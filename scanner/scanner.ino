#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "secrets.h"

const int PORT = 35000;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
WiFiClient client;

void show(const String& title, const String& value) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(title);
  display.setTextSize(3);
  display.setCursor(0, 24);
  display.println(value);
  display.display();
  Serial.println(title + ": " + value);
}

// Skickar ett kommando och laser tills adaptern svarar med >
String ask(const String& cmd, unsigned long timeout = 5000) {
  while (client.available()) client.read();
  client.print(cmd + "\r");
  String reply;
  unsigned long start = millis();
  while (millis() - start < timeout) {
    while (client.available()) {
      char c = client.read();
      if (c == '>') return reply;
      reply += c;
    }
    delay(1);
  }
  client.stop();  // too late: a slow answer must not reach the next question
  return "";
}

int readRpm() {
  String r = ask("010C");
  r.replace(" ", "");
  int i = r.indexOf("410C");
  if (i < 0 || (int)r.length() < i + 8) return -1;

  // All four characters must be hex digits, otherwise the answer is broken
  for (int k = i + 4; k < i + 8; k++) {
    if (!isxdigit(r[k])) return -1;
  }

  int a = strtol(r.substring(i + 4, i + 6).c_str(), nullptr, 16);
  int b = strtol(r.substring(i + 6, i + 8).c_str(), nullptr, 16);
  return (a * 256 + b) / 4;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.setTextColor(SSD1306_WHITE);

  show("WiFi", "...");
  WiFi.begin(WIFI_NAME, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);
}

void loop() {
  if (!client.connected()) {
    show("Adapter", "...");
    if (!client.connect(HOST, PORT)) { delay(2000); return; }
    ask("ATZ");
    ask("ATE0");
    ask("ATSP0");
    ask("0100", 15000);  // the first question makes the adapter search for the protocol
    if (!client.connected()) return;
  }
  int rpm = readRpm();
  show("Varvtal", rpm < 0 ? String("--") : String(rpm));
  delay(500);
}