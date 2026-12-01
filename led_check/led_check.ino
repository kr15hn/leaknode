#define PIN_RED 25
#define PIN_GRN 26

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_GRN, OUTPUT);
}

void loop() {
  Serial.println("RED on");
  digitalWrite(PIN_RED, HIGH); digitalWrite(PIN_GRN, LOW);
  delay(1500);

  Serial.println("GREEN on");
  digitalWrite(PIN_RED, LOW); digitalWrite(PIN_GRN, HIGH);
  delay(1500);

  Serial.println("BOTH on");
  digitalWrite(PIN_RED, HIGH); digitalWrite(PIN_GRN, HIGH);
  delay(1500);

  Serial.println("BOTH off");
  digitalWrite(PIN_RED, LOW); digitalWrite(PIN_GRN, LOW);
  delay(1500);
}