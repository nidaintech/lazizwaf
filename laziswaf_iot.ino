/*************************************************
 *  IoT Donation Box - Laziswaf
 *  ESP32 + TCS3200 + OLED + Telegram + Firebase
 *************************************************/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <FirebaseESP32.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>

/* ===================== PIN CONFIG ===================== */
#define S2 2
#define S3 4
#define sensorOut 15

/* ===================== OLED CONFIG ===================== */
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

/* ===================== WIFI CONFIG ===================== */
#define WIFI_SSID "YOUR_WIFI"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define BOT_TOKEN "YOUR_BOT_TOKEN"
#define FIREBASE_AUTH "YOUR_FIREBASE_AUTH"

/* ===================== GLOBAL OBJECT ===================== */
WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

/* ===================== GLOBAL VARIABLES ===================== */
int Red = 0, Green = 0, Blue = 0;
int Frequency = 0;

bool statusUang = false;
bool msgSent = false;

int totalUang = 0;
int nominalSekarang = 0;

/* ========================================================== */
/* ====================== SETUP ============================== */
/* ========================================================== */

void setup() {
  Serial.begin(115200);

  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(sensorOut, INPUT);

  initDisplay();
  connectWiFi();
  initFirebase();
  syncTime();
  bot.sendMessage(CHAT_ID, "Laziswaf IoT Bot Started", "");
}

/* ========================================================== */
/* ======================= LOOP ============================== */
/* ========================================================== */

void loop() {

  showIdleScreen();

  Red   = getRed();
  Green = getGreen();
  Blue  = getBlue();

  Serial.printf("R:%d G:%d B:%d\n", Red, Green, Blue);

  detectMoney();

  if (statusUang && !msgSent) {
    processDonation();
  }
}

/* ========================================================== */
/* =================== NETWORK FUNCTIONS ==================== */
/* ========================================================== */

void connectWiFi() {
  Serial.print("Connecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");
  Serial.println(WiFi.localIP());

  secured_client.setCACert(TELEGRAM_CERTIFICATE_ROOT);
}

void initFirebase() {
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

void syncTime() {
  configTime(0, 0, "pool.ntp.org");
  while (time(nullptr) < 100000) {
    delay(100);
  }
}

/* ========================================================== */
/* ==================== DISPLAY FUNCTIONS =================== */
/* ========================================================== */

void initDisplay() {
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("OLED Failed");
    while (true);
  }

  display.clearDisplay();
  display.display();
}

void showIdleScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 10);
  display.println("Infaq Yuk!");
  display.display();
}

/* ========================================================== */
/* ==================== SENSOR FUNCTIONS ==================== */
/* ========================================================== */

int getRed() {
  digitalWrite(S2, LOW);
  digitalWrite(S3, LOW);
  return pulseIn(sensorOut, LOW);
}

int getGreen() {
  digitalWrite(S2, HIGH);
  digitalWrite(S3, HIGH);
  return pulseIn(sensorOut, LOW);
}

int getBlue() {
  digitalWrite(S2, LOW);
  digitalWrite(S3, HIGH);
  return pulseIn(sensorOut, LOW);
}

/* ========================================================== */
/* =================== MONEY DETECTION ====================== */
/* ========================================================== */

void detectMoney() {

  if (Red >= 115 && Red <= 135 && Green >= 110 && Green <= 130 && Blue >= 105 && Blue <= 125 && !statusUang) {
    nominalSekarang = 1000;
  }
  else if (Red >= 175 && Red <= 195 && Green >= 155 && Green <= 175 && Blue >= 120 && Blue <= 135 && !statusUang) {
    nominalSekarang = 2000;
  }
  else if (Red >= 70 && Red <= 85 && Green >= 80 && Green <= 95 && Blue >= 70 && Blue <= 85 && !statusUang) {
    nominalSekarang = 5000;
  }
  else if (Red >= 155 && Red <= 175 && Green >= 160 && Green <= 180 && Blue >= 125 && Blue <= 140 && !statusUang) {
    nominalSekarang = 10000;
  }
  else if (Red >= 105 && Red <= 120 && Green >= 80 && Green <= 95 && Blue >= 60 && Blue <= 75 && !statusUang) {
    nominalSekarang = 50000;
  }
  else if (Red >= 195 && Red <= 215 && Green >= 235 && Green <= 255 && Blue >= 180 && Blue <= 195 && !statusUang) {
    nominalSekarang = 100000;
  }
  else if (Red > 500 && Green > 500 && Blue > 500) {
    statusUang = false;
    msgSent = false;
    nominalSekarang = 0;
  }

  if (nominalSekarang > 0) {
    totalUang += nominalSekarang;
    statusUang = true;
  }
}

/* ========================================================== */
/* =================== PROCESS DONATION ===================== */
/* ========================================================== */

void processDonation() {

  showThankYouScreen();

  sendTelegram();
  sendFirebase();

  nominalSekarang = 0;
  msgSent = true;
}

void showThankYouScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 10);
  display.println("Terima Kasih!");
  display.display();
  delay(2000);
}

void sendTelegram() {
  bot.sendMessage(CHAT_ID, "Ada uang masuk: " + String(nominalSekarang));
  bot.sendMessage(CHAT_ID, "Total saldo: " + String(totalUang));
}

void sendFirebase() {
  FirebaseJson json;
  json.set("jumlah", nominalSekarang);
  json.set("total", totalUang);
  json.set("timestamp", (int)time(nullptr));

  Firebase.pushJSON(fbdo, "/total_laziswaf_logs", json);
}