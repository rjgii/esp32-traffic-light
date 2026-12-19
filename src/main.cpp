#include <Arduino.h>
#include <Matter.h>

// Primary light objects for traffic light functionality
MatterDimmableLight greenLight;
MatterDimmableLight yellowLight;
MatterDimmableLight redLight;

// Define switches for expanded functionality
MatterOnOffLight oneAtATimeLight;
MatterOnOffLight letsPlayLight;
MatterOnOffLight partyModeLight;
MatterOnOffLight fadeModeLight;

// Hardware PWM pins
const uint8_t PIN_CH1 = 1;
const uint8_t PIN_CH2 = 2;
const uint8_t PIN_CH3 = 3;

constexpr uint32_t RED_LIGHT_DURATION_MS = 1000;
constexpr uint32_t YELLOW_LIGHT_ON_DURATION_MS = 1000;
constexpr uint32_t YELLOW_LIGHT_OFF_DURATION_MS = 500;
constexpr uint8_t YELLOW_FLASH_COUNT = 3;
constexpr uint32_t GAME_DURATION_MS = 30000;
constexpr uint32_t MIN_LIGHT_ON_TIME_MS = 2000;
constexpr uint32_t MAX_LIGHT_ON_TIME_MS = 5000;
constexpr uint32_t PARTY_MIN_LIGHT_ON_TIME_MS = 500;
constexpr uint32_t PARTY_MAX_LIGHT_ON_TIME_MS = 2000;
constexpr uint32_t PARTY_MIN_LIGHT_OFF_TIME_MS = 500;
constexpr uint32_t PARTY_MAX_LIGHT_OFF_TIME_MS = 2000;
constexpr uint32_t FADE_DURATION_MS = 8000;
constexpr uint32_t FADE_RAMP_DURATION_MS = FADE_DURATION_MS / 2;
constexpr uint32_t STARTUP_FADE_DURATION_MS = 2000;
constexpr uint32_t STARTUP_FADE_OVERLAP_MS = 500;
constexpr uint32_t STARTUP_FADE_START_INTERVAL_MS = STARTUP_FADE_DURATION_MS - STARTUP_FADE_OVERLAP_MS;

enum class PrimaryLight {
  Green,
  Yellow,
  Red
};

enum class GamePhase {
  Idle,
  RedLight,
  YellowOn,
  YellowOff,
  GreenIntro,
  RandomLights
};

struct PartyLightTimer {
  PrimaryLight light;
  uint32_t phaseStartedAt;
  uint32_t phaseDurationMs;
};

struct FadeLightState {
  PrimaryLight light;
  uint32_t startedAt;
  uint8_t peakPercent;
  bool active;
};

struct StartupFadeState {
  PrimaryLight light;
  uint32_t startedAt;
  bool active;
};

PartyLightTimer partyLightTimers[] = {
  {PrimaryLight::Green, 0, 0},
  {PrimaryLight::Yellow, 0, 0},
  {PrimaryLight::Red, 0, 0}
};

FadeLightState fadeLightStates[] = {
  {PrimaryLight::Green, 0, 0, false},
  {PrimaryLight::Yellow, 0, 0, false},
  {PrimaryLight::Red, 0, 0, false}
};

StartupFadeState startupFadeStates[] = {
  {PrimaryLight::Red, 0, false},
  {PrimaryLight::Yellow, 0, false},
  {PrimaryLight::Green, 0, false}
};

GamePhase gamePhase = GamePhase::Idle;
bool partyModeActive = false;
bool fadeModeActive = false;
bool startupSequenceActive = false;
uint32_t phaseStartedAt = 0;
uint32_t phaseDurationMs = 0;
uint32_t gameStartedAt = 0;
uint8_t yellowFlashesCompleted = 0;
uint8_t fadeNextLightIndex = 0;
uint32_t fadeNextStartedAt = 0;
uint8_t startupNextFadeIndex = 0;
uint32_t startupNextFadeAt = 0;

void stopStartupSequence() {
  startupSequenceActive = false;
  for (StartupFadeState &state : startupFadeStates) {
    state.active = false;
  }
}

bool stopOtherModes(MatterOnOffLight *modeToKeep) {
  if (modeToKeep != &letsPlayLight && letsPlayLight.getOnOff() && !letsPlayLight.setOnOff(false)) {
    Serial.println("Failed to stop the red-light game.");
    return false;
  }
  if (modeToKeep != &partyModeLight && partyModeLight.getOnOff() && !partyModeLight.setOnOff(false)) {
    Serial.println("Failed to stop party mode.");
    return false;
  }
  if (modeToKeep != &fadeModeLight && fadeModeLight.getOnOff() && !fadeModeLight.setOnOff(false)) {
    Serial.println("Failed to stop fade mode.");
    return false;
  }
  return true;
}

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

bool turnOffAllPrimaryLights() {
  bool success = true;
  if (!greenLight.setOnOff(false)) success = false;
  if (!yellowLight.setOnOff(false)) success = false;
  if (!redLight.setOnOff(false)) success = false;
  return success;
}

bool setPrimaryLight(PrimaryLight light, bool state) {
  switch (light) {
    case PrimaryLight::Green: return greenLight.setOnOff(state);
    case PrimaryLight::Yellow: return yellowLight.setOnOff(state);
    case PrimaryLight::Red: return redLight.setOnOff(state);
  }
  return false;
}

bool getPrimaryLightState(PrimaryLight light) {
  switch (light) {
    case PrimaryLight::Green: return greenLight.getOnOff();
    case PrimaryLight::Yellow: return yellowLight.getOnOff();
    case PrimaryLight::Red: return redLight.getOnOff();
  }
  return false;
}

MatterDimmableLight *getPrimaryLight(PrimaryLight light) {
  switch (light) {
    case PrimaryLight::Green: return &greenLight;
    case PrimaryLight::Yellow: return &yellowLight;
    case PrimaryLight::Red: return &redLight;
  }
  return nullptr;
}

bool setPrimaryLightPercent(PrimaryLight light, uint8_t percent) {
  MatterDimmableLight *endpoint = getPrimaryLight(light);
  if (endpoint == nullptr) return false;

  if (percent == 0) {
    return !endpoint->getOnOff() || endpoint->setOnOff(false);
  }

  const uint8_t brightness = 1 + (static_cast<uint16_t>(percent) * 253) / 100;
  if (!endpoint->setBrightness(brightness)) return false;
  return endpoint->getOnOff() || endpoint->setOnOff(true);
}

void startStartupSequence() {
  const uint32_t now = millis();
  startupNextFadeIndex = 1;
  startupNextFadeAt = now + STARTUP_FADE_START_INTERVAL_MS;
  startupFadeStates[0].startedAt = now;
  startupFadeStates[0].active = true;
  startupSequenceActive = true;
}

void updateStartupSequence() {
  if (!startupSequenceActive) return;

  const uint32_t now = millis();
  while (startupNextFadeIndex < sizeof(startupFadeStates) / sizeof(startupFadeStates[0]) &&
         static_cast<int32_t>(now - startupNextFadeAt) >= 0) {
    StartupFadeState &state = startupFadeStates[startupNextFadeIndex++];
    state.startedAt = startupNextFadeAt;
    state.active = true;
    startupNextFadeAt += STARTUP_FADE_START_INTERVAL_MS;
  }

  bool anyFadeActive = false;
  for (StartupFadeState &state : startupFadeStates) {
    if (!state.active) continue;

    const uint32_t elapsed = now - state.startedAt;
    uint8_t brightnessPercent = 0;
    if (elapsed >= STARTUP_FADE_DURATION_MS) {
      state.active = false;
    } else {
      anyFadeActive = true;
      const uint32_t rampDuration = STARTUP_FADE_DURATION_MS / 2;
      if (elapsed < rampDuration) {
        brightnessPercent = (100 * elapsed) / rampDuration;
      } else {
        brightnessPercent = (100 * (STARTUP_FADE_DURATION_MS - elapsed)) / rampDuration;
      }
    }

    if (!setPrimaryLightPercent(state.light, brightnessPercent)) {
      Serial.println("Failed to update a startup light fade.");
      stopStartupSequence();
      if (!turnOffAllPrimaryLights()) {
        Serial.println("Failed to turn off all primary lights.");
      }
      return;
    }
  }

  if (startupNextFadeIndex == sizeof(startupFadeStates) / sizeof(startupFadeStates[0]) && !anyFadeActive) {
    startupSequenceActive = false;
  }
}

void startFadeCycle(uint8_t lightIndex, uint32_t startedAt) {
  FadeLightState &state = fadeLightStates[lightIndex];
  state.startedAt = startedAt;
  state.peakPercent = random(0, 101);
  state.active = true;
}

void abortFadeMode(const char *reason) {
  Serial.println(reason);
  fadeModeActive = false;
  for (FadeLightState &state : fadeLightStates) {
    state.active = false;
  }
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights.");
  }
  if (fadeModeLight.getOnOff() && !fadeModeLight.setOnOff(false)) {
    Serial.println("Failed to turn off fade mode.");
  }
}

bool startFadeMode() {
  stopStartupSequence();
  fadeModeActive = false;
  if (!stopOtherModes(&fadeModeLight)) return false;
  if (oneAtATimeLight.getOnOff() && !oneAtATimeLight.setOnOff(false)) {
    Serial.println("Failed to disable one-at-a-time mode.");
    return false;
  }
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights before fade mode.");
    return false;
  }

  for (FadeLightState &state : fadeLightStates) {
    state.active = false;
  }
  const uint32_t now = millis();
  fadeNextLightIndex = 1;
  fadeNextStartedAt = now + FADE_RAMP_DURATION_MS;
  startFadeCycle(0, now);
  fadeModeActive = true;
  return true;
}

void updateFadeMode() {
  if (!fadeModeActive) return;

  const uint32_t now = millis();
  while (static_cast<int32_t>(now - fadeNextStartedAt) >= 0) {
    startFadeCycle(fadeNextLightIndex, fadeNextStartedAt);
    fadeNextLightIndex = (fadeNextLightIndex + 1) % 3;
    fadeNextStartedAt += FADE_RAMP_DURATION_MS;
  }

  for (FadeLightState &state : fadeLightStates) {
    if (!fadeModeActive) return;
    if (!state.active) continue;

    const uint32_t elapsed = now - state.startedAt;
    uint8_t brightnessPercent = 0;
    if (elapsed >= FADE_DURATION_MS) {
      state.active = false;
    } else if (elapsed < FADE_RAMP_DURATION_MS) {
      brightnessPercent = (static_cast<uint32_t>(state.peakPercent) * elapsed) / FADE_RAMP_DURATION_MS;
    } else {
      brightnessPercent = (static_cast<uint32_t>(state.peakPercent) * (FADE_DURATION_MS - elapsed)) / FADE_RAMP_DURATION_MS;
    }

    if (!setPrimaryLightPercent(state.light, brightnessPercent)) {
      abortFadeMode("Failed to update a fading light.");
      return;
    }
  }
}

uint32_t randomPartyLightDuration(bool isOn) {
  if (isOn) {
    return random(PARTY_MIN_LIGHT_ON_TIME_MS, PARTY_MAX_LIGHT_ON_TIME_MS + 1);
  }
  return random(PARTY_MIN_LIGHT_OFF_TIME_MS, PARTY_MAX_LIGHT_OFF_TIME_MS + 1);
}

bool startPartyMode() {
  stopStartupSequence();
  partyModeActive = false;
  if (!stopOtherModes(&partyModeLight)) return false;
  if (oneAtATimeLight.getOnOff() && !oneAtATimeLight.setOnOff(false)) {
    Serial.println("Failed to disable one-at-a-time mode.");
    return false;
  }
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights before party mode.");
    return false;
  }

  for (PartyLightTimer &timer : partyLightTimers) {
    if (!setPrimaryLight(timer.light, true)) {
      Serial.println("Failed to start a party-mode light.");
      if (!turnOffAllPrimaryLights()) {
        Serial.println("Failed to turn off all primary lights.");
      }
      return false;
    }
    timer.phaseStartedAt = millis();
    timer.phaseDurationMs = randomPartyLightDuration(true);
  }
  partyModeActive = true;
  return true;
}

void abortPartyMode(const char *reason) {
  Serial.println(reason);
  partyModeActive = false;
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights.");
  }
  if (partyModeLight.getOnOff() && !partyModeLight.setOnOff(false)) {
    Serial.println("Failed to turn off party mode.");
  }
}

void updatePartyMode() {
  if (!partyModeActive) return;

  const uint32_t now = millis();
  for (PartyLightTimer &timer : partyLightTimers) {
    if (!partyModeActive) return;
    if (now - timer.phaseStartedAt < timer.phaseDurationMs) continue;

    const bool turnOn = !getPrimaryLightState(timer.light);
    if (!setPrimaryLight(timer.light, turnOn)) {
      abortPartyMode("Failed to change a party-mode light.");
      return;
    }
    if (!partyModeActive) return;

    timer.phaseStartedAt = now;
    timer.phaseDurationMs = randomPartyLightDuration(turnOn);
  }
}

bool chooseRandomLightNotOn(PrimaryLight &chosenLight) {
  PrimaryLight availableLights[3];
  uint8_t availableCount = 0;

  if (!greenLight.getOnOff()) availableLights[availableCount++] = PrimaryLight::Green;
  if (!yellowLight.getOnOff()) availableLights[availableCount++] = PrimaryLight::Yellow;
  if (!redLight.getOnOff()) availableLights[availableCount++] = PrimaryLight::Red;
  if (availableCount == 0) return false;

  chosenLight = availableLights[random(availableCount)];
  return true;
}

uint32_t randomLightOnDuration() {
  return random(MIN_LIGHT_ON_TIME_MS, MAX_LIGHT_ON_TIME_MS + 1);
}

void abortGame(const char *reason) {
  Serial.println(reason);
  gamePhase = GamePhase::Idle;
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights.");
  }
  if (letsPlayLight.getOnOff() && !letsPlayLight.setOnOff(false)) {
    Serial.println("Failed to turn off the game switch.");
  }
}

bool startGame() {
  stopStartupSequence();
  gamePhase = GamePhase::Idle;
  if (!stopOtherModes(&letsPlayLight)) return false;
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights before the game.");
    return false;
  }
  if (!oneAtATimeLight.setOnOff(true)) {
    Serial.println("Failed to enable one-at-a-time mode.");
    return false;
  }
  if (!redLight.setOnOff(true)) {
    Serial.println("Failed to turn on the red light.");
    if (!turnOffAllPrimaryLights()) {
      Serial.println("Failed to turn off all primary lights.");
    }
    return false;
  }

  gamePhase = GamePhase::RedLight;
  phaseStartedAt = millis();
  phaseDurationMs = RED_LIGHT_DURATION_MS;
  return true;
}

void startNextRandomLight(uint32_t now) {
  PrimaryLight nextLight;
  if (!chooseRandomLightNotOn(nextLight)) {
    abortGame("No available primary light for the game.");
    return;
  }
  if (!setPrimaryLight(nextLight, true)) {
    abortGame("Failed to change the game light.");
    return;
  }

  gamePhase = GamePhase::RandomLights;
  phaseStartedAt = now;
  phaseDurationMs = randomLightOnDuration();
}

void finishGame() {
  gamePhase = GamePhase::Idle;
  if (!turnOffAllPrimaryLights()) {
    Serial.println("Failed to turn off all primary lights.");
  }
  if (!letsPlayLight.setOnOff(false)) {
    Serial.println("Failed to turn off the game switch.");
  }
}

void updateGame() {
  const uint32_t now = millis();
  if (gamePhase == GamePhase::Idle) return;

  if (gamePhase == GamePhase::RandomLights && now - gameStartedAt >= GAME_DURATION_MS) {
    finishGame();
    return;
  }
  if (now - phaseStartedAt < phaseDurationMs) return;

  switch (gamePhase) {
    case GamePhase::RedLight:
      if (!redLight.setOnOff(false) || !yellowLight.setOnOff(true)) {
        abortGame("Failed to start the yellow-light sequence.");
        return;
      }
      gamePhase = GamePhase::YellowOn;
      phaseStartedAt = now;
      phaseDurationMs = YELLOW_LIGHT_ON_DURATION_MS;
      yellowFlashesCompleted = 0;
      break;

    case GamePhase::YellowOn:
      if (!yellowLight.setOnOff(false)) {
        abortGame("Failed to turn off the yellow light.");
        return;
      }
      ++yellowFlashesCompleted;
      gamePhase = GamePhase::YellowOff;
      phaseStartedAt = now;
      phaseDurationMs = YELLOW_LIGHT_OFF_DURATION_MS;
      break;

    case GamePhase::YellowOff:
      if (yellowFlashesCompleted < YELLOW_FLASH_COUNT) {
        if (!yellowLight.setOnOff(true)) {
          abortGame("Failed to turn on the yellow light.");
          return;
        }
        gamePhase = GamePhase::YellowOn;
        phaseStartedAt = now;
        phaseDurationMs = YELLOW_LIGHT_ON_DURATION_MS;
      } else {
        if (!greenLight.setOnOff(true)) {
          abortGame("Failed to start the green-light sequence.");
          return;
        }
        gamePhase = GamePhase::GreenIntro;
        phaseStartedAt = now;
        phaseDurationMs = randomLightOnDuration();
      }
      break;

    case GamePhase::GreenIntro:
      gameStartedAt = now;
      startNextRandomLight(now);
      break;

    case GamePhase::RandomLights:
      startNextRandomLight(now);
      break;

    case GamePhase::Idle:
      break;
  }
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

  letsPlayLight.begin(false);

  oneAtATimeLight.onChange([](bool enabled) {
    if (enabled && fadeModeActive && !fadeModeLight.setOnOff(false)) {
      Serial.println("Failed to stop fade mode.");
      return false;
    }
    if (enabled && partyModeActive && !partyModeLight.setOnOff(false)) {
      Serial.println("Failed to stop party mode.");
      return false;
    }
    if (enabled && !enforceOneAtATime()) {
      Serial.println("Failed to enforce one-at-a-time mode.");
      return false;
    }
    return true;
  });

  letsPlayLight.onChange([](bool enabled) {
    if (enabled) return startGame();

    gamePhase = GamePhase::Idle;
    if (!turnOffAllPrimaryLights()) {
      Serial.println("Failed to turn off all primary lights.");
      return false;
    }
    return true;
  });

  partyModeLight.begin(false);
  partyModeLight.onChange([](bool enabled) {
    if (enabled) return startPartyMode();

    partyModeActive = false;
    if (!turnOffAllPrimaryLights()) {
      Serial.println("Failed to turn off all primary lights.");
      return false;
    }
    return true;
  });

  fadeModeLight.begin(false);
  fadeModeLight.onChange([](bool enabled) {
    if (enabled) return startFadeMode();

    fadeModeActive = false;
    for (FadeLightState &state : fadeLightStates) {
      state.active = false;
    }
    if (!turnOffAllPrimaryLights()) {
      Serial.println("Failed to turn off all primary lights.");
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

  startStartupSequence();
}

void loop() {
  updateStartupSequence();
  updateGame();
  updatePartyMode();
  updateFadeMode();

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