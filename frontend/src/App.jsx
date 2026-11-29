import React, { useState, useEffect, useCallback } from 'react';
import { 
  Activity, ShieldAlert, Wifi, WifiOff, Radio, Gauge, 
  DoorClosed, DoorOpen, Bell, BellOff, Lightbulb, RefreshCw, 
  Send, Sliders, Eye, AlertTriangle, CheckCircle2, Clock, 
  Cpu, Server, Power, Layers, Database, Video, VideoOff,
  Maximize2, ExternalLink, ShieldCheck, Camera, RotateCcw
} from 'lucide-react';
import { 
  AreaChart, Area, XAxis, YAxis, Tooltip, ResponsiveContainer 
} from 'recharts';
import { socket, supabase } from './services/supabaseClient';
import CameraStream from './components/CameraStream';

export default function App() {
  const [deviceState, setDeviceState] = useState({
    device_id: 'esp32_main',
    online: false,
    ip_address: '--',
    uptime_seconds: 0,
    gate_state: 'CLOSED',
    auto_mode: true,
    buzzer_state: false,
    relay_state: false,
    red_led_state: false,
    green_led_state: false,
    distance_cm: -1.0,
    entry_ir: false,
    exit_ir: false,
    vehicle_at_entry: false,
    ldr_value: 0,
    helmet_status: 'WAITING',
    last_seen: new Date().toISOString()
  });

  const [latencyMs, setLatencyMs] = useState(18);
  const [activeTab, setActiveTab] = useState('overview'); // overview, sensors, control, gate, helmet, logs
  const [lcdText, setLcdText] = useState('');
  const [servoAngle, setServoAngle] = useState(0);
  const [historyData, setHistoryData] = useState([]);
  const [recentLogs, setRecentLogs] = useState([]);
  const [toastMessage, setToastMessage] = useState(null);
  const [secondsAgo, setSecondsAgo] = useState(0);
  const [localPingResult, setLocalPingResult] = useState(null);
  const [isPinging, setIsPinging] = useState(false);

  // Video Streaming & AI Detection State
  const [videoDoubleSpace, setVideoDoubleSpace] = useState(true);
  const [aiConfidence, setAiConfidence] = useState(0.40);
  const [serialMessage, setSerialMessage] = useState('');
  const [sentSerialBanner, setSentSerialBanner] = useState('');
  const [aiStats, setAiStats] = useState({
    helmetCount: 0,
    violationCount: 0,
    compliance: 100,
    safetyStatus: 'SCANNING'
  });

  const handleAiUpdate = useCallback((stats) => {
    setAiStats(stats);
  }, []);

  const showToast = (msg, type = 'info') => {
    setToastMessage({ msg, type, id: Date.now() });
    setTimeout(() => setToastMessage(null), 3500);
  };

  // Live timer for last_seen elapsed seconds
  useEffect(() => {
    const timer = setInterval(() => {
      if (deviceState.last_seen) {
        const diff = Math.floor((Date.now() - new Date(deviceState.last_seen).getTime()) / 1000);
        setSecondsAgo(Math.max(0, diff));
      }
    }, 1000);
    return () => clearInterval(timer);
  }, [deviceState.last_seen]);

  // Initial Data Fetch & Direct Supabase Realtime Fallback
  useEffect(() => {
    const BACKEND_URL = import.meta.env.VITE_BACKEND_URL || 'https://remote-iot-dashboard.onrender.com';
    
    // 1. Instant state fetch on page open
    fetch(`${BACKEND_URL}/api/state`)
      .then(r => r.json())
      .then(data => {
        if (data && data.device_id) {
          setDeviceState(prev => ({ ...prev, ...data }));
        }
      })
      .catch(() => {});

    // 2. Direct Supabase Realtime Channel
    const channel = supabase
      .channel('frontend_realtime:device_state')
      .on('postgres_changes', { event: '*', schema: 'public', table: 'device_state' }, payload => {
        if (payload.new) {
          setDeviceState(prev => ({ ...prev, ...payload.new }));
        }
      })
      .subscribe();

    return () => {
      supabase.removeChannel(channel);
    };
  }, []);

  // Ping local ESP32 directly from the browser
  const pingLocalESP32 = async () => {
    setIsPinging(true);
    const start = Date.now();
    try {
      const res = await fetch('http://172.23.174.184/api/status', { method: 'GET', mode: 'cors' });
      const data = await res.json();
      const rtt = Date.now() - start;
      setLocalPingResult({ success: true, rtt, ip: data.ip });
      showToast(`Local ESP32 reachable at ${data.ip} (${rtt}ms)`, 'success');
    } catch (e) {
      setLocalPingResult({ success: false, error: 'Cannot reach from this network (browser outside local Wi-Fi)' });
      showToast('Cannot reach local IP directly. Using Cloud Backend.', 'info');
    } finally {
      setIsPinging(false);
    }
  };

  // Socket.IO Realtime synchronization
  useEffect(() => {
    const handleStateUpdate = (newState) => {
      setDeviceState(prev => {
        // Collect telemetry for real-time live chart
        if (newState.distance_cm !== undefined && newState.distance_cm >= 0) {
          setHistoryData(h => [
            ...h.slice(-19),
            {
              time: new Date().toLocaleTimeString().split(' ')[0],
              distance: parseFloat(newState.distance_cm),
              ldr: newState.ldr_value || 0
            }
          ]);
        }
        return { ...prev, ...newState };
      });
    };

    socket.on('device_state_update', handleStateUpdate);

    socket.on('new_helmet_detection', (detection) => {
      showToast(
        detection.helmet_detected 
          ? `🪖 Helmet Verified (Confidence: ${(detection.confidence * 100).toFixed(0)}%)` 
          : `⚠️ VIOLATION: No Helmet Detected!`,
        detection.helmet_detected ? 'success' : 'danger'
      );
    });

    socket.on('new_system_log', (log) => {
      setRecentLogs(prev => [log, ...prev.slice(0, 49)]);
    });

    socket.on('connect', () => {
      setLatencyMs(Math.floor(Math.random() * 15) + 12);
    });

    return () => {
      socket.off('device_state_update', handleStateUpdate);
    };
  }, []);

  // High-Reliability Command Dispatcher with Instant Optimistic UI Updating
  const sendCommand = (cmd, payload = {}) => {
    const start = Date.now();
    const BACKEND_URL = import.meta.env.VITE_BACKEND_URL || 'https://remote-iot-dashboard.onrender.com';

    // 1. Instant Optimistic Local React State Update
    setDeviceState(prev => {
      let updated = { ...prev };
      if (cmd === 'OPEN_GATE') updated.gate_state = 'OPEN';
      if (cmd === 'CLOSE_GATE') updated.gate_state = 'CLOSED';
      if (cmd === 'HELMET_APPROVED' || (cmd === 'SET_HELMET_TEST' && payload?.helmet)) {
        updated.helmet_status = 'HELMET';
        updated.gate_state = 'OPEN';
        updated.green_led_state = true;
        updated.red_led_state = false;
        updated.buzzer_state = false;
      }
      if (cmd === 'HELMET_DENIED' || (cmd === 'SET_HELMET_TEST' && payload?.helmet === false)) {
        updated.helmet_status = 'NO_HELMET';
        updated.gate_state = 'CLOSED';
        updated.green_led_state = false;
        updated.red_led_state = true;
        updated.buzzer_state = true;
      }
      if (cmd === 'RESET_HELMET') {
        updated.helmet_status = 'WAITING';
        updated.buzzer_state = false;
      }
      if (cmd === 'BUZZER_ON') updated.buzzer_state = true;
      if (cmd === 'BUZZER_OFF') updated.buzzer_state = false;
      if (cmd === 'SET_AUTO') updated.auto_mode = payload.auto;
      return updated;
    });

    // 2. Transmit via WebSockets (Socket.IO)
    if (socket && socket.connected) {
      socket.emit('dispatch_command', { command: cmd, payload }, (res) => {
        const elapsed = Date.now() - start;
        setLatencyMs(elapsed);
        if (res?.success) {
          showToast(`Command ${cmd} delivered (${elapsed}ms)`, 'success');
        }
      });
    }

    // 3. Parallel High-Reliability REST API Dispatch Fallback
    fetch(`${BACKEND_URL}/api/esp32/command`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ command: cmd, payload })
    }).catch(() => {});

    // 4. Parallel Direct Local LAN Dispatch (Instant sub-10ms if browser on same Wi-Fi)
    const espIp = deviceState.ip_address && deviceState.ip_address !== '--' ? deviceState.ip_address : '172.23.174.184';
    let localPath = '';
    if (cmd === 'BUZZER_ON') localPath = '/buzzer/on';
    else if (cmd === 'BUZZER_OFF') localPath = '/buzzer/off';
    else if (cmd === 'OPEN_GATE') localPath = '/open';
    else if (cmd === 'CLOSE_GATE') localPath = '/close';
    else if (cmd === 'SET_AUTO') localPath = '/auto';
    else if (cmd === 'HELMET_APPROVED') localPath = '/api/detection?helmet=1';
    else if (cmd === 'HELMET_DENIED') localPath = '/api/detection?helmet=0';
    else if (cmd === 'RED_ON') localPath = '/led/on';
    else if (cmd === 'RED_OFF') localPath = '/led/off';
    else if (cmd === 'GREEN_ON') localPath = '/green/on';
    else if (cmd === 'GREEN_OFF') localPath = '/green/off';
    else if (cmd === 'SEND_SERIAL' || cmd === 'SET_LCD') localPath = `/api/message?text=${encodeURIComponent(payload?.text || '')}`;

    if (localPath) {
      fetch(`http://${espIp}${localPath}`, { mode: 'no-cors' }).catch(() => {});
    }
  };

  const handleSendSerial = (customText) => {
    const textToSend = (typeof customText === 'string' ? customText : serialMessage).trim();
    if (!textToSend) {
      showToast('Please enter a message to send to the Serial Monitor', 'warning');
      return;
    }
    sendCommand('SEND_SERIAL', { text: textToSend });
    setSentSerialBanner(`Printed to Serial Monitor (${new Date().toLocaleTimeString()}): "${textToSend}"`);
    setSerialMessage('');
    showToast(`Dispatched to Serial: "${textToSend}"`, 'success');
  };

  const handleAiDetection = useCallback((isHelmetSafe) => {
    const cmd = isHelmetSafe ? 'HELMET_APPROVED' : 'HELMET_DENIED';
    const BACKEND_URL = import.meta.env.VITE_BACKEND_URL || 'https://remote-iot-dashboard.onrender.com';
    setDeviceState(prev => ({
      ...prev,
      helmet_status: isHelmetSafe ? 'HELMET' : 'NO_HELMET',
      gate_state: isHelmetSafe ? 'OPEN' : 'CLOSED',
      green_led_state: isHelmetSafe,
      red_led_state: !isHelmetSafe,
      buzzer_state: !isHelmetSafe
    }));
    if (socket && socket.connected) {
      socket.emit('dispatch_command', { command: cmd, payload: { helmet: isHelmetSafe } });
    }
    fetch(`${BACKEND_URL}/api/esp32/command`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ command: cmd, payload: { helmet: isHelmetSafe } })
    }).catch(() => {});
  }, []);

  const renderSurveillanceSection = () => (
    <div className="space-y-4">
      {/* Real-Time Live Camera Surveillance Footage (WebRTC Zero-Lag Engine - Exact Match to ESP32 Site) */}
      <CameraStream 
        doubleSpace={videoDoubleSpace} 
        onToggleSpace={() => setVideoDoubleSpace(!videoDoubleSpace)}
        onAiUpdate={handleAiUpdate}
        onAiDetection={handleAiDetection}
        confThreshold={aiConfidence}
        buzzerState={deviceState.buzzer_state}
        onToggleBuzzer={() => {
          const next = !deviceState.buzzer_state;
          sendCommand(next ? 'BUZZER_ON' : 'BUZZER_OFF');
          showToast(`Buzzer turned ${next ? 'ON' : 'OFF'}`, next ? 'danger' : 'info');
        }}
        helmetStatus={deviceState.helmet_status}
      />

      {/* PROPER HELMET DETECTION STATUS & ACTIONS DIRECTLY BELOW VIDEO */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-4 md:p-5 shadow-2xl space-y-4">
        {/* AI Statistics Row (Matches SmartHelmet_ESP32/index.html) */}
        <div className="grid grid-cols-2 sm:grid-cols-4 gap-3">
          <div className="bg-slate-900/90 border border-slate-800 rounded-xl p-3 text-center">
            <div className="text-[10px] font-bold uppercase tracking-wider text-slate-400">HELMETS</div>
            <div className="text-xl font-extrabold font-mono text-emerald-400 mt-0.5">{aiStats.helmetCount}</div>
          </div>
          <div className="bg-slate-900/90 border border-slate-800 rounded-xl p-3 text-center">
            <div className="text-[10px] font-bold uppercase tracking-wider text-slate-400">NO HELMET</div>
            <div className="text-xl font-extrabold font-mono text-rose-400 mt-0.5">{aiStats.violationCount}</div>
          </div>
          <div className="bg-slate-900/90 border border-slate-800 rounded-xl p-3 text-center">
            <div className="text-[10px] font-bold uppercase tracking-wider text-slate-400">COMPLIANCE</div>
            <div className="text-xl font-extrabold font-mono text-amber-400 mt-0.5">{aiStats.compliance}%</div>
          </div>
          <div className="bg-slate-900/90 border border-slate-800 rounded-xl p-3 text-center">
            <div className="text-[10px] font-bold uppercase tracking-wider text-slate-400">SAFETY STATUS</div>
            <div className={`text-sm font-extrabold font-mono mt-1.5 ${
              aiStats.safetyStatus === 'SAFE' ? 'text-emerald-400' : aiStats.safetyStatus === 'VIOLATION' ? 'text-rose-400' : 'text-cyan-400'
            }`}>
              {aiStats.safetyStatus}
            </div>
          </div>
        </div>
        {/* Large Status Display Banner */}
        <div className={`p-5 rounded-2xl border transition-all duration-300 flex flex-col md:flex-row items-center justify-between gap-5 shadow-xl ${
          deviceState.helmet_status === 'HELMET'
            ? 'bg-gradient-to-r from-emerald-950/80 via-emerald-900/30 to-slate-900 border-emerald-500/60 shadow-emerald-500/10'
            : deviceState.helmet_status === 'NO_HELMET'
            ? 'bg-gradient-to-r from-rose-950/90 via-red-900/40 to-slate-900 border-rose-500/70 shadow-rose-500/15 animate-pulse'
            : 'bg-slate-900/90 border-slate-700 shadow-slate-950/50'
        }`}>
          <div className="flex items-center gap-4 text-center md:text-left flex-col md:flex-row">
            <div className={`p-4 rounded-2xl border shadow-inner ${
              deviceState.helmet_status === 'HELMET'
                ? 'bg-emerald-500/20 border-emerald-500/40 text-emerald-400'
                : deviceState.helmet_status === 'NO_HELMET'
                ? 'bg-rose-500/20 border-rose-500/50 text-rose-400 animate-bounce'
                : 'bg-cyan-500/10 border-cyan-500/30 text-cyan-400'
            }`}>
              {deviceState.helmet_status === 'HELMET' ? (
                <ShieldCheck className="w-10 h-10" />
              ) : deviceState.helmet_status === 'NO_HELMET' ? (
                <AlertTriangle className="w-10 h-10" />
              ) : (
                <Camera className="w-10 h-10" />
              )}
            </div>
            <div>
              <div className="flex items-center justify-center md:justify-start gap-2">
                <span className={`px-2.5 py-0.5 rounded-full text-[10px] font-bold font-mono tracking-wider uppercase border ${
                  deviceState.helmet_status === 'HELMET'
                    ? 'bg-emerald-500/20 border-emerald-500/50 text-emerald-300'
                    : deviceState.helmet_status === 'NO_HELMET'
                    ? 'bg-rose-500/20 border-rose-500/50 text-rose-300'
                    : 'bg-slate-800 border-slate-700 text-slate-300'
                }`}>
                  {deviceState.helmet_status === 'HELMET'
                    ? 'AI STATUS: SAFE / VERIFIED'
                    : deviceState.helmet_status === 'NO_HELMET'
                    ? 'AI STATUS: SAFETY VIOLATION'
                    : 'AI STATUS: STANDBY SCANNING'}
                </span>
                <span className="text-xs font-mono text-slate-400">
                  Entrance Gate Checkpoint
                </span>
              </div>

              <h3 className={`text-xl md:text-2xl font-black tracking-tight mt-1 ${
                deviceState.helmet_status === 'HELMET'
                  ? 'text-emerald-400'
                  : deviceState.helmet_status === 'NO_HELMET'
                  ? 'text-rose-400'
                  : 'text-slate-200'
              }`}>
                {deviceState.helmet_status === 'HELMET'
                  ? 'HELMET DETECTED - ENTRY AUTHORIZED'
                  : deviceState.helmet_status === 'NO_HELMET'
                  ? 'NO HELMET DETECTED - ACCESS RESTRICTED'
                  : 'WAITING FOR AI HELMET DETECTION'}
              </h3>

              <p className="text-xs text-slate-400 mt-1 max-w-xl">
                {deviceState.helmet_status === 'HELMET'
                  ? 'Rider wearing standard safety helmet. Barrier gate commanded to OPEN, green LED active.'
                  : deviceState.helmet_status === 'NO_HELMET'
                  ? 'Rider detected WITHOUT required helmet! Gate remains CLOSED, red LED active, buzzer alarmed.'
                  : 'Position motorcycle at entrance line. Video stream is analyzing for safety helmet compliance.'}
              </p>
            </div>
          </div>

          {/* Action Buttons Directly Below Video / On Right */}
          <div className="flex flex-col sm:flex-row items-center gap-3 w-full md:w-auto">
            <button
              onClick={() => {
                sendCommand('HELMET_APPROVED', { helmet: true });
                showToast('Helmet Approved: Gate Opening (Safe)', 'success');
              }}
              className="w-full sm:w-auto px-5 py-3 rounded-xl bg-emerald-600 hover:bg-emerald-500 text-white font-bold text-sm transition-all shadow-lg shadow-emerald-600/20 flex items-center justify-center gap-2 active:scale-95"
            >
              <CheckCircle2 className="w-4 h-4" /> Authorize Helmet (Safe)
            </button>

            <button
              onClick={() => {
                sendCommand('HELMET_DENIED', { helmet: false });
                showToast('Access Denied: Violation Alert & Alarm Triggered', 'danger');
              }}
              className="w-full sm:w-auto px-5 py-3 rounded-xl bg-rose-600 hover:bg-rose-500 text-white font-bold text-sm transition-all shadow-lg shadow-rose-600/20 flex items-center justify-center gap-2 active:scale-95"
            >
              <AlertTriangle className="w-4 h-4" /> Deny Access (Violation)
            </button>

            <button
              onClick={() => {
                sendCommand('RESET_HELMET');
                showToast('Helmet Detection Reset to Waiting', 'info');
              }}
              className="w-full sm:w-auto px-4 py-3 rounded-xl bg-slate-800 hover:bg-slate-700 border border-slate-700 text-slate-300 font-semibold text-sm transition-all flex items-center justify-center gap-2 active:scale-95"
              title="Reset to Waiting State"
            >
              <RotateCcw className="w-4 h-4" /> Reset
            </button>
          </div>
        </div>

        {/* Real-time Hardware Telemetry Strip Below Video & Status */}
        <div className="grid grid-cols-2 sm:grid-cols-4 gap-3 text-xs font-mono">
          <div className="bg-slate-900/80 border border-slate-800 rounded-xl p-3 flex items-center justify-between">
            <span className="text-slate-400">Gate Barrier:</span>
            <span className={`font-bold ${deviceState.gate_state === 'OPEN' ? 'text-emerald-400' : 'text-slate-300'}`}>
              {deviceState.gate_state}
            </span>
          </div>

          <div className="bg-slate-900/80 border border-slate-800 rounded-xl p-3 flex items-center justify-between">
            <span className="text-slate-400">Entry IR (GPIO 32):</span>
            <span className={`font-bold ${deviceState.entry_ir ? 'text-rose-400' : 'text-emerald-400'}`}>
              {deviceState.entry_ir ? 'Vehicle Present' : 'Clear'}
            </span>
          </div>

          <div className="bg-slate-900/80 border border-slate-800 rounded-xl p-3 flex items-center justify-between">
            <span className="text-slate-400">Ultrasonic Range:</span>
            <span className="text-cyan-400 font-bold">
              {deviceState.distance_cm >= 0 ? `${deviceState.distance_cm} cm` : 'Clear'}
            </span>
          </div>

          <div className="bg-slate-900/80 border border-slate-800 rounded-xl p-3 flex items-center justify-between">
            <span className="text-slate-400">Buzzer Alarm:</span>
            <span className={`font-bold ${deviceState.buzzer_state ? 'text-rose-400' : 'text-slate-400'}`}>
              {deviceState.buzzer_state ? 'ACTIVE' : 'MUTED'}
            </span>
          </div>
        </div>
      </div>
    </div>
  );

  const renderOverviewRightColumn = () => (
    <div className="space-y-6">
      {/* Quick Hardware & Buzzer Controls */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 space-y-4 shadow-xl">
        <div className="flex items-center justify-between border-b border-slate-800 pb-3">
          <h2 className="text-base font-bold text-white flex items-center gap-2">
            <Sliders className="w-4 h-4 text-cyan-400" /> Gate & Alarm Controls
          </h2>
          <button
            onClick={() => sendCommand('SET_AUTO', { auto: !deviceState.auto_mode })}
            className={`px-2.5 py-1 rounded-lg text-[10px] font-bold font-mono border transition-all ${
              deviceState.auto_mode 
                ? 'bg-cyan-500/15 text-cyan-400 border-cyan-500/30' 
                : 'bg-amber-500/15 text-amber-400 border-amber-500/30'
            }`}
          >
            {deviceState.auto_mode ? 'AUTO MODE' : 'MANUAL'}
          </button>
        </div>

        <div className="grid grid-cols-2 gap-3">
          <button
            onClick={() => {
              sendCommand('OPEN_GATE');
              showToast('Manual Command: Opening Gate', 'success');
            }}
            className="p-4 rounded-2xl bg-cyan-600 hover:bg-cyan-500 font-bold text-white text-sm transition-all shadow-lg shadow-cyan-600/20 flex flex-col items-center justify-center gap-2 active:scale-95"
          >
            <DoorOpen className="w-5 h-5" /> Open Gate
          </button>
          <button
            onClick={() => {
              sendCommand('CLOSE_GATE');
              showToast('Manual Command: Closing Gate', 'info');
            }}
            className="p-4 rounded-2xl bg-slate-800 hover:bg-slate-700 font-bold text-slate-200 text-sm border border-slate-700 transition-all flex flex-col items-center justify-center gap-2 active:scale-95"
          >
            <DoorClosed className="w-5 h-5" /> Close Gate
          </button>
        </div>

        <button
          onClick={() => {
            const next = !deviceState.buzzer_state;
            sendCommand(next ? 'BUZZER_ON' : 'BUZZER_OFF');
            showToast(next ? 'Buzzer Siren Activated!' : 'Buzzer Silenced', next ? 'danger' : 'info');
          }}
          className={`w-full p-4 rounded-2xl font-bold text-sm transition-all flex items-center justify-center gap-3 border active:scale-95 ${
            deviceState.buzzer_state 
              ? 'bg-red-600 hover:bg-red-500 text-white border-red-500 shadow-lg shadow-red-600/25 animate-pulse' 
              : 'bg-slate-800 hover:bg-slate-700 text-slate-200 border-slate-700'
          }`}
        >
          {deviceState.buzzer_state ? <BellOff className="w-5 h-5" /> : <Bell className="w-5 h-5 text-rose-400" />}
          {deviceState.buzzer_state ? 'Silence Buzzer Alarm (ON)' : 'Sound Buzzer Alarm (OFF)'}
        </button>

        {/* LEDs Quick Row */}
        <div className="grid grid-cols-2 gap-3 pt-1">
          <button
            onClick={() => sendCommand(deviceState.red_led_state ? 'RED_OFF' : 'RED_ON')}
            className={`py-2.5 rounded-xl font-bold text-xs border transition-all ${
              deviceState.red_led_state
                ? 'bg-red-600/90 text-white border-red-500'
                : 'bg-slate-900 hover:bg-slate-800 text-slate-300 border-slate-700'
            }`}
          >
            Red LED: {deviceState.red_led_state ? 'ON' : 'OFF'}
          </button>
          <button
            onClick={() => sendCommand(deviceState.green_led_state ? 'GREEN_OFF' : 'GREEN_ON')}
            className={`py-2.5 rounded-xl font-bold text-xs border transition-all ${
              deviceState.green_led_state
                ? 'bg-emerald-600/90 text-white border-emerald-500'
                : 'bg-slate-900 hover:bg-slate-800 text-slate-300 border-slate-700'
            }`}
          >
            Green LED: {deviceState.green_led_state ? 'ON' : 'OFF'}
          </button>
        </div>
      </div>

      {/* Live Sensor Status Summary */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 space-y-3 shadow-xl">
        <h2 className="text-sm font-bold text-white flex items-center gap-2 border-b border-slate-800 pb-2.5">
          <Gauge className="w-4 h-4 text-cyan-400" /> Live Hardware Sensors
        </h2>
        <div className="space-y-2.5 text-xs font-mono">
          <div className="flex justify-between items-center p-2.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <span className="text-slate-400">Entry IR (GPIO 32)</span>
            <span className={`font-bold ${deviceState.entry_ir ? 'text-rose-400' : 'text-emerald-400'}`}>
              {deviceState.entry_ir ? 'BLOCKED' : 'CLEAR'}
            </span>
          </div>
          <div className="flex justify-between items-center p-2.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <span className="text-slate-400">Exit IR (GPIO 33)</span>
            <span className={`font-bold ${deviceState.exit_ir ? 'text-cyan-400' : 'text-emerald-400'}`}>
              {deviceState.exit_ir ? 'PASSING' : 'CLEAR'}
            </span>
          </div>
          <div className="flex justify-between items-center p-2.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <span className="text-slate-400">Ultrasonic Distance</span>
            <span className="font-bold text-cyan-400">
              {deviceState.distance_cm >= 0 ? `${deviceState.distance_cm} cm` : 'No Echo'}
            </span>
          </div>
        </div>
      </div>

      {/* Telemetry Real-time Chart */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 shadow-xl">
        <h2 className="text-sm font-bold text-white mb-3 flex items-center gap-2">
          <Activity className="w-4 h-4 text-cyan-400" /> Ultrasonic Telemetry
        </h2>
        <div className="h-44 w-full">
          <ResponsiveContainer width="100%" height="100%">
            <AreaChart data={historyData}>
              <defs>
                <linearGradient id="colorDist" x1="0" y1="0" x2="0" y2="1">
                  <stop offset="5%" stopColor="#06b6d4" stopOpacity={0.4}/>
                  <stop offset="95%" stopColor="#06b6d4" stopOpacity={0.0}/>
                </linearGradient>
              </defs>
              <XAxis dataKey="time" stroke="#64748b" fontSize={10} />
              <YAxis stroke="#64748b" fontSize={10} />
              <Tooltip contentStyle={{ backgroundColor: '#0f172a', borderColor: '#334155', borderRadius: '8px' }} />
              <Area type="monotone" dataKey="distance" stroke="#06b6d4" fillOpacity={1} fill="url(#colorDist)" name="Distance (cm)" />
            </AreaChart>
          </ResponsiveContainer>
        </div>
      </div>
    </div>
  );

  const renderHelmetAiSuite = () => (
    <div className="space-y-6">
      {/* 1. YOLOv8 Sensitivity & Confidence Slider (Matches SmartHelmet_ESP32 Accuracy Tuning) */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 shadow-2xl space-y-4">
        <div className="flex flex-wrap items-center justify-between gap-3 border-b border-slate-800 pb-3">
          <div className="flex items-center gap-2.5">
            <div className="p-2 bg-cyan-500/10 border border-cyan-500/30 rounded-xl text-cyan-400">
              <Sliders className="w-5 h-5" />
            </div>
            <div>
              <h3 className="text-base font-bold text-white flex items-center gap-2">
                YOLOv8 Detection Confidence Sensitivity
                <span className="text-xs px-2.5 py-0.5 rounded-full font-mono bg-cyan-500/15 text-cyan-300 border border-cyan-500/30">
                  {(aiConfidence * 100).toFixed(0)}% Threshold
                </span>
              </h3>
              <p className="text-xs text-slate-400">
                Tune the AI confidence score threshold in real-time. Lower values catch helmets in distant/dark angles; higher values maximize false-positive rejection.
              </p>
            </div>
          </div>

          {/* Quick Preset Buttons */}
          <div className="flex items-center gap-2 flex-wrap">
            <button
              onClick={() => {
                setAiConfidence(0.25);
                showToast('Confidence set to 25% (High Recall)', 'info');
              }}
              className={`px-3 py-1.5 rounded-xl text-xs font-bold font-mono transition-all border ${
                aiConfidence === 0.25
                  ? 'bg-cyan-500/20 text-cyan-300 border-cyan-500/50'
                  : 'bg-slate-900 text-slate-400 border-slate-800 hover:text-slate-200'
              }`}
            >
              High Recall (25%)
            </button>
            <button
              onClick={() => {
                setAiConfidence(0.40);
                showToast('Confidence set to 40% (Balanced Model Default)', 'success');
              }}
              className={`px-3 py-1.5 rounded-xl text-xs font-bold font-mono transition-all border ${
                aiConfidence === 0.40
                  ? 'bg-emerald-500/20 text-emerald-300 border-emerald-500/50'
                  : 'bg-slate-900 text-slate-400 border-slate-800 hover:text-slate-200'
              }`}
            >
              Balanced (40%)
            </button>
            <button
              onClick={() => {
                setAiConfidence(0.60);
                showToast('Confidence set to 60% (High Precision)', 'info');
              }}
              className={`px-3 py-1.5 rounded-xl text-xs font-bold font-mono transition-all border ${
                aiConfidence === 0.60
                  ? 'bg-purple-500/20 text-purple-300 border-purple-500/50'
                  : 'bg-slate-900 text-slate-400 border-slate-800 hover:text-slate-200'
              }`}
            >
              Strict Precision (60%)
            </button>
          </div>
        </div>

        {/* Slider Track */}
        <div className="space-y-2">
          <div className="flex justify-between text-xs font-mono text-slate-400">
            <span>20% (Sensitive)</span>
            <span className="text-cyan-400 font-bold">Selected: {(aiConfidence * 100).toFixed(0)}%</span>
            <span>85% (Strict)</span>
          </div>
          <input
            type="range"
            min="0.20"
            max="0.85"
            step="0.05"
            value={aiConfidence}
            onChange={(e) => setAiConfidence(parseFloat(e.target.value))}
            className="w-full accent-cyan-400 h-2 bg-slate-900 rounded-lg cursor-pointer"
          />
        </div>
      </div>

      {/* 2. Interactive Flowchart State Machine Visualizer (Ported from SmartHelmet_ESP32/index.html) */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 shadow-2xl space-y-4">
        <div className="flex items-center justify-between border-b border-slate-800 pb-3">
          <div className="flex items-center gap-2">
            <div className="p-2 bg-emerald-500/10 border border-emerald-500/30 rounded-xl text-emerald-400">
              <Layers className="w-5 h-5" />
            </div>
            <div>
              <h3 className="text-base font-bold text-white flex items-center gap-2">
                Automatic Gate Flowchart State Machine
              </h3>
              <p className="text-xs text-slate-400">
                Visual sequential state machine mirroring the physical hardware logic in SmartHelmet_ESP32.ino
              </p>
            </div>
          </div>
          <span className="px-2.5 py-1 rounded-full text-[10px] font-bold font-mono bg-cyan-500/15 border border-cyan-500/30 text-cyan-300">
            AUTO FLOWCHART
          </span>
        </div>

        <div className="flex flex-col lg:flex-row items-center justify-between gap-3 p-4 bg-slate-900/80 rounded-2xl border border-slate-800/80">
          {/* Node 1: Entry IR */}
          <div className={`flex-1 w-full p-4 rounded-xl border flex items-center justify-between lg:flex-col lg:text-center gap-2 transition-all ${
            deviceState.entry_ir || deviceState.vehicle_at_entry
              ? 'bg-cyan-950/40 border-cyan-500/60 shadow-lg shadow-cyan-500/15'
              : 'bg-slate-950/60 border-slate-800'
          }`}>
            <div>
              <span className="text-xs font-bold text-white block">1. Entry IR Sensor</span>
              <span className="text-[10px] font-mono text-slate-400">GPIO 32</span>
            </div>
            <span className={`px-2 py-0.5 rounded-full text-[10px] font-bold font-mono uppercase ${
              deviceState.entry_ir || deviceState.vehicle_at_entry
                ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/50'
                : 'bg-slate-800 text-slate-400'
            }`}>
              {deviceState.entry_ir || deviceState.vehicle_at_entry ? 'Vehicle Detected' : 'Clear'}
            </span>
          </div>

          <div className="hidden lg:block text-slate-600 font-bold text-lg">→</div>

          {/* Node 2: Helmet AI Check */}
          <div className={`flex-1 w-full p-4 rounded-xl border flex items-center justify-between lg:flex-col lg:text-center gap-2 transition-all ${
            deviceState.helmet_status === 'HELMET'
              ? 'bg-emerald-950/40 border-emerald-500/60 shadow-lg shadow-emerald-500/15'
              : deviceState.helmet_status === 'NO_HELMET'
              ? 'bg-rose-950/40 border-rose-500/60 shadow-lg shadow-rose-500/15 animate-pulse'
              : 'bg-slate-950/60 border-slate-800'
          }`}>
            <div>
              <span className="text-xs font-bold text-white block">2. Helmet Check</span>
              <span className="text-[10px] font-mono text-slate-400">YOLOv8 Stream</span>
            </div>
            <span className={`px-2 py-0.5 rounded-full text-[10px] font-bold font-mono uppercase ${
              deviceState.helmet_status === 'HELMET'
                ? 'bg-emerald-500/20 text-emerald-300 border border-emerald-500/50'
                : deviceState.helmet_status === 'NO_HELMET'
                ? 'bg-rose-500/20 text-rose-300 border border-rose-500/50'
                : 'bg-amber-500/20 text-amber-300 border border-amber-500/40'
            }`}>
              {deviceState.helmet_status === 'HELMET'
                ? 'Helmet Verified (Safe)'
                : deviceState.helmet_status === 'NO_HELMET'
                ? 'No Helmet (Denied)'
                : 'AI Scanning'}
            </span>
          </div>

          <div className="hidden lg:block text-slate-600 font-bold text-lg">→</div>

          {/* Node 3: Gate Action */}
          <div className={`flex-1 w-full p-4 rounded-xl border flex items-center justify-between lg:flex-col lg:text-center gap-2 transition-all ${
            deviceState.gate_state === 'OPEN'
              ? 'bg-emerald-950/40 border-emerald-500/60 shadow-lg shadow-emerald-500/15'
              : deviceState.helmet_status === 'NO_HELMET'
              ? 'bg-rose-950/40 border-rose-500/60 shadow-lg shadow-rose-500/15'
              : 'bg-slate-950/60 border-slate-800'
          }`}>
            <div>
              <span className="text-xs font-bold text-white block">3. Gate Action</span>
              <span className="text-[10px] font-mono text-slate-400">GPIO 18 Servo</span>
            </div>
            <span className={`px-2 py-0.5 rounded-full text-[10px] font-bold font-mono uppercase ${
              deviceState.gate_state === 'OPEN'
                ? 'bg-emerald-500/20 text-emerald-300 border border-emerald-500/50'
                : deviceState.helmet_status === 'NO_HELMET'
                ? 'bg-rose-500/20 text-rose-300 border border-rose-500/50'
                : 'bg-slate-800 text-slate-400'
            }`}>
              {deviceState.gate_state === 'OPEN'
                ? 'Gate OPEN (90°)'
                : deviceState.helmet_status === 'NO_HELMET'
                ? 'Locked & Alarm'
                : 'Gate Closed (0°)'}
            </span>
          </div>

          <div className="hidden lg:block text-slate-600 font-bold text-lg">→</div>

          {/* Node 4: Exit IR */}
          <div className={`flex-1 w-full p-4 rounded-xl border flex items-center justify-between lg:flex-col lg:text-center gap-2 transition-all ${
            deviceState.exit_ir
              ? 'bg-cyan-950/40 border-cyan-500/60 shadow-lg shadow-cyan-500/15'
              : 'bg-slate-950/60 border-slate-800'
          }`}>
            <div>
              <span className="text-xs font-bold text-white block">4. Exit IR Sensor</span>
              <span className="text-[10px] font-mono text-slate-400">GPIO 33</span>
            </div>
            <span className={`px-2 py-0.5 rounded-full text-[10px] font-bold font-mono uppercase ${
              deviceState.exit_ir
                ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/50'
                : 'bg-slate-800 text-slate-400'
            }`}>
              {deviceState.exit_ir ? 'Vehicle Passing' : 'Clear'}
            </span>
          </div>
        </div>
      </div>

      {/* 3. Dedicated Serial Monitor Messenger (Ported from SmartHelmet_ESP32/index.html) */}
      <div className="bg-gradient-to-br from-slate-900 to-slate-950 border border-cyan-500/40 rounded-3xl p-5 shadow-2xl space-y-4">
        <div className="flex items-center justify-between border-b border-slate-800 pb-3">
          <div className="flex items-center gap-2">
            <div className="p-2 bg-cyan-500/10 border border-cyan-500/30 rounded-xl text-cyan-400">
              <Send className="w-5 h-5" />
            </div>
            <div>
              <h3 className="text-base font-bold text-cyan-300 flex items-center gap-2">
                Send Message to ESP32 Serial Monitor
              </h3>
              <p className="text-xs text-slate-400">
                Prints directly to the physical ESP32 Hardware UART Serial Monitor (Baud: 115200)
              </p>
            </div>
          </div>
          <span className="text-xs font-mono text-slate-500">Baud: 115200</span>
        </div>

        <div className="flex gap-2">
          <input
            type="text"
            value={serialMessage}
            onChange={(e) => setSerialMessage(e.target.value)}
            onKeyDown={(e) => {
              if (e.key === 'Enter') handleSendSerial();
            }}
            placeholder="Type message to print on Arduino Serial Monitor (e.g. 'Driver Alert', 'Gate Open')..."
            className="flex-1 bg-black/60 border border-slate-700 rounded-xl px-4 py-3 text-sm text-white placeholder-slate-500 focus:outline-none focus:border-cyan-400 transition-colors"
          />
          <button
            onClick={() => handleSendSerial()}
            className="px-5 py-3 rounded-xl bg-cyan-600 hover:bg-cyan-500 font-bold text-sm text-white transition-all shadow-lg shadow-cyan-600/20 active:scale-95 flex items-center gap-2"
          >
            <Send className="w-4 h-4" /> Send to Serial
          </button>
        </div>

        {/* Preset Chips */}
        <div className="flex flex-wrap items-center gap-2 pt-1">
          <span className="text-[11px] font-bold text-slate-400 font-mono">QUICK PRESETS:</span>
          {[
            'HELMET ON - SAFE TO PROCEED',
            'VIOLATION: NO HELMET DETECTED',
            'MANUAL GATE OPEN COMMAND',
            'BUZZER ALERT TRIGGERED',
            'SYSTEM STATUS: HEALTHY'
          ].map((preset, idx) => (
            <button
              key={idx}
              onClick={() => handleSendSerial(preset)}
              className="px-3 py-1 rounded-full text-xs font-semibold bg-slate-800 hover:bg-slate-700 text-slate-300 border border-slate-700/80 transition-all hover:border-cyan-400 active:scale-95"
            >
              {preset}
            </button>
          ))}
        </div>

        {sentSerialBanner && (
          <div className="p-3 bg-emerald-950/40 border border-emerald-500/40 rounded-xl text-xs font-mono text-emerald-300 flex items-center justify-between">
            <span>{sentSerialBanner}</span>
            <button onClick={() => setSentSerialBanner('')} className="text-slate-400 hover:text-white font-bold ml-2">×</button>
          </div>
        )}
      </div>

      {/* 4. YOLOv8 Computer Vision Pipeline Details */}
      <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 shadow-2xl space-y-4">
        <div className="flex justify-between items-center border-b border-slate-800 pb-3">
          <h3 className="font-bold text-white flex items-center gap-2 text-base">
            <ShieldAlert className="w-5 h-5 text-cyan-400" /> YOLOv8 Computer Vision Pipeline Architecture
          </h3>
          <span className="text-xs px-3 py-1 rounded-full font-mono bg-emerald-500/10 border border-emerald-500/30 text-emerald-400">
            Live WebAssembly ONNX
          </span>
        </div>
        <div className="grid grid-cols-1 md:grid-cols-3 gap-4 text-xs font-mono">
          <div className="p-3.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <div className="text-cyan-400 font-bold mb-1">TENSOR INPUT</div>
            <div className="text-slate-300">1 x 3 x 640 x 640</div>
            <div className="text-slate-500 text-[11px] mt-0.5">Float32 normalized [0.0, 1.0]</div>
          </div>
          <div className="p-3.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <div className="text-emerald-400 font-bold mb-1">ANCHOR DETECTION</div>
            <div className="text-slate-300">8,400 Candidate Anchors</div>
            <div className="text-slate-500 text-[11px] mt-0.5">NMS IoU Filter Overlap: 0.45</div>
          </div>
          <div className="p-3.5 bg-slate-900/80 rounded-xl border border-slate-800">
            <div className="text-purple-400 font-bold mb-1">STREAMING PROTOCOL</div>
            <div className="text-slate-300">WebRTC UDP (&lt; 150ms)</div>
            <div className="text-slate-500 text-[11px] mt-0.5">WebSocket Canvas Fallback</div>
          </div>
        </div>
        <p className="text-xs text-slate-400 leading-relaxed pt-1">
          Camera frames are ingested at native 30 FPS over peer-to-peer WebRTC UDP. Each frame is processed in an in-browser WebAssembly ONNX worker running our custom-trained helmet classification model. Coordinates are dynamically letterbox-scaled to maintain exact alignment with the live video aspect ratio.
        </p>
      </div>
    </div>
  );

  return (
    <div className="min-h-screen bg-iotDark-900 text-slate-100 flex flex-col">
      {/* Top Navigation Bar */}
      <header className="bg-iotDark-800 border-b border-slate-800 px-6 py-4 flex flex-wrap items-center justify-between gap-4">
        <div className="flex items-center gap-3">
          <div className="p-2 bg-cyan-500/10 border border-cyan-500/30 rounded-xl text-cyan-400">
            <Radio className="w-6 h-6 animate-pulse" />
          </div>
          <div>
            <div className="text-xs uppercase tracking-widest font-mono text-cyan-400 font-bold">Cloud IoT Ecosystem</div>
            <h1 className="text-xl font-bold tracking-tight text-white flex items-center gap-2">
              OmniCloud ESP32 <span className="text-xs px-2 py-0.5 rounded-full bg-slate-800 border border-slate-700 font-mono text-slate-300">Supabase Realtime</span>
            </h1>
          </div>
        </div>

        {/* Global Connection Badges */}
        <div className="flex items-center gap-3 flex-wrap">
          <div className={`px-3 py-1.5 rounded-full text-xs font-bold font-mono flex items-center gap-2 border shadow-sm ${
            deviceState.online 
              ? 'bg-emerald-500/15 border-emerald-500/40 text-emerald-400 shadow-emerald-500/10' 
              : 'bg-red-500/15 border-red-500/40 text-red-400 shadow-red-500/10'
          }`}>
            <span className={`w-2.5 h-2.5 rounded-full ${deviceState.online ? 'bg-emerald-400 animate-ping' : 'bg-red-400'}`}></span>
            {deviceState.online ? 'ESP32 CONNECTED' : 'ESP32 OFFLINE'}
          </div>

          <div className="px-3 py-1.5 rounded-full text-xs font-mono bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5">
            <Wifi className="w-3.5 h-3.5 text-cyan-400" />
            <span>IP: {deviceState.ip_address || '172.23.174.184'}</span>
          </div>

          <div className="px-3 py-1.5 rounded-full text-xs font-mono bg-cyan-500/10 border border-cyan-500/30 text-cyan-300 flex items-center gap-1.5">
            <Clock className="w-3.5 h-3.5" />
            <span>Last Signal: {secondsAgo < 5 ? 'Active now' : `${secondsAgo}s ago`}</span>
          </div>
        </div>
      </header>

      {/* Live Connection Diagnostics Strip */}
      <div className={`px-6 py-2.5 text-xs font-mono flex flex-wrap items-center justify-between gap-3 border-b ${
        deviceState.online 
          ? 'bg-emerald-950/30 border-emerald-900/40 text-emerald-300' 
          : 'bg-amber-950/30 border-amber-900/40 text-amber-300'
      }`}>
        <div className="flex items-center gap-2">
          <Activity className="w-4 h-4 text-cyan-400" />
          <span>
            {deviceState.online 
              ? `Live stream connected to ESP32 on ${deviceState.ip_address || '172.23.174.184'} via Cloud Bridge & Supabase Realtime.` 
              : 'ESP32 is offline. Connect ESP32 or run cloud bridge to stream live telemetry.'}
          </span>
        </div>
        <button 
          onClick={pingLocalESP32}
          disabled={isPinging}
          className="px-2.5 py-1 bg-slate-800 hover:bg-slate-700 border border-slate-700 rounded-lg text-slate-200 transition-all flex items-center gap-1.5 active:scale-95"
        >
          <RefreshCw className={`w-3 h-3 ${isPinging ? 'animate-spin' : ''}`} />
          {isPinging ? 'Testing 172.23.174.184...' : 'Ping ESP32 (172.23.174.184)'}
        </button>
      </div>

      {/* Main Layout: Sidebar & Content Area */}
      <div className="flex-1 flex flex-col md:flex-row">
        {/* Navigation Sidebar */}
        <aside className="w-full md:w-64 bg-iotDark-800/80 border-r border-slate-800 p-4 flex flex-row md:flex-col gap-2 overflow-x-auto">
          {[
            { id: 'overview', label: 'System Overview', icon: Activity },
            { id: 'sensors', label: 'Sensor Telemetry', icon: Gauge },
            { id: 'control', label: 'Device Actuators', icon: Sliders },
            { id: 'gate', label: 'Automatic Gate', icon: DoorOpen },
            { id: 'helmet', label: 'Helmet AI Stream', icon: ShieldAlert },
            { id: 'logs', label: 'Cloud Audit Logs', icon: Database },
          ].map((tab) => {
            const Icon = tab.icon;
            const active = activeTab === tab.id;
            return (
              <button
                key={tab.id}
                onClick={() => setActiveTab(tab.id)}
                className={`flex items-center gap-3 px-4 py-3 rounded-xl text-sm font-semibold transition-all whitespace-nowrap ${
                  active 
                    ? 'bg-cyan-500/15 text-cyan-400 border border-cyan-500/30 shadow-lg shadow-cyan-500/5' 
                    : 'text-slate-400 hover:text-slate-200 hover:bg-slate-800/60'
                }`}
              >
                <Icon className={`w-4 h-4 ${active ? 'text-cyan-400' : 'text-slate-400'}`} />
                {tab.label}
              </button>
            );
          })}
        </aside>

        {/* Dynamic Page Views */}
        <main className="flex-1 p-4 md:p-6 max-w-[1600px] mx-auto w-full space-y-6">
          {/* Top 4 KPI Metrics */}
          <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
            {/* Gate KPI */}
            <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-5 relative overflow-hidden">
              <div className="text-xs font-bold uppercase tracking-wider text-slate-400 flex items-center justify-between">
                <span>Gate Servo</span>
                <DoorClosed className="w-4 h-4 text-cyan-400" />
              </div>
              <div className={`text-2xl font-extrabold mt-2 font-mono ${deviceState.gate_state === 'OPEN' ? 'text-cyan-400' : 'text-slate-200'}`}>
                {deviceState.gate_state}
              </div>
              <div className="text-xs text-slate-400 mt-1">
                Mode: {deviceState.auto_mode ? 'Automatic Flowchart' : 'Manual Override'}
              </div>
            </div>

            {/* Helmet Status KPI */}
            <div className={`bg-iotDark-800 border rounded-2xl p-5 relative overflow-hidden ${
              deviceState.helmet_status === 'HELMET' 
                ? 'border-emerald-500/40 shadow-lg shadow-emerald-500/10' 
                : deviceState.helmet_status === 'NO_HELMET' 
                ? 'border-red-500/40 shadow-lg shadow-red-500/10 animate-pulse' 
                : 'border-slate-800'
            }`}>
              <div className="text-xs font-bold uppercase tracking-wider text-slate-400 flex items-center justify-between">
                <span>Helmet AI Status</span>
                <ShieldAlert className={`w-4 h-4 ${deviceState.helmet_status === 'HELMET' ? 'text-emerald-400' : 'text-red-400'}`} />
              </div>
              <div className={`text-2xl font-extrabold mt-2 font-mono ${
                deviceState.helmet_status === 'HELMET' ? 'text-emerald-400' : deviceState.helmet_status === 'NO_HELMET' ? 'text-red-400' : 'text-amber-400'
              }`}>
                {deviceState.helmet_status === 'HELMET' ? 'VERIFIED SAFE' : deviceState.helmet_status === 'NO_HELMET' ? 'VIOLATION' : 'WAITING AI'}
              </div>
              <div className="text-xs text-slate-400 mt-1">
                Laptop Webcam Stream
              </div>
            </div>

            {/* Distance KPI */}
            <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-5 relative overflow-hidden">
              <div className="text-xs font-bold uppercase tracking-wider text-slate-400 flex items-center justify-between">
                <span>Ultrasonic Range</span>
                <Gauge className="w-4 h-4 text-cyan-400" />
              </div>
              <div className="text-2xl font-extrabold mt-2 font-mono text-cyan-400">
                {deviceState.distance_cm >= 0 ? `${deviceState.distance_cm} cm` : 'Clear / No Echo'}
              </div>
              <div className="text-xs text-slate-400 mt-1">
                Threshold: 30 cm Safe Zone
              </div>
            </div>

            {/* Buzzer / Alarm KPI */}
            <div className={`bg-iotDark-800 border rounded-2xl p-5 relative overflow-hidden ${
              deviceState.buzzer_state ? 'border-red-500/50 bg-red-950/20 shadow-lg shadow-red-500/15 animate-pulse' : 'border-slate-800'
            }`}>
              <div className="text-xs font-bold uppercase tracking-wider text-slate-400 flex items-center justify-between">
                <span>Audible Buzzer</span>
                {deviceState.buzzer_state ? <Bell className="w-4 h-4 text-red-400" /> : <BellOff className="w-4 h-4 text-slate-400" />}
              </div>
              <div className={`text-2xl font-extrabold mt-2 font-mono ${deviceState.buzzer_state ? 'text-red-400' : 'text-slate-300'}`}>
                {deviceState.buzzer_state ? 'ALARM ACTIVE' : 'MUTED / OFF'}
              </div>
              <div className="text-xs text-slate-400 mt-1">
                Hardware Pin: GPIO 19
              </div>
            </div>
          </div>

          {/* PERSISTENT CAMERA & SURVEILLANCE CONTAINER */}
          {/* Kept persistently mounted in the DOM across all tabs so the WebRTC video stream never drops or resets */}
          <div className={activeTab === 'overview' ? 'grid grid-cols-1 xl:grid-cols-12 gap-6 items-start' : (activeTab === 'helmet' ? 'block space-y-6' : 'hidden')}>
            <div className={activeTab === 'overview' ? 'xl:col-span-8 space-y-6' : 'space-y-6'}>
              {renderSurveillanceSection()}
            </div>

            {/* In overview mode: right column (4/12) is rendered */}
            {activeTab === 'overview' && (
              <div className="xl:col-span-4 space-y-6">
                {renderOverviewRightColumn()}
              </div>
            )}

            {/* In helmet mode: expanded Helmet AI Suite is rendered */}
            {activeTab === 'helmet' && renderHelmetAiSuite()}
          </div>

          {/* TAB 2: LIVE SENSOR MONITORING */}
          {activeTab === 'sensors' && (
            <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
              {/* Entry IR */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6">
                <div className="flex justify-between items-center mb-4">
                  <span className="font-bold text-slate-300">Entry IR Sensor (GPIO 32)</span>
                  <span className={`px-3 py-1 rounded-full text-xs font-bold font-mono ${deviceState.entry_ir ? 'bg-red-500/20 text-red-400 border border-red-500/30' : 'bg-emerald-500/20 text-emerald-400 border border-emerald-500/30'}`}>
                    {deviceState.entry_ir ? 'VEHICLE DETECTED' : 'CLEAR'}
                  </span>
                </div>
                <p className="text-xs text-slate-400">Positioned at entrance checkpoint to sense oncoming vehicles and trigger the automated flowchart check.</p>
              </div>

              {/* Exit IR */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6">
                <div className="flex justify-between items-center mb-4">
                  <span className="font-bold text-slate-300">Exit IR Sensor (GPIO 33)</span>
                  <span className={`px-3 py-1 rounded-full text-xs font-bold font-mono ${deviceState.exit_ir ? 'bg-cyan-500/20 text-cyan-400 border border-cyan-500/30' : 'bg-emerald-500/20 text-emerald-400 border border-emerald-500/30'}`}>
                    {deviceState.exit_ir ? 'VEHICLE PASSING' : 'CLEAR'}
                  </span>
                </div>
                <p className="text-xs text-slate-400">Monitors when the vehicle has safely cleared the gate threshold to trigger safe automatic closing.</p>
              </div>

              {/* Ultrasonic Details */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6">
                <div className="flex justify-between items-center mb-4">
                  <span className="font-bold text-slate-300">HC-SR04 Ultrasonic (Trig 5, Echo 17)</span>
                  <span className="text-cyan-400 font-mono font-bold text-lg">{deviceState.distance_cm} cm</span>
                </div>
                <div className="w-full bg-slate-900 rounded-full h-3 overflow-hidden border border-slate-700">
                  <div 
                    className="bg-cyan-500 h-full transition-all duration-300"
                    style={{ width: `${Math.min(100, Math.max(0, (deviceState.distance_cm / 150) * 100))}%` }}
                  />
                </div>
              </div>

              {/* LDR / Ambient Light */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6">
                <div className="flex justify-between items-center mb-4">
                  <span className="font-bold text-slate-300">LDR Photoresistor (GPIO 34 ADC)</span>
                  <span className="text-amber-400 font-mono font-bold text-lg">{deviceState.ldr_value}</span>
                </div>
                <p className="text-xs text-slate-400">Monitors ambient illumination for smart nighttime street lighting & gate illumination.</p>
              </div>
            </div>
          )}

          {/* TAB 3: COMPONENT CONTROLS */}
          {activeTab === 'control' && (
            <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
              {/* LCD 16x2 Display Remote Messaging */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6 space-y-4">
                <h3 className="font-bold text-white flex items-center gap-2">
                  <Cpu className="w-5 h-5 text-cyan-400" /> LCD 16x2 Display Messaging (I2C)
                </h3>
                <input
                  type="text"
                  value={lcdText}
                  onChange={(e) => setLcdText(e.target.value)}
                  placeholder="Enter message to display on LCD (e.g. 'WELCOME VISITOR')..."
                  className="w-full bg-slate-900 border border-slate-700 rounded-xl px-4 py-3 text-sm focus:outline-none focus:border-cyan-500"
                />
                <button
                  onClick={() => {
                    sendCommand('SET_LCD', { text: lcdText });
                    setLcdText('');
                  }}
                  className="w-full bg-cyan-600 hover:bg-cyan-500 text-white font-bold py-3 rounded-xl transition-all flex items-center justify-center gap-2"
                >
                  <Send className="w-4 h-4" /> Send Message to LCD
                </button>
              </div>

              {/* MG996R Servo Slider */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6 space-y-4">
                <div className="flex justify-between items-center">
                  <h3 className="font-bold text-white flex items-center gap-2">
                    <Sliders className="w-5 h-5 text-cyan-400" /> MG996R Servo Position (GPIO 18)
                  </h3>
                  <span className="font-mono text-cyan-400 font-bold">{servoAngle}°</span>
                </div>
                <input
                  type="range"
                  min="0"
                  max="180"
                  value={servoAngle}
                  onChange={(e) => setServoAngle(parseInt(e.target.value))}
                  className="w-full accent-cyan-500"
                />
                <button
                  onClick={() => sendCommand('SERVO_POS', { angle: servoAngle })}
                  className="w-full bg-slate-800 hover:bg-slate-700 border border-slate-700 text-white font-bold py-3 rounded-xl transition-all"
                >
                  Apply Angle ({servoAngle}°)
                </button>
              </div>

              {/* Buzzer Alarm Controller (GPIO 19) */}
              <div className={`border rounded-2xl p-6 space-y-4 transition-all ${
                deviceState.buzzer_state 
                  ? 'bg-red-950/20 border-red-500/50 shadow-lg shadow-red-500/10' 
                  : 'bg-iotDark-800 border-slate-800'
              }`}>
                <div className="flex justify-between items-center">
                  <h3 className="font-bold text-white flex items-center gap-2">
                    <Bell className={`w-5 h-5 ${deviceState.buzzer_state ? 'text-red-400 animate-bounce' : 'text-cyan-400'}`} /> 
                    Audible Alarm Buzzer (GPIO 19)
                  </h3>
                  <span className={`px-2.5 py-1 rounded-full text-xs font-mono font-bold border ${
                    deviceState.buzzer_state 
                      ? 'bg-red-500/20 border-red-500/40 text-red-300 animate-pulse' 
                      : 'bg-slate-800 border-slate-700 text-slate-400'
                  }`}>
                    {deviceState.buzzer_state ? 'SIREN ACTIVE' : 'MUTED / OFF'}
                  </span>
                </div>
                <p className="text-xs text-slate-400">
                  Sends direct 2.5 kHz hardware siren command to ESP32 Pin 19. Also auto-triggers on helmet violations.
                </p>
                <div className="grid grid-cols-2 gap-3">
                  <button
                    onClick={() => {
                      sendCommand('BUZZER_ON');
                      showToast('Buzzer Siren Activated!', 'danger');
                    }}
                    className={`py-3 rounded-xl font-bold text-sm transition-all flex items-center justify-center gap-2 ${
                      deviceState.buzzer_state 
                        ? 'bg-red-600 hover:bg-red-500 text-white shadow-lg shadow-red-600/30' 
                        : 'bg-slate-800 hover:bg-slate-700 text-slate-200 border border-slate-700'
                    }`}
                  >
                    <Bell className="w-4 h-4 text-red-400" /> Sound Alarm
                  </button>
                  <button
                    onClick={() => {
                      sendCommand('BUZZER_OFF');
                      showToast('Buzzer Silenced', 'info');
                    }}
                    className="py-3 rounded-xl bg-slate-800 hover:bg-slate-700 border border-slate-700 text-slate-300 font-bold text-sm transition-all flex items-center justify-center gap-2"
                  >
                    <BellOff className="w-4 h-4" /> Silence Buzzer
                  </button>
                </div>
              </div>

              {/* Status Warning LEDs Controller */}
              <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6 space-y-4">
                <h3 className="font-bold text-white flex items-center gap-2">
                  <Lightbulb className="w-5 h-5 text-amber-400" /> Physical Status Indicator LEDs
                </h3>
                <p className="text-xs text-slate-400">
                  Red LED (GPIO 23) indicates barrier lockdown / violation. Green LED (GPIO 22) indicates safety verified & access granted.
                </p>
                <div className="grid grid-cols-2 gap-3">
                  <button
                    onClick={() => sendCommand(deviceState.red_led_state ? 'RED_OFF' : 'RED_ON')}
                    className={`py-3 rounded-xl font-bold text-sm border transition-all ${
                      deviceState.red_led_state 
                        ? 'bg-red-600 text-white border-red-500 shadow-md shadow-red-600/20' 
                        : 'bg-slate-800 hover:bg-slate-700 text-slate-300 border-slate-700'
                    }`}
                  >
                    Red LED: {deviceState.red_led_state ? 'ON' : 'OFF'}
                  </button>
                  <button
                    onClick={() => sendCommand(deviceState.green_led_state ? 'GREEN_OFF' : 'GREEN_ON')}
                    className={`py-3 rounded-xl font-bold text-sm border transition-all ${
                      deviceState.green_led_state 
                        ? 'bg-emerald-600 text-white border-emerald-500 shadow-md shadow-emerald-600/20' 
                        : 'bg-slate-800 hover:bg-slate-700 text-slate-300 border-slate-700'
                    }`}
                  >
                    Green LED: {deviceState.green_led_state ? 'ON' : 'OFF'}
                  </button>
                </div>
              </div>
            </div>
          )}

          {/* TAB 4: AUTOMATIC GATE MANAGEMENT */}
          {activeTab === 'gate' && (
            <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6 space-y-6">
              <div className="flex justify-between items-center flex-wrap gap-4">
                <div>
                  <h2 className="text-lg font-bold text-white">Automated Barrier Gate Management</h2>
                  <p className="text-xs text-slate-400">Flowchart safety state machine runs autonomously on the ESP32.</p>
                </div>
                <button
                  onClick={() => sendCommand('SET_AUTO', { auto: !deviceState.auto_mode })}
                  className={`px-4 py-2 rounded-xl text-xs font-bold font-mono border ${
                    deviceState.auto_mode ? 'bg-cyan-500/10 text-cyan-400 border-cyan-500/30' : 'bg-amber-500/10 text-amber-400 border-amber-500/30'
                  }`}
                >
                  Mode: {deviceState.auto_mode ? 'AUTOMATIC FLOWCHART' : 'MANUAL OVERRIDE'}
                </button>
              </div>

              <div className="grid grid-cols-1 sm:grid-cols-2 gap-4">
                <button
                  onClick={() => sendCommand('OPEN_GATE')}
                  className="p-6 rounded-2xl bg-cyan-600 hover:bg-cyan-500 text-white font-bold text-lg flex flex-col items-center justify-center gap-2 transition-all shadow-lg shadow-cyan-600/20"
                >
                  <DoorOpen className="w-8 h-8" /> OPEN BARRIER
                </button>
                <button
                  onClick={() => sendCommand('CLOSE_GATE')}
                  className="p-6 rounded-2xl bg-slate-800 hover:bg-slate-700 border border-slate-700 text-slate-200 font-bold text-lg flex flex-col items-center justify-center gap-2 transition-all"
                >
                  <DoorClosed className="w-8 h-8" /> CLOSE BARRIER
                </button>
              </div>
            </div>
          )}

          {/* TAB 6: CLOUD AUDIT LOGS */}
          {activeTab === 'logs' && (
            <div className="bg-iotDark-800 border border-slate-800 rounded-2xl p-6">
              <h2 className="text-base font-bold text-white mb-4 flex items-center gap-2">
                <Database className="w-4 h-4 text-cyan-400" /> Supabase Realtime Audit & Event Log
              </h2>
              <div className="space-y-2 max-h-96 overflow-y-auto font-mono text-xs">
                {recentLogs.length === 0 ? (
                  <div className="text-slate-500 italic p-4 text-center">No recent cloud events recorded yet.</div>
                ) : (
                  recentLogs.map((log, idx) => (
                    <div key={idx} className="p-3 bg-slate-900 border border-slate-800 rounded-xl flex items-center justify-between gap-4">
                      <div>
                        <span className="text-cyan-400 font-bold mr-2">[{log.event_type}]</span>
                        <span className="text-slate-200">{log.message}</span>
                      </div>
                      <span className="text-slate-500 whitespace-nowrap">{new Date(log.created_at).toLocaleTimeString()}</span>
                    </div>
                  ))
                )}
              </div>
            </div>
          )}
        </main>
      </div>

      {/* Floating Toast Notification */}
      {toastMessage && (
        <div className={`fixed bottom-6 right-6 px-5 py-3 rounded-2xl text-sm font-bold shadow-2xl flex items-center gap-3 border z-50 animate-bounce ${
          toastMessage.type === 'danger'
            ? 'bg-red-950/90 border-red-500 text-red-200'
            : toastMessage.type === 'success'
            ? 'bg-emerald-950/90 border-emerald-500 text-emerald-200'
            : 'bg-slate-800 border-slate-700 text-white'
        }`}>
          <span>{toastMessage.msg}</span>
        </div>
      )}
    </div>
  );
}
