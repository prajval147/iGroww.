#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Preferences.h>

// OLED Display Settings (0.91" 128x32)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

// Pin Definitions (ESP32 DevKit + L293D Module)
#define BUTTON_PIN      15  // Crop select push button (to GND)
#define SOIL_AO_PIN     34  // Soil moisture analog output
#define RAIN_AO_PIN     35  // Raindrop analog output
#define SOIL_PWR_PIN    25  // Switched VCC for soil sensor
#define RAIN_PWR_PIN    26  // Switched VCC for rain sensor
#define MOTOR_IN1_PIN   27  // L293D IN1
#define MOTOR_IN2_PIN   14  // L293D IN2
#define ONE_WIRE_BUS    18  // DS18B20 Data pin

// Sensor Calibration (Replace with your actual dry and wet ADC readings)
const int SOIL_DRY = 3500;
const int SOIL_WET = 1400;
const int RAIN_DRY = 3500;
const int RAIN_WET = 1400;

struct CropProfile {
  const char* name;
  int minMoisture; // Turn ON only when moisture drops below this %
  int maxMoisture; // Turn OFF at or above this %
  float minTemp;   // Cold hold threshold (°C)
  float maxTemp;   // Heat hold threshold (°C)
};

const int NUM_CROPS = 5;
CropProfile crops[NUM_CROPS] = {
  {"Tomato", 40, 65, 18.0, 30.0},
  {"Rice",   75, 90, 20.0, 35.0},
  {"Wheat",  30, 50, 12.0, 25.0},
  {"Chilli", 35, 60, 20.0, 32.0},
  {"Cactus", 15, 30, 15.0, 35.0}
};

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature tempSensor(&oneWire);
Preferences prefs;

int activeCrop = 0;
int soilPercent = 0;
int rainPercent = 0;
float currentTemp = 25.0;
String pumpStatus = "OPTIMAL";
bool pumpRunning = false;

unsigned long lastButtonPress = 0;
unsigned long lastSensorRead = 0;
const unsigned long SENSOR_INTERVAL = 1000;

void setMotor(bool turnOn) {
  pumpRunning = turnOn;
  if (turnOn) {
    digitalWrite(MOTOR_IN1_PIN, HIGH);
    digitalWrite(MOTOR_IN2_PIN, LOW);
  } else {
    digitalWrite(MOTOR_IN1_PIN, LOW);
    digitalWrite(MOTOR_IN2_PIN, LOW);
  }
}

int readSensorPercent(int pwrPin, int analogPin, int dryVal, int wetVal) {
  digitalWrite(pwrPin, HIGH);
  delay(15);
  long sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(analogPin);
    delay(2);
  }
  digitalWrite(pwrPin, LOW);

  int raw = sum / 8;
  int pct = map(raw, dryVal, wetVal, 0, 100);
  return constrain(pct, 0, 100);
}

void updateOLED() {
  CropProfile crop = crops[activeCrop];
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print(F("Crop "));
  display.print(activeCrop + 1);
  display.print(F(" : "));
  display.print(crop.name);

  display.setCursor(0, 12);
  display.print(F("Soil:"));
  display.print(soilPercent);
  display.print(F("% Tgt:"));
  display.print(crop.minMoisture);
  display.print(F("-"));
  display.print(crop.maxMoisture);
  display.print(F("%"));

  display.setCursor(0, 24);
  display.print(F("Rain:"));
  display.print(rainPercent);
  display.print(F("% | "));
  display.print(pumpStatus);

  display.display();
}

void evaluateIrrigation() {
  CropProfile crop = crops[activeCrop];

  if (rainPercent > 20) {
    setMotor(false);
    pumpStatus = "RAIN HOLD";
    return;
  }

  if (currentTemp != DEVICE_DISCONNECTED_C) {
    if (currentTemp < crop.minTemp) {
      setMotor(false);
      pumpStatus = "COLD HOLD";
      return;
    }
    if (currentTemp > (crop.maxTemp + 3.0) && soilPercent >= (crop.minMoisture - 15)) {
      setMotor(false);
      pumpStatus = "HEAT HOLD";
      return;
    }
  }

  if (soilPercent < crop.minMoisture) {
    setMotor(true);
    pumpStatus = "PUMP:ON";
  } else if (soilPercent >= crop.maxMoisture) {
    setMotor(false);
    pumpStatus = "OPTIMAL";
  } else if (!pumpRunning) {
    setMotor(false);
    pumpStatus = "OPTIMAL";
  } else {
    pumpStatus = "PUMP:ON";
  }
}

void setup() {
  Serial.begin(115200);

  digitalWrite(MOTOR_IN1_PIN, LOW);
  digitalWrite(MOTOR_IN2_PIN, LOW);
  pinMode(MOTOR_IN1_PIN, OUTPUT);
  pinMode(MOTOR_IN2_PIN, OUTPUT);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(SOIL_PWR_PIN, OUTPUT);
  pinMode(RAIN_PWR_PIN, OUTPUT);

  digitalWrite(SOIL_PWR_PIN, LOW);
  digitalWrite(RAIN_PWR_PIN, LOW);

  prefs.begin("irrigation", false);
  activeCrop = prefs.getInt("crop", 0);
  if (activeCrop < 0 || activeCrop >= NUM_CROPS) activeCrop = 0;

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
  }

  tempSensor.begin();

  soilPercent = readSensorPercent(SOIL_PWR_PIN, SOIL_AO_PIN, SOIL_DRY, SOIL_WET);
  rainPercent = readSensorPercent(RAIN_PWR_PIN, RAIN_AO_PIN, RAIN_DRY, RAIN_WET);
  tempSensor.requestTemperatures();
  currentTemp = tempSensor.getTempCByIndex(0);

  evaluateIrrigation();
  updateOLED();
}

void loop() {
  unsigned long now = millis();

  if (digitalRead(BUTTON_PIN) == LOW && (now - lastButtonPress > 250)) {
    lastButtonPress = now;
    activeCrop = (activeCrop + 1) % NUM_CROPS;
    prefs.putInt("crop", activeCrop);

    evaluateIrrigation();
    updateOLED();

    Serial.print(F("Switched to Crop "));
    Serial.print(activeCrop + 1);
    Serial.print(F(": "));
    Serial.println(crops[activeCrop].name);
  }

  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    soilPercent = readSensorPercent(SOIL_PWR_PIN, SOIL_AO_PIN, SOIL_DRY, SOIL_WET);
    rainPercent = readSensorPercent(RAIN_PWR_PIN, RAIN_AO_PIN, RAIN_DRY, RAIN_WET);
    tempSensor.requestTemperatures();
    currentTemp = tempSensor.getTempCByIndex(0);

    evaluateIrrigation();
    updateOLED();

    Serial.print(F("Crop: "));
    Serial.print(crops[activeCrop].name);
    Serial.print(F(" | Soil: "));
    Serial.print(soilPercent);
    Serial.print(F("% | Rain: "));
    Serial.print(rainPercent);
    Serial.print(F("% | Temp: "));
    Serial.print(currentTemp);
    Serial.print(F("C | Status: "));
    Serial.println(pumpStatus);
  }
}