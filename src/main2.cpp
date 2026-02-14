#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <Arduino.h>
#include <Wire.h>

// =========================
// LCD I2C (0x27, 16x2)
// =========================
LiquidCrystal_I2C lcd(0x27, 16, 2);

// =========================
// Keypad 4x4
// =========================
const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

byte rowPins[ROWS] = { 32, 33, 25, 26 };
byte colPins[COLS] = { 27, 14, 13, 16 };

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// =========================
// Shared: queue for key events
// =========================
static QueueHandle_t g_keyQueue = NULL;

// LCD text buffer (only used by LCD task)
static String line2 = "";

// =========================
// LCD helpers (used only by LCD task)
// =========================
static void lcdPrintPadded(uint8_t col, uint8_t row, const String &text) {
  lcd.setCursor(col, row);
  lcd.print(text);
  int pad = 16 - (int)text.length();
  for (int i = 0; i < pad; i++) lcd.print(' ');
}

static void lcdReady() {
  lcd.clear();
  lcdPrintPadded(0, 0, "READY");
  lcdPrintPadded(0, 1, "");
  line2 = "";
}

static void lcdShowKey(char k) {
  String s = "Key: ";
  s += k;
  lcdPrintPadded(0, 0, s);
}

static void lcdPushChar(char k) {
  line2 += k;
  if (line2.length() > 16) {
    line2.remove(0, line2.length() - 16);
  }
  lcdPrintPadded(0, 1, line2);
}

// =========================
// Task 1: Keypad producer -> sends keys to queue
// =========================
void taskKeypad(void *pv) {
  (void)pv;
  for (;;) {
    char key = keypad.getKey();
    if (key != NO_KEY) {
      // Non-blocking send: if queue is full, we drop the key (simple for tutorial)
      xQueueSend(g_keyQueue, &key, 0);
      Serial.println(key);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// =========================
// Task 2: LCD consumer -> blocks waiting for queue events
// =========================
void taskLcd(void *pv) {
  (void)pv;

  lcdReady();

  for (;;) {
    char key = 0;

    // Block here until a key arrives (no polling)
    if (xQueueReceive(g_keyQueue, &key, portMAX_DELAY) == pdTRUE) {

      if (key == '*') {
        lcdShowKey(key);
        line2 = "";
        lcdPrintPadded(0, 1, "");
        continue;
      }

      if (key == '#') {
        lcdPrintPadded(0, 0, "ENTER");
        line2 = "";
        lcdPrintPadded(0, 1, "");
        vTaskDelay(pdMS_TO_TICKS(350));
        lcdReady();
        continue;
      }

      lcdShowKey(key);
      lcdPushChar(key);
    }
  }
}

void setup() {
  Serial.begin(115200);

  Wire.begin();     // SDA=21, SCL=22 defaults on ESP32 Arduino
  lcd.init();
  lcd.backlight();

  // Queue of chars: length 10 is enough for a simple tutorial
  g_keyQueue = xQueueCreate(10, sizeof(char));

  xTaskCreate(taskKeypad, "Keypad", 2048, NULL, 2, NULL);
  xTaskCreate(taskLcd,    "LCD",    4096, NULL, 1, NULL);
}

void loop() {
  // Not used: tasks do the work
  vTaskDelay(pdMS_TO_TICKS(1000));
}







































































































































