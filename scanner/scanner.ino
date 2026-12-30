#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "secrets.h"

const int PORT = 35000;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
WiFiClient client;

void show(const String& title, const String& value, int size = 3) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(title);
  display.setTextSize(size);
  display.setCursor(0, 16);
  String lines = value;
  lines.replace(" ", "\n");  // one fault code on each line
  display.println(lines);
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

// Reads the answer to 03. Returns the codes, "inga" or "--".
// Several control units can answer, one line each. If any line looks wrong
// the result is "--", because half a list would look like a complete one.
String parseFaultCodes(String r) {
  r.replace(" ", "");
  bool answered = false;
  String codes;

  while (r.length() > 0) {
    int end = r.indexOf('\r');
    String line = end < 0 ? r : r.substring(0, end);
    r = end < 0 ? String("") : r.substring(end + 1);
    line.trim();
    if (line.length() == 0) continue;

    // 43, number of codes, then four characters for each code
    if (!line.startsWith("43") || line.length() < 4) return "--";
    for (int k = 0; k < (int)line.length(); k++) {
      if (!isxdigit(line[k])) return "--";
    }
    int count = strtol(line.substring(2, 4).c_str(), nullptr, 16);
    if ((int)line.length() != 4 + count * 4) return "--";
    answered = true;

    for (int k = 0; k < count; k++) {
      String code = line.substring(4 + k * 4, 8 + k * 4);
      // The first character holds both the letter and the first digit
      int first = strtol(code.substring(0, 1).c_str(), nullptr, 16);
      codes += String("PCBU"[first / 4]) + String(first % 4) + code.substring(1) + " ";
    }
  }

  if (!answered) return "--";
  codes.trim();
  return codes.length() > 0 ? codes : String("inga");
}

void showFaultCodes() {
  String answer = ask("03");
  String codes = parseFaultCodes(answer);
  show("Felkoder", codes, codes.length() > 17 ? 1 : 2);  // large text has room for three codes
  delay(3000);

  if (codes == "--") {
    // Show what the car really said, so that the problem can be found
    answer.replace(" ", "");
    answer.replace("\r", "/");
    show("Svar", answer, 1);
    delay(3000);
  }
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
    showFaultCodes();
  }
  int rpm = readRpm();
  show("Varvtal", rpm < 0 ? String("--") : String(rpm));
  delay(500);
}
