#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include <Adafruit_SHT31.h>

// ====== PINOVI ======
const int PIN_HEATER = 23;
const int PIN_FAN    = 18;
const int PIN_TURN   = 5;
const int PIN_BUZZER = 4;
const int PIN_LED    = 2;
const int PIN_BUTTON = 19;
const int SDA_PIN    = 21;
const int SCL_PIN    = 22;
// ====================

const bool RELAY_ACTIVE_LOW = true;
float setpointC = 37.4;
const float hysteresis = 0.2;
const float alarmBand  = 2.0;

const unsigned long TURN_INTERVAL = 1UL * 60UL * 1000UL;
const unsigned long TURN_DURATION = 5UL * 1000UL;

Adafruit_SHT31 sht31 = Adafruit_SHT31();
hd44780_I2Cexp lcd;

float tempC = NAN, humRH = NAN;
unsigned long lastRead = 0;
unsigned long nextTurnAt = 0, turningUntil = 0;

// ======= FUNKCIJE =======

void relayWrite(int pin, bool on) {
  digitalWrite(pin, RELAY_ACTIVE_LOW ? !on : on);
}

bool relayIsOn(int pin) {
  return digitalRead(pin) == (RELAY_ACTIVE_LOW ? LOW : HIGH);
}

void readSensor() {
  if (millis() - lastRead >= 1000) {
    lastRead = millis();
    tempC = sht31.readTemperature();
    humRH = sht31.readHumidity();
    Serial.printf("T=%.2f°C RH=%.1f%% SP=%.1f°C\n", tempC, humRH, setpointC);
  }
}

void handleButton() {
  static bool prevState = HIGH;
  static unsigned long tDown = 0;
  static unsigned long lastClickTime = 0;
  const unsigned long debounceDelay = 300;

  bool state = digitalRead(PIN_BUTTON);

  if (prevState == HIGH && state == LOW) {
    tDown = millis();
  } 
  else if (prevState == LOW && state == HIGH) {
    unsigned long now = millis();
    if (now - lastClickTime > debounceDelay) {
      lastClickTime = now;

      setpointC += 0.2;
      if (setpointC > 40.0) setpointC = 20.0;

      Serial.printf("[BTN] Novi setpoint: %.1f°C\n", setpointC);
    }
  }

  prevState = state;
}

void controlHeaterFan() {
  if (isnan(tempC)) return;

  bool heater = false, fan = false;

  if (tempC < setpointC - hysteresis) {
    heater = true;
    fan = true;
  } else if (tempC > setpointC + hysteresis) {
    heater = false;
    fan = false;
  }

  relayWrite(PIN_HEATER, heater);
  relayWrite(PIN_FAN, fan);
}

void controlMotor() {
  unsigned long now = millis();

  if (turningUntil && now >= turningUntil) {
    relayWrite(PIN_TURN, false);
    turningUntil = 0;
    nextTurnAt = now + TURN_INTERVAL;
  }

  if (!turningUntil && now >= nextTurnAt) {
    relayWrite(PIN_TURN, true);
    turningUntil = now + TURN_DURATION;
  }
}

void handleAlarm() {
  bool alarm = !isnan(tempC) && (
    tempC < setpointC - alarmBand ||
    tempC > setpointC + alarmBand
  );
  digitalWrite(PIN_BUZZER, alarm ? HIGH : LOW);
} 

void updateLCD() {
  lcd.setCursor(0, 0);
  lcd.print("T:");
  isnan(tempC) ? lcd.print("----") : lcd.print(tempC, 1);
  lcd.print((char)223); lcd.print("C SP:");
  lcd.print(setpointC, 1);

  lcd.setCursor(0, 1);
  lcd.print("RH:");
  isnan(humRH) ? lcd.print("--.-") : lcd.print(humRH, 1);
  lcd.print("% ");
  lcd.print(relayIsOn(PIN_HEATER) ? "H" : "-");
  lcd.print(relayIsOn(PIN_FAN)    ? "F" : "-");
  lcd.print(relayIsOn(PIN_TURN)   ? "M" : "-");
}

// ==========================

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);

  lcd.begin(16, 2);
  lcd.backlight();
  lcd.clear();

  if (!sht31.begin(0x44)) {
    lcd.print("SHT FAIL!");
    while (true) {
      digitalWrite(PIN_BUZZER, HIGH); delay(200);
      digitalWrite(PIN_BUZZER, LOW); delay(300);
    }
  }

  pinMode(PIN_HEATER, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_TURN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  relayWrite(PIN_HEATER, false);
  relayWrite(PIN_FAN, false);
  relayWrite(PIN_TURN, false);
  digitalWrite(PIN_BUZZER, LOW);

  nextTurnAt = millis() + TURN_INTERVAL;
}

void loop() {
  readSensor();
  handleButton();
  controlHeaterFan();
  controlMotor();
  handleAlarm();
  updateLCD();
  delay(200);
}
