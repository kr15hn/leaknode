// Leak node v1: With Wi-Fi. Sensors -> state -> OLED/LEDs/buzzer + JSON on Serial.
// Libraries: Adafruit SSD1306, Adafruit GFX, DHT sensor library, Adafruit Unified Sensor

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// ---------- Mock States ----------
#define ENABLE_MOCK  true
// ---------- WiFi ----------
#define ENABLE_WIFI  true
#if ENABLE_WIFI
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

const char* WIFI_SSID = "krishn";
const char* WIFI_PASS = "passwordhere";
const char* NTFY_TOPIC = "leaknode-v1";
#endif
// ---------- settings you may change ----------
const char* ZONE = "Kitchen";
const float HUM_WARN = 80.0;        // % humidity for EARLY_WARNING
const int   VIB_PULSES = 5;         // pulses within VIB_WINDOW = abnormal vibration
const unsigned long VIB_WINDOW = 2000;
// Check these with the Serial Monitor (see notes): which pin level means "wet" / "vibrating"
const int WET_LEVEL = LOW;          // rain module DO goes LOW when wet (most modules)
const int VIB_LEVEL = HIGH;         // SW-420 DO goes HIGH on vibration (most modules)

// ---------- pins (match the 3D guide) ----------
const int PIN_SW   = 14;
const int PIN_RAIN = 19;
const int PIN_DHT  = 32;
const int PIN_RED  = 25;
const int PIN_GRN  = 26;
const int PIN_BUZ  = 33;
const int PIN_SDA  = 21;
const int PIN_SCL  = 22;

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
DHT dht(PIN_DHT, DHT22);
bool oledOk = false;

enum State { NORMAL, EARLY_WARNING, CONFIRMED_LEAK, SENSOR_FAULT };
const char* NAMES[] = {"NORMAL", "EARLY_WARNING", "CONFIRMED_LEAK", "SENSOR_FAULT"};

float hum = NAN, temp = NAN;
int dhtFails = 0;
bool water = false, vibAbn = false;
int lastSw = LOW;
unsigned long vibStart = 0;
int vibCount = 0;
unsigned long tDht = 0, tOled = 0, tJson = 0;
State st = NORMAL;

#if ENABLE_MOCK
// Fake conditions. Toggle from Serial Monitor: w = water, v = vibration, h = humidity, f = DHT fault, c = clear all.
// BOOT button (IO0) on the ESP32 also toggles fake water.
bool mockWater = false, mockVib = false, mockHum = false, mockFault = false;
int lastBoot = HIGH;

void handleMock() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'w') mockWater = !mockWater;
    else if (c == 'v') mockVib = !mockVib;
    else if (c == 'h') mockHum = !mockHum;
    else if (c == 'f') mockFault = !mockFault;
    else if (c == 'c') mockWater = mockVib = mockHum = mockFault = false;
    else continue;
    Serial.printf("MOCK water=%d vib=%d hum=%d fault=%d\n", mockWater, mockVib, mockHum, mockFault);
  }
  int b = digitalRead(0);
  if (b == LOW && lastBoot == HIGH) { mockWater = !mockWater; Serial.printf("MOCK water=%d (BOOT button)\n", mockWater); }
  lastBoot = b;
}

void applyMock() {
  if (mockWater) water = true;
  if (mockVib)   vibAbn = true;
  if (mockHum)   hum = 90.0;
  if (mockFault) dhtFails = 3;
}
#endif

#if ENABLE_WIFI
State lastSent = NORMAL;
unsigned long tWifiTry = 0, tAlertTry = 0;
bool wasConnected = false;

void wifiKeepAlive() {
  bool ok = (WiFi.status() == WL_CONNECTED);
  if (ok && !wasConnected) { Serial.print("WiFi connected, IP "); Serial.println(WiFi.localIP()); }
  wasConnected = ok;
  if (ok || millis() - tWifiTry < 10000) return;   // retry every 10 s, never blocks
  tWifiTry = millis();
  Serial.println("WiFi: connecting...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

bool sendAlert() {
  if (WiFi.status() != WL_CONNECTED) { Serial.println("ntfy: no WiFi, will retry"); return false; }
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.setTimeout(4000);
  if (!http.begin(client, String("https://ntfy.sh/") + NTFY_TOPIC)) return false;
  http.addHeader("Title", String(ZONE) + ": " + NAMES[st]);
  http.addHeader("Priority", st == CONFIRMED_LEAK ? "urgent" : "default");
  http.addHeader("Tags", st == CONFIRMED_LEAK ? "rotating_light" : "warning");
  String body = String("Water: ") + (water ? "yes" : "no") + ", vibration: " + (vibAbn ? "yes" : "no");
  if (!isnan(hum)) body += ", humidity " + String(hum, 0) + "%, temp " + String(temp, 1) + "C";
  int code = http.POST(body);
  Serial.printf("ntfy HTTP %d\n", code);
  http.end();
  return code >= 200 && code < 300;
}
#endif

void beep(int ms) { digitalWrite(PIN_BUZ, HIGH); delay(ms); digitalWrite(PIN_BUZ, LOW); }

void setup() {
  Serial.begin(115200);
  pinMode(PIN_SW, INPUT);
  pinMode(PIN_RAIN, INPUT);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_GRN, OUTPUT);
  pinMode(PIN_BUZ, OUTPUT);
#if ENABLE_MOCK
  pinMode(0, INPUT_PULLUP);
#endif
  Wire.begin(PIN_SDA, PIN_SCL);
  dht.begin();

  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledOk) Serial.println("OLED not found (check SDA/SCL/VCC/GND and soldering)");

  // power-on self test: both LEDs + short beep + splash
  digitalWrite(PIN_RED, HIGH); digitalWrite(PIN_GRN, HIGH);
  if (oledOk) {
    oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(2); oled.setCursor(0, 8);  oled.println("Leak node");
    oled.setTextSize(1); oled.setCursor(0, 36); oled.print("Zone: "); oled.println(ZONE);
    oled.setCursor(0, 50); oled.println("Self test...");
    oled.display();
  }
  beep(150);
  delay(1200);
  digitalWrite(PIN_RED, LOW); digitalWrite(PIN_GRN, LOW);
  vibStart = millis();
#if ENABLE_WIFI
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  tWifiTry = millis();
#endif
}

void readSensors() {
  unsigned long now = millis();

#if ENABLE_MOCK
  handleMock();
#endif

  water = (digitalRead(PIN_RAIN) == WET_LEVEL);

  // count vibration pulses (rising edges) inside a sliding window
  int sw = digitalRead(PIN_SW);
  if (sw == VIB_LEVEL && lastSw != VIB_LEVEL) vibCount++;
  lastSw = sw;
  if (now - vibStart >= VIB_WINDOW) {
    vibAbn = (vibCount >= VIB_PULSES);
    vibCount = 0;
    vibStart = now;
  }

  // DHT22 needs >= 2 s between reads
  if (now - tDht >= 2000) {
    tDht = now;
    float h = dht.readHumidity(), t = dht.readTemperature();
    if (isnan(h) || isnan(t)) {
      if (dhtFails < 100) dhtFails++;
    } else {
      dhtFails = 0; hum = h; temp = t;
    }
  }
#if ENABLE_MOCK
  applyMock();
#endif
}

State decide() {
  if (water) return CONFIRMED_LEAK;                       // direct water always wins
  if (dhtFails >= 3) return SENSOR_FAULT;                 // DHT disconnected / broken
  if ((!isnan(hum) && hum > HUM_WARN) || vibAbn) return EARLY_WARNING;
  return NORMAL;
}

void drive() {
  unsigned long now = millis();
  bool slow = (now / 500) % 2, fast = (now / 150) % 2;
  switch (st) {
    case NORMAL:         digitalWrite(PIN_GRN, HIGH); digitalWrite(PIN_RED, LOW);  digitalWrite(PIN_BUZ, LOW); break;
    case EARLY_WARNING:  digitalWrite(PIN_GRN, LOW);  digitalWrite(PIN_RED, slow); digitalWrite(PIN_BUZ, LOW); break;
    case CONFIRMED_LEAK: digitalWrite(PIN_GRN, LOW);  digitalWrite(PIN_RED, HIGH); digitalWrite(PIN_BUZ, fast); break;
    case SENSOR_FAULT:   digitalWrite(PIN_GRN, fast); digitalWrite(PIN_RED, !fast); digitalWrite(PIN_BUZ, LOW);  break;
  }
}

bool wifiUp() {
#if ENABLE_WIFI
  return WiFi.status() == WL_CONNECTED;
#else
  return false;
#endif
}

// 18x10 px icon at the top-right corner: dot + 3 arcs, slashed when OFF
void drawWifi(bool on) {
  const int cx = 119, cy = 9;
  oled.fillCircle(cx, cy, 1, SSD1306_WHITE);
  for (int r = 4; r <= 8; r += 2) oled.drawCircleHelper(cx, cy, r, 0x3, SSD1306_WHITE);
  if (!on) {
    oled.drawLine(110, 0, 127, 10, SSD1306_BLACK);   // clear a gap so the slash stands out
    oled.drawLine(110, 1, 127, 11, SSD1306_WHITE);
    oled.drawLine(111, 1, 126, 10, SSD1306_WHITE);
  }
}

void drawOled() {
  if (!oledOk) return;
  oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1); oled.setCursor(0, 0); oled.print("Zone: "); oled.println(ZONE);
  drawWifi(wifiUp());
  oled.setTextSize(2); oled.setCursor(0, 14);
  oled.println(st == NORMAL ? "NORMAL" : st == EARLY_WARNING ? "WARNING" : st == CONFIRMED_LEAK ? "LEAK!" : "FAULT");
  oled.setTextSize(1);
  oled.setCursor(0, 38);
  if (isnan(hum)) oled.print("T/H: --"); else { oled.print("T:"); oled.print(temp, 1); oled.print("C H:"); oled.print(hum, 0); oled.print("%"); }
  oled.setCursor(0, 50);
  oled.print("Water:"); oled.print(water ? "YES" : "no");
  oled.print(" Vib:"); oled.print(vibAbn ? "YES" : "no");
  oled.display();
}

void printJson() {
  char h[12], t[12];
  if (isnan(hum)) strcpy(h, "null"); else snprintf(h, sizeof h, "%.1f", hum);
  if (isnan(temp)) strcpy(t, "null"); else snprintf(t, sizeof t, "%.1f", temp);
  Serial.printf("{\"zone\":\"%s\",\"status\":\"%s\",\"water\":%s,\"vibration\":%s,\"humidity\":%s,\"temp\":%s}\n",
                ZONE, NAMES[st], water ? "true" : "false", vibAbn ? "true" : "false", h, t);
}

void loop() {
  readSensors();
  st = decide();
#if ENABLE_WIFI
  wifiKeepAlive();
  if (st != lastSent && millis() - tAlertTry >= 5000) {
    tAlertTry = millis();
    if (sendAlert()) lastSent = st;
  }
#endif
  drive();
  unsigned long now = millis();
  if (now - tOled >= 300)  { tOled = now; drawOled(); }
  if (now - tJson >= 1000) { tJson = now; printJson(); }
}
