#include <LiquidCrystal.h>
#include <string.h>

LiquidCrystal lcd(12, 11, 5, 4, 3, 2);
char previous[33] = {};
char line[34];
byte used = 0;
unsigned long lastMessage = 0;
bool online = false;

void render(const char *frame) {
  for (byte row = 0; row < 2; ++row) {
    byte offset = 16 * row;
    if (memcmp(previous + offset, frame + offset, 16)) {
      lcd.setCursor(0, row);
      for (byte i = 0; i < 16; ++i) lcd.write(frame[offset+i]);
      memcpy(previous + offset, frame + offset, 16);
    }
  }
}
void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  render("SkySense LCD    " "Attente de Qt   ");
  Serial.println(F("LCD16 READY"));
}
void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      if (used == 33 && line[0] == '@') {
        line[33] = 0;
        render(line+1);
        online = true;
        lastMessage = millis();
        Serial.print(F("LCD16:"));
        Serial.println(previous);
      }
      used = 0;
    } else if (used < sizeof(line)) {
      line[used++] = c;
    }
  }
  if (online && millis() - lastMessage >= 4500UL) {
    online = false;
    render("Qt hors ligne   " "Flux interrompu ");
  }
}
