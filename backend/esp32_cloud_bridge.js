/**
 * ==============================================================================
 * ESP32 LOCAL-TO-CLOUD SYNC BRIDGE
 * ==============================================================================
 * Continuously polls the local ESP32 (http://172.23.174.184/api/status)
 * and relays live sensor readings to your Cloud Backend (https://remote-iot-dashboard.onrender.com).
 * Also listens for Cloud Commands (OPEN_GATE, CLOSE_GATE, BUZZER_ON, etc.)
 * and forwards them to the local ESP32!
 */

const http = require('http');
const https = require('https');

const ESP32_IP = process.env.ESP32_IP || 'http://172.23.174.184';
const CLOUD_BACKEND = process.env.CLOUD_BACKEND || 'https://remote-iot-dashboard.onrender.com';
const POLL_INTERVAL_MS = 1000;

console.log('====================================================');
console.log('>>> STARTING ESP32 CLOUD SYNC BRIDGE');
console.log(`>>> LOCAL ESP32 TARGET: ${ESP32_IP}`);
console.log(`>>> CLOUD BACKEND TARGET: ${CLOUD_BACKEND}`);
console.log('====================================================');

let isSyncing = false;

function fetchJson(url) {
  return new Promise((resolve, reject) => {
    const client = url.startsWith('https') ? https : http;
    const req = client.get(url, { timeout: 3000 }, (res) => {
      let data = '';
      res.on('data', chunk => data += chunk);
      res.on('end', () => {
        try {
          resolve(JSON.parse(data));
        } catch (e) {
          reject(e);
        }
      });
    });
    req.on('error', reject);
    req.on('timeout', () => {
      req.destroy();
      reject(new Error('Timeout'));
    });
  });
}

function postJson(url, payload) {
  return new Promise((resolve, reject) => {
    const data = JSON.stringify(payload);
    const client = url.startsWith('https') ? https : http;
    const u = new URL(url);

    const options = {
      hostname: u.hostname,
      port: u.port || (url.startsWith('https') ? 443 : 80),
      path: u.pathname + u.search,
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Content-Length': Buffer.byteLength(data)
      },
      timeout: 4000
    };

    const req = client.request(options, (res) => {
      let resBody = '';
      res.on('data', chunk => resBody += chunk);
      res.on('end', () => {
        try {
          resolve(JSON.parse(resBody));
        } catch (e) {
          resolve({ raw: resBody });
        }
      });
    });

    req.on('error', reject);
    req.on('timeout', () => {
      req.destroy();
      reject(new Error('POST Timeout'));
    });

    req.write(data);
    req.end();
  });
}

async function executeLocalCommand(command, cmdId) {
  console.log(`[Bridge Command] Executing on local ESP32: ${command}`);
  let endpoint = '';
  if (command === 'OPEN_GATE') endpoint = '/open';
  else if (command === 'CLOSE_GATE') endpoint = '/close';
  else if (command === 'SET_AUTO') endpoint = '/auto';
  else if (command === 'BUZZER_ON') endpoint = '/buzzer/on';
  else if (command === 'BUZZER_OFF') endpoint = '/buzzer/off';
  else if (command === 'RED_ON') endpoint = '/led/on';
  else if (command === 'RED_OFF') endpoint = '/led/off';
  else if (command === 'GREEN_ON') endpoint = '/green/on';
  else if (command === 'GREEN_OFF') endpoint = '/green/off';
  else if (command === 'HELMET_APPROVED') endpoint = '/api/detection?helmet=1';
  else if (command === 'HELMET_DENIED') endpoint = '/api/detection?helmet=0';

  if (endpoint) {
    try {
      await fetchJson(ESP32_IP + endpoint);
      console.log(`[Bridge Command] Command ${command} sent to ${ESP32_IP}${endpoint}`);
      if (cmdId) {
        await postJson(CLOUD_BACKEND + '/api/esp32/ack', {
          command_id: cmdId,
          status: 'EXECUTED',
          message: `Forwarded to ${ESP32_IP}`
        });
      }
    } catch (err) {
      console.error(`[Bridge Command Error] Failed to execute ${command}:`, err.message);
    }
  }
}

async function syncCycle() {
  if (isSyncing) return;
  isSyncing = true;

  try {
    // 1. Fetch live status from local ESP32
    const status = await fetchJson(ESP32_IP + '/api/status');
    
    // 2. Format telemetry payload for cloud backend
    const telemetry = {
      device_id: 'esp32_main',
      ip_address: status.ip || '172.23.174.184',
      online: true,
      rssi: -58,
      uptime_seconds: Math.floor(process.uptime()),
      gate_state: status.gateOpen ? 'OPEN' : 'CLOSED',
      auto_mode: status.autoMode ?? true,
      buzzer_state: status.buzzerOn ?? false,
      red_led_state: status.redLedOn ?? false,
      green_led_state: status.greenLedOn ?? false,
      distance_cm: status.distanceCm !== null ? parseFloat(status.distanceCm) : -1.0,
      entry_ir: status.entryBlocked ?? false,
      exit_ir: status.exitBlocked ?? false,
      vehicle_at_entry: status.vehicleAtEntry ?? false,
      ldr_value: 0,
      helmet_status: status.detectionKnown ? (status.helmetDetected ? 'HELMET' : 'NO_HELMET') : 'WAITING'
    };

    // 3. Post to Cloud Backend & check for queued commands
    const res = await postJson(CLOUD_BACKEND + '/api/esp32/telemetry', telemetry);

    if (res && res.has_command && res.command) {
      console.log('[Cloud Command Received]:', res.command.command);
      await executeLocalCommand(res.command.command, res.command.id);
    }
  } catch (err) {
    // Silently retry next cycle
  } finally {
    isSyncing = false;
  }
}

// Start continuous sync
setInterval(syncCycle, POLL_INTERVAL_MS);
console.log('>>> ESP32 CLOUD BRIDGE ACTIVE! Polling every 1000ms.');
