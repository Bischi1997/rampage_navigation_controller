#include <Arduino.h>
#include <HijelHID_BLEKeyboard.h>

// RALLY RAMPAGE NAVIGATION CONTROLLER - ESP32 PORT
// Port target: ESP32 with built-in BLE HID (no external Bluefruit module)

HijelHID_BLEKeyboard bleKeyboard("Rampage_Controller_ESP32", "Rally Rampage", 100);

// LEDs (active HIGH) - ESP32-C3 SuperMini defaults
const int ledGREEN = 20;
const int ledRED = 21;

// GPIO map for ESP32-C3 SuperMini (Nologo target)
// NOTE: adjust to your wiring if your board revision exposes different pins.
const int button1 = 3;
const int button2 = 4;
const int button3 = 5;
const int button4 = 6;
const int button5 = 7;
const int button6 = 8;    // rocker
const int button7 = 10;   // rocker
const int modeSelect = 1;

// Battery ADC (must be ADC-capable pin on ESP32-C3)
const int VBATPIN = 0;

// ADC conversion (tune for your board and resistor divider)
const float adcRefVoltage = 3.3f;
const float vbatDividerRatio = 2.0f;  // 2x if divider halves battery voltage at ADC pin
const float adcMax = 4095.0f;         // ESP32 ADC is 12-bit

// 0: none, 1: Locus, 2: Rally Navigator, 3: OsMand, 4: Piste
int softApp = 1;

const int buttonWait = 250;
const int ledFlashDelay = 150;
const unsigned long debounceMs = 30;
const unsigned long repeatInitialDelayMs = 300;
const unsigned long repeatIntervalMs = 120;

enum InputId {
  IN_BUTTON1 = 0,
  IN_BUTTON2,
  IN_BUTTON3,
  IN_BUTTON4,
  IN_BUTTON5,
  IN_BUTTON6,
  IN_BUTTON7,
  IN_MODE,
  IN_COUNT
};

enum RunButtonId {
  RUN_B1 = 0,
  RUN_B2,
  RUN_B3,
  RUN_B4,
  RUN_B5,
  RUN_B6,
  RUN_B7,
  RUN_BUTTON_COUNT
};

enum ActionType {
  ACT_NONE = 0,
  ACT_KEY,
  ACT_MEDIA
};

struct ButtonAction {
  ActionType type;
  uint8_t keyCode;
  uint16_t mediaCode;
};

const InputId runButtonInputs[RUN_BUTTON_COUNT] = {
  IN_BUTTON1, IN_BUTTON2, IN_BUTTON3, IN_BUTTON4, IN_BUTTON5, IN_BUTTON6, IN_BUTTON7
};

const int inputPins[IN_COUNT] = {
  button1, button2, button3, button4, button5, button6, button7, modeSelect
};

const ButtonAction app0Map[RUN_BUTTON_COUNT] = {
  {ACT_NONE, 0, 0}, {ACT_NONE, 0, 0}, {ACT_NONE, 0, 0}, {ACT_NONE, 0, 0},
  {ACT_NONE, 0, 0}, {ACT_NONE, 0, 0}, {ACT_NONE, 0, 0}
};

const ButtonAction app1Map[RUN_BUTTON_COUNT] = {
  {ACT_MEDIA, 0, MEDIA_VOLUME_UP},
  {ACT_MEDIA, 0, MEDIA_VOLUME_DOWN},
  {ACT_KEY, KEY_R, 0},
  {ACT_KEY, KEY_C, 0},
  {ACT_KEY, KEY_D, 0},
  {ACT_MEDIA, 0, MEDIA_VOLUME_UP},
  {ACT_MEDIA, 0, MEDIA_VOLUME_DOWN}
};

const ButtonAction app2Map[RUN_BUTTON_COUNT] = {
  {ACT_MEDIA, 0, MEDIA_VOLUME_UP},
  {ACT_MEDIA, 0, MEDIA_VOLUME_DOWN},
  {ACT_KEY, KEY_R, 0},
  {ACT_MEDIA, 0, MEDIA_NEXT_TRACK},
  {ACT_MEDIA, 0, MEDIA_PREV_TRACK},
  {ACT_MEDIA, 0, MEDIA_NEXT_TRACK},
  {ACT_MEDIA, 0, MEDIA_PREV_TRACK}
};

const ButtonAction app3Map[RUN_BUTTON_COUNT] = {
  {ACT_KEY, KEY_UP, 0},
  {ACT_KEY, KEY_DOWN, 0},
  {ACT_KEY, KEY_C, 0},
  {ACT_KEY, KEY_LEFT, 0},
  {ACT_KEY, KEY_RIGHT, 0},
  {ACT_KEY, KEY_EQUAL, 0},
  {ACT_KEY, KEY_MINUS, 0}
};

const ButtonAction app4Map[RUN_BUTTON_COUNT] = {
  {ACT_KEY, KEY_W, 0},
  {ACT_KEY, KEY_X, 0},
  {ACT_KEY, KEY_A, 0},
  {ACT_KEY, KEY_D, 0},
  {ACT_KEY, KEY_Q, 0},
  {ACT_KEY, KEY_Q, 0},
  {ACT_KEY, KEY_D, 0}
};

const ButtonAction* const appMaps[] = {app0Map, app1Map, app2Map, app3Map, app4Map};

int stableState[IN_COUNT];
int lastReading[IN_COUNT];
unsigned long lastChangeMs[IN_COUNT];
bool pressedEvent[IN_COUNT];
int lastAnnouncedSoftApp = -1;
bool wasInRunMode = false;
bool actionBlinkActive = false;
unsigned long actionBlinkRestoreAt = 0;
bool selectFlashActive = false;
int selectFlashTogglesLeft = 0;
bool selectFlashGreenOn = false;
unsigned long selectFlashNextAt = 0;
bool softApp0BlinkState = false;
unsigned long softApp0NextAt = 0;
unsigned long runHoldStartMs[IN_COUNT];
unsigned long runLastFireMs[IN_COUNT];

void flashLedIndicator(int selectedSoftApp) {
  selectFlashActive = true;
  selectFlashTogglesLeft = selectedSoftApp * 2;
  selectFlashGreenOn = false;
  digitalWrite(ledGREEN, LOW);
  digitalWrite(ledRED, LOW);
  selectFlashNextAt = millis() + ledFlashDelay;
}

void blinkGreenAction() {
  digitalWrite(ledGREEN, LOW);
  actionBlinkActive = true;
  actionBlinkRestoreAt = millis() + buttonWait;
}

void sendKeyboardText(const String &text) {
  if (!bleKeyboard.isConnected()) {
    return;
  }
  bleKeyboard.print(text);
}

void sendKey(uint8_t key) {
  if (!bleKeyboard.isConnected()) {
    return;
  }
  bleKeyboard.tap(key);
}

void sendMediaKey(uint16_t mediaKey) {
  if (!bleKeyboard.isConnected()) {
    return;
  }
  bleKeyboard.tap(mediaKey);
}

float readBatteryVoltage() {
  int raw = analogRead(VBATPIN);
  float vPin = (static_cast<float>(raw) * adcRefVoltage) / adcMax;
  return vPin * vbatDividerRatio;
}

void initDebounce() {
  unsigned long now = millis();
  for (int i = 0; i < IN_COUNT; i++) {
    int reading = digitalRead(inputPins[i]);
    stableState[i] = reading;
    lastReading[i] = reading;
    lastChangeMs[i] = now;
    pressedEvent[i] = false;
    runHoldStartMs[i] = 0;
    runLastFireMs[i] = 0;
  }
}

void updateDebounce() {
  unsigned long now = millis();
  for (int i = 0; i < IN_COUNT; i++) {
    pressedEvent[i] = false;
    int reading = digitalRead(inputPins[i]);

    if (reading != lastReading[i]) {
      lastReading[i] = reading;
      lastChangeMs[i] = now;
    }

    if ((now - lastChangeMs[i]) >= debounceMs && stableState[i] != reading) {
      stableState[i] = reading;
      if (stableState[i] == LOW) {
        pressedEvent[i] = true;
      }
    }
  }
}

void updateSelectionFlash() {
  if (!selectFlashActive) {
    return;
  }

  unsigned long now = millis();
  if (now < selectFlashNextAt) {
    return;
  }

  if (selectFlashTogglesLeft > 0) {
    selectFlashGreenOn = !selectFlashGreenOn;
    digitalWrite(ledGREEN, selectFlashGreenOn ? HIGH : LOW);
    selectFlashTogglesLeft--;
    selectFlashNextAt = now + ledFlashDelay;
    return;
  }

  digitalWrite(ledGREEN, LOW);
  digitalWrite(ledRED, HIGH);
  selectFlashActive = false;
}

void updateActionBlink(bool inRunMode) {
  if (!inRunMode) {
    actionBlinkActive = false;
    return;
  }

  if (actionBlinkActive && millis() >= actionBlinkRestoreAt) {
    digitalWrite(ledGREEN, HIGH);
    actionBlinkActive = false;
  }
}

void updateSoftApp0Blink(bool active) {
  if (!active) {
    softApp0BlinkState = false;
    softApp0NextAt = 0;
    return;
  }

  unsigned long now = millis();
  if (softApp0NextAt == 0) {
    softApp0NextAt = now + 150;
  }

  if (now >= softApp0NextAt) {
    softApp0BlinkState = !softApp0BlinkState;
    digitalWrite(ledGREEN, softApp0BlinkState ? HIGH : LOW);
    softApp0NextAt = now + 150;
  }
}

void resetRunRepeatState() {
  for (int i = IN_BUTTON1; i <= IN_BUTTON7; i++) {
    runHoldStartMs[i] = 0;
    runLastFireMs[i] = 0;
  }
}

bool shouldTriggerRunButton(InputId id, unsigned long now) {
  if (stableState[id] != LOW) {
    runHoldStartMs[id] = 0;
    runLastFireMs[id] = 0;
    return false;
  }

  if (runHoldStartMs[id] == 0) {
    runHoldStartMs[id] = now;
  }

  if (pressedEvent[id]) {
    runLastFireMs[id] = now;
    return true;
  }

  if ((now - runHoldStartMs[id]) < repeatInitialDelayMs) {
    return false;
  }

  if ((now - runLastFireMs[id]) >= repeatIntervalMs) {
    runLastFireMs[id] = now;
    return true;
  }

  return false;
}

void executeAction(const ButtonAction& action) {
  if (action.type == ACT_KEY) {
    sendKey(action.keyCode);
    return;
  }
  if (action.type == ACT_MEDIA) {
    sendMediaKey(action.mediaCode);
  }
}

void processRunAppButtons(int appId, unsigned long now) {
  if (appId < 0 || appId >= static_cast<int>(sizeof(appMaps) / sizeof(appMaps[0]))) {
    return;
  }

  const ButtonAction* map = appMaps[appId];
  for (int i = 0; i < RUN_BUTTON_COUNT; i++) {
    if (!shouldTriggerRunButton(runButtonInputs[i], now)) {
      continue;
    }

    const ButtonAction& action = map[i];
    if (action.type == ACT_NONE) {
      continue;
    }

    Serial.print("Button ");
    Serial.println(i + 1);
    executeAction(action);
    blinkGreenAction();
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting up ESP32 Rampage controller ...");

  pinMode(button1, INPUT_PULLUP);
  pinMode(button2, INPUT_PULLUP);
  pinMode(button3, INPUT_PULLUP);
  pinMode(button4, INPUT_PULLUP);
  pinMode(button5, INPUT_PULLUP);
  pinMode(button6, INPUT_PULLUP);
  pinMode(button7, INPUT_PULLUP);
  pinMode(modeSelect, INPUT_PULLUP);

  pinMode(ledGREEN, OUTPUT);
  pinMode(ledRED, OUTPUT);
  pinMode(VBATPIN, INPUT);

  digitalWrite(ledGREEN, LOW);
  digitalWrite(ledRED, LOW);

  bleKeyboard.begin();
  Serial.println("BLE keyboard started.");
  initDebounce();
}

void loop() {
  unsigned long now = millis();
  updateDebounce();
  bool inModeSelect = (stableState[IN_MODE] == LOW);
  bool inRunMode = !inModeSelect;
  updateSelectionFlash();
  updateActionBlink(inRunMode);

  // MODE SELECT LOOP
  if (inModeSelect) {
    if (!selectFlashActive) {
      digitalWrite(ledRED, HIGH);
      digitalWrite(ledGREEN, LOW);
    }

    if (pressedEvent[IN_BUTTON1]) {
      softApp = 1;
      Serial.println("Mode select -> softApp 1: Locus Maps");
      sendKeyboardText("SoftApp 1: Locus Maps. ");
      flashLedIndicator(1);
    }

    if (pressedEvent[IN_BUTTON2]) {
      softApp = 2;
      Serial.println("Mode select -> softApp 2: Rally Navigator");
      sendKeyboardText("SoftApp 2: Rally Navigator. ");
      flashLedIndicator(2);
    }

    if (pressedEvent[IN_BUTTON3]) {
      softApp = 3;
      Serial.println("Mode select -> softApp 3: OsMand");
      sendKeyboardText("SoftApp 3: OsMand. ");
      flashLedIndicator(3);
    }

    if (pressedEvent[IN_BUTTON4]) {
      softApp = 4;
      Serial.println("Mode select -> softApp 4: Piste Roadbook Reader");
      sendKeyboardText("SoftApp 4: Piste Roadbook Reader. ");
      flashLedIndicator(4);
    }

    if (pressedEvent[IN_BUTTON5]) {
      float measuredvbat = readBatteryVoltage();
      Serial.print("Battery voltage: ");
      Serial.println(measuredvbat, 2);

      if (bleKeyboard.isConnected()) {
        bleKeyboard.print("PIN or battery voltage: ");
        bleKeyboard.print(measuredvbat, 2);
        bleKeyboard.print("v. ");
      }

      flashLedIndicator(5);
    }

    if (pressedEvent[IN_BUTTON6]) {
      softApp = 1;
      Serial.println("Mode select -> softApp 1: Locus Maps button mapping");
      sendKeyboardText("SoftApp 1: Locus Maps. ");
      flashLedIndicator(1);
    }

    if (pressedEvent[IN_BUTTON7]) {
      softApp = 2;
      Serial.println("Mode select -> softApp 2: Rally Navigator");
      sendKeyboardText("SoftApp 2: Rally Navigator. ");
      flashLedIndicator(2);
    }
  }

  // SOFT APP RUN LOOP
  if (inRunMode) {
    selectFlashActive = false;
    digitalWrite(ledRED, LOW);

    if (!wasInRunMode || lastAnnouncedSoftApp != softApp) {
      if (softApp == 0) {
        Serial.println("You are in softApp: ZERO");
      }
      if (softApp == 1) {
        Serial.println("You are in softApp: Locus");
      }
      if (softApp == 2) {
        Serial.println("You are in softApp: Rally Navigator");
      }
      if (softApp == 3) {
        Serial.println("You are in softApp: OsMand");
      }
      if (softApp == 4) {
        Serial.println("You are in softApp: Piste");
      }
      lastAnnouncedSoftApp = softApp;
    }

    if (softApp == 0) {
      updateSoftApp0Blink(true);
    } else {
      updateSoftApp0Blink(false);
      if (!actionBlinkActive) {
        digitalWrite(ledGREEN, HIGH);
      }
    }

    if (softApp >= 1 && softApp <= 4) {
      processRunAppButtons(softApp, now);
    }
  } else {
    resetRunRepeatState();
  }
  wasInRunMode = inRunMode;
}
