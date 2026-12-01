#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define PIN_RAIN 19
Adafruit_SSD1306 oled(128, 64, &Wire, -1);

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RAIN, INPUT);
  Wire.begin(21, 22);
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
}

void loop() {
  int v = digitalRead(PIN_RAIN);
  Serial.print("DO = "); Serial.println(v);

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(0, 0);  oled.println("Water:");
  oled.setCursor(0, 24); oled.println(v == LOW ? "WET" : "dry");
  oled.setTextSize(1);
  oled.setCursor(0, 54); oled.print("DO pin = "); oled.print(v);
  oled.display();
  delay(300);
}