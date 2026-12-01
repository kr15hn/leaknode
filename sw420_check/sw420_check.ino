#define PIN_VIB 14

void setup() {
  Serial.begin(115200);
  pinMode(PIN_VIB, INPUT);
}

void loop() {
  Serial.println(digitalRead(PIN_VIB) ? "VIBRATION" : "still");
  delay(200);
}