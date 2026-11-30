#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESP32Servo.h>
#include <PubSubClient.h>
#include "index_html.h"

// ============================================================================
// SMART HELMET DETECTION & AUTOMATIC GATE CONTROL SYSTEM
// Real-World Deployment Firmware (LED & LCD Connections Removed)
// FINAL FLOWCHART LOGIC (Working Flowchart with Proper Timing):
// 1. System Start -> Initialize (~2 sec) -> Connect Wi-Fi (~5 sec)
// 2. Gate Closed & System Ready (Waiting for Vehicle)
// 3. Entry IR Sensor Detects Vehicle (Immediate - no ultrasonic filter)
// 4. Capture Live Camera Feed -> Send to ML Module (~1-2 sec)
// 5. Helmet Detected? (by ML on Website)
//    ├─ YES: Show "Helmet Worn" on Dashboard
//    │       -> Open Gate (Servo 0°->90°, ~1 sec)
//    │       -> Monitor Exit IR Sensor (Wait for Vehicle to Pass)
//    │       ├─ Vehicle Passed (Exit IR Triggered)
//    │       │   -> Close Gate (Servo 90°->0°) -> Reset Session
//    │       └─ NOT Passed (10 sec Timeout)
//    │           -> Keep Gate Open & Show Warning -> Close Gate -> Reset Session
//    └─ NO:  Show "Helmet Not Worn" on Dashboard
//            -> Buzzer Beeps for 30 sec (TIMED, NOT CONTINUOUS)
//            -> Gate Remains Closed
//            -> After 30 sec: Stop Buzzer -> Auto-Reset Session -> Ready
// ============================================================================

// ------------ WIFI CREDENTIALS ------------
const char* WIFI_SSID     = "GalaxyF15";
const char* WIFI_PASSWORD = "";

// ------------ MQTT SETTINGS ------------
const char* MQTT_BROKER       = "broker.hivemq.com";
const int   MQTT_PORT         = 1883;
const char* MQTT_USER         = "";
const char* MQTT_PASS         = "";

const char* TOPIC_CONTROL     = "smarthelmet/control";
const char* TOPIC_STATUS      = "smarthelmet/status";
const char* TOPIC_DETECTION   = "smarthelmet/detection";

// ------------ HARDWARE PIN DEFINITIONS ------------
// Note: LED (Pins 22, 23) and LCD connections removed per hardware setup
#define PIN_ENTRY_IR    32   // Entry IR Sensor (Active LOW)
#define PIN_EXIT_IR     33   // Exit IR Sensor (Active LOW)
#define PIN_TRIG        5    // Ultrasonic Trigger Pin
#define PIN_ECHO        17   // Ultrasonic Echo Pin
#define PIN_SERVO       18   // Model Barrier Gate Servo (0° to 90°)
#define PIN_BUZZER      19   // Safety Warning Buzzer (Digital Output GPIO 19)

// ------------ FLOWCHART TIMINGS & THRESHOLDS ------------
#define IR_ACTIVE_LEVEL          LOW
#define GATE_CLOSED_ANGLE        0      // Gate Closed (0°)
#define GATE_OPEN_ANGLE          90     // Gate Open (90°)
#define VEHICLE_DISTANCE_MAX     20.0f  // Vehicle distance within 20 cm
#define SAFE_DISTANCE            20.0f  // Ultrasonic obstacle safe clearance
#define BUZZER_BEEP_DURATION_MS  30000  // Beep for 30 seconds on violation (per final flowchart)
#define GATE_MAX_TIMEOUT_MS      10000  // Gate Timeout: 10 sec max open time

// ------------ OBJECTS ------------
WebServer server(80);
Servo gateServo;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ------------ SYSTEM STATE MACHINE ------------
enum SystemState {
  STATE_READY,        // "Waiting for Vehicle" - Gate closed, awaiting Entry IR
  STATE_ANALYZING,    // "Analyzing Helmet" - Entry IR triggered, sending camera to ML
  STATE_OPENING,      // "Gate Opening" - Helmet approved (>= 80%)
  STATE_PASSING,      // "Vehicle Passing" - Gate open at 90°, awaiting Exit IR (Max 10s)
  STATE_CLOSING,      // "Gate Closing" - Exit IR triggered or timeout reached
  STATE_VIOLATION     // "Violation Alert" - No helmet, buzzer beeps 30s then auto-resets
};

SystemState currentState   = STATE_READY;

bool vehicleAtEntry        = false;
bool helmetResultReceived  = false;
bool helmetApproved        = false;
bool gateOpen              = false;
bool waitingForExit        = false;
bool buzzerOn              = false;

bool entryDetected         = false;
bool exitDetected          = false;
float distanceCm           = -1.0f;

// Operational mode: true = automatic flowchart logic; false = manual override
bool autoMode              = true;

// Non-blocking Buzzer and Gate Timers
unsigned long buzzerStartTime   = 0;
unsigned long buzzerDurationMs  = 0;
bool buzzerTimed                = false;

unsigned long gateOpenedTime    = 0;
unsigned long lastSensorRead    = 0;
unsigned long lastMqttPublish   = 0;
unsigned long lastMqttReconnect = 0;

// Change detection flags for clean Serial Monitor telemetry output
bool prevEntryDetected         = false;
bool prevExitDetected          = false;
float prevDistanceCm           = -1.0f;
bool prevVehicleAtEntry        = false;
bool prevHelmetResultReceived  = false;
bool prevHelmetApproved        = false;
bool prevGateOpen              = false;
bool prevBuzzerOn              = false;
SystemState prevSystemState    = STATE_READY;
bool firstSerialPrint          = true;

// ------------ JSON & TEXT HELPERS ------------
String jsonBool(bool v) { return v ? "true" : "false"; }

String getStateString(SystemState state) {
  switch (state) {
    case STATE_READY:     return "Waiting for Vehicle";
    case STATE_ANALYZING: return "Analyzing Helmet";
    case STATE_OPENING:   return "Gate Opening";
    case STATE_PASSING:   return "Vehicle Passing";
    case STATE_CLOSING:   return "Gate Closing";
    case STATE_VIOLATION: return "Violation Alert (Gate Locked)";
    default:              return "Ready Again";
  }
}

void sendJson(const String& body, int code = 200) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", body);
}

void sendText(const String& body, int code = 200) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "text/plain; charset=utf-8", body);
}

// ------------ ACTUATOR HARDWARE DRIVERS ------------
void setGate(bool open) {
  gateOpen = open;
  if (!gateServo.attached()) {
    gateServo.attach(PIN_SERVO, 500, 2400);
  }
  gateServo.write(open ? GATE_OPEN_ANGLE : GATE_CLOSED_ANGLE);
  if (open) {
    gateOpenedTime = millis();
    waitingForExit = true;
    currentState = STATE_PASSING;
    Serial.println("=========================================");
    Serial.println(">>> GATE OPENED (90°) - ACCESS AUTHORIZED");
    Serial.println(">>> WAITING FOR EXIT IR (MAX 10s TIMEOUT)");
    Serial.println("=========================================");
  } else {
    waitingForExit = false;
    vehicleAtEntry = false;
    helmetResultReceived = false;
    helmetApproved = false;
    currentState = STATE_READY;
    Serial.println("=========================================");
    Serial.println(">>> GATE CLOSED (0°) - SYSTEM READY");
    Serial.println(">>> WAITING FOR NEXT VEHICLE");
    Serial.println("=========================================");
  }
}

// ------------ DIGITAL BUZZER ACTUATOR CONTROL (GPIO 19) ------------
void setBuzzer(bool on) {
  buzzerOn = on;
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

// Start a non-blocking timed buzzer alert (e.g. 5000ms for violation, 400ms for timeout warning)
void startTimedBuzzer(unsigned long durationMs) {
  setBuzzer(true);
  buzzerStartTime = millis();
  buzzerDurationMs = durationMs;
  buzzerTimed = true;
}

void checkBuzzerTimer() {
  if (buzzerTimed && (millis() - buzzerStartTime >= buzzerDurationMs)) {
    setBuzzer(false);
    buzzerTimed = false;
    // Per final flowchart: after 30 sec violation buzzer stops -> auto-reset to ready
    if (currentState == STATE_VIOLATION) {
      Serial.println("\n========================================================");
      Serial.println("[FLOWCHART]: 30 sec buzzer complete -> STOP BUZZER");
      Serial.println("[FLOWCHART]: AUTO-RESETTING -> Gate Closed & System Ready");
      Serial.println("========================================================");
      resetSession();
    }
  }
}

// ------------ ULTRASONIC SENSOR (HC-SR04) ------------
float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  // 12000us timeout prevents loop blocking (~2.0 meters max range)
  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 12000UL);
  if (duration == 0) return -1.0f;
  return duration * 0.0343f / 2.0f;
}

// ------------ RESET SESSION (READY FOR NEXT VEHICLE) ------------
void resetSession() {
  setGate(false);
  setBuzzer(false);
  buzzerTimed = false;
  vehicleAtEntry = false;
  helmetResultReceived = false;
  helmetApproved = false;
  waitingForExit = false;
  currentState = STATE_READY;
  Serial.println("\n[FLOWCHART]: Session Reset Complete -> System Ready for Next Vehicle");
}

// ------------ COMPLETE FLOWCHART EXECUTION ENGINE ------------
void updateSensors() {
  unsigned long now = millis();
  if (now - lastSensorRead < 80) return; // Non-blocking 12.5 Hz sampling
  lastSensorRead = now;

  entryDetected = (digitalRead(PIN_ENTRY_IR) == IR_ACTIVE_LEVEL);
  exitDetected  = (digitalRead(PIN_EXIT_IR) == IR_ACTIVE_LEVEL);
  distanceCm    = readDistanceCm();

  // Maintain non-blocking buzzer duration timer
  checkBuzzerTimer();

  if (!autoMode) return; // Manual override active from dashboard

  // -------------------------------------------------------------
  // FLOWCHART STEP 1: ENTRY IR TRIGGERED (IMMEDIATE - no ultrasonic filter)
  // Per final flowchart: Entry IR alone triggers analysis
  // Ultrasonic is still read above for telemetry display only
  // -------------------------------------------------------------
  if (currentState == STATE_READY && !gateOpen) {
    if (entryDetected) {
      vehicleAtEntry = true;
      currentState = STATE_ANALYZING;
      helmetResultReceived = false;
      helmetApproved = false;
      setBuzzer(false);

      Serial.println("\n========================================================");
      Serial.println("[FLOWCHART STEP 1]: VEHICLE DETECTED AT ENTRY IR");
      Serial.print("ULTRASONIC DISTANCE (Telemetry): ");
      if (distanceCm > 0) {
        Serial.print(distanceCm, 1);
        Serial.println(" cm");
      } else {
        Serial.println("NO ECHO");
      }
      Serial.println("STATE: Capturing Camera Feed -> Sending to ML Module...");
      Serial.println("========================================================");
    }
  }

  // -------------------------------------------------------------
  // FLOWCHART STEP 2: ANALYZING HELMET STATE
  // Per final flowchart: once Entry IR triggers, just wait for ML result
  // No distance-based abort - the ML result (helmet/no-helmet) drives next step
  // -------------------------------------------------------------
  // (State machine holds here until applyDetection() is called by webpage or MQTT)

  // -------------------------------------------------------------
  // FLOWCHART VIOLATION STATE: 30-sec timed buzzer handles auto-reset
  // No distance-based recovery needed - checkBuzzerTimer() auto-calls resetSession()
  // after 30 seconds per final flowchart
  // -------------------------------------------------------------

  // -------------------------------------------------------------
  // FLOWCHART STEP 4: VEHICLE PASSING & EXIT IR MONITORING
  // -------------------------------------------------------------
  if (gateOpen && waitingForExit) {
    // Check if vehicle has crossed Exit IR Sensor (with 1.2s grace period so servo can reach 90°)
    if ((now - gateOpenedTime > 1200) && exitDetected) {
      Serial.println("\n========================================================");
      Serial.println("[FLOWCHART STEP 5]: EXIT IR TRIGGERED -> VEHICLE PASSED!");
      Serial.println("ACTION: Closing Gate (Servo to 0°) & Resetting Session");
      Serial.println("========================================================");
      currentState = STATE_CLOSING;
      setGate(false);
      resetSession();
    }
    // Check 10-Second Gate Timeout
    else if (now - gateOpenedTime > GATE_MAX_TIMEOUT_MS) {
      Serial.println("\n========================================================");
      Serial.println("[FLOWCHART TIMEOUT]: 10 SECONDS ELAPSED WITHOUT EXIT!");
      Serial.println("ACTION: Auto-Closing Gate (Servo 0°)");
      Serial.println("========================================================");
      currentState = STATE_CLOSING;
      setGate(false);
      resetSession();
    }
  }
}

// ------------ DETECTION HANDLER (CALLED BY WEBPAGE / YOLOv8 AI) ------------
void applyDetection(bool helmet, bool force = false) {
  // If already in violation with 30s buzzer running, ignore repeated no-helmet frames
  if (currentState == STATE_VIOLATION && !helmet) {
    return;
  }

  // STRICT FLOWCHART RULE: WITHOUT ENTRY IR SIGNAL, SYSTEM CANNOT DETECT HELMET!
  // Helmet detection is ONLY accepted AFTER vehicle triggers Entry IR (STATE_ANALYZING / vehicleAtEntry)
  if (!force) {
    if (currentState != STATE_ANALYZING && !vehicleAtEntry && !entryDetected) {
      Serial.println("[Detection Blocked]: Entry IR not triggered yet! Vehicle must arrive at Entry IR first.");
      return;
    }
  }

  // Once helmet is approved and gate is OPEN or vehicle is passing,
  // NEVER allow subsequent camera frames to trigger buzzer!
  if (!helmet && !force && (gateOpen || currentState == STATE_OPENING || currentState == STATE_PASSING)) {
    Serial.println("[Detection] Rider already approved & passing - ignoring false violation frame");
    return;
  }

  helmetResultReceived = true;
  helmetApproved = helmet;

  if (helmet) {
    // ---------------------------------------------------------
    // FLOWCHART: Helmet Detected (>= 80% Confidence) -> Open Gate (90°)
    // NO BUZZER BEEP - Buzzer remains strictly OFF on valid helmet!
    // ---------------------------------------------------------
    currentState = STATE_OPENING;
    setBuzzer(false);
    buzzerTimed = false;
    autoMode = true; // Ensure auto mode is active so exit sensor can close gate
    Serial.println("\n========================================================");
    Serial.println("[FLOWCHART RESULT]: HELMET DETECTED (CONFIDENCE >= 80%)");
    Serial.println("ACTION: Sending Approval -> OPENING GATE (Servo to 90°)");
    Serial.println("ACTION: Buzzer stays OFF (No alarm on valid helmet)");
    Serial.println("========================================================");
    setGate(true); // Opens servo to 90° and starts 10s exit timer
  } else {
    // ---------------------------------------------------------
    // FLOWCHART: No Helmet Detected -> Buzzer Beeps 30s -> Gate Closed -> Auto-Reset
    // Per final flowchart: buzzer beeps for EXACTLY 30 seconds then STOPS
    // After 30 sec: checkBuzzerTimer() calls resetSession() automatically
    // ---------------------------------------------------------
    currentState = STATE_VIOLATION;
    vehicleAtEntry = false;
    Serial.println("\n========================================================");
    Serial.println("[FLOWCHART RESULT]: NO HELMET DETECTED - VIOLATION!");
    Serial.println("ACTION: Show 'Helmet Not Worn' on Dashboard | Gate CLOSED");
    Serial.println("ACTION: Buzzer BEEPING for 30 Seconds -> Auto-Reset to Ready");
    Serial.println("========================================================");
    if (autoMode && gateOpen) {
      setGate(false); // Ensure gate stays strictly closed
    }
    startTimedBuzzer(BUZZER_BEEP_DURATION_MS); // 30 sec timed buzzer (30000 ms)
  }
}

// ------------ TELEMETRY REPORTER (PRINT ONLY AFTER CHANGES) ------------
void printPeriodicStatus() {
  bool distanceChanged = false;
  if ((distanceCm < 0 && prevDistanceCm >= 0) || (distanceCm >= 0 && prevDistanceCm < 0)) {
    distanceChanged = true;
  } else if (distanceCm >= 0 && prevDistanceCm >= 0 && fabs(distanceCm - prevDistanceCm) >= 3.0f) {
    distanceChanged = true;
  }

  bool stateChanged = (entryDetected != prevEntryDetected) ||
                      (exitDetected != prevExitDetected) ||
                      (vehicleAtEntry != prevVehicleAtEntry) ||
                      (helmetResultReceived != prevHelmetResultReceived) ||
                      (helmetApproved != prevHelmetApproved) ||
                      (gateOpen != prevGateOpen) ||
                      (buzzerOn != prevBuzzerOn) ||
                      (currentState != prevSystemState) ||
                      distanceChanged ||
                      firstSerialPrint;

  if (!stateChanged) return;

  firstSerialPrint         = false;
  prevEntryDetected        = entryDetected;
  prevExitDetected         = exitDetected;
  prevDistanceCm           = distanceCm;
  prevVehicleAtEntry       = vehicleAtEntry;
  prevHelmetResultReceived = helmetResultReceived;
  prevHelmetApproved       = helmetApproved;
  prevGateOpen             = gateOpen;
  prevBuzzerOn             = buzzerOn;
  prevSystemState          = currentState;

  Serial.println("\n--- [TELEMETRY UPDATE: HARDWARE STATUS] ---");
  Serial.print("System State:     ");
  Serial.println(getStateString(currentState));
  Serial.print("Entry IR (32):    ");
  Serial.println(entryDetected ? "DETECTED (Vehicle At Entry)" : "CLEAR");
  Serial.print("Exit IR (33):     ");
  Serial.println(exitDetected ? "DETECTED (Vehicle Passing)" : "CLEAR");
  Serial.print("Ultrasonic (5/17):");
  if (distanceCm < 0) {
    Serial.println("NO ECHO / CLEAR");
  } else {
    Serial.print(distanceCm, 1);
    Serial.print(" cm ");
    if (distanceCm <= VEHICLE_DISTANCE_MAX) Serial.println("(Within 20cm Threshold)");
    else Serial.println("(Outside 20cm)");
  }
  Serial.print("Helmet Status:    ");
  if (!helmetResultReceived) {
    Serial.println("AWAITING AI CAMERA INSPECTION");
  } else {
    Serial.println(helmetApproved ? "HELMET DETECTED (SAFE - 90°)" : "NO HELMET (VIOLATION - ALARM)");
  }
  Serial.print("Gate Servo (18):  ");
  Serial.println(gateOpen ? "OPEN (90°)" : "CLOSED (0°)");
  Serial.print("Buzzer Alarm (19):");
  Serial.println(buzzerOn ? "ON (ALARM ACTIVE)" : "OFF");
  Serial.print("Mode:             ");
  Serial.println(autoMode ? "AUTOMATIC (FLOWCHART)" : "MANUAL OVERRIDE");
  Serial.println("------------------------------------------");
}

// ------------ JSON TELEMETRY SERIALIZER ------------
String statusJson() {
  updateSensors();
  String d = distanceCm < 0 ? "null" : String(distanceCm, 1);
  String helmet = helmetResultReceived ? jsonBool(helmetApproved) : "null";

  String s = "{";
  s += "\"wifi\":" + jsonBool(WiFi.status() == WL_CONNECTED) + ",";
  s += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  s += "\"systemState\":\"" + getStateString(currentState) + "\",";
  s += "\"autoMode\":" + jsonBool(autoMode) + ",";
  s += "\"gateOpen\":" + jsonBool(gateOpen) + ",";
  s += "\"buzzerOn\":" + jsonBool(buzzerOn) + ",";
  s += "\"vehicleAtEntry\":" + jsonBool(vehicleAtEntry) + ",";
  s += "\"vehicleDetected\":" + jsonBool(vehicleAtEntry || entryDetected || (distanceCm > 0 && distanceCm <= VEHICLE_DISTANCE_MAX)) + ",";
  s += "\"distanceCm\":" + d + ",";
  s += "\"entryBlocked\":" + jsonBool(entryDetected) + ",";
  s += "\"exitBlocked\":" + jsonBool(exitDetected) + ",";
  s += "\"detectionKnown\":" + jsonBool(helmetResultReceived) + ",";
  s += "\"helmetDetected\":" + helmet + ",";
  s += "\"waitingForExit\":" + jsonBool(waitingForExit);
  s += "}";
  return s;
}

// ------------ HTTP ROUTE HANDLERS ------------
void handleRoot() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleStatus() {
  sendJson(statusJson());
}

void handleDetection() {
  if (!server.hasArg("helmet")) {
    sendJson("{\"ok\":false,\"error\":\"Use /api/detection?helmet=1 or 0\"}", 400);
    return;
  }
  String v = server.arg("helmet");
  if (v != "1" && v != "0") {
    sendJson("{\"ok\":false,\"error\":\"helmet must be 1 or 0\"}", 400);
    return;
  }
  bool force = server.hasArg("manual") || server.hasArg("force");
  applyDetection(v == "1", force);

  if (mqttClient.connected()) {
    mqttClient.publish(TOPIC_STATUS, statusJson().c_str());
  }
  sendJson("{\"ok\":true,\"message\":\"Detection applied successfully\"}");
}

void handleMessage() {
  String msg = "";
  if (server.hasArg("text"))         msg = server.arg("text");
  else if (server.hasArg("msg"))     msg = server.arg("msg");
  else if (server.hasArg("message")) msg = server.arg("message");
  else if (server.hasArg("plain"))   msg = server.arg("plain");

  msg.trim();
  if (msg.length() == 0) {
    sendJson("{\"ok\":false,\"error\":\"Message parameter is empty\"}", 400);
    return;
  }

  Serial.println("\n========================================");
  Serial.print("[WEB MESSAGE RECEIVED]: ");
  Serial.println(msg);
  Serial.println("========================================\n");

  sendJson("{\"ok\":true,\"message\":\"Message printed to Serial Monitor\"}");
}

void handleControl() {
  String path = server.uri();

  if (path == "/open") {
    autoMode = false; // Manual override
    setGate(true);
    sendJson("{\"ok\":true,\"message\":\"Gate opened manually\"}");
  } else if (path == "/close") {
    autoMode = false; // Manual override
    setGate(false);
    sendJson("{\"ok\":true,\"message\":\"Gate closed manually\"}");
  } else if (path == "/auto") {
    autoMode = true; // Resume flowchart automatic mode
    resetSession();
    Serial.println("[MODE]: RESUMED AUTOMATIC FLOWCHART MODE");
    sendJson("{\"ok\":true,\"message\":\"Resumed automatic flowchart mode\"}");
  } else if (path == "/buzzer/on") {
    // Manual buzzer ON - works in any mode, disables autoMode so sensor loop won't silence it
    autoMode = false;
    setBuzzer(true);
    buzzerTimed = false; // Manual control - no auto-timeout
    Serial.println("[MANUAL]: Buzzer ON (Manual Override Active)");
    sendJson("{\"ok\":true,\"message\":\"Buzzer ON\"}");
  } else if (path == "/buzzer/off") {
    // Manual buzzer OFF - always works, clears any timed buzzer too
    setBuzzer(false);
    buzzerTimed = false;
    // If in violation state, also reset session so system returns to ready
    if (currentState == STATE_VIOLATION) {
      Serial.println("[MANUAL]: Buzzer OFF in VIOLATION - resetting to Ready");
      resetSession();
    }
    Serial.println("[MANUAL]: Buzzer OFF");
    sendJson("{\"ok\":true,\"message\":\"Buzzer OFF\"}");
  } else if (path == "/servo") {
    // Direct servo angle control endpoint (used by remote dashboard SERVO_POS command)
    if (server.hasArg("angle")) {
      int angle = server.arg("angle").toInt();
      angle = constrain(angle, 0, 180);
      gateServo.write(angle);
      gateOpen = (angle >= 45);
      Serial.print("[SERVO]: Set to angle ");
      Serial.println(angle);
      sendJson("{\"ok\":true,\"message\":\"Servo angle set\",\"angle\":" + String(angle) + "}");
    } else {
      sendJson("{\"ok\":false,\"error\":\"angle parameter required\"}", 400);
    }
  } else if (path == "/led/on" || path == "/led/off" || path == "/green/on" || path == "/green/off") {
    // LED connections removed from hardware setup - return friendly response
    sendJson("{\"ok\":true,\"message\":\"LED connections removed from hardware setup\"}");
  } else {
    sendJson("{\"ok\":false,\"error\":\"Unknown endpoint\"}", 404);
  }
}

void handleNotFound() {
  if (server.method() == HTTP_OPTIONS) {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "*");
    server.send(204);
    return;
  }
  sendText("Not found", 404);
}

// ------------ MQTT PROTOCOL HANDLER ------------
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();
  String lower = msg;
  lower.toLowerCase();

  Serial.print("[MQTT] Received on ");
  Serial.print(topic);
  Serial.print(": ");
  Serial.println(msg);

  if (String(topic) == TOPIC_CONTROL) {
    if (lower == "open" || lower == "open_gate") {
      autoMode = false;
      setGate(true);
    } else if (lower == "close" || lower == "close_gate") {
      autoMode = false;
      setGate(false);
    } else if (lower == "auto") {
      autoMode = true;
      resetSession();
    } else if (lower == "buzzer_on") {
      autoMode = false;
      setBuzzer(true);
      buzzerTimed = false;
    } else if (lower == "buzzer_off") {
      setBuzzer(false);
      buzzerTimed = false;
      if (currentState == STATE_VIOLATION) {
        resetSession();
      }
    }
  } else if (String(topic) == TOPIC_DETECTION) {
    if (lower == "1" || lower == "helmet" || lower == "true" || lower == "approved") {
      applyDetection(true);
    } else if (lower == "0" || lower == "no_helmet" || lower == "false" || lower == "denied") {
      applyDetection(false);
    } else if (lower == "manual_0" || lower == "force_0") {
      applyDetection(false, true);
    }
  }

  if (mqttClient.connected()) {
    mqttClient.publish(TOPIC_STATUS, statusJson().c_str());
  }
}

void reconnectMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttReconnect < 15000) return;
  lastMqttReconnect = millis();

  if (!mqttClient.connected()) {
    Serial.print("[MQTT] Connecting to broker: ");
    Serial.println(MQTT_BROKER);
    String clientId = "ESP32_SmartHelmet_" + String(random(0xffff), HEX);
    mqttClient.setSocketTimeout(1);

    bool connected = false;
    if (strlen(MQTT_USER) > 0) {
      connected = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASS);
    } else {
      connected = mqttClient.connect(clientId.c_str());
    }

    if (connected) {
      Serial.println("[MQTT] Connected successfully!");
      mqttClient.subscribe(TOPIC_CONTROL);
      mqttClient.subscribe(TOPIC_DETECTION);
      mqttClient.publish(TOPIC_STATUS, statusJson().c_str());
    } else {
      Serial.print("[MQTT] Connect failed, rc=");
      Serial.println(mqttClient.state());
    }
  }
}

// ------------ WIFI INITIALIZATION ------------
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("==================================================");
    Serial.println(">>> WI-FI CONNECTED!");
    Serial.print(">>> ESP32 DASHBOARD URL: http://");
    Serial.println(WiFi.localIP());
    Serial.println("==================================================");
  } else {
    Serial.println("Wi-Fi connection timed out. Check credentials.");
  }
}

// ------------ SETUP ------------
void setup() {
  Serial.begin(115200);
  delay(300);

  // Configure HC-SR04 Ultrasonic pins
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);

  // Configure Entry and Exit IR Sensors with internal pull-ups
  pinMode(PIN_ENTRY_IR, INPUT_PULLUP);
  pinMode(PIN_EXIT_IR, INPUT_PULLUP);

  // Initialize Digital Buzzer on Pin 19 (Continuous On/Off)
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  setBuzzer(false);

  // Initialize Servo Gate on Pin 18 (0° Closed)
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  gateServo.setPeriodHertz(50);
  gateServo.attach(PIN_SERVO, 500, 2400);
  setGate(false);

  connectWiFi();

  // Web server endpoints (Accept HTTP_ANY for full CORS and cross-origin compatibility)
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_ANY, handleStatus);
  server.on("/api/detection", HTTP_ANY, handleDetection);
  server.on("/api/message", HTTP_ANY, handleMessage);
  server.on("/message", HTTP_ANY, handleMessage);

  server.on("/open", HTTP_ANY, handleControl);
  server.on("/close", HTTP_ANY, handleControl);
  server.on("/auto", HTTP_ANY, handleControl);
  server.on("/buzzer/on", HTTP_ANY, handleControl);
  server.on("/buzzer/off", HTTP_ANY, handleControl);
  server.on("/servo", HTTP_ANY, handleControl);
  server.on("/led/on", HTTP_ANY, handleControl);
  server.on("/led/off", HTTP_ANY, handleControl);
  server.on("/green/on", HTTP_ANY, handleControl);
  server.on("/green/off", HTTP_ANY, handleControl);

  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("[HTTP] Web Server running on port 80.");

  // MQTT configuration
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(512);
  mqttClient.setSocketTimeout(1);

  Serial.println("==================================================");
  Serial.println("SMART HELMET & AUTOMATIC GATE SYSTEM READY!");
  Serial.println("STATE: Waiting for Vehicle (Gate Closed at 0°)");
  Serial.println("==================================================");
}

// ------------ MAIN LOOP ------------
void loop() {
  server.handleClient();
  updateSensors();
  printPeriodicStatus();

  // Maintain MQTT connection
  if (!mqttClient.connected()) {
    reconnectMqtt();
  } else {
    mqttClient.loop();

    if (millis() - lastMqttPublish >= 2500) {
      lastMqttPublish = millis();
      String currentStatus = statusJson();
      mqttClient.publish(TOPIC_STATUS, currentStatus.c_str());
    }
  }
}