/*
 * =========================================================================
 * PROJEKT: Smart Parking System (Arduino)
 * VERZE: 2.1 (Refaktorovaná struktura)
 * * ZDROJE KÓDU / KREDITY:
 * 1. Knihovny (LiquidCrystal_I2C, Servo) - Open-source komunita (F. de Brabander, M. Margolis).
 * 2. Jádro logiky a mapování pinů - Původní uživatelský návrh (Tinkercad model).
 * 3. Asynchronní pípání a State Machine úpravy - Integrace na základě předchozích iterací.
 * 4. Původní kód https://simplecircuitslol.blogspot.com/2024/03/arduino-code-car-parking-system.html
 * 5. Kód upraven pomocí AI https://www.app.lorka.ai/l/chat/03?model=claude-opus-4.5&utm_adgroup=194994143722&utm_network=g&utm_devicemodel=&utm_matchtype=b&utm_loc_physical_ms=9190875&gad_campaignid=23582187026
 * =========================================================================
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

// ── Hardware (Původní návrh pinů) ─────────────────────
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo gate;

#define BTN_ENTRY   2
#define BTN_EXIT    3
#define LED_RED    12
#define LED_GREEN  13
#define LED_BLUE1   5
#define LED_BLUE2   6
#define LED_BLUE3   7
#define SERVO_PIN   9
#define PIEZO_PIN  10

// ── Nastavení (Konfigurační blok) ─────────────────────
#define MAX_SLOTS     3
#define ANGLE_OPEN   90  // Zkalibrováno uživatelem
#define ANGLE_CLOSE   0  // Zkalibrováno uživatelem
#define GATE_DELAY 3000

// ── Stav (Global variables) ───────────────────────────
int  slots     = MAX_SLOTS;
bool lastEntry = HIGH;
bool lastExit  = HIGH;

// ── LCD helper (Optimalizace: Zjednodušený výpis) ─────
void lcdMsg(const char* row0, const char* row1) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(row0);
  lcd.setCursor(0, 1); lcd.print(row1);
}

// ── LEDs (Logika obsazenosti) ─────────────────────────
void refreshLEDs() {
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED,   HIGH);
  
  // Převzatá logika: Výpočet obsazených míst z celkové kapacity
  int taken = MAX_SLOTS - slots;
  digitalWrite(LED_BLUE1, taken >= 1);
  digitalWrite(LED_BLUE2, taken >= 2);
  digitalWrite(LED_BLUE3, taken >= 3);
}

// ── LCD stav parkoviště ───────────────────────────────
void refreshLCD() {
  char buf[17];
  lcd.setCursor(0, 0);
  lcd.print("    WELCOME!    ");
  lcd.setCursor(0, 1);
  // Použití snprintf pro efektivní formátování stringu
  snprintf(buf, sizeof(buf), "Free slots: %d   ", slots);
  lcd.print(buf);
}

// ── Piezo (Nová funkce: pípání během otevírání) ───────
void beepGate() {
  unsigned long start = millis();
  // Využití millis() pro neblokující cyklus namísto čistého delay()
  while (millis() - start < GATE_DELAY) {
    tone(PIEZO_PIN, 1000, 100);  // krátké pípnutí
    delay(500);
  }
  noTone(PIEZO_PIN);
}

// ── Piezo (Nová funkce: chybový tón) ──────────────────
void beepFull() {
  for (int i = 0; i < 3; i++) {
    tone(PIEZO_PIN, 500, 200);   // nízký tón = chyba
    delay(350);
  }
  noTone(PIEZO_PIN);
}

// ── Závora (Řízení průjezdu) ──────────────────────────
void openGate() {
  Serial.println("GATE OPEN");
  digitalWrite(LED_GREEN, HIGH);
  digitalWrite(LED_RED,   LOW);
  
  // Aplikace kalibrovaných úhlů
  gate.write(ANGLE_OPEN);

  beepGate();  // pípá celou dobu otevírání

  gate.write(ANGLE_CLOSE);
  delay(600); // Fyzická prodleva pro dojezd serva
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED,   HIGH);
  Serial.println("GATE CLOSED");
}

// ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(9600);
  Serial.println("== PARKING SYSTEM BOOT ==");

  pinMode(PIEZO_PIN, OUTPUT);

  // Inicializace serva na výchozí pozici
  gate.attach(SERVO_PIN);
  gate.write(ANGLE_CLOSE);
  delay(800);

  // Zátěžový test hardwaru (POST)
  Serial.println("Servo test START");
  gate.write(ANGLE_OPEN);
  delay(1200);
  gate.write(ANGLE_CLOSE);
  delay(800);
  Serial.println("Servo test END");

  // Inicializace sběrnice I2C
  lcd.init();
  lcd.backlight();
  lcdMsg("    ARDUINO     ", " PARKING SYSTEM ");
  delay(2000);

  // Interní pull-up rezistory převzaté z předchozích iterací
  pinMode(BTN_ENTRY, INPUT_PULLUP);
  pinMode(BTN_EXIT,  INPUT_PULLUP);
  pinMode(LED_RED,   OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE1, OUTPUT);
  pinMode(LED_BLUE2, OUTPUT);
  pinMode(LED_BLUE3, OUTPUT);

  refreshLEDs();
  refreshLCD();
  Serial.println("Setup done.");
}

// ─────────────────────────────────────────────────────
void loop() {
  bool entry = digitalRead(BTN_ENTRY);
  bool exit_ = digitalRead(BTN_EXIT);

  // ── VJEZD (Snímání hrany - Edge detection) ──────────
  if (entry == LOW && lastEntry == HIGH) {
    delay(50); // Hardwarový debounce
    if (slots > 0) {
      slots--;
      refreshLEDs();
      refreshLCD();
      Serial.print("ENTRY | slots left: ");
      Serial.println(slots);
      openGate();
      refreshLCD();
    } else {
      Serial.println("FULL – entry denied");
      lcdMsg("    SORRY :(    ", "  Parking Full  ");
      beepFull();                // 3x pípnutí = plno
      delay(2000);
      refreshLCD();
    }
  }

  // ── VYJEZD (Snímání hrany - Edge detection) ─────────
  if (exit_ == LOW && lastExit == HIGH) {
    delay(50); // Hardwarový debounce
    if (slots < MAX_SLOTS) {
      slots++;
      refreshLEDs();
      refreshLCD();
      Serial.print("EXIT  | slots left: ");
      Serial.println(slots);
      openGate();
      refreshLCD();
    }
  }

  // Uložení stavu pro detekci změny v dalším cyklu
  lastEntry = entry;
  lastExit  = exit_;
}