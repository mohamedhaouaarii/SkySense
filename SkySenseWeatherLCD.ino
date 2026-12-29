#include <DHT.h>
#include <LiquidCrystal.h>

// LCD 2004 wiring: RS, E, D4, D5, D6, D7
// Arduino Uno pins:  7, 6, 5, 10, 11, 12
LiquidCrystal lcd(7, 6, 5, 10, 11, 12);

#define DHT_PIN 4
#define DHT_TYPE DHT11  // Use DHT22 in Wokwi.
#define RAIN_PIN A0
#define SPEED_PIN 2     // Digital output from the pass-by speed sensor.
#define LED_GREEN 8
#define LED_RED 9

// The dry sensor measured about 449 here, so wet must read clearly below it.
constexpr int rainWetThreshold = 350;
constexpr int rainDryThreshold = 425;
constexpr uint8_t rainConfirmReports = 2;
constexpr float pulsesPerRev = 1.0; // One detected pass is one pulse for the RPM demo.
constexpr unsigned long speedDebounceUs = 5000; // Ignore brief output chatter.
constexpr unsigned long reportIntervalMs = 2000;

DHT dht(DHT_PIN, DHT_TYPE);
volatile unsigned long speedPulses = 0;
volatile unsigned long lastSpeedPulseUs = 0;
unsigned long previousReportMs = 0;
bool raining = false;
uint8_t rainCandidateReports = 0;

void countSpeedPulse() {
  const unsigned long pulseUs = micros();
  if (pulseUs - lastSpeedPulseUs >= speedDebounceUs) {
    ++speedPulses;
    lastSpeedPulseUs = pulseUs;
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(RAIN_PIN, INPUT);
  pinMode(SPEED_PIN, INPUT_PULLUP);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(SPEED_PIN), countSpeedPulse, FALLING);
  dht.begin();
  lcd.begin(20, 4);
  lcd.setCursor(0, 0);
  lcd.print("SkySense ready");
}

void loop() {
  const unsigned long now = millis();
  const unsigned long elapsedMs = now - previousReportMs;
  if (elapsedMs < reportIntervalMs) return;
  previousReportMs = now;

  const float temperature = dht.readTemperature();
  const float humidity = dht.readHumidity();
  long rainTotal = 0;
  for (uint8_t i = 0; i < 12; ++i) {
    rainTotal += analogRead(RAIN_PIN);
    delay(2);
  }
  const int rainRaw = rainTotal / 12;

  // Hysteresis plus two consecutive report windows keeps a dry sensor stable.
  const bool rainCandidate = !raining ? (rainRaw < rainWetThreshold)
                                      : !(rainRaw > rainDryThreshold);
  if (rainCandidate == raining) {
    rainCandidateReports = 0;
  } else if (++rainCandidateReports >= rainConfirmReports) {
    raining = rainCandidate;
    rainCandidateReports = 0;
  }

  noInterrupts();
  const unsigned long pulses = speedPulses;
  speedPulses = 0;
  interrupts();
  const float rpm = pulses * 60000.0 / (elapsedMs * pulsesPerRev);

  const bool dhtOk = !isnan(temperature) && !isnan(humidity);
  digitalWrite(LED_GREEN, dhtOk ? HIGH : LOW);
  digitalWrite(LED_RED, dhtOk ? LOW : HIGH);

  lcd.clear();
  lcd.setCursor(0, 0);
  if (dhtOk) {
    lcd.print("T:"); lcd.print(temperature, 1); lcd.print("C H:"); lcd.print(humidity, 0); lcd.print('%');
  } else {
    lcd.print("DHT: ERREUR");
  }
  lcd.setCursor(0, 1);
  lcd.print("Pluie:"); lcd.print(raining ? "OUI" : "NON"); lcd.print(" R:"); lcd.print(rainRaw);
  lcd.setCursor(0, 2);
  lcd.print("Vitesse:"); lcd.print(rpm, 1); lcd.print(" RPM");
  lcd.setCursor(0, 3);
  lcd.print("Impulsions:"); lcd.print(pulses);

  Serial.print(F("METEO;TEMP_C="));
  if (dhtOk) Serial.print(temperature, 1); else Serial.print(F("NA"));
  Serial.print(F(";HUM_PCT="));
  if (dhtOk) Serial.print(humidity, 1); else Serial.print(F("NA"));
  Serial.print(F(";PLUIE=")); Serial.print(raining ? F("OUI") : F("NON"));
  Serial.print(F(";VITESSE_RPM=")); Serial.print(rpm, 1);
  Serial.print(F(";PULSES=")); Serial.print(pulses);
  Serial.print(F(";PLUIE_RAW=")); Serial.print(rainRaw);
  Serial.print(F(";ETAT=")); Serial.println(dhtOk ? F("OK") : F("ERREUR_DHT"));
}
