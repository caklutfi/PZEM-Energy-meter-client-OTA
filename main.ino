#include <WiFi.h>
#include <WiFiManager.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- Config Pin ---
const int RESET_PIN   = 7;  
const int I2C_SDA     = 8;
const int I2C_SCL     = 9;

// --- Config MQTT ---
const char* mqtt_server = "test.mosquitto.org";
const char* mqtt_topic  = "caklutfi/power/pzem_main";

// --- Objects ---
Adafruit_SSD1306 display(128, 64, &Wire, -1);
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long buttonPressTime = 0;
bool buttonActive = false;

// --- UI: Progress Bar ---
void drawProgress(int percentage, String label) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 5);
  display.println("DISPLAY NODE BOOT...");
  
  display.setCursor(0, 20);
  display.println(label);
  
  display.drawRect(0, 35, 128, 12, SSD1306_WHITE);
  int width = map(percentage, 0, 100, 0, 124);
  display.fillRect(2, 37, width, 8, SSD1306_WHITE);
  
  display.setCursor(50, 52);
  display.printf("%d%%", percentage);
  display.display();
}

// --- Callback: Menangkap Data dari MQTT ---
void callback(char* topic, byte* payload, unsigned int length) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payload, length);

  if (error) {
    Serial.print("Deserialize failed: ");
    Serial.println(error.f_str());
    return;
  }

  // Mengambil data hasil kiriman Sensor Node
  float v = doc["v"]; 
  float i = doc["i"];
  float p = doc["p"];
  float e = doc["e_today"];

  // Update Tampilan OLED
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0,0);
  display.printf("V: %.1fV  I: %.2fA", v, i);
  
  display.setCursor(0, 20);
  display.setTextSize(2);
  display.printf("%.1f W", p);
  
  display.setTextSize(1);
  display.setCursor(0, 50);
  display.printf("Energy: %.2f kWh", e);
  display.display();
  
  Serial.println("[MQTT] Data Updated on OLED");
}

void setup() {
  // Turunkan frekuensi agar dingin
  setCpuFrequencyMhz(80);
  
  Serial.begin(115200);
  pinMode(RESET_PIN, INPUT_PULLUP);
  
  Wire.begin(I2C_SDA, I2C_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { for(;;); }

  drawProgress(20, "Init Display...");
  
  // WiFi Manager
  WiFiManager wm;
  drawProgress(50, "Connecting WiFi...");
  if (!wm.autoConnect("PZEM-Display-Portal")) {
    ESP.restart();
  }

  drawProgress(80, "Connecting MQTT...");
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  ArduinoOTA.setHostname("esp32c3-display-node");
  ArduinoOTA.begin();

  drawProgress(100, "Ready!");
  delay(1000);
}

void handleResetButton() {
  if (digitalRead(RESET_PIN) == LOW) {
    if (!buttonActive) { buttonActive = true; buttonPressTime = millis(); }
    long duration = (millis() - buttonPressTime) / 1000;
    
    if (duration >= 1) {
      display.clearDisplay();
      display.setCursor(0, 10);
      display.printf("Reset WiFi in: %ds", 10 - (int)duration);
      display.display();
    }
    if (duration >= 10) {
      WiFiManager wm;
      wm.resetSettings();
      ESP.restart();
    }
  } else { buttonActive = false; }
}

void loop() {
  ArduinoOTA.handle();
  handleResetButton();

  if (!client.connected()) {
    String clientId = "C3Display-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      client.subscribe(mqtt_topic);
      Serial.println("MQTT Connected & Subscribed");
    } else {
      delay(5000);
    }
  }
  client.loop();
}
