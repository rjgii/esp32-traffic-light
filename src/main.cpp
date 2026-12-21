#include <Arduino.h>
#include <Matter.h>

// Primary light objects for traffic light functionality
MatterDimmableLight greenLight;
MatterDimmableLight yellowLight;
MatterDimmableLight redLight;

// Hardware PWM pins
const uint8_t PIN_CH1 = 1;
const uint8_t PIN_CH2 = 2;
const uint8_t PIN_CH3 = 3;

// Helper to apply Matter state (0-254 brightness) to 8-bit PWM
void updateChannel(uint8_t pin, bool state, uint8_t brightness) {
  uint8_t duty = state ? map(brightness, 0, 254, 0, 255) : 0;
  analogWrite(pin, duty);
}

bool handlePrimaryLightChange(uint8_t pin, bool state, uint8_t brightness) {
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

  // Register state-change callbacks
  greenLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(PIN_CH1, state, brightness);
  });

  yellowLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(PIN_CH2, state, brightness);
  });

  redLight.onChange([](bool state, uint8_t brightness) {
    return handlePrimaryLightChange(PIN_CH3, state, brightness);
  });

  // Start Matter stack over Thread
  Matter.begin();
  
  // For initial setup:
  // Serial.printf("Free Heap: %u | Largest Block: %u\n", 
  //             ESP.getFreeHeap(), 
  //             heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

  // if (!Matter.isDeviceCommissioned()) {
  //   Serial.println("\n--- Matter Device Ready for Commissioning ---");
  //   Serial.printf("Manual Pairing Code: %s\r\n", Matter.getManualPairingCode().c_str());
  //   Serial.printf("QR Code URL: %s\r\n", Matter.getOnboardingQRCodeUrl().c_str());
  // }

}

void loop() {
  // Hold the onboard BOOT button for 5s to factory reset Matter credentials.
  static bool buttonPressed = false;
  static uint32_t buttonPressedAt = 0;
  if (digitalRead(BOOT_PIN) == LOW) {
    if (!buttonPressed) {
      buttonPressed = true;
      buttonPressedAt = millis();
    } else if (millis() - buttonPressedAt >= 5000) {
      Serial.println("Decommissioning Matter device...");
      Matter.decommission();
      ESP.restart();
    }
  } else {
    buttonPressed = false;
  }
}