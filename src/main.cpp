#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <Arduino.h>
#include <Wire.h>
#include <string.h>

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

// LCD text buffer (only used by LCD task) - Usando buffer fijo en lugar de String
static char line2[17];      // 16 caracteres + terminador '\0'
static size_t line2_len = 0;

// =========================
// LCD helpers (used only by LCD task)
// =========================
static void lcdPrintPadded(uint8_t col, uint8_t row, const char *text) {
  lcd.setCursor(col, row);
  lcd.print(text);
  size_t len = strlen(text);
  int pad = 16 - (int)len;
  for (int i = 0; i < pad; i++) lcd.print(' ');
}

static void lcdReady() {
  lcd.clear();
  lcdPrintPadded(0, 0, "READY");
  
  // Limpiar buffer de la segunda línea
  memset(line2, 0, sizeof(line2));
  line2_len = 0;
  lcdPrintPadded(0, 1, "");
}

static void lcdShowKey(char k) {
  char buffer[17];  // "Key: " (5) + char (1) + '\0' (1) = 7, pero usamos 17 para padding
  snprintf(buffer, sizeof(buffer), "Key: %c", k);
  lcdPrintPadded(0, 0, buffer);
}

static void lcdPushChar(char k) {
  // Si aún hay espacio, añadimos al final
  if (line2_len < 16) {
    line2[line2_len++] = k;
  } else {
    // Si está lleno, desplazamos todo una posición a la izquierda
    memmove(line2, line2 + 1, 15);  // mueve 15 chars
    line2[15] = k;                  // último carácter
    // line2_len se mantiene en 16
  }
  
  // Asegurar terminador
  line2[line2_len] = '\0';
  
  // Imprimir en LCD
  lcdPrintPadded(0, 1, line2);
}

static void lcdClearLine2() {
  memset(line2, 0, sizeof(line2));
  line2_len = 0;
  lcdPrintPadded(0, 1, "");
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
      // En una versión mejorada, podrías usar xQueueSend con timeout o manejar el error
      BaseType_t result = xQueueSend(g_keyQueue, &key, 0);
      if (result == pdTRUE) {
        Serial.println(key);
      } else {
        // Cola llena - podrías mostrar un indicador o contar pérdidas
        Serial.print("WARNING: Cola llena, tecla perdida: ");
        Serial.println(key);
      }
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
        lcdClearLine2();
        continue;
      }

      if (key == '#') {
        lcdPrintPadded(0, 0, "ENTER");
        lcdClearLine2();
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
  delay(100);  // Pequeño delay para estabilizar Serial

  Wire.begin();     // SDA=21, SCL=22 defaults on ESP32 Arduino
  lcd.init();
  lcd.backlight();

  // Queue of chars: length 10 is enough for a simple tutorial
  g_keyQueue = xQueueCreate(10, sizeof(char));
  
  // Verificación crítica: si la cola no se crea, no podemos continuar
  if (g_keyQueue == NULL) {
    Serial.println("ERROR: No se pudo crear la cola de teclas");
    // Mostrar error también en el LCD
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("QUEUE ERROR");
    lcd.setCursor(0, 1);
    lcd.print("NO MEMORY");
    // No creamos tareas porque dependen de la cola
    return;
  }

  // Crear tareas solo si la cola se creó correctamente
  BaseType_t task1 = xTaskCreate(taskKeypad, "Keypad", 2048, NULL, 2, NULL);
  BaseType_t task2 = xTaskCreate(taskLcd,    "LCD",    4096, NULL, 1, NULL);
  
  // Verificar que las tareas se crearon correctamente
  if (task1 != pdPASS || task2 != pdPASS) {
    Serial.println("ERROR: No se pudieron crear todas las tareas");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("TASK ERROR");
  } else {
    Serial.println("Sistema iniciado correctamente");
  }
}

void loop() {
  // Not used: tasks do the work
  vTaskDelay(pdMS_TO_TICKS(1000));
}
