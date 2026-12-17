#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>

// --- WiFi & MQTT Configuration ---
const char* WIFI_SSID     = "WIFI_NAME";
const char* WIFI_PASSWORD = "PASSWORD";
const char* MQTT_SERVER   = "mqtt-dashboard.com";
const int   MQTT_PORT     = 1883;

// --- Pin Definitions ---
#define LED_PIN           4
#define DHT_PIN           5
#define DHT_TYPE          DHT22
#define MQ2_PIN           34   // ADC1 pin (safe alongside WiFi)
#define SERVO_PIN         18

// --- OLED Configuration ---
#define SCREEN_WIDTH      128
#define SCREEN_HEIGHT     64
#define OLED_RESET        -1
#define OLED_ADDR         0x3C

// --- Gas Threshold (12-bit ADC: 0 - 4095) ---
#define GAS_ALERT_LIMIT   1800

// --- MQTT Topics ---
const char* TOPIC_LED     = "home/led";
const char* TOPIC_FAN     = "home/fan";
const char* TOPIC_REQUEST = "home/command";
const char* TOPIC_DATA    = "home/environment";

// --- Objects ---
WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Servo fanServo;

// --- State & Continuous Sweep Variables ---
bool ledState = false;
bool fanState = false;

unsigned long lastServoMove = 0;
const int servoInterval = 15;   // Lower = faster sweep (ms)
int servoPos = 0;
int servoStep = 5;              // Degrees moved per step

// --- Display Status Message on OLED ---
void showStatus(const String& line1, const String& line2 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 16);
  display.println(line1);
  if (line2.length() > 0) {
    display.setCursor(0, 34);
    display.println(line2);
  }
  display.display();
}

// --- Display Sensor Dashboard on OLED ---
void updateOLED(float temp, float hum, int gasVal, bool gasAlert) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("SMART HOME MONITOR"));
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

  display.setCursor(0, 16);
  display.printf("Temp : %.1f C\n", temp);

  display.setCursor(0, 28);
  display.printf("Hum  : %.1f %%\n", hum);

  display.setCursor(0, 40);
  display.printf("Gas  : %d %s\n", gasVal, gasAlert ? "[ALERT!]" : "[OK]");

  display.drawLine(0, 52, 128, 52, SSD1306_WHITE);
  display.setCursor(0, 55);
  display.printf("LED:%s  FAN:%s", ledState ? "ON " : "OFF", fanState ? "ON " : "OFF");

  display.display();
}

// --- MQTT Callback Handler ---
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();
  msg.toUpperCase();

  String topicStr = String(topic);
  Serial.printf("MQTT [%s]: %s\n", topic, msg.c_str());

  // 1. LED Control
  if (topicStr == TOPIC_LED) {
    if (msg == "ON") {
      digitalWrite(LED_PIN, HIGH);
      ledState = true;
      client.publish(TOPIC_DATA, "LED turned ON");
      showStatus("LED Control", "Status: ON");
    } else if (msg == "OFF") {
      digitalWrite(LED_PIN, LOW);
      ledState = false;
      client.publish(TOPIC_DATA, "LED turned OFF");
      showStatus("LED Control", "Status: OFF");
    }
  }

  // 2. Fan Control 
  else if (topicStr == TOPIC_FAN) {
    if (msg == "ON") {
      fanState = true;
      client.publish(TOPIC_DATA, "Fan turned ON");
      showStatus("Fan Control", "Status: RUNNING");
    } else if (msg == "OFF") {
      fanState = false;
      servoPos = 0;
      fanServo.write(0); 
      client.publish(TOPIC_DATA, "Fan turned OFF");
      showStatus("Fan Control", "Status: OFF");
    }
  }

  // 3. On-Demand Sensor Telemetry
  else if (topicStr == TOPIC_REQUEST && msg == "READ") {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    int gasRaw = analogRead(MQ2_PIN);
    bool gasAlert = (gasRaw >= GAS_ALERT_LIMIT);

    if (isnan(t) || isnan(h)) {
      client.publish(TOPIC_DATA, "Sensor Error: DHT22 read failed");
      showStatus("Sensor Error!", "Check DHT22 wiring");
      return;
    }

    updateOLED(t, h, gasRaw, gasAlert);

    String dataMsg = "Temp: " + String(t, 1) + "C, Hum: " + String(h, 1) +
                     "%, Gas: " + String(gasRaw) + (gasAlert ? " (ALERT!)" : " (OK)");

    client.publish(TOPIC_DATA, dataMsg.c_str());
    Serial.println("Published: " + dataMsg);
  }
}

// --- MQTT Reconnect with Unique Client ID ---
void reconnect() {
  while (!client.connected()) {
    String clientId = "ESP32_SmartHome_" + String(random(0xffff), HEX);
    Serial.print("Connecting to MQTT as " + clientId + "...");

    if (client.connect(clientId.c_str())) {
      Serial.println(" Connected!");
      client.subscribe(TOPIC_LED);
      client.subscribe(TOPIC_FAN);
      client.subscribe(TOPIC_REQUEST);
      showStatus("MQTT Connected!", "Send 'READ' to update");
    } else {
      Serial.printf(" Failed (rc=%d). Retrying in 2s...\n", client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(MQ2_PIN, INPUT);
  dht.begin();

  fanServo.attach(SERVO_PIN);
  fanServo.write(0); 

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("SSD1306 allocation failed!"));
    for (;;);
  }
  showStatus("Booting System...", "Connecting WiFi");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected! IP: " + WiFi.localIP().toString());
  showStatus("WiFi Connected", WiFi.localIP().toString());

  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  if (fanState && (millis() - lastServoMove >= servoInterval)) {
    lastServoMove = millis();
    servoPos += servoStep;

    if (servoPos >= 180) {
      servoPos = 180;
      servoStep = -servoStep; // Reverse direction
    } else if (servoPos <= 0) {
      servoPos = 0;
      servoStep = -servoStep; // Reverse direction
    }

    fanServo.write(servoPos);
  }
}