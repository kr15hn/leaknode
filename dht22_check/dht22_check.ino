#include <DHT.h>

#define PIN_DHT 32
DHT dht(PIN_DHT, DHT22);

void setup() {
  Serial.begin(115200);
  dht.begin();
}

void loop() {
  delay(2500);                       // DHT22 needs 2 s between reads
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println("DHT read FAILED: check the 3 wires and the +/OUT/- order");
    return;
  }
  Serial.print("Humidity: "); Serial.print(h, 1);
  Serial.print(" %   Temp: "); Serial.print(t, 1); Serial.println(" C");
}