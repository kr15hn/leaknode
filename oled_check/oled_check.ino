#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 oled(128, 64, &Wire, -1);

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);               // SDA = P21, SCL = P22

  // Scan the I2C bus so we can see if the display is detected at all
  Serial.println("Scanning I2C...");
  int found = 0;
  for (byte addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("Found device at 0x");
      Serial.println(addr, HEX);
      found++;
    }
  }
  if (found == 0) Serial.println("Nothing found. Check wiring and solder joints.");

  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED init failed at 0x3C");
    while (true) delay(1000);
  }

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.println("OLED OK!");
  oled.setTextSize(1);
  oled.setCursor(0, 24);
  oled.println("Leak node test");
  oled.drawRect(0, 40, 128, 24, SSD1306_WHITE);
  oled.display();
}

void loop() {
  // moving bar inside the rectangle so you can see the screen is live
  static int x = 2;
  oled.fillRect(2, 42, 124, 20, SSD1306_BLACK);
  oled.fillRect(x, 46, 12, 12, SSD1306_WHITE);
  oled.display();
  x += 4;
  if (x > 112) x = 2;
  delay(60);
}