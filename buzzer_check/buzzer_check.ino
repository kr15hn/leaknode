#define PIN_BUZ 33

void setup() { pinMode(PIN_BUZ, OUTPUT); }

void loop() {
  digitalWrite(PIN_BUZ, HIGH); delay(200);
  digitalWrite(PIN_BUZ, LOW);  delay(800);
}