#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <esp_sleep.h>

// Select 0 = ESP32 only, 1 = touchscreen, 2 = e-paper, 3 = touchscreen + e-paper.
// For stages 0-2, disconnect untested peripherals with power off and avoid floating inputs.
// The RTC remains powered/running, but no RTC or other wake source is enabled.
#define TEST_STAGE 3

// Used when TEST_STAGE includes the touchscreen: 1 = monitor, 3 = hibernate.
#define TOUCH_POWER_MODE 3

#define SDA_PIN 21
#define SCL_PIN 22
#define TOUCH_ADDRESS 0x38
#define TOUCH_INT_PIN 34
#define DISPLAY_CS_PIN 5
#define DISPLAY_DC_PIN 10
#define DISPLAY_RESET_PIN 9
#define DISPLAY_BUSY_PIN 19

#define TOUCH_MODE_MONITOR 1
#define TOUCH_MODE_HIBERNATE 3

#if TEST_STAGE < 0 || TEST_STAGE > 3
#error TEST_STAGE must be between 0 and 3
#endif

#if TOUCH_POWER_MODE != TOUCH_MODE_MONITOR && TOUCH_POWER_MODE != TOUCH_MODE_HIBERNATE
#error TOUCH_POWER_MODE must be 1 (monitor) or 3 (hibernate)
#endif

bool writeTouchRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(TOUCH_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

void sendDisplayCommand(uint8_t command, const uint8_t *data, size_t length) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(DISPLAY_CS_PIN, LOW);
  digitalWrite(DISPLAY_DC_PIN, LOW);
  SPI.transfer(command);

  if (length > 0) {
    digitalWrite(DISPLAY_DC_PIN, HIGH);
    for (size_t i = 0; i < length; ++i) {
      SPI.transfer(data[i]);
    }
  }

  digitalWrite(DISPLAY_CS_PIN, HIGH);
  SPI.endTransaction();
}

void sendDisplayCommand(uint8_t command) {
  sendDisplayCommand(command, nullptr, 0);
}

void prepareTouchscreen() {
  Wire.begin(SDA_PIN, SCL_PIN);
  const bool configured =
      writeTouchRegister(0x80, 128) &&
      writeTouchRegister(0x87, 5) &&
      writeTouchRegister(0xA4, 0) &&
      writeTouchRegister(0x88, 80) &&
      writeTouchRegister(0x89, 80) &&
      writeTouchRegister(0xA5, TOUCH_POWER_MODE);

  if (!configured) {
    Serial.println("ERROR: FT6336U I2C setup failed; not entering sleep.");
    Serial.flush();
    while (true) {
      delay(1000);
    }
  }

  Serial.print("FT6336U set to ");
  Serial.println(TOUCH_POWER_MODE == TOUCH_MODE_HIBERNATE ? "hibernate." : "monitor.");
}

void prepareDisplay() {
  pinMode(DISPLAY_CS_PIN, OUTPUT);
  digitalWrite(DISPLAY_CS_PIN, HIGH);
  pinMode(DISPLAY_DC_PIN, OUTPUT);
  digitalWrite(DISPLAY_DC_PIN, HIGH);
  pinMode(DISPLAY_RESET_PIN, OUTPUT);
  digitalWrite(DISPLAY_RESET_PIN, HIGH);
  pinMode(DISPLAY_BUSY_PIN, INPUT);

  SPI.begin();

  digitalWrite(DISPLAY_RESET_PIN, LOW);
  delay(10);
  digitalWrite(DISPLAY_RESET_PIN, HIGH);
  delay(10);

  sendDisplayCommand(0x12);
  delay(10);

  const uint8_t driverOutput[] = {0xC7, 0x00, 0x00};
  sendDisplayCommand(0x01, driverOutput, sizeof(driverOutput));
  const uint8_t borderWaveform = 0x05;
  sendDisplayCommand(0x3C, &borderWaveform, 1);
  const uint8_t temperatureSensor = 0x80;
  sendDisplayCommand(0x18, &temperatureSensor, 1);

  const uint8_t entryMode = 0x03;
  sendDisplayCommand(0x11, &entryMode, 1);
  const uint8_t xArea[] = {0x00, 0x18};
  sendDisplayCommand(0x44, xArea, sizeof(xArea));
  const uint8_t yArea[] = {0x00, 0x00, 0xC7, 0x00};
  sendDisplayCommand(0x45, yArea, sizeof(yArea));
  const uint8_t xCounter = 0x00;
  sendDisplayCommand(0x4E, &xCounter, 1);
  const uint8_t yCounter[] = {0x00, 0x00};
  sendDisplayCommand(0x4F, yCounter, sizeof(yCounter));

  const uint8_t deepSleep = 0x01;
  sendDisplayCommand(0x10, &deepSleep, 1);
  Serial.println("E-paper controller sent to hibernate.");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("Deep-sleep current test");
  Serial.printf("Test stage: %d\n", TEST_STAGE);

  if (TEST_STAGE == 1 || TEST_STAGE == 3) {
    prepareTouchscreen();
  }

  if (TEST_STAGE == 2 || TEST_STAGE == 3) {
    prepareDisplay();
  }

  pinMode(TOUCH_INT_PIN, INPUT);
  const esp_err_t wakeSourceResult = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (wakeSourceResult != ESP_OK) {
    Serial.printf("ERROR: Could not disable wake sources (%d); not entering sleep.\n",
                  static_cast<int>(wakeSourceResult));
    Serial.flush();
    while (true) {
      delay(1000);
    }
  }

  Serial.println("No wake sources enabled; reset the watch to wake it.");
  Serial.println("Ensure the battery is powering the watch, then disconnect USB to measure.");
  Serial.flush();
  delay(10000);

  esp_deep_sleep_start();
}

void loop() {
}
