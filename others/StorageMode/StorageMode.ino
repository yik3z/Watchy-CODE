#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <GxEPD2_BW.h>

#define SDA_PIN 21
#define SCL_PIN 22
#define TOUCH_ADDRESS 0x38
#define TOUCH_POWER_REGISTER 0xA5
#define TOUCH_HIBERNATE_MODE 0x03
#define TOUCH_INTERRUPT_PIN 34

GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(5, 10, 9, 19));

bool hibernateTouchscreen() {
  Wire.beginTransmission(TOUCH_ADDRESS);
  Wire.write(TOUCH_POWER_REGISTER);
  Wire.write(TOUCH_HIBERNATE_MODE);
  return Wire.endTransmission() == 0;
}

void stopOnError(const char *message) {
  Serial.println(message);
  Serial.flush();
  while (true) {
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);

  display.init(0, false);
  display.setFullWindow();
  display.fillScreen(GxEPD_WHITE);
  display.display(false, false);
  display.hibernate();

  Wire.begin(SDA_PIN, SCL_PIN);
  if (!hibernateTouchscreen()) {
    stopOnError("ERROR: Could not hibernate the touchscreen; not entering sleep.");
  }
  pinMode(TOUCH_INTERRUPT_PIN, INPUT);

  const esp_err_t wakeSourceResult =
      esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (wakeSourceResult != ESP_OK) {
    Serial.printf("ERROR: Could not disable wake sources (%d); not entering sleep.\n",
                  static_cast<int>(wakeSourceResult));
    Serial.flush();
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Display is white; entering storage mode.");
  Serial.println("Reset or power-cycle the watch to wake it.");
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {
}
