/**
 * ==============================================================================
 * CLOUD IOT BACKEND SERVER (Node.js, Express, Socket.IO, Supabase)
 * ==============================================================================
 * Features:
 * - Listens for live Supabase database changes via Realtime WebSocket channels.
 * - Bridges real-time updates directly to connected React clients with zero lag (< 50ms).
 * - Exposes fast REST endpoints for ESP32 and Python Helmet Detector.
 * - Handles command queuing, acknowledgments, and connection heartbeat monitor.
 */

require('dotenv').config();
const express = require('express');
const http = require('http');
const cors = require('cors');
const { Server } = require('socket.io');
const { createClient } = require('@supabase/supabase-js');

const app = express();
const server = http.createServer(app);

const PORT = process.env.PORT || 5000;
const SUPABASE_URL = process.env.SUPABASE_URL || 'https://placeholder.supabase.co';
const SUPABASE_KEY = process.env.SUPABASE_SERVICE_ROLE_KEY || process.env.SUPABASE_ANON_KEY || 'placeholder-key';
const DEVICE_ID = process.env.DEVICE_ID || 'esp32_main';

app.use(cors({ origin: '*' }));
app.use(express.json());

// Initialize Supabase Client
const supabase = createClient(SUPABASE_URL, SUPABASE_KEY, {
  auth: { persistSession: false }
});

// Initialize Socket.IO Server with CORS
const io = new Server(server, {
  cors: {
    origin: '*',
    methods: ['GET', 'POST']
  }
});

// Cache for instant response
let latestDeviceState = {
  device_id: DEVICE_ID,
  online: false,
  ip_address: '',
  uptime_seconds: 0,
  gate_state: 'CLOSED',
  auto_mode: true,
  buzzer_state: false,
  distance_cm: -1.0,
  entry_ir: false,
  exit_ir: false,
  vehicle_at_entry: false,
  helmet_status: 'WAITING',
  last_seen: new Date().toISOString()
};

// ==========================================
// 1. SUPABASE REALTIME SUBSCRIPTION
// ==========================================
function setupSupabaseRealtime() {
  if (SUPABASE_URL.includes('placeholder')) {
    console.warn('[Supabase] Warning: Using placeholder credentials. Update .env with your Supabase credentials.');
    return;
  }

  console.log('[Supabase] Connecting to Realtime channels...');

  // Subscribe to device_state table changes
  supabase
    .channel('public:device_state')
    .on('postgres_changes', { event: '*', schema: 'public', table: 'device_state' }, (payload) => {
      if (payload.new) {
        latestDeviceState = payload.new;
        io.emit('device_state_update', latestDeviceState);
      }
    })
    .subscribe((status) => {
      console.log(`[Supabase Realtime: device_state] Status: ${status}`);
    });

  // Subscribe to helmet_detections
  supabase
    .channel('public:helmet_detections')
    .on('postgres_changes', { event: 'INSERT', schema: 'public', table: 'helmet_detections' }, (payload) => {
      if (payload.new) {
        io.emit('new_helmet_detection', payload.new);
      }
    })
    .subscribe();

  // Subscribe to system_logs
  supabase
    .channel('public:system_logs')
    .on('postgres_changes', { event: 'INSERT', schema: 'public', table: 'system_logs' }, (payload) => {
      if (payload.new) {
        io.emit('new_system_log', payload.new);
      }
    })
    .subscribe();
}

setupSupabaseRealtime();

// ==========================================
// 1.5 MQTT CLIENT FOR ESP32 COMMUNICATION
// ==========================================
const MQTT_BROKER = process.env.MQTT_BROKER || 'mqtt://broker.hivemq.com:1883';
const TOPIC_CONTROL = 'smarthelmet/control';
const TOPIC_STATUS = 'smarthelmet/status';
const TOPIC_DETECTION = 'smarthelmet/detection';

let mqttClient = null;

try {
  const mqtt = require('mqtt');
  const clientId = 'RemoteIotDashboard_' + Math.random().toString(16).substring(2, 8);
  console.log(`[MQTT] Connecting to HiveMQ broker: ${MQTT_BROKER} (Client: ${clientId})`);

  mqttClient = mqtt.connect(MQTT_BROKER, {
    clientId: clientId,
    reconnectPeriod: 2500,
    connectTimeout: 10000
  });

  mqttClient.on('connect', () => {
    console.log(`[MQTT] Connected to broker successfully!`);
    mqttClient.subscribe(TOPIC_STATUS, { qos: 0 }, (err) => {
      if (!err) {
        console.log(`[MQTT] Subscribed to ${TOPIC_STATUS}`);
      } else {
        console.error(`[MQTT] Subscription error:`, err.message);
      }
    });
  });

  mqttClient.on('message', async (topic, message) => {
    if (topic === TOPIC_STATUS) {
      try {
        const raw = message.toString();
        const status = JSON.parse(raw);
        const now = new Date().toISOString();

        latestDeviceState = {
          ...latestDeviceState,
          online: true,
          last_seen: now,
          ip_address: status.ip || latestDeviceState.ip_address,
          gate_state: status.gateOpen ? 'OPEN' : 'CLOSED',
          buzzer_state: !!status.buzzerOn,
          auto_mode: status.autoMode ?? true,
          distance_cm: (status.distanceCm !== null && status.distanceCm !== undefined && status.distanceCm !== 'null') ? parseFloat(status.distanceCm) : -1.0,
          entry_ir: !!status.entryBlocked,
          exit_ir: !!status.exitBlocked,
          vehicle_at_entry: !!status.vehicleAtEntry,
          helmet_status: status.detectionKnown ? (status.helmetDetected ? 'HELMET' : 'NO_HELMET') : 'WAITING'
        };

        // Broadcast to all web clients
        io.emit('device_state_update', latestDeviceState);

        // Async update Supabase state
        supabase.from('device_state').upsert({
          device_id: DEVICE_ID,
          online: true,
          ip_address: latestDeviceState.ip_address,
          gate_state: latestDeviceState.gate_state,
          buzzer_state: latestDeviceState.buzzer_state,
          auto_mode: latestDeviceState.auto_mode,
          distance_cm: latestDeviceState.distance_cm,
          entry_ir: latestDeviceState.entry_ir,
          exit_ir: latestDeviceState.exit_ir,
          vehicle_at_entry: latestDeviceState.vehicle_at_entry,
          helmet_status: latestDeviceState.helmet_status,
          last_seen: now
        }).then();
      } catch (e) {
        console.warn('[MQTT Parse Error]', e.message);
      }
    }
  });

  mqttClient.on('error', (err) => {
    console.warn('[MQTT Client Error]', err.message);
  });
} catch (e) {
  console.warn('[MQTT Init Warning]', e.message);
}

function publishMqttCommand(command, payload = {}) {
  if (!mqttClient || !mqttClient.connected) {
    console.warn('[MQTT] Client not connected, command queued for bridge:', command);
    return;
  }

  let controlMsg = null;
  let detectionMsg = null;

  if (command === 'OPEN_GATE') controlMsg = 'open';
  else if (command === 'CLOSE_GATE') controlMsg = 'close';
  else if (command === 'SET_AUTO') controlMsg = 'auto';
  else if (command === 'BUZZER_ON') controlMsg = 'buzzer_on';
  else if (command === 'BUZZER_OFF') controlMsg = 'buzzer_off';
  else if (command === 'RESET_HELMET') controlMsg = 'auto';
  else if (command === 'HELMET_APPROVED' || (command === 'SET_HELMET_TEST' && payload?.helmet === true)) {
    detectionMsg = '1';
    controlMsg = 'open'; // Also send open directly to guarantee gate opens
  } else if (command === 'HELMET_DENIED' || (command === 'SET_HELMET_TEST' && payload?.helmet === false)) {
    detectionMsg = '0';
  }

  if (controlMsg) {
    mqttClient.publish(TOPIC_CONTROL, controlMsg, { qos: 0 });
    console.log(`[MQTT Dispatched] ${TOPIC_CONTROL} -> "${controlMsg}"`);
  }
  if (detectionMsg) {
    mqttClient.publish(TOPIC_DETECTION, detectionMsg, { qos: 0 });
    console.log(`[MQTT Dispatched] ${TOPIC_DETECTION} -> "${detectionMsg}"`);
  }
}

// ==========================================
// 2. SOCKET.IO CLIENT INTERACTIONS
// ==========================================
io.on('connection', (socket) => {
  console.log(`[Socket.IO] Web Client connected: ${socket.id}`);

  // Send current cached state immediately upon connection
  socket.emit('device_state_update', latestDeviceState);

  // Client requests command dispatch
  socket.on('dispatch_command', async (cmdData, callback) => {
    try {
      const { command, payload } = cmdData;
      console.log(`[Command] Client dispatched: ${command}`, payload);

      // 1. Insert into Supabase device_commands
      const { data, error } = await supabase
        .from('device_commands')
        .insert({
          device_id: DEVICE_ID,
          command: command,
          payload: payload || {},
          status: 'PENDING'
        })
        .select()
        .single();

      if (error) throw error;

      // Update in-memory state optimistically for instant UI feedback
      if (command === 'OPEN_GATE') latestDeviceState.gate_state = 'OPEN';
      if (command === 'CLOSE_GATE') latestDeviceState.gate_state = 'CLOSED';
      if (command === 'SERVO_POS') {
        const angle = payload?.angle ?? 0;
        latestDeviceState.servo_angle = angle;
        latestDeviceState.gate_state = (angle >= 45) ? 'OPEN' : 'CLOSED';
      }
      if (command === 'HELMET_APPROVED' || (command === 'SET_HELMET_TEST' && payload?.helmet)) {
        latestDeviceState.helmet_status = 'HELMET';
      }
      if (command === 'HELMET_DENIED' || (command === 'SET_HELMET_TEST' && payload?.helmet === false)) {
        latestDeviceState.helmet_status = 'NO_HELMET';
      }
      if (command === 'RESET_HELMET') {
        latestDeviceState.helmet_status = 'WAITING';
      }
      if (command === 'BUZZER_ON') latestDeviceState.buzzer_state = true;
      if (command === 'BUZZER_OFF') latestDeviceState.buzzer_state = false;
      io.emit('device_state_update', latestDeviceState);

      // Log system command event
      await supabase.from('system_logs').insert({
        device_id: DEVICE_ID,
        event_type: 'COMMAND_EVENT',
        severity: 'INFO',
        message: `Command dispatched from web dashboard: ${command}`,
        metadata: { commandId: data.id, payload }
      });

      // Broadcast command event to any listening workers/ESP32
      io.emit('command_queued', data);

      // Publish directly to ESP32 over MQTT
      publishMqttCommand(command, payload);

      if (typeof callback === 'function') {
        callback({ success: true, commandId: data.id });
      }
    } catch (err) {
      console.error('[Command Error]', err.message);
      if (typeof callback === 'function') {
        callback({ success: false, error: err.message });
      }
    }
  });

  socket.on('disconnect', () => {
    console.log(`[Socket.IO] Client disconnected: ${socket.id}`);
  });
});

// ==========================================
// 3. REST API ROUTES (For ESP32 & Python)
// ==========================================

// Health check
app.get('/health', (req, res) => {
  res.json({
    status: 'online',
    timestamp: new Date().toISOString(),
    uptime: Math.floor(process.uptime()),
    device_online: latestDeviceState.online,
    connected_clients: io.engine.clientsCount
  });
});

// GET Current State
app.get('/api/state', (req, res) => {
  res.json(latestDeviceState);
});

// POST Command from Web Dashboard (REST Fallback / High-Reliability Dispatch)
app.post('/api/esp32/command', async (req, res) => {
  try {
    const { command, payload } = req.body;
    if (!command) return res.status(400).json({ error: 'Command required' });

    console.log(`[REST Command] Received: ${command}`, payload);

    // Update in-memory state optimistically
    if (command === 'OPEN_GATE') latestDeviceState.gate_state = 'OPEN';
    if (command === 'CLOSE_GATE') latestDeviceState.gate_state = 'CLOSED';
    if (command === 'SERVO_POS') {
      const angle = payload?.angle ?? 0;
      latestDeviceState.servo_angle = angle;
      latestDeviceState.gate_state = (angle >= 45) ? 'OPEN' : 'CLOSED';
    }
    if (command === 'HELMET_APPROVED' || (command === 'SET_HELMET_TEST' && payload?.helmet)) {
      latestDeviceState.helmet_status = 'HELMET';
    }
    if (command === 'HELMET_DENIED' || (command === 'SET_HELMET_TEST' && payload?.helmet === false)) {
      latestDeviceState.helmet_status = 'NO_HELMET';
    }
    if (command === 'RESET_HELMET') {
      latestDeviceState.helmet_status = 'WAITING';
    }
    if (command === 'BUZZER_ON') latestDeviceState.buzzer_state = true;
    if (command === 'BUZZER_OFF') latestDeviceState.buzzer_state = false;
    io.emit('device_state_update', latestDeviceState);

    // Insert into Supabase device_commands
    const { data, error } = await supabase
      .from('device_commands')
      .insert({
        device_id: DEVICE_ID,
        command: command,
        payload: payload || {},
        status: 'PENDING'
      })
      .select()
      .single();

    if (error) console.warn('[Supabase Command Insert Warning]', error.message);

    if (data) io.emit('command_queued', data);

    // Publish directly to ESP32 over MQTT
    publishMqttCommand(command, payload);

    res.json({ success: true, command, commandId: data?.id });
  } catch (err) {
    res.status(500).json({ success: false, error: err.message });
  }
});

// POST Telemetry from ESP32 (High-speed ingestion)
app.post('/api/esp32/telemetry', async (req, res) => {
  try {
    const data = req.body;
    const now = new Date().toISOString();

    latestDeviceState = {
      ...latestDeviceState,
      ...data,
      online: true,
      last_seen: now
    };

    // Broadcast immediately over WebSockets
    io.emit('device_state_update', latestDeviceState);

    // Asynchronously update Supabase in background (non-blocking)
    supabase.from('device_state').upsert({
      device_id: data.device_id || DEVICE_ID,
      online: true,
      ip_address: data.ip_address || '',
      rssi: data.rssi || 0,
      uptime_seconds: data.uptime_seconds || 0,
      gate_state: data.gate_state || 'CLOSED',
      auto_mode: data.auto_mode ?? true,
      buzzer_state: data.buzzer_state ?? false,
      relay_state: data.relay_state ?? false,
      red_led_state: data.red_led_state ?? false,
      green_led_state: data.green_led_state ?? false,
      distance_cm: data.distance_cm ?? -1.0,
      entry_ir: data.entry_ir ?? false,
      exit_ir: data.exit_ir ?? false,
      vehicle_at_entry: data.vehicle_at_entry ?? false,
      ldr_value: data.ldr_value ?? 0,
      helmet_status: data.helmet_status || 'WAITING',
      last_seen: now
    }).then();

    // Check for any pending command to return in response (piggyback polling for ESP32)
    const { data: pendingCmds } = await supabase
      .from('device_commands')
      .select('*')
      .eq('device_id', DEVICE_ID)
      .eq('status', 'PENDING')
      .order('created_at', { ascending: true })
      .limit(1);

    const nextCommand = pendingCmds && pendingCmds.length > 0 ? pendingCmds[0] : null;

    res.json({
      success: true,
      has_command: !!nextCommand,
      command: nextCommand
    });
  } catch (err) {
    res.status(500).json({ success: false, error: err.message });
  }
});

// POST Command Acknowledgment from ESP32
app.post('/api/esp32/ack', async (req, res) => {
  try {
    const { command_id, status, message } = req.body;
    if (!command_id) return res.status(400).json({ error: 'command_id required' });

    await supabase
      .from('device_commands')
      .update({
        status: status || 'EXECUTED',
        executed_at: new Date().toISOString(),
        ack_message: message || 'Acknowledged by ESP32'
      })
      .eq('id', command_id);

    io.emit('command_ack', { command_id, status, message });
    res.json({ success: true });
  } catch (err) {
    res.status(500).json({ success: false, error: err.message });
  }
});

// POST Helmet Detection from Python Laptop Webcam
app.post('/api/helmet/detection', async (req, res) => {
  try {
    const { helmet_detected, riders_count, confidence, status, snapshot_url } = req.body;

    const record = {
      device_id: DEVICE_ID,
      helmet_detected: !!helmet_detected,
      riders_count: riders_count || 1,
      confidence: confidence || 0.95,
      status: status || (helmet_detected ? 'SAFE' : 'VIOLATION'),
      snapshot_url: snapshot_url || '',
      detected_at: new Date().toISOString()
    };

    const { data, error } = await supabase
      .from('helmet_detections')
      .insert(record)
      .select()
      .single();

    if (error) throw error;

    // Update current device state helmet status
    const helmetStatusStr = helmet_detected ? 'HELMET' : 'NO_HELMET';
    latestDeviceState.helmet_status = helmetStatusStr;

    await supabase
      .from('device_state')
      .update({ helmet_status: helmetStatusStr })
      .eq('device_id', DEVICE_ID);

    // Auto-create log if violation detected
    if (!helmet_detected) {
      await supabase.from('system_logs').insert({
        device_id: DEVICE_ID,
        event_type: 'HELMET_EVENT',
        severity: 'CRITICAL',
        message: 'SAFETY VIOLATION: Rider detected without helmet!',
        metadata: { confidence, riders_count }
      });
    }

    io.emit('new_helmet_detection', data);
    io.emit('device_state_update', latestDeviceState);

    res.json({ success: true, detection: data });
  } catch (err) {
    res.status(500).json({ success: false, error: err.message });
  }
});

// Offline watchdog check (Runs every 8 seconds)
setInterval(async () => {
  const now = Date.now();
  const lastSeenMs = new Date(latestDeviceState.last_seen).getTime();
  if (latestDeviceState.online && (now - lastSeenMs > 12000)) {
    latestDeviceState.online = false;
    io.emit('device_state_update', latestDeviceState);
    supabase.from('device_state').update({ online: false }).eq('device_id', DEVICE_ID).then();
    console.log('[Watchdog] ESP32 heartbeat timed out -> marked OFFLINE');
  }
}, 8000);

// Start Server
server.listen(PORT, () => {
  console.log(`====================================================`);
  console.log(`>>> REMOTE IOT BACKEND RUNNING ON PORT: ${PORT}`);
  console.log(`>>> DEVICE TARGET: ${DEVICE_ID}`);
  console.log(`====================================================`);
});
