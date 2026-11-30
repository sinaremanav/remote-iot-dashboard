#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESP32Servo.h>
#include "index_html.h"

/**
 * ==============================================================================
 * SMART HELMET & AUTOMATIC GATE SYSTEM - DUAL-MODE FIRMWARE (LOCAL + CLOUD)
 * ==============================================================================
 * This firmware maintains TWO INDEPENDENT OPERATION MODES simultaneously:
 * 1. LOCAL WEBSITE: Hosted directly on the ESP32 (http://<ESP32_LOCAL_IP>/)
 *    - Full offline functionality, local control buttons, camera feed & status.
 * 2. CLOUD SUPABASE BACKEND SYNC:
 *    - Connects to your remote Node.js/Supabase backend server.
 *    - Pushes live telemetry (IR sensors, ultrasonic, gate state, buzzer).
 *    - Receives commands instantly (open, close, buzzer, auto-mode) and sends ACKs.
 *
 * HARDWARE PIN ALLOCATION (Preserved exactly as existing setup):
 * - Entry IR Sensor:    GPIO 32 (Active LOW)
 * - Exit IR Sensor:     GPIO 33 (Active LOW)
 * - Ultrasonic Trig:    GPIO 5
 * - Ultrasonic Echo:    GPIO 17
 * - Gate Servo (MG996): GPIO 18 (0° = Closed, 90° = Open)
 * - Buzzer:             GPIO 19 (LEDC PWM continuous 2.5kHz alarm tone)
 * - Green Indicator:    GPIO 22
 * - Red Indicator:      GPIO 23
 * - LDR Light Sensor:   GPIO 34 (ADC1 Analog)
 * ==============================================================================
 */

// ------------ 1. WI-FI SETTINGS ------------
const char* WIFI_SSID     = "GalaxyF15";
const char* WIFI_PASSWORD = "";

// ------------ 2. CLOUD BACKEND SETTINGS ------------
// Connected to your live Render cloud backend:
String BACKEND_URL = "https://remote-iot-dashboard.onrender.com";
const char* DEVICE_ID = "esp32_main";

// Telemetry sync interval (milliseconds)
const unsigned long CLOUD_SYNC_INTERVAL_MS = 1500;

// ------------ 3. HARDWARE PIN DEFINITIONS ------------
#define PIN_ENTRY_IR    32
#define PIN_EXIT_IR     33
#define PIN_TRIG        5
#define PIN_ECHO        17
#define PIN_SERVO       18
#define PIN_BUZZER      19
#define PIN_GREEN_LED   22
#define PIN_RED_LED     23
#define PIN_LDR         34

// Buzzer PWM Hardware Configuration (LEDC)
#define BUZZER_PWM_CHANNEL  0
#define BUZZER_PWM_FREQ     2500  // 2.5 kHz continuous clear tone
#define BUZZER_PWM_RES      8     // 8-bit (0-255)

// ------------ 4. SYSTEM CONSTANTS ------------
#define IR_ACTIVE_LEVEL LOW
#define GATE_CLOSED     0
#define GATE_OPEN       90
#define SAFE_DISTANCE   30.0f // cm safety clearance threshold

// ------------ 5. GLOBAL OBJECTS ------------
WebServer server(80);
Servo gateServo;

// ------------ 6. SYSTEM STATE VARIABLES ------------
bool vehicleAtEntry        = false;
bool helmetResultReceived  = false;
bool helmetApproved        = false;
bool gateOpen              = false;
bool waitingForExit        = false;

bool buzzerOn              = false;
bool redLedOn              = false;
bool greenLedOn            = false;
bool entryDetected         = false;
bool exitDetected          = false;
float distanceCm           = -1.0f;
int ldrValue               = 0;
bool autoMode              = true;

// Change-detection tracker for Serial Monitor
bool prevEntryDetected     = false;
bool prevExitDetected      = false;
float prevDistanceCm       = -1.0f;
bool prevVehicleAtEntry    = false;
bool prevHelmetResult      = false;
bool prevHelmetApproved    = false;
bool prevGateOpen          = false;
bool prevBuzzerOn          = false;
bool prevRedLedOn          = false;
bool prevGreenLedOn        = false;
bool firstSerialPrint      = true;

// Timing monitors
unsigned long lastSensorRead   = 0;
unsigned long lastCloudSync    = 0;
unsigned long gateOpenedTime   = 0;

// ------------ HELPER: JSON FORMATTER ------------
String jsonBool(bool v) { return v ? "true" : "false"; }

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
void setServoAngle(int angle) {
  if (angle < 0) angle = 0;
  if (angle > 180) angle = 180;
  gateOpen = (angle >= 45);

  if (!gateServo.attached()) {
    gateServo.attach(PIN_SERVO, 500, 2400);
  }
  gateServo.write(angle);
  Serial.print("[SERVO] Gate angle set to: ");
  Serial.print(angle);
  Serial.println("°");
}

void setGate(bool open) {
  gateOpen = open;
  int targetAngle = open ? GATE_OPEN : GATE_CLOSED;
  setServoAngle(targetAngle);

  if (open) {
    gateOpenedTime = millis();
    waitingForExit = true;
    Serial.println("=================================");
    Serial.println(">>> GATE OPENED - ACCESS GRANTED");
    Serial.println("=================================");
  } else {
    waitingForExit = false;
    vehicleAtEntry = false;
    helmetResultReceived = false;
    helmetApproved = false;
    Serial.println("=================================");
    Serial.println(">>> GATE CLOSED - READY FOR ENTRY");
    Serial.println("=================================");
  }
}

// ------------ DIGITAL BUZZER ACTUATOR CONTROL (GPIO 19) ------------
void setBuzzer(bool on) {
  buzzerOn = on;
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

void setRedLed(bool on) {
  redLedOn = on;
  digitalWrite(PIN_RED_LED, on ? HIGH : LOW);
}

void setGreenLed(bool on) {
  greenLedOn = on;
  digitalWrite(PIN_GREEN_LED, on ? HIGH : LOW);
}

// ------------ ULTRASONIC SENSOR (HC-SR04) ------------
float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 12000UL); // 12ms timeout (~2m)
  if (duration == 0) return -1.0f;
  return duration * 0.0343f / 2.0f;
}

// ------------ SENSOR UPDATE & AUTOMATIC FLOWCHART LOGIC ------------
void updateSensors() {
  unsigned long now = millis();
  if (now - lastSensorRead < 80) return; // Sample at ~12.5 Hz non-blocking
  lastSensorRead = now;

  entryDetected = (digitalRead(PIN_ENTRY_IR) == IR_ACTIVE_LEVEL);
  exitDetected  = (digitalRead(PIN_EXIT_IR) == IR_ACTIVE_LEVEL);
  distanceCm    = readDistanceCm();
  ldrValue      = analogRead(PIN_LDR);

  // -------------------------------------------------------------
  // HANDWRITTEN STATE MACHINE EXECUTION:
  // [Entry] -> [Entry IR detected]
  //    -> [helmet detection (Inside connected website/AI)]
  //         ├── If helmet detected: [open gate] -> [exit IR detect (Vehicle passed)] -> [gate closed]
  //         └── If helmet not detected: [gate remains closed] -> Alarm
  // -------------------------------------------------------------
  if (autoMode) {
    // STEP 1: Entry IR triggered
    if (entryDetected && !vehicleAtEntry && !gateOpen) {
      vehicleAtEntry = true;
      helmetResultReceived = false;
      helmetApproved = false;
      setRedLed(true);
      setGreenLed(false);
      setBuzzer(false);

      Serial.println("\n-------------------------------------------");
      Serial.println("[FLOWCHART STEP 1]: ENTRY VEHICLE DETECTED");
      Serial.println("WAITING FOR HELMET VERIFICATION...");
      Serial.println("-------------------------------------------");
    }

    // STEP 2: Helmet Approved
    if (vehicleAtEntry && helmetResultReceived && helmetApproved && !gateOpen) {
      setRedLed(false);
      setGreenLed(true);
      setBuzzer(false);

      Serial.println("[FLOWCHART STEP 2]: HELMET DETECTED -> ACCESS APPROVED -> OPENING GATE");
      setGate(true);
    }

    // STEP 3: Helmet Not Detected
    if (vehicleAtEntry && helmetResultReceived && !helmetApproved && !gateOpen) {
      setRedLed(true);
      setGreenLed(false);
      setBuzzer(true); // Continuous safety alarm

      Serial.println("[FLOWCHART STEP 3]: NO HELMET -> GATE REMAINS CLOSED -> ALARM ACTIVE");

      if (!entryDetected) {
        vehicleAtEntry = false;
        helmetResultReceived = false;
        setBuzzer(false);
        setRedLed(false);
      }
    }

    // STEP 4: Exit IR detected (Vehicle passed)
    if (gateOpen && waitingForExit && exitDetected) {
      if (distanceCm < 0 || distanceCm > SAFE_DISTANCE) {
        Serial.println("[FLOWCHART STEP 4]: EXIT IR DETECTED -> VEHICLE PASSED -> CLOSING GATE");
        setGate(false);
        setGreenLed(false);
      } else {
        Serial.println("[SAFETY HOLD]: Path not fully clear -> holding gate open");
      }
    }

    // Safety timeout (15 seconds)
    if (gateOpen && (now - gateOpenedTime > 15000)) {
      if (distanceCm < 0 || distanceCm > SAFE_DISTANCE) {
        Serial.println("[SAFETY TIMEOUT]: Gate open > 15s -> Auto closing");
        setGate(false);
        setGreenLed(false);
      }
    }
  }
}

// ------------ SERIAL MONITOR: PRINT ONLY ON STATE CHANGE ------------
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
                      (helmetResultReceived != prevHelmetResult) ||
                      (helmetApproved != prevHelmetApproved) ||
                      (gateOpen != prevGateOpen) ||
                      (buzzerOn != prevBuzzerOn) ||
                      (redLedOn != prevRedLedOn) ||
                      (greenLedOn != prevGreenLedOn) ||
                      distanceChanged ||
                      firstSerialPrint;

  if (!stateChanged) return;

  firstSerialPrint    = false;
  prevEntryDetected   = entryDetected;
  prevExitDetected    = exitDetected;
  prevDistanceCm      = distanceCm;
  prevVehicleAtEntry  = vehicleAtEntry;
  prevHelmetResult    = helmetResultReceived;
  prevHelmetApproved  = helmetApproved;
  prevGateOpen        = gateOpen;
  prevBuzzerOn        = buzzerOn;
  prevRedLedOn        = redLedOn;
  prevGreenLedOn      = greenLedOn;

  Serial.println("\n--- [CHANGE DETECTED: TELEMETRY UPDATE] ---");
  Serial.print("Entry IR:         "); Serial.println(entryDetected ? "DETECTED (BLOCKED)" : "CLEAR");
  Serial.print("Exit IR:          "); Serial.println(exitDetected ? "DETECTED (BLOCKED)" : "CLEAR");
  Serial.print("Ultrasonic Dist:  ");
  if (distanceCm < 0) Serial.println("NO ECHO / CLEAR");
  else { Serial.print(distanceCm, 1); Serial.println(" cm"); }
  Serial.print("LDR Level:        "); Serial.println(ldrValue);
  Serial.print("Vehicle at Entry: "); Serial.println(vehicleAtEntry ? "YES" : "NO");
  Serial.print("Helmet Status:    ");
  if (!helmetResultReceived) Serial.println("WAITING FOR AI INSPECTION");
  else Serial.println(helmetApproved ? "HELMET APPROVED (SAFE)" : "NO HELMET (VIOLATION)");
  Serial.print("Gate Servo:       "); Serial.println(gateOpen ? "OPEN (90°)" : "CLOSED (0°)");
  Serial.print("Buzzer:           "); Serial.println(buzzerOn ? "ON (ALARM)" : "OFF");
  Serial.print("Mode:             "); Serial.println(autoMode ? "AUTOMATIC (FLOWCHART)" : "MANUAL OVERRIDE");
  Serial.println("------------------------------------------");
}

// ------------ LOCAL WEBSITE STATUS SERIALIZER ------------
String statusJson() {
  updateSensors();
  String d = distanceCm < 0 ? "null" : String(distanceCm, 1);
  String helmet = helmetResultReceived ? jsonBool(helmetApproved) : "null";

  String s = "{";
  s += "\"wifi\":" + jsonBool(WiFi.status() == WL_CONNECTED) + ",";
  s += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  s += "\"autoMode\":" + jsonBool(autoMode) + ",";
  s += "\"gateOpen\":" + jsonBool(gateOpen) + ",";
  s += "\"buzzerOn\":" + jsonBool(buzzerOn) + ",";
  s += "\"redLedOn\":" + jsonBool(redLedOn) + ",";
  s += "\"greenLedOn\":" + jsonBool(greenLedOn) + ",";
  s += "\"vehicleAtEntry\":" + jsonBool(vehicleAtEntry) + ",";
  s += "\"vehicleDetected\":" + jsonBool(vehicleAtEntry || entryDetected || (distanceCm > 0 && distanceCm < 80.0f)) + ",";
  s += "\"distanceCm\":" + d + ",";
  s += "\"entryBlocked\":" + jsonBool(entryDetected) + ",";
  s += "\"exitBlocked\":" + jsonBool(exitDetected) + ",";
  s += "\"detectionKnown\":" + jsonBool(helmetResultReceived) + ",";
  s += "\"helmetDetected\":" + helmet + ",";
  s += "\"waitingForExit\":" + jsonBool(waitingForExit);
  s += "}";
  return s;
}

// ------------ DETECTION HANDLER (LOCAL OR CLOUD) ------------
void applyDetection(bool helmet) {
  helmetResultReceived = true;
  helmetApproved = helmet;

  if (helmet) {
    Serial.println("\n[DETECTION]: HELMET DETECTED -> ACCESS AUTHORIZED");
    setRedLed(false);
    setGreenLed(true);
    setBuzzer(false);
    if (autoMode) setGate(true);
  } else {
    Serial.println("\n[DETECTION]: NO HELMET DETECTED -> ACCESS DENIED -> GATE LOCKED");
    setRedLed(true);
    setGreenLed(false);
    setBuzzer(true);
    if (autoMode && gateOpen) setGate(false);
  }
}

// ==============================================================
// 7. LOCAL WEB SERVER HANDLERS (Unchanged - Preserves Local Site)
// ==============================================================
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
  sendJson("{\"ok\":true,\"message\":\"Detection applied successfully\"}");
}

void handleControl() {
  String path = server.uri();
  if (path == "/open") {
    autoMode = false;
    setGate(true);
    sendJson("{\"ok\":true,\"message\":\"Gate opened manually\"}");
  } else if (path == "/close") {
    autoMode = false;
    setGate(false);
    sendJson("{\"ok\":true,\"message\":\"Gate closed manually\"}");
  } else if (path == "/auto") {
    autoMode = true;
    sendJson("{\"ok\":true,\"message\":\"Resumed automatic mode\"}");
  } else if (path == "/buzzer/on") {
    setBuzzer(true);
    sendJson("{\"ok\":true,\"message\":\"Buzzer ON\"}");
  } else if (path == "/buzzer/off") {
    setBuzzer(false);
    sendJson("{\"ok\":true,\"message\":\"Buzzer OFF\"}");
  } else if (path == "/led/on") {
    setRedLed(true);
    sendJson("{\"ok\":true,\"message\":\"Red LED ON\"}");
  } else if (path == "/led/off") {
    setRedLed(false);
    sendJson("{\"ok\":true,\"message\":\"Red LED OFF\"}");
  } else if (path == "/green/on") {
    setGreenLed(true);
    sendJson("{\"ok\":true,\"message\":\"Green LED ON\"}");
  } else if (path == "/green/off") {
    setGreenLed(false);
    sendJson("{\"ok\":true,\"message\":\"Green LED OFF\"}");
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

// ==============================================================
// 8. CLOUD BACKEND SYNC (Supabase Realtime API Bridge)
// ==============================================================
// Quick string helper to extract JSON fields without heavy memory overhead
String extractJsonField(const String& json, const String& key) {
  String searchKey = "\"" + key + "\":";
  int idx = json.indexOf(searchKey);
  if (idx < 0) return "";
  idx += searchKey.length();
  while (idx < json.length() && (json[idx] == ' ' || json[idx] == '\"')) idx++;
  int endIdx = idx;
  while (endIdx < json.length() && json[endIdx] != '\"' && json[endIdx] != ',' && json[endIdx] != '}' && json[endIdx] != ' ') {
    endIdx++;
  }
  return json.substring(idx, endIdx);
}

void sendCommandAck(const String& commandId, const String& status, const String& message) {
  if (WiFi.status() != WL_CONNECTED || commandId.length() == 0) return;

  HTTPClient http;
  String url = BACKEND_URL + "/api/esp32/ack";
  
  if (url.startsWith("https://")) {
    WiFiClientSecure secureClient;
    secureClient.setInsecure();
    http.begin(secureClient, url);
  } else {
    WiFiClient standardClient;
    http.begin(standardClient, url);
  }

  http.addHeader("Content-Type", "application/json");

  String payload = "{";
  payload += "\"command_id\":\"" + commandId + "\",";
  payload += "\"status\":\"" + status + "\",";
  payload += "\"message\":\"" + message + "\"";
  payload += "}";

  http.POST(payload);
  http.end();
}

void executeRemoteCommand(const String& cmdObjStr) {
  String cmdId = extractJsonField(cmdObjStr, "id");
  String command = extractJsonField(cmdObjStr, "command");

  Serial.println("\n[CLOUD COMMAND RECEIVED]: " + command + " (ID: " + cmdId + ")");

  if (command == "OPEN_GATE") {
    autoMode = false;
    setGate(true);
    sendCommandAck(cmdId, "EXECUTED", "Gate opened via cloud command");
  } else if (command == "CLOSE_GATE") {
    autoMode = false;
    setGate(false);
    sendCommandAck(cmdId, "EXECUTED", "Gate closed via cloud command");
  } else if (command == "SET_AUTO") {
    autoMode = true;
    sendCommandAck(cmdId, "EXECUTED", "Switched to Automatic Mode");
  } else if (command == "SET_MANUAL") {
    autoMode = false;
    sendCommandAck(cmdId, "EXECUTED", "Switched to Manual Mode");
  } else if (command == "BUZZER_ON") {
    setBuzzer(true);
    sendCommandAck(cmdId, "EXECUTED", "Buzzer activated");
  } else if (command == "BUZZER_OFF") {
    setBuzzer(false);
    sendCommandAck(cmdId, "EXECUTED", "Buzzer deactivated");
  } else if (command == "SERVO_POS") {
    int angle = 0;
    int angleIdx = payload.indexOf("\"angle\":");
    if (angleIdx >= 0) {
      angle = payload.substring(angleIdx + 8).toInt();
    }
    autoMode = false;
    setServoAngle(angle);
    sendCommandAck(cmdId, "EXECUTED", "Servo angle set to " + String(angle));
  } else if (command == "HELMET_APPROVED") {
    applyDetection(true);
    sendCommandAck(cmdId, "EXECUTED", "Helmet approved applied");
  } else if (command == "HELMET_DENIED") {
    applyDetection(false);
    sendCommandAck(cmdId, "EXECUTED", "Helmet denied applied");
  } else {
    sendCommandAck(cmdId, "REJECTED", "Unknown command: " + command);
  }
}

void syncCloudTelemetry() {
  if (WiFi.status() != WL_CONNECTED) return;
  unsigned long now = millis();
  if (now - lastCloudSync < CLOUD_SYNC_INTERVAL_MS) return;
  lastCloudSync = now;

  HTTPClient http;
  String url = BACKEND_URL + "/api/esp32/telemetry";
  
  if (url.startsWith("https://")) {
    WiFiClientSecure secureClient;
    secureClient.setInsecure();
    http.begin(secureClient, url);
  } else {
    WiFiClient standardClient;
    http.begin(standardClient, url);
  }

  http.addHeader("Content-Type", "application/json");
  http.setTimeout(2500); // 2.5s timeout non-blocking

  // Build telemetry JSON payload matching Supabase device_state schema
  String gateStr = gateOpen ? "OPEN" : "CLOSED";
  String helmetStr = "WAITING";
  if (helmetResultReceived) {
    helmetStr = helmetApproved ? "HELMET" : "NO_HELMET";
  }

  String payload = "{";
  payload += "\"device_id\":\"" + String(DEVICE_ID) + "\",";
  payload += "\"ip_address\":\"" + WiFi.localIP().toString() + "\",";
  payload += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  payload += "\"uptime_seconds\":" + String(millis() / 1000) + ",";
  payload += "\"gate_state\":\"" + gateStr + "\",";
  payload += "\"auto_mode\":" + jsonBool(autoMode) + ",";
  payload += "\"buzzer_state\":" + jsonBool(buzzerOn) + ",";
  payload += "\"red_led_state\":" + jsonBool(redLedOn) + ",";
  payload += "\"green_led_state\":" + jsonBool(greenLedOn) + ",";
  payload += "\"distance_cm\":" + (distanceCm < 0 ? String("-1.0") : String(distanceCm, 1)) + ",";
  payload += "\"entry_ir\":" + jsonBool(entryDetected) + ",";
  payload += "\"exit_ir\":" + jsonBool(exitDetected) + ",";
  payload += "\"vehicle_at_entry\":" + jsonBool(vehicleAtEntry) + ",";
  payload += "\"ldr_value\":" + String(ldrValue) + ",";
  payload += "\"helmet_status\":\"" + helmetStr + "\"";
  payload += "}";

  int httpCode = http.POST(payload);

  if (httpCode == 200) {
    String response = http.getString();
    // Check if piggybacked command is waiting
    if (response.indexOf("\"has_command\":true") >= 0) {
      int cmdIdx = response.indexOf("\"command\":{");
      if (cmdIdx >= 0) {
        int endCmdIdx = response.indexOf("}", cmdIdx);
        if (endCmdIdx > cmdIdx) {
          String cmdObj = response.substring(cmdIdx + 10, endCmdIdx + 1);
          executeRemoteCommand(cmdObj);
        }
      }
    }
  }

  http.end();
}

// ------------ WI-FI INITIALIZATION ------------
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("==================================================");
    Serial.println(">>> WI-FI CONNECTED!");
    Serial.print(">>> LOCAL ESP32 DASHBOARD: http://");
    Serial.println(WiFi.localIP());
    Serial.print(">>> CLOUD BACKEND TARGET:   ");
    Serial.println(BACKEND_URL);
    Serial.println("==================================================");
  } else {
    Serial.println("Wi-Fi connection failed. Please verify credentials.");
  }
}

// ------------ SETUP ------------
void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_RED_LED, OUTPUT);
  pinMode(PIN_GREEN_LED, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_ENTRY_IR, INPUT_PULLUP);
  pinMode(PIN_EXIT_IR, INPUT_PULLUP);
  pinMode(PIN_LDR, INPUT);

  // Initialize Digital Buzzer on Pin 19 (Continuous On/Off)
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  setBuzzer(false);

  digitalWrite(PIN_TRIG, LOW);
  setRedLed(false);
  setGreenLed(false);

  // Initialize Gate Servo on Pin 18 (Allocate hardware PWM timers for ESP32)
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  gateServo.setPeriodHertz(50);
  gateServo.attach(PIN_SERVO, 500, 2400);
  setGate(false);

  // Connect Wi-Fi
  connectWiFi();

  // Local Web Server Endpoints
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/detection", HTTP_GET, handleDetection);

  server.on("/open", HTTP_GET, handleControl);
  server.on("/close", HTTP_GET, handleControl);
  server.on("/auto", HTTP_GET, handleControl);
  server.on("/buzzer/on", HTTP_GET, handleControl);
  server.on("/buzzer/off", HTTP_GET, handleControl);
  server.on("/led/on", HTTP_GET, handleControl);
  server.on("/led/off", HTTP_GET, handleControl);
  server.on("/green/on", HTTP_GET, handleControl);
  server.on("/green/off", HTTP_GET, handleControl);

  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("[HTTP] Local Web Server running on port 80.");
  Serial.println("SMART HELMET DUAL-MODE CONTROLLER READY!");
}

// ------------ MAIN LOOP ------------
void loop() {
  // 1. Maintain local web server requests
  server.handleClient();

  // 2. Read sensors & execute flowchart logic
  updateSensors();

  // 3. Print to Serial Monitor ONLY when readings change
  printPeriodicStatus();

  // 4. Synchronize state & check remote commands from Cloud Supabase backend
  syncCloudTelemetry();
}
