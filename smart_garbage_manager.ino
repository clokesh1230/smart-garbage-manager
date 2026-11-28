// Smart Garbage Manager System (ESP32)
// 1. Ultrasonic sensor detects a person coming near -> servo opens the lid.
// 2. When the person moves away, the lid closes.
// 3. The load cell (HX711) measures the weight of the garbage and the LCD shows it.
// 4. When the bin is full, the lid stays closed, the buzzer sounds and the web page
//    shows a FULL alert for the collector.
//
// Libraries (Arduino IDE > Library Manager): ESP32Servo, HX711 (by Bogdan Necula),
// LiquidCrystal I2C (by Frank de Brabander). WiFi and WebServer come with the ESP32 board package.

#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <HX711.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- Settings you must change ----------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const float CALIBRATION_FACTOR = -7050.0;  // calibrate with a known weight (see README)
const float FULL_WEIGHT_KG     = 5.0;      // bin is full at this weight
const int   APPROACH_CM        = 30;       // lid opens when someone is closer than this

// ---------- Pins ----------
const int TRIG_PIN   = 5;    // HC-SR04 TRIG
const int ECHO_PIN   = 18;   // HC-SR04 ECHO (use a voltage divider: ECHO outputs 5 V)
const int SERVO_PIN  = 13;   // lid servo signal
const int HX_DT_PIN  = 16;   // HX711 DT
const int HX_SCK_PIN = 17;   // HX711 SCK
const int BUZZER_PIN = 4;
const int LED_PIN    = 2;
// LCD I2C: SDA = GPIO 21, SCL = GPIO 22

const int LID_CLOSED_ANGLE = 0;
const int LID_OPEN_ANGLE   = 90;
const unsigned long LEAVE_DELAY_MS = 3000;  // lid closes this long after the person leaves
const unsigned long SETTLE_MS      = 2000;  // wait for the garbage to settle before weighing

Servo lid;
HX711 scale;
LiquidCrystal_I2C lcd(0x27, 16, 2);         // change 0x27 to 0x3F if the LCD stays blank
WebServer server(80);

enum State { CLOSED, OPEN, SETTLING };
State state = CLOSED;
unsigned long stateTime = 0, lastNear = 0, lastCheck = 0, lastUpdate = 0;
float weightKg = 0;
bool binFull = false;

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;
  return duration * 0.0343 / 2.0;
}

void showMsg(const String& line1, const String& line2) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(line1);
  lcd.setCursor(0, 1); lcd.print(line2);
}

void measureAndUpdate() {
  weightKg = scale.get_units(10);
  if (weightKg < 0) weightKg = 0;
  lastUpdate = millis();

  if (weightKg >= FULL_WEIGHT_KG) binFull = true;
  else if (weightKg < FULL_WEIGHT_KG * 0.2) binFull = false;   // bin was emptied

  int percent = constrain((int)(weightKg / FULL_WEIGHT_KG * 100), 0, 100);
  showMsg("Weight: " + String(weightKg, 2) + "kg",
          binFull ? "BIN FULL!" : "Filled: " + String(percent) + "%");
  digitalWrite(LED_PIN, binFull ? HIGH : LOW);
  digitalWrite(BUZZER_PIN, binFull ? HIGH : LOW);

  Serial.printf("Weight: %.2f kg | %s\n", weightKg, binFull ? "FULL" : "OK");
}

void handleRoot() {
  int percent = constrain((int)(weightKg / FULL_WEIGHT_KG * 100), 0, 100);
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
                "<meta name='viewport' content='width=device-width, initial-scale=1'>"
                "<meta http-equiv='refresh' content='5'><title>Smart Garbage Manager</title>"
                "<style>body{font-family:Arial;max-width:420px;margin:20px auto;padding:0 16px}"
                ".box{padding:16px;border-radius:8px;margin:12px 0;color:#fff;text-align:center;font-size:1.3rem}"
                ".ok{background:#1b7f4b}.full{background:#c62828}"
                ".bar{height:20px;background:#ddd;border-radius:10px;overflow:hidden}"
                ".fill{height:100%;background:#0a6a66}</style></head><body>";
  html += "<h2>Smart Garbage Manager</h2>";
  html += binFull ? "<div class='box full'>BIN FULL - please collect</div>"
                  : "<div class='box ok'>Bin is OK</div>";
  html += "<p>Weight: <b>" + String(weightKg, 2) + " kg</b> of " + String(FULL_WEIGHT_KG, 1) + " kg</p>";
  html += "<div class='bar'><div class='fill' style='width:" + String(percent) + "%'></div></div>";
  html += "<p>Filled: " + String(percent) + "%</p>";
  html += "<p>Last update: " + String((millis() - lastUpdate) / 1000) + " seconds ago</p>";
  html += "<p><small>This page refreshes every 5 seconds.</small></p></body></html>";
  server.send(200, "text/html", html);
}

void handleJson() {
  String json = "{\"weight_kg\":" + String(weightKg, 2) +
                ",\"full\":" + String(binFull ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  lcd.init();
  lcd.backlight();
  showMsg("Smart Garbage", "Starting...");

  lid.attach(SERVO_PIN);
  lid.write(LID_CLOSED_ANGLE);

  scale.begin(HX_DT_PIN, HX_SCK_PIN);
  scale.set_scale(CALIBRATION_FACTOR);
  scale.tare();                                  // bin must be EMPTY at power on

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  showMsg("Connecting WiFi", "");
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(300);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Open this on the collector's phone: http://" + WiFi.localIP().toString());
    showMsg("Web page IP:", WiFi.localIP().toString());
    delay(3000);
  } else {
    showMsg("WiFi failed", "Working offline");
    delay(2000);
  }

  server.on("/", handleRoot);
  server.on("/status", handleJson);
  server.begin();
  measureAndUpdate();
}

void loop() {
  server.handleClient();

  float d = readDistanceCm();
  bool near = (d > 0 && d < APPROACH_CM);

  switch (state) {
    case CLOSED:
      if (near && !binFull) {                     // person came near: open the lid
        lid.write(LID_OPEN_ANGLE);
        state = OPEN;
        lastNear = millis();
        showMsg("Lid open", "Throw the waste");
      }
      break;

    case OPEN:
      if (near) lastNear = millis();
      if (millis() - lastNear > LEAVE_DELAY_MS) { // person went away: close the lid
        lid.write(LID_CLOSED_ANGLE);
        state = SETTLING;
        stateTime = millis();
        showMsg("Lid closed", "Measuring...");
      }
      break;

    case SETTLING:
      if (millis() - stateTime > SETTLE_MS) {     // now weigh the garbage
        measureAndUpdate();
        state = CLOSED;
      }
      break;
  }

  // While the bin is full, keep checking so the alert clears after it is emptied
  if (state == CLOSED && binFull && millis() - lastCheck > 3000) {
    lastCheck = millis();
    measureAndUpdate();
  }
  delay(100);
}
