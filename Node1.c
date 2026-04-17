#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <mcp_can.h>

// -------- OLED --------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define OLED_ADDR     0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// -------- BMP280 --------
Adafruit_BMP280 bmp;

// -------- MCP2515 CAN --------
#define CAN_CS 5
MCP_CAN CAN(CAN_CS);

// -------- Pins --------
int ldrPin    = 34;
int buzzerPin = 25;
int shockPin  = 26;

int threshold = 2500;

// -------- Timing --------
unsigned long lastOledUpdate = 0;
unsigned long lastCanSend    = 0;

const unsigned long oledInterval = 300;
const unsigned long canInterval  = 500;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(21, 22);
  Wire.setClock(100000);

  if (!bmp.begin(0x76)) {
    Serial.println("BMP280 not found!");
    while (1);
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED not found!");
    while (1);
  }

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  pinMode(buzzerPin, OUTPUT);
  pinMode(shockPin, INPUT);

  analogReadResolution(12);
  analogSetPinAttenuation(ldrPin, ADC_11db);

  if (CAN.begin(MCP_ANY, CAN_500KBPS, MCP_8MHZ) == CAN_OK) {
    Serial.println("CAN Init OK!");
  } else {
    Serial.println("CAN Init FAIL!");
    while (1);
  }
  CAN.setMode(MCP_NORMAL);
}

void loop() {
  float temp = bmp.readTemperature();
  int shockValue = digitalRead(shockPin);
  int ldrValue   = analogRead(ldrPin);

  bool laserOK = (ldrValue >= threshold);

  // -------- Buzzer --------
  digitalWrite(buzzerPin, laserOK ? LOW : HIGH);

  // -------- OLED --------
  if (millis() - lastOledUpdate >= oledInterval) {
    lastOledUpdate = millis();

    display.clearDisplay();

    display.setCursor(0, 0);
    display.print("Temperature:");
    display.setCursor(0, 12);
    display.print(temp);
    display.println(" C");

    display.setCursor(0, 28);
    display.print("Shock: ");
    display.println(shockValue ? "DETECTED" : "NORMAL");

    display.setCursor(0, 44);
    display.print("Laser: ");
    display.print(laserOK ? "OK" : "BREAK");

    display.display();
  }

  // -------- CAN SEND (ONE ID PER SENSOR) --------
  if (millis() - lastCanSend >= canInterval) {
    lastCanSend = millis();

    unsigned char data[1];

    // Temperature
    data[0] = (int)temp;
    CAN.sendMsgBuf(0x101, 0, 1, data);

    // Shock
    data[0] = shockValue;
    CAN.sendMsgBuf(0x102, 0, 1, data);

    // Laser
    data[0] = laserOK;
    CAN.sendMsgBuf(0x103, 0, 1, data);
  }
}