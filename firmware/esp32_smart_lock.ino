#include "secrets.h"
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>
#include <Keypad.h>
#include <Adafruit_Fingerprint.h>
#include <WebServer.h>



FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ---------------- Solenoid ----------------
#define SOLENOID_PIN 5

// ---------------- Keypad ----------------
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {13, 12, 14, 27};
byte colPins[COLS] = {26, 25, 33, 32};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);
String inputKey = "";
String passwordKey = "1234";

// ---------------- Fingerprint ----------------
#define RX_PIN 16
#define TX_PIN 17
Adafruit_Fingerprint finger(&Serial2);

// ---------------- Lock ----------------
bool lockState = true;
bool unlockingInProgress = false;
unsigned long unlockStartTime = 0;
const unsigned long unlockDuration = 5000;

// ---------------- Web Server ----------------
WebServer server(80);

// ---------------- Sensors ----------------
const int MQ2_AO_PIN = 34;   // Analog input (AO)
const int VIB_PIN = 4;       // Digital input for vibration sensor

const int MQ2_THRESHOLD = 400; // Adjust for your sensor
const unsigned long VIBRATION_COOLDOWN_MS = 10000;
unsigned long lastVibrationSent = 0;

// ---------------- Function Prototypes ----------------
void triggerUnlock();
void getFingerprint();
void enrollFingerprint(uint8_t id);
void handleRoot();
void handleUnlock();
void handleEnroll();
void checkFirebaseEnrollment();

void setup() {
  Serial.begin(115200);

  // Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected! IP: " + WiFi.localIP().toString());

  // Firebase
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  while (!Firebase.ready()) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nFirebase ready!");

  // Solenoid
  pinMode(SOLENOID_PIN, OUTPUT);
  digitalWrite(SOLENOID_PIN, HIGH); // Locked

  // Fingerprint
  Serial2.begin(57600, SERIAL_8N1, RX_PIN, TX_PIN);
  finger.begin(57600);
  if (finger.verifyPassword()) {
    Serial.println("Fingerprint sensor detected!");
  } else {
    Serial.println("Fingerprint sensor NOT found!");
  }

  // Vibration
  pinMode(VIB_PIN, INPUT);

  // Web Server
  server.on("/", handleRoot);
  server.on("/unlock", handleUnlock);
  server.on("/enroll", handleEnroll);
  server.begin();
  Serial.println("WebServer started...");
}

void loop() {
  // Firebase unlock
  if (Firebase.RTDB.getString(&fbdo, "/smartlock/state")) {
    String state = fbdo.stringData();
    if (state == "unlock" && lockState && !unlockingInProgress) {
      Serial.println("Firebase request: Unlocking...");
      triggerUnlock();
    }
  }

  // Check Firebase enrollment
  checkFirebaseEnrollment();

  // Keypad
  char key = keypad.getKey();
  if (key) {
    if (key == '#') {
      if (inputKey == passwordKey && lockState && !unlockingInProgress) {
        Serial.println("Keypad correct! Unlocking...");
        triggerUnlock();
      } else {
        Serial.println("Wrong password!");
      }
      inputKey = "";
    } else if (key == '*') inputKey = "";
    else inputKey += key;
  }

  // Fingerprint
  if (!unlockingInProgress) getFingerprint();

  // MQ2 Gas detection (AO only)
  int mq2Analog = analogRead(MQ2_AO_PIN);
  if (mq2Analog >= MQ2_THRESHOLD) {
    Serial.printf("Gas detected! AO=%d >= %d\n", mq2Analog, MQ2_THRESHOLD);
    if (lockState && !unlockingInProgress) {
      triggerUnlock();
    }
    Firebase.RTDB.setString(&fbdo, "/alerts/gas", "detected");
    Firebase.RTDB.setInt(&fbdo, "/alerts/gas_time_ms", millis());
  }

  // Vibration sensor
  static int lastVibState = LOW;
  int vibState = digitalRead(VIB_PIN);
  if (vibState == HIGH && lastVibState == LOW) {
    unsigned long now = millis();
    if (now - lastVibrationSent >= VIBRATION_COOLDOWN_MS) {
      Serial.println("Vibration detected! Sending alert to Firebase...");
      Firebase.RTDB.setString(&fbdo, "/alerts/vibration", "detected");
      Firebase.RTDB.setInt(&fbdo, "/alerts/vibration_time_ms", now);
      lastVibrationSent = now;
    }
  }
  lastVibState = vibState;

  // Auto-relock
  if (unlockingInProgress && millis() - unlockStartTime >= unlockDuration) {
    digitalWrite(SOLENOID_PIN, HIGH);
    lockState = true;
    unlockingInProgress = false;
    Serial.println("Locking after 5 sec...");
    Firebase.RTDB.setString(&fbdo, "/smartlock/state", "lock");
  }

  // Handle HTTP
  server.handleClient();
}

// ---------------- Unlock ----------------
void triggerUnlock() {
  digitalWrite(SOLENOID_PIN, LOW);
  lockState = false;
  unlockingInProgress = true;
  unlockStartTime = millis();
  Serial.println("🔓 Door Unlocked!");
}

// ---------------- Fingerprint ----------------
void getFingerprint() {
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_OK) {
    p = finger.image2Tz();
    if (p == FINGERPRINT_OK) {
      p = finger.fingerFastSearch();
      if (p == FINGERPRINT_OK) {
        Serial.println("Fingerprint matched! Unlocking...");
        triggerUnlock();
      }
    }
  }
}

// ---------------- Enrollment ----------------
void enrollFingerprint(uint8_t id) {
  int p = -1;
  Serial.println("Starting fingerprint enrollment...");

  Serial.println("Place finger on sensor...");
  while (p != FINGERPRINT_OK) p = finger.getImage();
  finger.image2Tz(1);

  Serial.println("Remove finger and place same finger again...");
  delay(2000);

  p = -1;
  while (p != FINGERPRINT_OK) p = finger.getImage();
  finger.image2Tz(2);

  if (finger.createModel() != FINGERPRINT_OK) {
    Serial.println("Failed to create model!");
    return;
  }

  if (finger.storeModel(id) == FINGERPRINT_OK) {
    Serial.print("Fingerprint enrolled successfully with ID #");
    Serial.println(id);
    Firebase.RTDB.setString(&fbdo, "/fingerprintEnroll/status", "done");
  } else {
    Serial.println("Error storing fingerprint!");
    Firebase.RTDB.setString(&fbdo, "/fingerprintEnroll/status", "error");
  }
}

// ---------------- Firebase Enrollment ----------------
void checkFirebaseEnrollment() {
  if (Firebase.RTDB.getInt(&fbdo, "/fingerprintEnroll/id")) {
    int enrollId = fbdo.intData();
    if (enrollId > 0) {
      Serial.printf("Enrollment request received for ID %d\n", enrollId);
      enrollFingerprint(enrollId);
      Firebase.RTDB.setInt(&fbdo, "/fingerprintEnroll/id", 0);
    }
  }
}

// ---------------- HTTP Handlers ----------------
void handleRoot() {
  server.send(200, "text/plain", "ESP32 Smart Lock Online ✅");
}

void handleUnlock() {
  if (lockState && !unlockingInProgress) {
    triggerUnlock();
    server.send(200, "text/plain", "Unlocked by Web ✅");
  } else {
    server.send(200, "text/plain", "Already unlocked or busy");
  }
}

void handleEnroll() {
  if (server.hasArg("id")) {
    uint8_t id = server.arg("id").toInt();
    if (id < 1 || id > 127) {
      server.send(400, "text/plain", "Invalid ID. Must be 1-127.");
      return;
    }
    server.send(200, "text/plain", "Enrollment started. Follow serial monitor instructions.");
    enrollFingerprint(id);
  } else {
    server.send(400, "text/plain", "Missing fingerprint ID");
  }
}