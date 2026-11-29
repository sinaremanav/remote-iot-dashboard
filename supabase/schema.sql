-- ==============================================================================
-- SUPABASE POSTGRESQL SCHEMA FOR REMOTE IOT DASHBOARD & ESP32
-- Features:
-- 1. Real-time Device State & Heartbeat (Single row per device with realtime broadcast)
-- 2. Commands Queue & Acknowledgment table
-- 3. Telemetry & Sensor History table for time-series charts (Recharts)
-- 4. Helmet Detection Events table (from Python Webcam AI)
-- 5. System Event Logs table
-- ==============================================================================

-- 1. Enable UUID Extension
CREATE EXTENSION IF NOT EXISTS "uuid-ossp";

-- 2. Table: device_state (Current live status of ESP32)
CREATE TABLE IF NOT EXISTS device_state (
    device_id TEXT PRIMARY KEY DEFAULT 'esp32_main',
    online BOOLEAN DEFAULT false,
    ip_address TEXT DEFAULT '',
    rssi INTEGER DEFAULT 0,
    uptime_seconds BIGINT DEFAULT 0,
    gate_state TEXT DEFAULT 'CLOSED', -- 'OPEN', 'CLOSED', 'OPENING', 'CLOSING'
    auto_mode BOOLEAN DEFAULT true,
    buzzer_state BOOLEAN DEFAULT false,
    relay_state BOOLEAN DEFAULT false,
    red_led_state BOOLEAN DEFAULT false,
    green_led_state BOOLEAN DEFAULT false,
    distance_cm NUMERIC(6, 2) DEFAULT -1.0,
    entry_ir BOOLEAN DEFAULT false,
    exit_ir BOOLEAN DEFAULT false,
    vehicle_at_entry BOOLEAN DEFAULT false,
    ldr_value INTEGER DEFAULT 0,
    lcd_message TEXT DEFAULT '',
    helmet_status TEXT DEFAULT 'WAITING', -- 'HELMET', 'NO_HELMET', 'WAITING'
    last_seen TIMESTAMP WITH TIME ZONE DEFAULT timezone('utc'::text, now()) NOT NULL
);

-- 3. Table: device_commands (Commands dispatched from Web/Backend to ESP32)
CREATE TABLE IF NOT EXISTS device_commands (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    device_id TEXT DEFAULT 'esp32_main',
    command TEXT NOT NULL,          -- 'OPEN_GATE', 'CLOSE_GATE', 'SET_AUTO', 'BUZZER_ON', 'BUZZER_OFF', 'RELAY_ON', 'RELAY_OFF', 'SET_LCD', 'SERVO_POS'
    payload JSONB DEFAULT '{}'::jsonb, -- e.g. {"angle": 90}, {"text": "Welcome"}
    status TEXT DEFAULT 'PENDING',  -- 'PENDING', 'EXECUTED', 'FAILED', 'EXPIRED'
    created_at TIMESTAMP WITH TIME ZONE DEFAULT timezone('utc'::text, now()) NOT NULL,
    executed_at TIMESTAMP WITH TIME ZONE,
    ack_message TEXT DEFAULT ''
);

-- 4. Table: sensor_telemetry (Historical telemetry logs for Recharts)
CREATE TABLE IF NOT EXISTS sensor_telemetry (
    id BIGSERIAL PRIMARY KEY,
    device_id TEXT DEFAULT 'esp32_main',
    distance_cm NUMERIC(6, 2),
    entry_ir BOOLEAN,
    exit_ir BOOLEAN,
    ldr_value INTEGER,
    gate_state TEXT,
    buzzer_state BOOLEAN,
    recorded_at TIMESTAMP WITH TIME ZONE DEFAULT timezone('utc'::text, now()) NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_telemetry_recorded_at ON sensor_telemetry (recorded_at DESC);

-- 5. Table: helmet_detections (AI detection events from laptop webcam Python script)
CREATE TABLE IF NOT EXISTS helmet_detections (
    id BIGSERIAL PRIMARY KEY,
    device_id TEXT DEFAULT 'esp32_main',
    helmet_detected BOOLEAN NOT NULL,
    riders_count INTEGER DEFAULT 1,
    confidence NUMERIC(4, 3) DEFAULT 0.000,
    status TEXT NOT NULL,           -- 'SAFE', 'VIOLATION'
    snapshot_url TEXT DEFAULT '',
    detected_at TIMESTAMP WITH TIME ZONE DEFAULT timezone('utc'::text, now()) NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_helmet_detected_at ON helmet_detections (detected_at DESC);

-- 6. Table: system_logs (Audit and event activity history)
CREATE TABLE IF NOT EXISTS system_logs (
    id BIGSERIAL PRIMARY KEY,
    device_id TEXT DEFAULT 'esp32_main',
    event_type TEXT NOT NULL,       -- 'GATE_EVENT', 'HELMET_EVENT', 'COMMAND_EVENT', 'SYSTEM_EVENT', 'SECURITY_ALERT'
    severity TEXT DEFAULT 'INFO',   -- 'INFO', 'WARNING', 'CRITICAL'
    message TEXT NOT NULL,
    metadata JSONB DEFAULT '{}'::jsonb,
    created_at TIMESTAMP WITH TIME ZONE DEFAULT timezone('utc'::text, now()) NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_system_logs_created_at ON system_logs (created_at DESC);

-- 7. Insert Initial Device State row
INSERT INTO device_state (device_id, online, gate_state, auto_mode)
VALUES ('esp32_main', false, 'CLOSED', true)
ON CONFLICT (device_id) DO NOTHING;

-- 8. Enable Realtime Publications for Supabase Realtime Channels
-- This allows instant WebSocket updates to the React dashboard (< 100ms)
ALTER PUBLICATION supabase_realtime ADD TABLE device_state;
ALTER PUBLICATION supabase_realtime ADD TABLE device_commands;
ALTER PUBLICATION supabase_realtime ADD TABLE helmet_detections;
ALTER PUBLICATION supabase_realtime ADD TABLE system_logs;

-- 9. Row Level Security (RLS) policies
ALTER TABLE device_state ENABLE ROW LEVEL SECURITY;
ALTER TABLE device_commands ENABLE ROW LEVEL SECURITY;
ALTER TABLE sensor_telemetry ENABLE ROW LEVEL SECURITY;
ALTER TABLE helmet_detections ENABLE ROW LEVEL SECURITY;
ALTER TABLE system_logs ENABLE ROW LEVEL SECURITY;

-- Allow Public/Anon access with valid API key (Can be restricted to Authenticated users in production)
CREATE POLICY "Allow public read on device_state" ON device_state FOR SELECT USING (true);
CREATE POLICY "Allow public update on device_state" ON device_state FOR UPDATE USING (true);

CREATE POLICY "Allow public read on device_commands" ON device_commands FOR SELECT USING (true);
CREATE POLICY "Allow public insert on device_commands" ON device_commands FOR INSERT WITH CHECK (true);
CREATE POLICY "Allow public update on device_commands" ON device_commands FOR UPDATE USING (true);

CREATE POLICY "Allow public read on sensor_telemetry" ON sensor_telemetry FOR SELECT USING (true);
CREATE POLICY "Allow public insert on sensor_telemetry" ON sensor_telemetry FOR INSERT WITH CHECK (true);

CREATE POLICY "Allow public read on helmet_detections" ON helmet_detections FOR SELECT USING (true);
CREATE POLICY "Allow public insert on helmet_detections" ON helmet_detections FOR INSERT WITH CHECK (true);

CREATE POLICY "Allow public read on system_logs" ON system_logs FOR SELECT USING (true);
CREATE POLICY "Allow public insert on system_logs" ON system_logs FOR INSERT WITH CHECK (true);
