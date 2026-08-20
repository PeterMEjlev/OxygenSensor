#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DFRobot_OxygenSensor.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

// DFRobot Gravity I2C O2 sensor (SEN0322).
// Default I2C address with the dial in its shipped position is ADDRESS_3 (0x73).
// If you've moved the address dial, change this to ADDRESS_0/1/2 (0x70/0x71/0x72).
#define OXYGEN_ADDRESS ADDRESS_3
// Number of samples the sensor library averages per read (1-100). Higher = smoother
// but laggier; 3 keeps the filter delay to ~3 s so the reading tracks gas changes.
#define OXYGEN_COLLECT_NUMBER 3

// Active buzzer driven directly off XIAO D10 (GPIO10). Keep beeps short so the
// pin isn't sourcing current for long stretches (no transistor in the path).
// NOTE: avoid D6/GPIO21 here — that's UART0 TX, so the ROM boot log chirps the
// buzzer at power-up. D10 is a plain GPIO and stays quiet during boot.
#define BUZZER_PIN 10
#define OXYGEN_ALARM_THRESHOLD 0.5f   // beep when reading drops below this %
#define ALARM_REPEAT_MS 5000UL         // re-beep every 5 s while still below

// LiPo battery monitor. The pack feeds A0 (D0 / GPIO2) through a 2-resistor
// divider, so the pin sees half the real pack voltage.
#define BATTERY_PIN A0
#define BATTERY_DIVIDER 2.0f          // multiply pin voltage by this for real V
#define BATTERY_FULL_V 4.2f           // 1S LiPo fully charged -> 100%
#define BATTERY_EMPTY_V 3.3f          // safe cutoff -> 0%
#define BATTERY_SPLASH_MS 3000UL      // show battery % this long at startup

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DFRobot_OxygenSensor oxygenSensor;

bool oxygenSensorReady = false;
float oxygenLevel = 0.0f;

bool alarmActive = false;          // true while we're in a low-O2 episode
unsigned long lastBeepMs = 0;      // millis() of the last alarm beep

// A short, attention-grabbing pattern of three quick beeps (~0.5 s total).
void alarmBeep() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(80);
    digitalWrite(BUZZER_PIN, LOW);
    delay(80);
  }
}

// Read A0 and return the real battery voltage. analogReadMilliVolts() applies
// the ESP32-C3's factory ADC calibration, so it already gives the true pin
// voltage in mV; we just undo the resistor divider.
float readBatteryVoltage() {
  float pinVolts = analogReadMilliVolts(BATTERY_PIN) / 1000.0f;
  return pinVolts * BATTERY_DIVIDER;
}

// Rough 1S LiPo state-of-charge: linear between empty and full, clamped 0-100.
int batteryPercent(float voltage) {
  float pct = (voltage - BATTERY_EMPTY_V) / (BATTERY_FULL_V - BATTERY_EMPTY_V) * 100.0f;
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  return (int)(pct + 0.5f);
}

// Startup splash: big battery percentage with the measured voltage underneath.
void showBatterySplash() {
  float voltage = readBatteryVoltage();
  int pct = batteryPercent(voltage);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("Battery");
  display.setTextSize(3);
  display.setCursor(0, 9);
  display.print(pct);
  display.print("%");
  // Voltage in the bottom-right corner, e.g. "4.05V".
  display.setTextSize(1);
  display.setCursor(86, 24);
  display.print(voltage, 2);
  display.print("V");
  display.display();
}

void setup() {
  Serial.begin(115200);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // XIAO ESP32-C3: SDA=D4 (GPIO6), SCL=D5 (GPIO7)
  Wire.begin(6, 7);

  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("SSD1306 not found — check wiring");
    while (true);
  }

  oxygenSensorReady = oxygenSensor.begin(OXYGEN_ADDRESS);
  if (!oxygenSensorReady) {
    Serial.println("O2 sensor not found — check wiring/address");
  }

  // Show the battery percentage for the first few seconds, which also gives the
  // O2 sensor a moment to warm up before the main loop starts reading it.
  showBatterySplash();
  delay(BATTERY_SPLASH_MS);
}

void loop() {
  if (oxygenSensorReady) {
    oxygenLevel = oxygenSensor.getOxygenData(OXYGEN_COLLECT_NUMBER);
    Serial.print("O2: ");
    Serial.print(oxygenLevel, 1);
    Serial.println(" %");
  }

  // Low-oxygen alarm: beep on first detection, then repeat every 5 s while
  // the reading stays below the threshold. Clears once O2 recovers.
  if (oxygenSensorReady && oxygenLevel < OXYGEN_ALARM_THRESHOLD) {
    if (!alarmActive || millis() - lastBeepMs >= ALARM_REPEAT_MS) {
      alarmBeep();
      lastBeepMs = millis();
      alarmActive = true;
    }
  } else {
    alarmActive = false;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  // "O" big, "2" as a lowered subscript.
  display.setTextSize(3);
  display.setCursor(0, 4);
  display.print("O");
  display.setTextSize(2);
  display.setCursor(18, 12);
  display.print("2");
  // Reading with one decimal, e.g. "20.9%". Starts at x=34 so "XX.X%" (90 px
  // wide at text size 3) ends at 124, just inside the 128 px display.
  display.setTextSize(3);
  display.setCursor(34, 4);
  if (oxygenSensorReady) {
    display.print(oxygenLevel, 1);
    display.print("%");
  } else {
    display.print("--");
  }
  display.display();

  delay(800);
}
