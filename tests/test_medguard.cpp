// Runs the real sketch against fake hardware and checks each user-visible flow.
#include "../firmware/MedGuard/MedGuard.ino"

static int failures = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static void run(uint32_t ms) { uint32_t end = millis() + ms; while ((int32_t)(end - millis()) > 0) loop(); }
static void press(const char* keys) { for (; *keys; keys++) { pressedKey = *keys; loop(); } }
static void open(int drawer)  { pinLevel[BUTTON_PINS[drawer]] = HIGH; }
static void close(int drawer) { pinLevel[BUTTON_PINS[drawer]] = LOW; }
static bool shows(const char* text) { run(150); return oled.screen.find(text) != std::string::npos; }
static bool lit(const uint8_t* pins, int drawer) { return pinLevel[pins[drawer]] == LOW; }

static void boot(const char* time) {
  for (int i = 0; i < DRAWER_COUNT; i++) close(i);
  activeDrawer = -1;
  clockReady = false;
  setup();
  press(time);
}

static void clockEntry() {
  boot("2500#");
  CHECK(mode == MODE_SET_CLOCK);          // 25:00 is refused
  CHECK(shows("INVALID TIME"));
  press("*0729#");
  CHECK(mode == MODE_NORMAL && currentHour() == 7 && currentMinute() == 29);
  run(6000);
  CHECK(shows("9 RESET"));                // the whole key hint fits on the home screen
}

static void scheduledDose() {
  flash.clear();
  boot("0729#");
  run(61000);
  CHECK(mode == MODE_REMINDER_WAIT_OPEN && activeDrawer == 0);
  CHECK(buzzerHz > 0 && shows("MEDICINE TIME!"));
  open(0);
  run(2000);
  CHECK(mode == MODE_REMINDER_WAIT_OPEN);  // a short knock doesn't count as open
  run(1500);
  CHECK(mode == MODE_REMINDER_WAIT_CLOSE && buzzerHz == 0 && lit(GREEN_PINS, 0));
  close(0);
  run(500);
  CHECK(mode == MODE_ENTER_QUANTITY);
  press("99#");
  CHECK(mode == MODE_ENTER_QUANTITY);      // more than the stock is refused
  press("*2#");
  CHECK(mode == MODE_CONFIRM_QUANTITY && stock[0] == 14);
  press("#");
  CHECK(mode == MODE_NORMAL && stock[0] == 12 && scheduleStatus[0] == SCHEDULE_TAKEN);
  boot("0800#");
  CHECK(stock[0] == 12);                   // stock survives a restart
}

static void wrongDrawer() {
  flash.clear();
  boot("1200#");
  press("1");
  open(2);
  run(3500);
  CHECK(lit(RED_PINS, 2) && shows("WRONG DRAWER 3!"));
  CHECK(mode == MODE_REMINDER_WAIT_OPEN);
  close(2);
  run(500);
  CHECK(!lit(RED_PINS, 2) && !shows("WRONG DRAWER"));
}

static void muteAndTimeout() {
  flash.clear();
  boot("0759#");
  run(61000);
  press("*");
  run(1000);
  CHECK(mode == MODE_REMINDER_WAIT_OPEN && buzzerHz == 0);
  run(121000);
  CHECK(mode == MODE_NORMAL && scheduleStatus[1] == SCHEDULE_MISSED && stock[1] == 20);
}

static void lowStockAndReset() {
  flash.clear();
  boot("1200#");
  press("3");
  open(2); run(3500); close(2); run(500);
  press("7##");
  CHECK(stock[2] == 3 && shows("LOW STOCK!"));
  run(6000);
  press("9*");
  CHECK(stock[2] == 3);
  press("9#");
  CHECK(stock[2] == 10);
}

static void newDay() {
  boot("2359#");
  scheduleStatus[0] = SCHEDULE_TAKEN;
  run(61000);
  CHECK(currentHour() == 0 && scheduleStatus[0] == SCHEDULE_PENDING);
}

int main() {
  clockEntry(); scheduledDose(); wrongDrawer(); muteAndTimeout(); lowStockAndReset(); newDay();
  printf("%d checks, %d failed\n", checks, failures);
  return failures != 0;
}
