#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <Wire.h> 
#include <LiquidCrystal_I2C.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>

// --- 1. CONFIGURATION ---

// WiFi Credentials
#define WIFI_SSID "NexInnovation"
#define WIFI_PASSWORD "PtS@6112"

// Firebase Config
#define API_KEY "AIzaSyC1jXNeBQqYmvc5WhD3UjktAXaWJcHc90U"
#define DATABASE_URL "https://home-automation-4ch-default-rtdb.firebaseio.com/"

// --- 2. PIN DEFINITIONS ---
const int relayPins[4] = {15, 2, 4, 5}; 
const int ledPins[4]   = {23, 25, 33, 32};
const int touchPins[4] = {13, 14, 26, 27};

// --- 3. GLOBAL VARIABLES ---
// relayState stores the LOGICAL state (True = Device is ON, False = Device is OFF)
bool relayState[4] = {false, false, false, false}; 
int lastTouchState[4] = {LOW, LOW, LOW, LOW};      

// Firebase objects
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
bool signupOK = false;

// Initialize LCD (Address 0x27)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// --- 4. FUNCTIONS ---

// Function: Update Hardware based on LOGICAL state
void updateHardware(int index) {
  // 1. RELAY (Active LOW): 
  // If state is ON (true), write LOW. 
  // If state is OFF (false), write HIGH.
  digitalWrite(relayPins[index], relayState[index] ? LOW : HIGH);
  
  // 2. LED (Active HIGH):
  // If state is ON (true), write HIGH.
  // If state is OFF (false), write LOW.
  digitalWrite(ledPins[index], relayState[index] ? HIGH : LOW);

  // 3. LCD Update
  lcd.setCursor(index * 4, 1); 
  lcd.print("R");
  lcd.print(index + 1);
  lcd.print(relayState[index] ? "ON " : "OF ");
}

// Function: Upload current state to Firebase
void sendToFirebase(int index) {
  if (Firebase.ready() && signupOK) {
    String path = "/outputs/relay" + String(index + 1);
    // Send 'true' for ON, 'false' for OFF
    Firebase.RTDB.setBool(&fbdo, path.c_str(), relayState[index]);
  }
}

// --- 5. SETUP ---
void setup() {
  Serial.begin(115200);

  // --- PIN INITIALIZATION ---
  for (int i = 0; i < 4; i++) {
    pinMode(relayPins[i], OUTPUT);
    pinMode(ledPins[i], OUTPUT);
    pinMode(touchPins[i], INPUT);
    
    // IMPORTANT: Set Initial State
    // Relays are Active LOW, so write HIGH to turn them OFF initially
    digitalWrite(relayPins[i], HIGH); 
    // LEDs are Active HIGH, so write LOW to turn them OFF initially
    digitalWrite(ledPins[i], LOW);
  }

  // LCD Startup
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Home Automation");
  lcd.setCursor(0, 1);
  lcd.print("System Starting");
  delay(1000);

  // WiFi Connection
  lcd.setCursor(0, 1);
  lcd.print("Connecting WiFi ");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }
  Serial.println("\nWiFi Connected");
  lcd.setCursor(0, 1);
  lcd.print("WiFi OK!        ");
  delay(1000);

  // Firebase Init
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  config.token_status_callback = tokenStatusCallback;

  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println("Firebase Auth Success");
    signupOK = true;
  } else {
    Serial.printf("Firebase Error: %s\n", config.signer.tokens.error.message.c_str());
  }

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // --- DB CHECK ---
  lcd.setCursor(0, 1);
  lcd.print("Checking DB...  ");
  
  if (signupOK) {
    if (!Firebase.RTDB.get(&fbdo, "/outputs")) {
      Serial.println("Bucket missing. Creating defaults...");
      for(int i=0; i<4; i++){
        String path = "/outputs/relay" + String(i + 1);
        Firebase.RTDB.setBool(&fbdo, path.c_str(), false);
        relayState[i] = false; 
      }
    }
  }
  
  // Clear LCD & Show Status
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Home Automation");
  
  // Force update hardware to ensure relays are OFF (HIGH) and LEDs are OFF (LOW)
  for(int i=0; i<4; i++) updateHardware(i);
}

// --- 6. MAIN LOOP ---
void loop() {
  
  // PART A: TOUCH INPUTS
  for (int i = 0; i < 4; i++) {
    int currentTouch = digitalRead(touchPins[i]);

    if (currentTouch == HIGH && lastTouchState[i] == LOW) {
      Serial.print("Touch Switch: "); Serial.println(i+1);
      
      relayState[i] = !relayState[i];
      updateHardware(i);
      sendToFirebase(i);
    }
    lastTouchState[i] = currentTouch;
  }

  // PART B: FIREBASE LISTENER
  if (Firebase.ready() && signupOK) {
    for (int i = 0; i < 4; i++) {
      String path = "/outputs/relay" + String(i + 1);
      
      if (Firebase.RTDB.getBool(&fbdo, path)) {
        bool serverState = fbdo.boolData();
        
        if (serverState != relayState[i]) {
          relayState[i] = serverState;
          updateHardware(i);
          Serial.print("Remote update: Relay "); Serial.println(i+1);
        }
      }
    }
  }
  delay(100); 
}