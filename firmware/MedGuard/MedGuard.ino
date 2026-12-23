#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Keypad.h>
#include <Preferences.h>

// =====================================================
// MEDGUARD - FINAL DEMO SYSTEM
// ESP32 Arduino Core 3.x
// =====================================================

constexpr uint8_t DRAWER_COUNT = 4;
constexpr uint8_t SCHEDULE_COUNT = 6;

// ---------------- OLED ----------------
constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t OLED_ADDRESS = 0x3C;

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(
  U8G2_R0,
  U8X8_PIN_NONE,
  OLED_SCL,
  OLED_SDA
);

// ---------------- Buzzer ----------------
constexpr uint8_t BUZZER_PIN = 25;

// ---------------- RGB LEDs ----------------
// Common-anode LEDs: LOW = ON, HIGH = OFF
const uint8_t RED_PINS[DRAWER_COUNT]   = {16, 18, 23, 32};
const uint8_t GREEN_PINS[DRAWER_COUNT] = {17, 19, 26, 33};

// ---------------- Drawer buttons ----------------
// External 10k pull-up on each button.
// LOW = closed/pressed, HIGH = open/released.
const uint8_t BUTTON_PINS[DRAWER_COUNT] = {34, 35, 36, 39};

// ---------------- Keypad ----------------
constexpr byte KEYPAD_ROWS = 4;
constexpr byte KEYPAD_COLS = 3;

char keypadKeys[KEYPAD_ROWS][KEYPAD_COLS] = {
  {'1', '2', '3'},
  {'4', '5', '6'},
  {'7', '8', '9'},
  {'*', '0', '#'}
};

byte keypadRowPins[KEYPAD_ROWS] = {13, 14, 27, 4};

// IMPORTANT: this is the tested physical order on this MedGuard build.
// The last two columns are intentionally swapped in software.
byte keypadColumnPins[KEYPAD_COLS] = {5, 2, 15};

Keypad keypad = Keypad(
  makeKeymap(keypadKeys),
  keypadRowPins,
  keypadColumnPins,
  KEYPAD_ROWS,
  KEYPAD_COLS
);

// =====================================================
// DEMO MEDICATION DATA
// Made-up samples and times for the demo. Not real medicines, not medical advice.
// =====================================================

struct Medication {
  const char* name;
  const char* dose;
  const char* foodInstruction;
  uint16_t defaultStock;
};

Medication medications[DRAWER_COUNT] = {
  {"SAMPLE A",        "1 CAPSULE", "BEFORE BREAKFAST", 14},
  {"SAMPLE B",        "1 TABLET",  "AFTER FOOD",       20},
  {"SAMPLE C",        "1 CAPSULE", "AFTER FOOD",       10},
  {"SAMPLE D",        "1 TABLET",  "WITH/WITHOUT FOOD",24}
};

struct ScheduleEntry {
  uint8_t drawer;
  uint8_t hour;
  uint8_t minute;
};

ScheduleEntry schedules[SCHEDULE_COUNT] = {
  {0,  7, 30}, // Sample A
  {1,  8,  0}, // Sample B, dose 1
  {3, 10,  0}, // Sample D, dose 1
  {2, 14,  0}, // Sample C
  {3, 16,  0}, // Sample D, dose 2
  {1, 20,  0}  // Sample B, dose 2
};

enum ScheduleStatus : uint8_t {
  SCHEDULE_PENDING = 0,
  SCHEDULE_TAKEN,
  SCHEDULE_MISSED
};

ScheduleStatus scheduleStatus[SCHEDULE_COUNT];

// =====================================================
// PERSISTENT INVENTORY (ESP32 NVS / Preferences)
// =====================================================

Preferences preferences;
bool preferencesReady = false;
uint16_t stock[DRAWER_COUNT] = {0, 0, 0, 0};
const char* STOCK_KEYS[DRAWER_COUNT] = {"stock0", "stock1", "stock2", "stock3"};

void saveStock(uint8_t drawer) {
  if (drawer >= DRAWER_COUNT || !preferencesReady) return;
  preferences.putUInt(STOCK_KEYS[drawer], stock[drawer]);
}

void loadStock() {
  preferencesReady = preferences.begin("medguard", false);
  if (!preferencesReady) {
    Serial.println("ERROR: Preferences namespace failed");
    for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
      stock[i] = medications[i].defaultStock;
    }
    return;
  }

  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    uint32_t saved = preferences.getUInt(STOCK_KEYS[i], medications[i].defaultStock);
    if (saved > 999) saved = medications[i].defaultStock;
    stock[i] = (uint16_t)saved;
  }
}

void resetInventoryToDefaults() {
  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    stock[i] = medications[i].defaultStock;
    saveStock(i);
  }
}

// =====================================================
// CLOCK
// =====================================================

bool clockReady = false;
uint32_t secondsOfDay = 0;
uint32_t clockDay = 0;
uint32_t lastClockTick = 0;
uint32_t lastCheckedMinute = UINT32_MAX;

uint8_t currentHour() {
  return secondsOfDay / 3600UL;
}

uint8_t currentMinute() {
  return (secondsOfDay % 3600UL) / 60UL;
}

uint8_t currentSecond() {
  return secondsOfDay % 60UL;
}

void resetDailyScheduleStatus() {
  for (uint8_t i = 0; i < SCHEDULE_COUNT; i++) {
    scheduleStatus[i] = SCHEDULE_PENDING;
  }
  Serial.println("New day: schedule status reset");
}

void setClock(uint8_t hour, uint8_t minute) {
  secondsOfDay = ((uint32_t)hour * 3600UL) + ((uint32_t)minute * 60UL);
  lastClockTick = millis();
  clockReady = true;
  lastCheckedMinute = UINT32_MAX;

  Serial.printf("Clock set: %02u:%02u\n", hour, minute);
}

void updateClock() {
  if (!clockReady) return;

  uint32_t now = millis();
  while ((uint32_t)(now - lastClockTick) >= 1000UL) {
    lastClockTick += 1000UL;
    secondsOfDay++;

    if (secondsOfDay >= 86400UL) {
      secondsOfDay = 0;
      clockDay++;
      resetDailyScheduleStatus();
      lastCheckedMinute = UINT32_MAX;
    }
  }
}

// =====================================================
// DRAWER FILTERING
// Opening must remain HIGH for 3 seconds.
// Closing must remain LOW for 300 ms.
// =====================================================

constexpr uint32_t OPEN_CONFIRM_MS = 3000;
constexpr uint32_t CLOSE_CONFIRM_MS = 300;

int rawButtonState[DRAWER_COUNT];
int stableButtonState[DRAWER_COUNT];
uint32_t rawStateChangedAt[DRAWER_COUNT];

bool isDrawerClosed(uint8_t drawer) {
  if (drawer >= DRAWER_COUNT) return false;
  return stableButtonState[drawer] == LOW;
}

void initializeButtons() {
  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    pinMode(BUTTON_PINS[i], INPUT);
    int reading = digitalRead(BUTTON_PINS[i]);
    rawButtonState[i] = reading;
    stableButtonState[i] = reading;
    rawStateChangedAt[i] = millis();
  }
}

void updateButtons() {
  uint32_t now = millis();

  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    int reading = digitalRead(BUTTON_PINS[i]);

    if (reading != rawButtonState[i]) {
      rawButtonState[i] = reading;
      rawStateChangedAt[i] = now;
    }

    if (reading == stableButtonState[i]) continue;

    uint32_t requiredTime = (reading == HIGH) ? OPEN_CONFIRM_MS : CLOSE_CONFIRM_MS;

    if ((uint32_t)(now - rawStateChangedAt[i]) >= requiredTime) {
      stableButtonState[i] = reading;
      Serial.printf("Drawer %u -> %s\n", i + 1,
                    stableButtonState[i] == LOW ? "CLOSED" : "OPEN");
    }
  }
}

// =====================================================
// RGB LED HELPERS
// =====================================================

void setDrawerLed(uint8_t drawer, bool redOn, bool greenOn) {
  if (drawer >= DRAWER_COUNT) return;
  digitalWrite(RED_PINS[drawer], redOn ? LOW : HIGH);
  digitalWrite(GREEN_PINS[drawer], greenOn ? LOW : HIGH);
}

void turnOffAllLeds() {
  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    setDrawerLed(i, false, false);
  }
}

// =====================================================
// BUZZER
// ledcWriteTone() outputs a 50% duty-cycle tone on ESP32 Arduino 3.x.
// =====================================================

constexpr uint16_t ALARM_TONE_A = 3200;
constexpr uint16_t ALARM_TONE_B = 4200;
constexpr uint32_t ALARM_TONE_CHANGE_MS = 260;

bool buzzerReady = false;
bool alarmMuted = false;
uint32_t alarmToneChangedAt = 0;
bool alarmToneHigh = false;

void buzzerTone(uint16_t frequency) {
  if (!buzzerReady) return;
  ledcWriteTone(BUZZER_PIN, frequency);
}

void stopBuzzer() {
  if (!buzzerReady) return;
  ledcWriteTone(BUZZER_PIN, 0);
}

void playToneBlocking(uint16_t frequency, uint16_t durationMs) {
  buzzerTone(frequency);
  delay(durationMs);
  stopBuzzer();
}

void playStartupSound() {
  playToneBlocking(2400, 90);
  delay(50);
  playToneBlocking(3400, 110);
}

void playSuccessSound() {
  playToneBlocking(2400, 100);
  delay(60);
  playToneBlocking(3300, 100);
  delay(60);
  playToneBlocking(4300, 170);
}

void playErrorSound() {
  // Short error pattern; active reminder resumes afterward if needed.
  playToneBlocking(1200, 160);
  delay(60);
  playToneBlocking(900, 220);
}

void testBuzzerFrequencies() {
  const uint16_t frequencies[] = {1000, 1500, 2000, 2500, 3000, 3500, 4000, 4500};

  for (uint8_t i = 0; i < 8; i++) {
    Serial.printf("Buzzer test: %u Hz\n", frequencies[i]);
    playToneBlocking(frequencies[i], 350);
    delay(100);
  }
}

// =====================================================
// UI / SYSTEM STATE
// =====================================================

enum SystemMode : uint8_t {
  MODE_SET_CLOCK,
  MODE_NORMAL,
  MODE_REMINDER_WAIT_OPEN,
  MODE_REMINDER_WAIT_CLOSE,
  MODE_ENTER_QUANTITY,
  MODE_CONFIRM_QUANTITY,
  MODE_RESET_STOCK_CONFIRM
};

SystemMode mode = MODE_SET_CLOCK;

int8_t activeDrawer = -1;
int8_t activeScheduleIndex = -1;
bool activeReminderIsManual = false;
uint32_t reminderStartedAt = 0;
constexpr uint32_t ALARM_TIMEOUT_MS = 120000UL; // 2 minutes

// Tracks wrong-drawer state transitions so error sound happens only once per opening.
bool wrongDrawerWasOpen[DRAWER_COUNT] = {false, false, false, false};
int8_t mostRecentWrongDrawer = -1;

// Clock entry
char timeDigits[5] = {'\0', '\0', '\0', '\0', '\0'};
uint8_t timeDigitCount = 0;
bool clockSettingCanCancel = false;
uint32_t timeErrorUntil = 0;

// Dose quantity entry
char quantityDigits[4] = {'\0', '\0', '\0', '\0'};
uint8_t quantityDigitCount = 0;
uint16_t pendingQuantity = 0;
uint32_t quantityErrorUntil = 0;

// Temporary message
char temporaryLine1[22] = "";
char temporaryLine2[22] = "";
char temporaryLine3[22] = "";
char temporaryLine4[22] = "";
uint32_t temporaryMessageUntil = 0;

uint32_t lastDisplayRefresh = 0;
constexpr uint32_t DISPLAY_REFRESH_MS = 100;

void copyText(char* destination, size_t destinationSize, const char* source) {
  snprintf(destination, destinationSize, "%s", source);
}

void setTemporaryMessage(
  const char* line1,
  const char* line2,
  const char* line3,
  const char* line4,
  uint32_t durationMs
) {
  copyText(temporaryLine1, sizeof(temporaryLine1), line1);
  copyText(temporaryLine2, sizeof(temporaryLine2), line2);
  copyText(temporaryLine3, sizeof(temporaryLine3), line3);
  copyText(temporaryLine4, sizeof(temporaryLine4), line4);
  temporaryMessageUntil = millis() + durationMs;
}

bool temporaryMessageActive() {
  return (int32_t)(temporaryMessageUntil - millis()) > 0;
}

// =====================================================
// SCHEDULE HELPERS
// =====================================================

int8_t findNextSchedule() {
  if (!clockReady) return -1;

  int32_t nowMinutes = (int32_t)currentHour() * 60 + currentMinute();
  int32_t bestDifference = 2000;
  int8_t bestIndex = -1;

  for (uint8_t i = 0; i < SCHEDULE_COUNT; i++) {
    int32_t eventMinutes = (int32_t)schedules[i].hour * 60 + schedules[i].minute;
    int32_t difference = eventMinutes - nowMinutes;

    // Completed/missed events are considered next-day events.
    if (scheduleStatus[i] != SCHEDULE_PENDING) {
      difference += 1440;
    } else if (difference < 0) {
      difference += 1440;
    }

    if (difference < bestDifference) {
      bestDifference = difference;
      bestIndex = i;
    }
  }

  return bestIndex;
}

// =====================================================
// REMINDER STATE MACHINE
// =====================================================

void clearWrongDrawerTracking() {
  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    wrongDrawerWasOpen[i] = false;
  }
  mostRecentWrongDrawer = -1;
}

void startReminder(uint8_t drawer, int8_t scheduleIndex, bool manualTest) {
  if (drawer >= DRAWER_COUNT) return;

  activeDrawer = drawer;
  activeScheduleIndex = scheduleIndex;
  activeReminderIsManual = manualTest;
  reminderStartedAt = millis();
  alarmMuted = false;
  alarmToneChangedAt = millis();
  alarmToneHigh = false;
  clearWrongDrawerTracking();

  mode = MODE_REMINDER_WAIT_OPEN;

  buzzerTone(ALARM_TONE_A);

  Serial.printf("%s reminder started for drawer %u\n",
                manualTest ? "Manual" : "Scheduled", drawer + 1);
}

void finishReminderState() {
  stopBuzzer();
  alarmMuted = false;
  activeDrawer = -1;
  activeScheduleIndex = -1;
  activeReminderIsManual = false;
  clearWrongDrawerTracking();
  mode = MODE_NORMAL;
}

void markReminderMissed() {
  if (activeDrawer < 0) return;

  uint8_t drawer = (uint8_t)activeDrawer;
  bool manual = activeReminderIsManual;
  int8_t scheduleIndex = activeScheduleIndex;

  if (!manual && scheduleIndex >= 0) {
    scheduleStatus[scheduleIndex] = SCHEDULE_MISSED;
  }

  char drawerLine[22];
  snprintf(drawerLine, sizeof(drawerLine), "DRAWER %u", drawer + 1);

  finishReminderState();

  setTemporaryMessage(
    manual ? "TEST TIMEOUT" : "MISSED DOSE",
    medications[drawer].name,
    drawerLine,
    "NO STOCK CHANGE",
    4500
  );

  Serial.printf("Reminder timed out for drawer %u\n", drawer + 1);
}

void beginQuantityEntry() {
  quantityDigitCount = 0;
  quantityDigits[0] = '\0';
  pendingQuantity = 0;
  quantityErrorUntil = 0;
  mode = MODE_ENTER_QUANTITY;
}

void completeDoseConfirmation() {
  if (activeDrawer < 0 || pendingQuantity == 0) return;

  uint8_t drawer = (uint8_t)activeDrawer;
  bool manual = activeReminderIsManual;
  int8_t scheduleIndex = activeScheduleIndex;

  if (pendingQuantity > stock[drawer]) {
    pendingQuantity = stock[drawer];
  }

  // Manual demo reminders also change inventory so the stock-tracking
  // feature can be demonstrated. Key 9 restores demo stock.
  stock[drawer] -= pendingQuantity;
  saveStock(drawer);

  if (!manual && scheduleIndex >= 0) {
    scheduleStatus[scheduleIndex] = SCHEDULE_TAKEN;
  }

  char stockLine[22];
  snprintf(stockLine, sizeof(stockLine), "STOCK LEFT: %u", stock[drawer]);

  bool lowStock = stock[drawer] <= 3;
  uint16_t remaining = stock[drawer];

  finishReminderState();
  playSuccessSound();

  if (lowStock) {
    char lowLine[22];
    snprintf(lowLine, sizeof(lowLine), "ONLY %u LEFT", remaining);
    setTemporaryMessage(
      "DOSE COMPLETE",
      medications[drawer].name,
      "LOW STOCK!",
      lowLine,
      5000
    );
  } else {
    setTemporaryMessage(
      manual ? "TEST COMPLETE" : "DOSE COMPLETE",
      medications[drawer].name,
      stockLine,
      "CONFIRMED",
      4000
    );
  }
}

void updateAlarmSound() {
  if (mode != MODE_REMINDER_WAIT_OPEN || activeDrawer < 0 || alarmMuted) {
    if (mode != MODE_REMINDER_WAIT_OPEN) stopBuzzer();
    return;
  }

  uint32_t now = millis();
  if ((uint32_t)(now - alarmToneChangedAt) >= ALARM_TONE_CHANGE_MS) {
    alarmToneChangedAt = now;
    alarmToneHigh = !alarmToneHigh;
    buzzerTone(alarmToneHigh ? ALARM_TONE_B : ALARM_TONE_A);
  }
}

void updateWrongDrawerDetection() {
  if (activeDrawer < 0) return;
  if (mode != MODE_REMINDER_WAIT_OPEN && mode != MODE_REMINDER_WAIT_CLOSE) return;

  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    if (i == (uint8_t)activeDrawer) continue;

    bool openNow = !isDrawerClosed(i);

    if (openNow && !wrongDrawerWasOpen[i]) {
      wrongDrawerWasOpen[i] = true;
      mostRecentWrongDrawer = i;
      // Temporarily interrupt alarm with a distinct error tone.
      stopBuzzer();
      playErrorSound();

      // Resume active alarm only if still waiting for the correct drawer.
      if (mode == MODE_REMINDER_WAIT_OPEN && !alarmMuted) {
        alarmToneChangedAt = millis();
        alarmToneHigh = false;
        buzzerTone(ALARM_TONE_A);
      }

      Serial.printf("WRONG DRAWER: %u\n", i + 1);
    }

    if (!openNow && wrongDrawerWasOpen[i]) {
      wrongDrawerWasOpen[i] = false;
      if (mostRecentWrongDrawer == i) {
        mostRecentWrongDrawer = -1;
      }
    }
  }
}

void updateReminderFlow() {
  if (activeDrawer < 0) return;

  uint32_t now = millis();

  if (mode == MODE_REMINDER_WAIT_OPEN) {
    if ((uint32_t)(now - reminderStartedAt) >= ALARM_TIMEOUT_MS) {
      markReminderMissed();
      return;
    }

    if (!isDrawerClosed((uint8_t)activeDrawer)) {
      // The 3-second open confirmation has already happened in updateButtons().
      stopBuzzer();
      alarmMuted = true;
      mode = MODE_REMINDER_WAIT_CLOSE;
      Serial.println("Correct drawer confirmed OPEN");
      return;
    }
  }

  if (mode == MODE_REMINDER_WAIT_CLOSE) {
    if (isDrawerClosed((uint8_t)activeDrawer)) {
      // The 300 ms close confirmation has already happened in updateButtons().
      Serial.println("Correct drawer confirmed CLOSED");
      beginQuantityEntry();
    }
  }
}

// =====================================================
// LED UPDATE
// Normal = all OFF.
// Active drawer = green.
// Wrong open drawer = red.
// =====================================================

void updateDrawerLeds() {
  turnOffAllLeds();

  if (activeDrawer < 0) return;

  if (mode == MODE_REMINDER_WAIT_OPEN) {
    bool blinkOn = ((millis() / 300UL) % 2UL) == 0;
    setDrawerLed((uint8_t)activeDrawer, false, blinkOn);
  } else if (mode == MODE_REMINDER_WAIT_CLOSE) {
    setDrawerLed((uint8_t)activeDrawer, false, true);
  }

  if (mode == MODE_REMINDER_WAIT_OPEN || mode == MODE_REMINDER_WAIT_CLOSE) {
    for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
      if (i == (uint8_t)activeDrawer) continue;
      if (wrongDrawerWasOpen[i]) {
        setDrawerLed(i, true, false);
      }
    }
  }
}

// =====================================================
// AUTOMATIC SCHEDULE CHECK
// =====================================================

uint32_t currentMinuteIdentifier() {
  return clockDay * 1440UL + (uint32_t)currentHour() * 60UL + currentMinute();
}

void checkMedicationSchedule() {
  if (!clockReady || mode != MODE_NORMAL || activeDrawer >= 0) return;

  uint32_t minuteId = currentMinuteIdentifier();
  if (minuteId == lastCheckedMinute) return;
  lastCheckedMinute = minuteId;

  for (uint8_t i = 0; i < SCHEDULE_COUNT; i++) {
    if (scheduleStatus[i] != SCHEDULE_PENDING) continue;

    if (schedules[i].hour == currentHour() && schedules[i].minute == currentMinute()) {
      startReminder(schedules[i].drawer, i, false);
      return;
    }
  }
}

// =====================================================
// OLED SCREENS
// =====================================================

void drawSplashScreen() {
  oled.clearBuffer();
  oled.drawFrame(0, 0, 128, 64);
  oled.setFont(u8g2_font_7x13B_tf);
  oled.drawStr(28, 22, "MEDGUARD");
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(15, 42, "SMART MEDICATION");
  oled.drawStr(31, 55, "GUARDIAN");
  oled.sendBuffer();
}

void drawClockSettingScreen() {
  char inputText[12];

  char d0 = timeDigitCount > 0 ? timeDigits[0] : '_';
  char d1 = timeDigitCount > 1 ? timeDigits[1] : '_';
  char d2 = timeDigitCount > 2 ? timeDigits[2] : '_';
  char d3 = timeDigitCount > 3 ? timeDigits[3] : '_';

  snprintf(inputText, sizeof(inputText), "%c%c:%c%c", d0, d1, d2, d3);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(24, 11, "SET CURRENT TIME");
  oled.drawHLine(0, 15, 128);
  oled.setFont(u8g2_font_9x18B_tf);
  oled.drawStr(38, 38, inputText);
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(8, 51, "ENTER HHMM THEN #");

  if ((int32_t)(timeErrorUntil - millis()) > 0) {
    oled.drawStr(30, 62, "INVALID TIME");
  } else if (clockSettingCanCancel) {
    oled.drawStr(15, 62, "* CLEAR/CANCEL");
  } else {
    oled.drawStr(32, 62, "* = CLEAR");
  }

  oled.sendBuffer();
}

void drawNormalScreen() {
  char line1[22];
  char line2[22];
  char line3[22];
  char line4[22];

  snprintf(line1, sizeof(line1), "TIME %02u:%02u:%02u",
           currentHour(), currentMinute(), currentSecond());

  int8_t next = findNextSchedule();
  if (next >= 0) {
    uint8_t drawer = schedules[next].drawer;
    snprintf(line2, sizeof(line2), "NEXT D%u %02u:%02u",
             drawer + 1, schedules[next].hour, schedules[next].minute);
    snprintf(line3, sizeof(line3), "%s", medications[drawer].name);
  } else {
    snprintf(line2, sizeof(line2), "NO SCHEDULE");
    line3[0] = '\0';
  }

  snprintf(line4, sizeof(line4), "5 STOCK 6 NEXT 9 RESET");

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(3, 10, line1);
  oled.drawHLine(0, 14, 128);
  oled.drawStr(3, 27, line2);
  oled.drawStr(3, 40, line3);
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(3, 53, line4);
  oled.drawStr(3, 63, "1-4 TEST 0 SOUND # TIME");
  oled.sendBuffer();
}

void drawReminderScreen() {
  if (activeDrawer < 0) return;

  uint8_t drawer = (uint8_t)activeDrawer;
  char drawerLine[22];
  char stockLine[22];
  snprintf(drawerLine, sizeof(drawerLine), "DRAWER %u  STOCK:%u", drawer + 1, stock[drawer]);
  snprintf(stockLine, sizeof(stockLine), "%s", medications[drawer].dose);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);

  if (mostRecentWrongDrawer >= 0 &&
      wrongDrawerWasOpen[(uint8_t)mostRecentWrongDrawer]) {
    char wrongLine[22];
    snprintf(wrongLine, sizeof(wrongLine), "WRONG DRAWER %u!", mostRecentWrongDrawer + 1);
    oled.drawStr(19, 10, "MEDICATION ERROR");
    oled.drawHLine(0, 14, 128);
    oled.drawStr(3, 28, wrongLine);
    snprintf(wrongLine, sizeof(wrongLine), "OPEN DRAWER %u", drawer + 1);
    oled.drawStr(3, 42, wrongLine);
    oled.drawStr(3, 56, medications[drawer].name);
    oled.sendBuffer();
    return;
  }

  oled.drawStr(18, 10, activeReminderIsManual ? "DEMO REMINDER" : "MEDICINE TIME!");
  oled.drawHLine(0, 14, 128);
  oled.drawStr(3, 27, medications[drawer].name);
  oled.drawStr(3, 39, stockLine);

  if (mode == MODE_REMINDER_WAIT_OPEN) {
    oled.drawStr(3, 51, medications[drawer].foodInstruction);
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(3, 63, "OPEN GREEN DRAWER  *=MUTE");
  } else {
    oled.drawStr(3, 51, "DRAWER OPENED OK");
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(3, 63, "TAKE MEDICINE & CLOSE");
  }

  oled.sendBuffer();
}

void drawQuantityScreen() {
  if (activeDrawer < 0) return;

  char qtyText[8];
  if (quantityDigitCount == 0) snprintf(qtyText, sizeof(qtyText), "QTY: _");
  else snprintf(qtyText, sizeof(qtyText), "QTY: %s", quantityDigits);

  char stockLine[22];
  snprintf(stockLine, sizeof(stockLine), "AVAILABLE: %u", stock[(uint8_t)activeDrawer]);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(3, 10, "ENTER TAKEN QUANTITY");
  oled.drawHLine(0, 14, 128);
  oled.drawStr(3, 27, medications[(uint8_t)activeDrawer].name);
  oled.drawStr(3, 39, stockLine);
  oled.drawStr(3, 51, qtyText);
  oled.setFont(u8g2_font_5x8_tf);

  if ((int32_t)(quantityErrorUntil - millis()) > 0) {
    oled.drawStr(3, 62, "INVALID QTY - TRY AGAIN");
  } else {
    oled.drawStr(3, 62, "DIGITS + #   * = CLEAR");
  }

  oled.sendBuffer();
}

void drawConfirmQuantityScreen() {
  if (activeDrawer < 0) return;

  char qtyLine[22];
  char stockAfterLine[22];
  uint16_t currentStock = stock[(uint8_t)activeDrawer];
  uint16_t after = pendingQuantity <= currentStock ? currentStock - pendingQuantity : 0;

  snprintf(qtyLine, sizeof(qtyLine), "TAKEN: %u", pendingQuantity);
  snprintf(stockAfterLine, sizeof(stockAfterLine), "STOCK AFTER: %u", after);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(26, 11, "CONFIRM DOSE");
  oled.drawHLine(0, 15, 128);
  oled.drawStr(3, 29, medications[(uint8_t)activeDrawer].name);
  oled.drawStr(3, 41, qtyLine);
  oled.drawStr(3, 53, stockAfterLine);
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(15, 63, "# YES    * BACK");
  oled.sendBuffer();
}

void drawResetStockScreen() {
  oled.clearBuffer();
  oled.drawFrame(0, 0, 128, 64);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(20, 14, "RESET DEMO STOCK?");
  oled.drawStr(11, 31, "14 / 20 / 10 / 24");
  oled.drawStr(22, 48, "# = CONFIRM");
  oled.drawStr(28, 60, "* = CANCEL");
  oled.sendBuffer();
}

void drawTemporaryMessage() {
  oled.clearBuffer();
  oled.drawFrame(0, 0, 128, 64);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(5, 13, temporaryLine1);
  oled.drawStr(5, 27, temporaryLine2);
  oled.drawStr(5, 41, temporaryLine3);
  oled.drawStr(5, 55, temporaryLine4);
  oled.sendBuffer();
}

void drawNextMedicineMessage() {
  int8_t next = findNextSchedule();
  if (next < 0) {
    setTemporaryMessage("NEXT MEDICINE", "NONE", "", "", 3000);
    return;
  }

  uint8_t drawer = schedules[next].drawer;
  char timeLine[22];
  char drawerLine[22];
  snprintf(timeLine, sizeof(timeLine), "%02u:%02u", schedules[next].hour, schedules[next].minute);
  snprintf(drawerLine, sizeof(drawerLine), "DRAWER %u", drawer + 1);

  setTemporaryMessage(
    "NEXT MEDICINE",
    medications[drawer].name,
    timeLine,
    drawerLine,
    4000
  );
}

void updateDisplay() {
  uint32_t now = millis();
  if ((uint32_t)(now - lastDisplayRefresh) < DISPLAY_REFRESH_MS) return;
  lastDisplayRefresh = now;

  switch (mode) {
    case MODE_SET_CLOCK:
      drawClockSettingScreen();
      return;

    case MODE_REMINDER_WAIT_OPEN:
    case MODE_REMINDER_WAIT_CLOSE:
      drawReminderScreen();
      return;

    case MODE_ENTER_QUANTITY:
      drawQuantityScreen();
      return;

    case MODE_CONFIRM_QUANTITY:
      drawConfirmQuantityScreen();
      return;

    case MODE_RESET_STOCK_CONFIRM:
      drawResetStockScreen();
      return;

    case MODE_NORMAL:
    default:
      break;
  }

  if (temporaryMessageActive()) {
    drawTemporaryMessage();
  } else {
    drawNormalScreen();
  }
}

// =====================================================
// KEYPAD HANDLING
// =====================================================

void clearClockEntry() {
  timeDigitCount = 0;
  for (uint8_t i = 0; i < sizeof(timeDigits); i++) timeDigits[i] = '\0';
}

void enterClockSetting(bool canCancel) {
  mode = MODE_SET_CLOCK;
  clockSettingCanCancel = canCancel;
  clearClockEntry();
  timeErrorUntil = 0;
}

void processClockSettingKey(char key) {
  if (key >= '0' && key <= '9') {
    if (timeDigitCount < 4) {
      timeDigits[timeDigitCount++] = key;
      timeDigits[timeDigitCount] = '\0';
    }
    return;
  }

  if (key == '*') {
    if (timeDigitCount > 0) {
      clearClockEntry();
    } else if (clockSettingCanCancel && clockReady) {
      mode = MODE_NORMAL;
    }
    return;
  }

  if (key == '#') {
    if (timeDigitCount != 4) {
      timeErrorUntil = millis() + 1500;
      return;
    }

    uint8_t hour = (timeDigits[0] - '0') * 10 + (timeDigits[1] - '0');
    uint8_t minute = (timeDigits[2] - '0') * 10 + (timeDigits[3] - '0');

    if (hour > 23 || minute > 59) {
      timeErrorUntil = millis() + 1500;
      return;
    }

    setClock(hour, minute);
    mode = MODE_NORMAL;

    char line[22];
    snprintf(line, sizeof(line), "TIME %02u:%02u", hour, minute);
    setTemporaryMessage("CLOCK UPDATED", line, "SYSTEM READY", "", 2200);
    playSuccessSound();
  }
}

void processQuantityKey(char key) {
  if (key >= '0' && key <= '9') {
    if (quantityDigitCount < 3) {
      // Avoid leading zeros except a single zero that can be replaced/cleared.
      if (quantityDigitCount == 0 && key == '0') {
        quantityDigits[0] = '0';
        quantityDigitCount = 1;
        quantityDigits[1] = '\0';
      } else {
        quantityDigits[quantityDigitCount++] = key;
        quantityDigits[quantityDigitCount] = '\0';
      }
    }
    return;
  }

  if (key == '*') {
    quantityDigitCount = 0;
    quantityDigits[0] = '\0';
    pendingQuantity = 0;
    return;
  }

  if (key == '#') {
    if (quantityDigitCount == 0) {
      quantityErrorUntil = millis() + 1500;
      return;
    }

    uint16_t value = (uint16_t)atoi(quantityDigits);
    uint16_t available = stock[(uint8_t)activeDrawer];

    if (value == 0 || value > available) {
      quantityErrorUntil = millis() + 1800;
      return;
    }

    pendingQuantity = value;
    mode = MODE_CONFIRM_QUANTITY;
  }
}

void processConfirmQuantityKey(char key) {
  if (key == '#') {
    completeDoseConfirmation();
  } else if (key == '*') {
    pendingQuantity = 0;
    quantityDigitCount = 0;
    quantityDigits[0] = '\0';
    mode = MODE_ENTER_QUANTITY;
  }
}

void processResetStockKey(char key) {
  if (key == '#') {
    resetInventoryToDefaults();
    mode = MODE_NORMAL;
    setTemporaryMessage("STOCK RESET", "D1 14   D2 20", "D3 10   D4 24", "DEMO READY", 3500);
    playSuccessSound();
  } else if (key == '*') {
    mode = MODE_NORMAL;
    setTemporaryMessage("RESET CANCELLED", "", "", "", 1800);
  }
}

void processNormalKey(char key) {
  if (key >= '1' && key <= '4') {
    uint8_t drawer = key - '1';
    startReminder(drawer, -1, true);
    return;
  }

  if (key == '5') {
    char l2[22], l3[22];
    snprintf(l2, sizeof(l2), "D1:%u  D2:%u", stock[0], stock[1]);
    snprintf(l3, sizeof(l3), "D3:%u  D4:%u", stock[2], stock[3]);
    setTemporaryMessage("MEDICINE STOCK", l2, l3, "9 = RESET STOCK", 4000);
    return;
  }

  if (key == '6') {
    drawNextMedicineMessage();
    return;
  }

  if (key == '9') {
    mode = MODE_RESET_STOCK_CONFIRM;
    return;
  }

  if (key == '0') {
    oled.clearBuffer();
    oled.setFont(u8g2_font_6x10_tf);
    oled.drawStr(28, 20, "BUZZER TEST");
    oled.drawStr(14, 39, "1000 -> 4500 HZ");
    oled.drawStr(15, 55, "FIND LOUDEST TONE");
    oled.sendBuffer();
    testBuzzerFrequencies();
    setTemporaryMessage("BUZZER TEST DONE", "", "", "", 1800);
    return;
  }

  if (key == '#') {
    enterClockSetting(true);
  }
}

void processReminderKey(char key) {
  if (key == '*' && mode == MODE_REMINDER_WAIT_OPEN) {
    alarmMuted = true;
    stopBuzzer();
    Serial.println("Alarm muted by user");
  }
}

void processKeypad() {
  char key = keypad.getKey();
  if (!key) return;

  Serial.print("Key: ");
  Serial.println(key);

  switch (mode) {
    case MODE_SET_CLOCK:
      processClockSettingKey(key);
      break;

    case MODE_NORMAL:
      processNormalKey(key);
      break;

    case MODE_REMINDER_WAIT_OPEN:
    case MODE_REMINDER_WAIT_CLOSE:
      processReminderKey(key);
      break;

    case MODE_ENTER_QUANTITY:
      processQuantityKey(key);
      break;

    case MODE_CONFIRM_QUANTITY:
      processConfirmQuantityKey(key);
      break;

    case MODE_RESET_STOCK_CONFIRM:
      processResetStockKey(key);
      break;
  }
}

// =====================================================
// SETUP / LOOP
// =====================================================

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("================================");
  Serial.println("MEDGUARD FINAL SYSTEM STARTING");
  Serial.println("================================");

  // LEDs first: normal state is all OFF.
  for (uint8_t i = 0; i < DRAWER_COUNT; i++) {
    pinMode(RED_PINS[i], OUTPUT);
    pinMode(GREEN_PINS[i], OUTPUT);
    setDrawerLed(i, false, false);
  }

  initializeButtons();
  resetDailyScheduleStatus();

  // OLED - confirmed SH1106 configuration.
  Wire.begin(OLED_SDA, OLED_SCL);
  delay(300);
  oled.setI2CAddress(OLED_ADDRESS << 1);
  oled.begin();
  oled.setPowerSave(0);
  oled.setContrast(255);
  drawSplashScreen();

  // Buzzer - ESP32 Arduino Core 3.x pin-based LEDC API.
  buzzerReady = ledcAttach(BUZZER_PIN, 3200, 8);
  if (!buzzerReady) {
    Serial.println("ERROR: buzzer LEDC setup failed");
  } else {
    stopBuzzer();
    Serial.println("Buzzer ready");
  }

  // Persistent stock.
  loadStock();
  Serial.printf("Stock: D1=%u D2=%u D3=%u D4=%u\n",
                stock[0], stock[1], stock[2], stock[3]);

  delay(800);
  playStartupSound();
  delay(300);

  enterClockSetting(false);
  Serial.println("Enter current time as HHMM#");
}

void loop() {
  updateClock();
  updateButtons();
  processKeypad();

  checkMedicationSchedule();
  updateWrongDrawerDetection();
  updateReminderFlow();
  updateAlarmSound();

  updateDrawerLeds();
  updateDisplay();

  delay(5);
}
