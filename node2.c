#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SensirionI2cSht4x.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ================== WIFI ==================
const char* ssid = "sai";
const char* password = "12345678";

// ================== MQTT ==================
const char* mqtt_server = "192.168.137.33";
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// ================== OLED ==================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ================== SHT40 ==================
SensirionI2cSht4x sht4x;

// ================== PINS ==================
#define LDR_PIN  34
#define LED_PIN  2

// ================== THRESHOLDS ==================
#define TEMP_THRESHOLD 40.0
#define LDR_THRESHOLD  2000

// ================== SHARED DATA ==================
float temperature = 0;
float humidity = 0;
int   ldrValue = 0;
int   fireAlert = 0;

// ================== WIFI ==================
void setupWiFi() {
  Serial.println("Connecting WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nWiFi Connected");
}

// ================== MQTT ==================
void reconnectMQTT() {
  while (!client.connected()) {
    if (client.connect("ESP32_NODE1")) {
      Serial.println("MQTT Connected");
    }
    delay(1000);
  }
}

// ================== TASK: SENSOR + OLED ==================
void TaskSensorDisplay(void *pv) {
  for (;;) {

    // ---- Read sensors ----
    sht4x.measureHighPrecision(temperature, humidity);
    ldrValue = analogRead(LDR_PIN);

    // ---- Fire logic ----
    if (temperature >= TEMP_THRESHOLD && ldrValue >= LDR_THRESHOLD) {
      digitalWrite(LED_PIN, HIGH);
      fireAlert = 1;
    } else {
      digitalWrite(LED_PIN, LOW);
      fireAlert = 0;
    }

    // ---- SERIAL ----
    Serial.print("Temp: ");
    Serial.print(temperature);
    Serial.print("  Hum: ");
    Serial.print(humidity);
    Serial.print("  LDR: ");
    Serial.print(ldrValue);
    Serial.print("  FIRE: ");
    Serial.println(fireAlert);

    // ---- OLED ----
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.println("Industrial Monitor");
    display.print("Temp: "); display.print(temperature); display.println(" C");
    display.print("Hum : "); display.print(humidity); display.println(" %");
    display.print("LDR : "); display.println(ldrValue);
    display.print("FIRE: "); display.println(fireAlert ? "ALERT" : "SAFE");

    display.display();

    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// ================== TASK: MQTT ==================
void TaskMQTT(void *pv) {
  for (;;) {
    if (!client.connected()) {
      reconnectMQTT();
    }
    client.loop();

    // ---- JSON WITH NODE1 ----
    String payload = "node1 {";
    payload += "\"temperature\":" + String(temperature, 2) + ",";
    payload += "\"humidity\":" + String(humidity, 2) + ",";
    payload += "\"ldr_value\":" + String(ldrValue) + ",";
    payload += "\"fire_alert\":" + String(fireAlert);
    payload += "}";

    client.publish("esp32/industrial/data", payload.c_str());
    Serial.println(payload);

    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ================== SETUP ==================
void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(21, 22);
  pinMode(LED_PIN, OUTPUT);

  analogReadResolution(12);
  analogSetPinAttenuation(LDR_PIN, ADC_11db);

  // OLED init
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED FAIL");
    while (1);
  }

  // SHT40 init
  sht4x.begin(Wire, SHT40_I2C_ADDR_44);
  sht4x.softReset();

  setupWiFi();
  client.setServer(mqtt_server, mqtt_port);

  // ---- CREATE TASKS ----
  xTaskCreatePinnedToCore(TaskSensorDisplay, "SensorDisplay",
                          4096, NULL, 2, NULL, 1);

  xTaskCreatePinnedToCore(TaskMQTT, "MQTT",
                          4096, NULL, 1, NULL, 0);
}

void loop() {
  // EMPTY (RTOS running)
}
