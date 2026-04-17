#include <SPI.h>
#include <mcp_can.h>
#include <Wire.h>
#include <SensirionI2cSht4x.h>
#include <Adafruit_INA219.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ---------- WIFI ----------
const char* ssid = "tarun";
const char* password = "12345678";

// ---------- MQTT ----------
const char* mqtt_server = "192.168.137.33";
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// ---------- CAN ----------
#define CAN_CS 5
MCP_CAN CAN(CAN_CS);

// ---------- SHT40 ----------
SensirionI2cSht4x sht4x;

// ---------- INA219 ----------
Adafruit_INA219 ina219;

// ---------- Flame & LED ----------
#define FLAME_PIN 27
#define LED_PIN   14   // ✅ FIXED (NO SEMICOLON)

// ---------- CAN DATA ----------
volatile int canTemp  = 0;
volatile int canShock = 0;
volatile int canLaser = 0;

// ---------- SENSOR DATA ----------
volatile float shtTemp = 0;
volatile float shtHum  = 0;
volatile int flameStatus = 0;

volatile float busVoltage = 0;
volatile float current_mA = 0;
volatile float power_mW   = 0;

// ---------- WIFI ----------
void setup_wifi() {
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
}

// ---------- MQTT ----------
void reconnect() {
  while (!client.connected()) {
    client.connect("ESP32_Node2");
    delay(1000);
  }
}

// ---------- TASK 1 : CAN ----------
void TaskCAN(void *pvParameters) {
  while (1) {
    if (CAN.checkReceive() == CAN_MSGAVAIL) {
      unsigned char len;
      unsigned char buf[8];
      long unsigned int rxId;

      CAN.readMsgBuf(&rxId, &len, buf);

      if (len >= 1) {
        switch (rxId) {
          case 0x101: canTemp  = buf[0]; break;
          case 0x102: canShock = buf[0]; break;
          case 0x103: canLaser = buf[0]; break;
          default: break;
        }
      }
    }
    vTaskDelay(5 / portTICK_PERIOD_MS);
  }
}

// ---------- TASK 2 : SENSOR ----------
void TaskSensor(void *pvParameters) {
  while (1) {
    float t, h;

    sht4x.measureHighPrecision(t, h);
    shtTemp = t;
    shtHum  = h;

    busVoltage = ina219.getBusVoltage_V();
    current_mA = ina219.getCurrent_mA();
    power_mW   = ina219.getPower_mW();

    flameStatus = digitalRead(FLAME_PIN);

    digitalWrite(
      LED_PIN,
      (flameStatus == HIGH || shtTemp > 50) ? HIGH : LOW
    );

    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

// ---------- TASK 3 : MQTT ----------
void TaskMQTT(void *pvParameters) {
  while (1) {
    if (!client.connected()) reconnect();
    client.loop();

    String payload = "{";
    payload += "\"node\":\"node2\",";
    payload += "\"sht_temp\":" + String(shtTemp, 2) + ",";
    payload += "\"sht_humidity\":" + String(shtHum, 2) + ",";
    payload += "\"can_temp\":" + String(canTemp) + ",";
    payload += "\"can_shock\":" + String(canShock) + ",";
    payload += "\"can_laser\":" + String(canLaser) + ",";
    payload += "\"voltage\":" + String(busVoltage, 2) + ",";
    payload += "\"current_mA\":" + String(current_mA, 2) + ",";
    payload += "\"power_mW\":" + String(power_mW, 2) + ",";
    payload += "\"fire_alert\":" + String(flameStatus);
    payload += "}";

    client.publish("factory/line1/node2/data", payload.c_str());
    Serial.println(payload);

    vTaskDelay(2000 / portTICK_PERIOD_MS);
  }
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);

  Wire.begin(21, 22);

  pinMode(FLAME_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);

  CAN.begin(MCP_ANY, CAN_500KBPS, MCP_8MHZ);
  CAN.setMode(MCP_NORMAL);

  sht4x.begin(Wire, 0x44);

  if (!ina219.begin()) {
    Serial.println("INA219 NOT detected!");
  }

  xTaskCreatePinnedToCore(TaskCAN, "CAN", 4096, NULL, 3, NULL, 0);
  xTaskCreatePinnedToCore(TaskSensor, "Sensor", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(TaskMQTT, "MQTT", 4096, NULL, 1, NULL, 1);

  Serial.println("Receiver Node Ready");
}

// ---------- LOOP ----------
void loop() {
  // RTOS handles everything
}