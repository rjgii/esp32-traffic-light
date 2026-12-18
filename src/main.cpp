#include <Arduino.h>
#include <Matter.h>

// Define three Matter Dimmable Light endpoints
MatterDimmableLight light1;
MatterDimmableLight light2;
MatterDimmableLight light3;

// Hardware PWM pins
const uint8_t PIN_CH1 = 1;
const uint8_t PIN_CH2 = 2;
const uint8_t PIN_CH3 = 3;

// Helper to apply Matter state (0-254 brightness) to 8-bit PWM
void updateChannel(uint8_t pin, bool state, uint8_t brightness) {
  uint8_t duty = state ? map(brightness, 0, 254, 0, 255) : 0;
  analogWrite(pin, duty);
}

void setup() {
  Serial.begin(115200);
  delay(2000); // Allow time for USB Serial monitor to connect

  pinMode(PIN_CH1, OUTPUT);
  pinMode(PIN_CH2, OUTPUT);
  pinMode(PIN_CH3, OUTPUT);

  // Initialize endpoints (default: Off, 50% brightness)
  light1.begin(false, 127);
  light2.begin(false, 127);
  light3.begin(false, 127);

  // Register state-change callbacks
  light1.onChange([](bool state, uint8_t brightness) {
    updateChannel(PIN_CH1, state, brightness);
    return true;
  });

  light2.onChange([](bool state, uint8_t brightness) {
    updateChannel(PIN_CH2, state, brightness);
    return true;
  });

  light3.onChange([](bool state, uint8_t brightness) {
    updateChannel(PIN_CH3, state, brightness);
    return true;
  });

  // Start Matter stack over Thread
  Matter.begin();

  if (!Matter.isDeviceCommissioned()) {
    Serial.println("\n--- Matter Device Ready for Commissioning ---");
    Serial.printf("Manual Pairing Code: %s\r\n", Matter.getManualPairingCode().c_str());
    Serial.printf("QR Code URL: %s\r\n", Matter.getOnboardingQRCodeUrl().c_str());
  }
}

void loop() {
  // Optional: Hold the onboard BOOT button (GPIO 9 on most H2 boards) for 5s to factory reset Matter credentials
  if (digitalRead(BOOT_PIN) == LOW) {
    delay(5000);
    if (digitalRead(BOOT_PIN) == LOW) {
      Serial.println("Decommissioning Matter device...");
      Matter.decommission();
      ESP.restart();
    }
  }
}