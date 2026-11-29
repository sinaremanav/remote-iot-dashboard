#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESP32Servo.h>
#include <PubSubClient.h>
#include "index_html.h"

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

// ------------ PIN DEFINITIONS ------------
#define PIN_ENTRY_IR    32
#define PIN_EXIT_IR     33
#define PIN_TRIG        5
#define PIN_ECHO        17
#define PIN_SERVO       18
#define PIN_BUZZER      19
#define PIN_GREEN_LED   22
#define PIN_RED_LED     23

// Buzzer PWM channel (LEDC) for passive/active buzzer compatibility
#define BUZZER_PWM_CHANNEL  0
#define BUZZER_PWM_FREQ     2500  // 2.5 kHz loud, clear, continuous alarm tone
#define BUZZER_PWM_RES      8     // 8-bit resolution (0-255)

// ------------ SETTINGS & CONSTANTS ------------
#define IR_ACTIVE_LEVEL LOW
#define GATE_CLOSED     0
#define GATE_OPEN       90
#define SAFE_DISTANCE   30.0f  // Ultrasonic distance threshold in cm for vehicle pass safety

// ------------ OBJECTS ------------
WebServer server(80);
Servo gateServo;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ------------ SYSTEM STATE MACHINE (FLOWCHART LOGIC) ------------
// Flowchart states:
// 1. IDLE: Monitoring Entry IR
// 2. VEHICLE_AT_ENTRY: Entry IR triggered -> vehicle stopped, waiting for helmet verification from website/AI
// 3. HELMET_APPROVED: Helmet detected -> Green LED ON, Red LED/Buzzer OFF -> Open Gate -> Waiting for Exit
// 4. ACCESS_DENIED: No helmet -> Red LED ON, Buzzer alarm -> Gate remains closed
// 5. WAITING_EXIT: Gate opened -> Waiting for vehicle to pass Exit IR with safe ultrasonic distance -> Gate closes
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

// Operational mode: true = automatic flowchart gate logic; false = manual override from dashboard
bool autoMode              = true;

// Previous values for change detection (Only print to Serial Monitor when readings change)
bool prevEntryDetected         = false;
bool prevExitDetected          = false;
float prevDistanceCm           = -1.0f;
bool prevVehicleAtEntry        = false;
bool prevHelmetResultReceived  = false;
bool prevHelmetApproved        = false;
bool prevGateOpen              = false;
bool prevBuzzerOn              = false;
bool prevRedLedOn              = false;
bool prevGreenLedOn            = false;
bool firstSerialPrint          = true;

unsigned long lastSensorRead   = 0;
unsigned long lastMqttPublish  = 0;
unsigned long lastMqttReconnect= 0;
unsigned long gateOpenedTime   = 0;

// ------------ JSON HELPER ------------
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
void setGate(bool open) {
  gateOpen = open;
  gateServo.write(open ? GATE_OPEN : GATE_CLOSED);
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

void setBuzzer(bool on) {
  buzzerOn = on;
  if (on) {
    // Generate a steady continuous 2.5 kHz tone on Pin 19.
    // If the buzzer is an active buzzer, this steady signal sounds it continuously.
    // If it is a passive buzzer, the 2.5 kHz frequency generates a loud, steady tone!
    #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
      ledcAttach(PIN_BUZZER, BUZZER_PWM_FREQ, BUZZER_PWM_RES);
      ledcWrite(PIN_BUZZER, 128); // 50% duty cycle
    #else
      ledcAttachPin(PIN_BUZZER, BUZZER_PWM_CHANNEL);
      ledcWrite(BUZZER_PWM_CHANNEL, 128); // 50% duty cycle
    #endif
  } else {
    #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
      ledcWrite(PIN_BUZZER, 0);
      ledcDetach(PIN_BUZZER);
    #else
      ledcWrite(BUZZER_PWM_CHANNEL, 0);
      ledcDetachPin(PIN_BUZZER);
    #endif
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
  }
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

  // 12000us timeout prevents loop blocking (~2.0 meters max range)
  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 12000UL);
  if (duration == 0) return -1.0f;
  return duration * 0.0343f / 2.0f;
}

// ------------ SENSOR UPDATE & AUTOMATIC GATE LOGIC ------------
void updateSensors() {
  unsigned long now = millis();
  if (now - lastSensorRead < 100) return; // Sample sensors at 10 Hz non-blocking
  lastSensorRead = now;

  entryDetected = (digitalRead(PIN_ENTRY_IR) == IR_ACTIVE_LEVEL);
  exitDetected  = (digitalRead(PIN_EXIT_IR) == IR_ACTIVE_LEVEL);
  distanceCm    = readDistanceCm();

  // -------------------------------------------------------------
  // HANDWRITTEN FLOWCHART LOGIC EXECUTION:
  //
  // [Entry] -> [Entry IR detected]
  //     -> [helmet detection (Inside connected website)]
  //          ├── If helmet detected: [open gate] -> [exit IR detect (Vehicle passed)] -> [gate closed]
  //          └── If helmet not detected: [gate remains closed] -> alarm
  // -------------------------------------------------------------
  if (autoMode) {
    // STEP 1: ENTRY DETECTION (Vehicle arrives at Entry IR)
    if (entryDetected && !vehicleAtEntry && !gateOpen) {
      vehicleAtEntry = true;
      helmetResultReceived = false;
      helmetApproved = false;
      setRedLed(true);    // Red indicator: Waiting for inspection
      setGreenLed(false);
      setBuzzer(false);

      Serial.println("\n-------------------------------------------");
      Serial.println("[FLOWCHART STEP 1]: ENTRY VEHICLE DETECTED");
      Serial.println("WAITING FOR WEBSITE HELMET DETECTION RESULT...");
      Serial.println("-------------------------------------------");
    }

    // STEP 2: HELMET APPROVED (Helmet detected -> Open gate)
    if (vehicleAtEntry && helmetResultReceived && helmetApproved && !gateOpen) {
      setRedLed(false);
      setGreenLed(true);
      setBuzzer(false);

      Serial.println("[FLOWCHART STEP 2]: HELMET DETECTED -> ACCESS APPROVED -> OPENING GATE");
      setGate(true);
    }

    // STEP 3: HELMET NOT DETECTED (No helmet -> Gate remains closed & Alarm)
    if (vehicleAtEntry && helmetResultReceived && !helmetApproved && !gateOpen) {
      setRedLed(true);
      setGreenLed(false);
      setBuzzer(true); // Sound safety violation alarm

      Serial.println("[FLOWCHART STEP 3]: NO HELMET DETECTED -> GATE REMAINS CLOSED -> ALARM ACTIVE");

      // Reset when entry sensor clears (vehicle moves away or driver puts on helmet)
      if (!entryDetected) {
        vehicleAtEntry = false;
        helmetResultReceived = false;
        setBuzzer(false);
        setRedLed(false);
      }
    }

    // STEP 4: EXIT DETECTION (Vehicle crosses Exit IR -> Close gate)
    if (gateOpen && waitingForExit && exitDetected) {
      // Ultrasonic safety check: Area must be clear or no obstacle before closing
      if (distanceCm < 0 || distanceCm > SAFE_DISTANCE) {
        Serial.println("[FLOWCHART STEP 4]: EXIT IR DETECTED -> VEHICLE PASSED -> CLOSING GATE");
        setGate(false);
        setGreenLed(false);
      } else {
        Serial.println("[FLOWCHART SAFETY]: EXIT DETECTED BUT OBSTACLE IN PATH -> HOLDING GATE");
      }
    }

    // Auto-timeout safeguard: Close gate after 15 seconds if exit sensor is missed
    if (gateOpen && (now - gateOpenedTime > 15000)) {
      if (distanceCm < 0 || distanceCm > SAFE_DISTANCE) {
        Serial.println("[SAFETY TIMEOUT]: Gate open > 15s -> Auto closing gate");
        setGate(false);
        setGreenLed(false);
      }
    }
  }
}

// ------------ STATE SERIAL MONITOR REPORTER (PRINT ONLY AFTER CHANGE) ------------
void printPeriodicStatus() {
  // Check if ultrasonic distance has meaningfully changed (>= 3.0 cm diff or echo lost/regained)
  bool distanceChanged = false;
  if ((distanceCm < 0 && prevDistanceCm >= 0) || (distanceCm >= 0 && prevDistanceCm < 0)) {
    distanceChanged = true;
  } else if (distanceCm >= 0 && prevDistanceCm >= 0 && fabs(distanceCm - prevDistanceCm) >= 3.0f) {
    distanceChanged = true;
  }

  // Check if any discrete state or sensor reading changed
  bool stateChanged = (entryDetected != prevEntryDetected) ||
                      (exitDetected != prevExitDetected) ||
                      (vehicleAtEntry != prevVehicleAtEntry) ||
                      (helmetResultReceived != prevHelmetResultReceived) ||
                      (helmetApproved != prevHelmetApproved) ||
                      (gateOpen != prevGateOpen) ||
                      (buzzerOn != prevBuzzerOn) ||
                      (redLedOn != prevRedLedOn) ||
                      (greenLedOn != prevGreenLedOn) ||
                      distanceChanged ||
                      firstSerialPrint;

  if (!stateChanged) return; // ONLY print after reading or state changes!

  firstSerialPrint       = false;
  prevEntryDetected      = entryDetected;
  prevExitDetected       = exitDetected;
  prevDistanceCm         = distanceCm;
  prevVehicleAtEntry     = vehicleAtEntry;
  prevHelmetResultReceived = helmetResultReceived;
  prevHelmetApproved     = helmetApproved;
  prevGateOpen           = gateOpen;
  prevBuzzerOn           = buzzerOn;
  prevRedLedOn           = redLedOn;
  prevGreenLedOn         = greenLedOn;

  Serial.println("\n--- [CHANGE DETECTED: TELEMETRY UPDATE] ---");
  Serial.print("Entry IR:         ");
  Serial.println(entryDetected ? "DETECTED (BLOCKED)" : "CLEAR");
  Serial.print("Exit IR:          ");
  Serial.println(exitDetected ? "DETECTED (BLOCKED)" : "CLEAR");
  Serial.print("Ultrasonic Dist:  ");
  if (distanceCm < 0) {
    Serial.println("NO ECHO / CLEAR");
  } else {
    Serial.print(distanceCm, 1);
    Serial.println(" cm");
  }
  Serial.print("Vehicle at Entry: ");
  Serial.println(vehicleAtEntry ? "YES" : "NO");
  Serial.print("Helmet Status:    ");
  if (!helmetResultReceived) {
    Serial.println("WAITING FOR AI INSPECTION");
  } else {
    Serial.println(helmetApproved ? "HELMET APPROVED (SAFE)" : "NO HELMET (VIOLATION)");
  }
  Serial.print("Gate Servo:       ");
  Serial.println(gateOpen ? "OPEN (90°)" : "CLOSED (0°)");
  Serial.print("Buzzer:           ");
  Serial.println(buzzerOn ? "ON (ALARM)" : "OFF");
  Serial.print("LEDs:             ");
  Serial.print("Red: ");
  Serial.print(redLedOn ? "ON" : "OFF");
  Serial.print(" | Green: ");
  Serial.println(greenLedOn ? "ON" : "OFF");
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

// ------------ DETECTION HANDLER (CALLED BY WEBSITE / AI) ------------
void applyDetection(bool helmet) {
  helmetResultReceived = true;
  helmetApproved = helmet;

  if (helmet) {
    Serial.println("\n[DETECTION]: HELMET DETECTED -> ACCESS AUTHORIZED");
    setRedLed(false);
    setGreenLed(true);
    setBuzzer(false);
    if (autoMode) {
      setGate(true);
    }
  } else {
    Serial.println("\n[DETECTION]: NO HELMET DETECTED -> ACCESS DENIED -> GATE LOCKED");
    setRedLed(true);
    setGreenLed(false);
    setBuzzer(true);
    if (autoMode) {
      // Ensure gate stays closed
      if (gateOpen) setGate(false);
    }
  }
}

// ------------ HTTP ENDPOINT ROUTING ------------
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
  sendJson("{\"ok\":true,\"message\":\"Detection state applied successfully\"}");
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
    Serial.println("[MODE]: RESUMED AUTOMATIC FLOWCHART MODE");
    sendJson("{\"ok\":true,\"message\":\"Resumed automatic flowchart mode\"}");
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

// ------------ MQTT SUBSCRIBER & DISPATCHER ------------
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

  // Command Topic: smarthelmet/control
  if (String(topic) == TOPIC_CONTROL) {
    if (lower == "open") {
      setGate(true);
    } else if (lower == "close") {
      setGate(false);
    } else if (lower == "auto") {
      autoMode = true;
    } else if (lower == "buzzer_on") {
      setBuzzer(true);
    } else if (lower == "buzzer_off") {
      setBuzzer(false);
    } else if (lower == "red_on") {
      setRedLed(true);
    } else if (lower == "red_off") {
      setRedLed(false);
    } else if (lower == "green_on") {
      setGreenLed(true);
    } else if (lower == "green_off") {
      setGreenLed(false);
    }
  }
  // Detection Topic: smarthelmet/detection
  else if (String(topic) == TOPIC_DETECTION) {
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
  if (millis() - lastMqttReconnect < 15000) return; // 15s backoff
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

  pinMode(PIN_RED_LED, OUTPUT);
  pinMode(PIN_GREEN_LED, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_ENTRY_IR, INPUT_PULLUP);
  pinMode(PIN_EXIT_IR, INPUT_PULLUP);

  // Initialize Buzzer on Pin 19 with LEDC PWM timer
  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    // ESP32 Arduino Core v3.x uses ledcAttach directly
  #else
    ledcSetup(BUZZER_PWM_CHANNEL, BUZZER_PWM_FREQ, BUZZER_PWM_RES);
  #endif
  pinMode(PIN_BUZZER, OUTPUT);
  setBuzzer(false);

  digitalWrite(PIN_TRIG, LOW);
  setRedLed(false);
  setGreenLed(false);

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

  Serial.println("SMART HELMET & AUTOMATIC GATE SYSTEM READY!");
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

    // Periodically publish live status telemetry (every 2.5 seconds)
    if (millis() - lastMqttPublish >= 2500) {
      lastMqttPublish = millis();
      String currentStatus = statusJson();
      mqttClient.publish(TOPIC_STATUS, currentStatus.c_str());
    }
  }
}
