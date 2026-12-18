#include <Arduino.h>
#include <Matter.h>

// Primary light objects for traffic light functionality
MatterDimmableLight greenLight;
MatterDimmableLight yellowLight;
MatterDimmableLight redLight;

// Define switches for expanded functionality
MatterOnOffLight oneAtATimeLight;

// Hardware PWM pins
const uint8_t PIN_CH1 = 1;
const uint8_t PIN_CH2 = 2;
const uint8_t PIN_CH3 = 3;

// Helper to apply Matter state (0-254 brightness) to 8-bit PWM
void updateChannel(uint8_t pin, bool state, uint8_t brightness) {
  uint8_t duty = state ? map(brightness, 0, 254, 0, 255) : 0;
  analogWrite(pin, duty);
}

bool turnOffOtherPrimaryLights(MatterDimmableLight *lightToKeep) {
  bool success = true;

  if (lightToKeep != &greenLight && greenLight.getOnOff() && !greenLight.setOnOff(false)) {
    success = false;
  }
  if (lightToKeep != &yellowLight && yellowLight.getOnOff() && !yellowLight.setOnOff(false)) {
    success = false;
  }
  if (lightToKeep != &redLight && redLight.getOnOff() && !redLight.setOnOff(false)) {
    success = false;
  }

  return success;
}

bool enforceOneAtATime() {
  MatterDimmableLight *firstOnLight = nullptr;
  if (greenLight.getOnOff()) {
    firstOnLight = &greenLight;
  } else if (yellowLight.getOnOff()) {
    firstOnLight = &yellowLight;
  } else if (redLight.getOnOff()) {
    firstOnLight = &redLight;
  }

  return firstOnLight == nullptr || turnOffOtherPrimaryLights(firstOnLight);
}

bool handlePrimaryLightChange(MatterDimmableLight *light, uint8_t pin, bool state, uint8_t brightness) {
  if (state && oneAtATimeLight.getOnOff() && !turnOffOtherPrimaryLights(light)) {
    Serial.println("Failed to enforce one-at-a-time mode.");
    return false;
  }

  updateChannel(pin, state, brightness);
  return true;
}

void setup() {
  // Set device identification BEFORE Matter.begin()
  Matter.setVendorName("RJG2");
  Matter.setProductName("Traffic Light");
  Matter.setSerialNumber("RJG2-MT-0001");

  Serial.begin(115200);
  delay(2000); // Allow time for USB Serial monitor to connect

  pinMode(PIN_CH1, OUTPUT);
  pinMode(PIN_CH2, OUTPUT);
  pinMode(PIN_CH3, OUTPUT);

  // Initialize endpoints (default: Off, 50% brightness)
  greenLight.begin(false, 127);
  yellowLight.begin(false, 127);
  redLight.begin(false, 127);
  oneAtATimeLight.begin(false);

  // Register state-change callbacks
  greenLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(&greenLight, PIN_CH1, state, brightness);
  });

  yellowLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(&yellowLight, PIN_CH2, state, brightness);
  });

  redLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(&redLight, PIN_CH3, state, brightness);
  });

  oneAtATimeLight.onChange([](bool enabled) {
    if (enabled && !enforceOneAtATime()) {
      Serial.println("Failed to enforce one-at-a-time mode.");
      return false;
    }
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