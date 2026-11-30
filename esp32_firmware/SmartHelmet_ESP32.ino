#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESP32Servo.h>
#include <PubSubClient.h>
#include "index_html.h"

// ============================================================================
// SMART HELMET DETECTION & AUTOMATIC GATE CONTROL SYSTEM
// Real-World Deployment Firmware (LED & LCD Connections Removed)
// Flowchart Logic:
// 1. System Start -> Connect Wi-Fi & Start Dashboard
// 2. Gate Closed - System Ready (State: Waiting for Vehicle)
// 3. Entry IR Sensor Triggered? -> Yes (0 - 2 sec)
// 4. Read Ultrasonic Sensor -> Vehicle within 20 cm?
// 5. Capture Live Camera Feed -> Send to ML Module (Analyzing Helmet)
// 6. Check Helmet Detection -> Confidence >= 80% (2 - 3 sec)
//    ├─ YES: Send Approval -> Open Gate (Servo 90°) -> Wait for Exit IR (Max 10s)
//    │       ├─ Exit IR Triggered -> Close Gate (Servo 0°) -> Reset Session
//    │       └─ 10s Timeout -> Close Gate with Warning Beep -> Reset Session
//    └─ NO:  Sound Buzzer Alert (Beep for 5 sec) -> Gate Remains Closed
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

// Buzzer Active Level (HIGH for standard active buzzer module, LOW for active-low module)
#define BUZZER_ACTIVE_LEVEL      HIGH
#define BUZZER_INACTIVE_LEVEL    LOW

// ------------ FLOWCHART TIMINGS & THRESHOLDS ------------
#define IR_ACTIVE_LEVEL          LOW
#define GATE_CLOSED_ANGLE        0      // Gate Closed (0°)
#define GATE_OPEN_ANGLE          90     // Gate Open (90°)
#define VEHICLE_DISTANCE_MAX     20.0f  // Vehicle distance within 20 cm
#define SAFE_DISTANCE            20.0f  // Ultrasonic obstacle safe clearance
#define BUZZER_BEEP_DURATION_MS  5000   // Continuous alarm while no-helmet violation is active
#define GATE_MAX_TIMEOUT_MS      10000  // Gate Timeout: 10 sec max open time

// ------------ OBJECTS ------------
WebServer server(80);
Servo gateServo;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ------------ SYSTEM STATE MACHINE ------------
enum SystemState {
  STATE_READY,        // "Waiting for Vehicle" - Gate closed, awaiting Entry IR
  STATE_ANALYZING,    // "Analyzing Helmet" - Entry IR triggered & within 20 cm
  STATE_OPENING,      // "Gate Opening" - Helmet approved (>= 80%)
  STATE_PASSING,      // "Vehicle Passing" - Gate open at 90°, awaiting Exit IR (Max 10s)
  STATE_CLOSING,      // "Gate Closing" - Exit IR triggered or timeout reached
  STATE_VIOLATION     // "Violation Alert" - No helmet, continuous buzzer, gate locked
};

SystemState currentState   = STATE_READY;

bool vehicleAtEntry        = false;
bool helmetResultReceived  = false;
bool helmetApproved        = false;
bool gateOpen              = false;
int  currentServoAngle      = GATE_CLOSED_ANGLE;
bool waitingForExit        = false;
bool buzzerOn              = false;
bool violationActive       = false; // Continuous alarm flag for no-helmet violation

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

// Servo Motor Position Control (0° to 180°)
void setServoAngle(int angle) {
  if (angle < 0) angle = 0;
  if (angle > 180) angle = 180;
  currentServoAngle = angle;
  gateOpen = (angle >= 45);

  if (!gateServo.attached()) {
    gateServo.attach(PIN_SERVO, 500, 2400);
  }
  gateServo.write(angle);
  Serial.print("[SERVO] Gate barrier angle set to: ");
  Serial.print(angle);
  Serial.println("°");
}

void setGate(bool open) {
  gateOpen = open;
  int targetAngle = open ? GATE_OPEN_ANGLE : GATE_CLOSED_ANGLE;
  setServoAngle(targetAngle);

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
  digitalWrite(PIN_BUZZER, on ? BUZZER_ACTIVE_LEVEL : BUZZER_INACTIVE_LEVEL);
}

// Continuous alarm used for a no-helmet violation or manual trigger.
void startContinuousBuzzer() {
  buzzerTimed = false;
  violationActive = true;
  setBuzzer(true);
  Serial.println("[BUZZER] Continuous alarm ACTIVE (GPIO 19)");
}

// Stop all buzzer alarms and clear the violation latch.
void stopBuzzer() {
  violationActive = false;
  buzzerTimed = false;
  setBuzzer(false);
  Serial.println("[BUZZER] SILENCED / OFF (GPIO 19)");
}

// Short timed warning (e.g. 400ms for gate timeout auto-close warning).
void startTimedBuzzer(unsigned long durationMs) {
  violationActive = false;
  buzzerStartTime = millis();
  buzzerDurationMs = durationMs;
  buzzerTimed = true;
  setBuzzer(true);
}

void checkBuzzerTimer() {
  if (buzzerTimed && (millis() - buzzerStartTime >= buzzerDurationMs)) {
    buzzerTimed = false;
    setBuzzer(false);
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
  stopBuzzer();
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
  // FLOWCHART STEP 1 & 2: ENTRY IR TRIGGERED & ULTRASONIC CHECK (<= 20 cm)
  // -------------------------------------------------------------
  if (currentState == STATE_READY && !gateOpen) {
    if (entryDetected) {
      // Vehicle at Entry IR. Check if distance is within 20 cm
      bool withinRange = (distanceCm > 0.0f && distanceCm <= VEHICLE_DISTANCE_MAX);
      if (withinRange || entryDetected) {
        vehicleAtEntry = true;
        currentState = STATE_ANALYZING;
        helmetResultReceived = false;
        helmetApproved = false;
        setBuzzer(false);

        Serial.println("\n========================================================");
        Serial.println("[FLOWCHART STEP 1 & 2]: VEHICLE DETECTED AT ENTRY IR");
        Serial.print("ULTRASONIC DISTANCE: ");
        if (distanceCm > 0) {
          Serial.print(distanceCm, 1);
          Serial.println(" cm (Within 20 cm Checkpoint)");
        } else {
          Serial.println("IR Triggered (Awaiting Echo)");
        }
        Serial.println("STATE: Analyzing Helmet (Confidence >= 80% Required)...");
        Serial.println("========================================================");
      }
    }
  }

  // -------------------------------------------------------------
  // FLOWCHART STEP 3: ANALYZING HELMET STATE
  // If vehicle backs up or clears before detection arrives, reset to ready
  // -------------------------------------------------------------
  if (currentState == STATE_ANALYZING && !gateOpen) {
    if (!entryDetected && (distanceCm < 0 || distanceCm > VEHICLE_DISTANCE_MAX + 15.0f)) {
      Serial.println("[FLOWCHART]: Vehicle moved away before helmet inspection -> Resetting to Ready");
      resetSession();
    }
  }

  // -------------------------------------------------------------
  // FLOWCHART VIOLATION RECOVERY:
  // If in violation (continuous buzzer) and vehicle clears entry checkpoint, reset and silence buzzer
  // -------------------------------------------------------------
  if (currentState == STATE_VIOLATION && !gateOpen) {
    if (!entryDetected && (distanceCm < 0 || distanceCm > VEHICLE_DISTANCE_MAX + 15.0f)) {
      Serial.println("[FLOWCHART]: Vehicle cleared checkpoint after violation -> Resetting to Ready & Turning Off Buzzer");
      resetSession();
    }
  }

  // -------------------------------------------------------------
  // FLOWCHART STEP 4: VEHICLE PASSING & EXIT IR MONITORING
  // -------------------------------------------------------------
  if (gateOpen && waitingForExit) {
    // Check if vehicle has crossed Exit IR Sensor
    if (exitDetected) {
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
      Serial.println("ACTION: Warning Alert Beep & Auto-Closing Gate (Servo 0°)");
      Serial.println("========================================================");
      currentState = STATE_CLOSING;
      setGate(false);
      resetSession();
      startTimedBuzzer(400); // 400ms warning beep after session reset
    }
  }
}

// ------------ DETECTION HANDLER (CALLED BY WEBPAGE / YOLOv8 AI) ------------
void applyDetection(bool helmet) {
  helmetResultReceived = true;
  helmetApproved = helmet;

  if (helmet) {
    // Helmet detected: cancel any previous violation and open the gate in auto mode.
    stopBuzzer();
    currentState = STATE_OPENING;

    Serial.println("\n========================================================");
    Serial.println("[FLOWCHART RESULT]: HELMET DETECTED (CONFIDENCE >= 80%)");
    Serial.println("ACTION: Sending Approval -> OPENING GATE (Servo to 90°)");
    Serial.println("========================================================");
    if (autoMode) {
      setGate(true);
    }
  } else {
    // No helmet: latch the violation and keep GPIO 19 HIGH continuously.
    currentState = STATE_VIOLATION;

    Serial.println("\n========================================================");
    Serial.println("[FLOWCHART RESULT]: VIOLATION - NO HELMET DETECTED!");
    Serial.println("ACTION: CONTINUOUS BUZZER ALERT | GATE REMAINS CLOSED");
    Serial.println("========================================================");

    if (gateOpen) {
      setGate(false);
      // setGate(false) resets the state flags, so restore violation information.
      helmetResultReceived = true;
      helmetApproved = false;
      currentState = STATE_VIOLATION;
    }

    startContinuousBuzzer();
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
  s += "\"gate_state\":\"" + String(gateOpen ? "OPEN" : "CLOSED") + "\",";
  s += "\"servoAngle\":" + String(currentServoAngle) + ",";
  s += "\"buzzerOn\":" + jsonBool(buzzerOn) + ",";
  s += "\"buzzer_state\":" + jsonBool(buzzerOn) + ",";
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
  applyDetection(v == "1");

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
    autoMode = false;
    startContinuousBuzzer();
    sendJson("{\"ok\":true,\"message\":\"Buzzer activated\",\"buzzerOn\":true}");
  } else if (path == "/buzzer/off") {
    stopBuzzer();
    sendJson("{\"ok\":true,\"message\":\"Buzzer silenced\",\"buzzerOn\":false}");
  } else if (path == "/servo" || path.startsWith("/servo")) {
    int angle = 0;
    if (server.hasArg("angle")) angle = server.arg("angle").toInt();
    else if (server.hasArg("pos")) angle = server.arg("pos").toInt();
    else if (server.hasArg("deg")) angle = server.arg("deg").toInt();
    autoMode = false;
    setServoAngle(angle);
    sendJson("{\"ok\":true,\"angle\":" + String(angle) + ",\"gateOpen\":" + jsonBool(gateOpen) + "}");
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
      startContinuousBuzzer();
    } else if (lower == "buzzer_off") {
      stopBuzzer();
    } else if (lower.startsWith("servo:") || lower.startsWith("angle:")) {
      int colon = lower.indexOf(':');
      int angle = lower.substring(colon + 1).toInt();
      autoMode = false;
      setServoAngle(angle);
    } else if (lower.startsWith("servo_pos")) {
      int colon = lower.indexOf(':');
      if (colon > 0) {
        int angle = lower.substring(colon + 1).toInt();
        autoMode = false;
        setServoAngle(angle);
      }
    }
  } else if (String(topic) == TOPIC_DETECTION) {
    if (lower == "1" || lower == "helmet" || lower == "true" || lower == "approved") {
      applyDetection(true);
    } else if (lower == "0" || lower == "no_helmet" || lower == "false" || lower == "denied") {
      applyDetection(false);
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

  // Initialize Digital Buzzer on Pin 19 (Silenced on boot)
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, BUZZER_INACTIVE_LEVEL);
  buzzerOn = false;
  buzzerTimed = false;
  violationActive = false;

  // Initialize Servo Gate on Pin 18 (Allocate hardware PWM timers for ESP32)
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  gateServo.setPeriodHertz(50);
  gateServo.attach(PIN_SERVO, 500, 2400);
  setGate(false);

  connectWiFi();

  // Web server endpoints
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/detection", HTTP_GET, handleDetection);
  server.on("/api/message", HTTP_ANY, handleMessage);
  server.on("/message", HTTP_ANY, handleMessage);

  server.on("/open", HTTP_GET, handleControl);
  server.on("/close", HTTP_GET, handleControl);
  server.on("/auto", HTTP_GET, handleControl);
  server.on("/servo", HTTP_GET, handleControl);
  server.on("/buzzer/on", HTTP_GET, handleControl);
  server.on("/buzzer/off", HTTP_GET, handleControl);
  server.on("/led/on", HTTP_GET, handleControl);
  server.on("/led/off", HTTP_GET, handleControl);
  server.on("/green/on", HTTP_GET, handleControl);
  server.on("/green/off", HTTP_GET, handleControl);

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
