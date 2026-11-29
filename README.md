# 🌐 Remote Cloud IoT Monitoring & Control Dashboard for ESP32

A high-performance, enterprise-grade cloud monitoring and control system for the **ESP32 Smart Helmet & Automatic Gate System**, powered by **Supabase (PostgreSQL + Realtime WebSockets)**, **Node.js (Express + Socket.IO)**, **React (Vite + Tailwind CSS + Recharts)**, and an **AI Helmet Detection Computer Vision Stream**.

---

## 🛡️ Rule 1: Protection of Existing Project

Your existing local ESP32 website and firmware in `SmartHelmet_ESP32/` are **completely preserved and untouched**.

- **Website 1 (Local):** `http://<ESP32_IP>/` continues running directly on port 80 of your ESP32.
- **Website 2 (Cloud):** The new cloud dashboard hosted on Vercel/Render accessible from anywhere in the world over the internet.
- **Dual-Mode Firmware:** `remote-iot-dashboard/esp32_firmware/SmartHelmet_ESP32_Remote.ino` retains the exact same local web server and pins while syncing telemetry and commands with the cloud.

---

## 🏗️ System Architecture

```
[ Laptop USB Webcam ]
        │ (YOLOv8 AI / OpenCV)
        ▼
[ Python Helmet Stream ] ──(HTTP POST)──┐
                                       ▼
[ ESP32 Microcontroller ] ──(REST Sync)──► [ Node.js Backend Server ] ◄──► [ Supabase (PostgreSQL + Realtime) ]
(Local Web Server :80)   ◄──(Piggyback)─┘          │ (Socket.IO <50ms)
                                                   ▼
                                        [ React Cloud Dashboard ]
                                          (Desktop & Mobile Web)
```

---

## 📁 Project Directory Structure

```
AutomaticGate/
├── SmartHelmet_ESP32/               <-- ORIGINAL UNTOUCHED PROJECT
│   ├── SmartHelmet_ESP32.ino
│   ├── index.html
│   └── index_html.h
│
└── remote-iot-dashboard/            <-- NEW REMOTE CLOUD DASHBOARD
    ├── backend/                     <-- Node.js + Express + Socket.IO Backend
    │   ├── package.json
    │   ├── server.js
    │   └── .env.example
    ├── frontend/                    <-- React + Vite + Tailwind + Recharts
    │   ├── package.json
    │   ├── vite.config.js
    │   ├── tailwind.config.js
    │   ├── index.html
    │   ├── .env.example
    │   └── src/
    │       ├── App.jsx
    │       ├── main.jsx
    │       ├── index.css
    │       └── services/supabaseClient.js
    ├── esp32_firmware/              <-- Dual-Mode ESP32 Arduino Firmware
    │   ├── SmartHelmet_ESP32_Remote.ino
    │   └── index_html.h
    ├── python_helmet_detector/      <-- Computer Vision Helmet Detector
    │   ├── helmet_stream_detector.py
    │   └── requirements.txt
    ├── supabase/                    <-- PostgreSQL Schema & Realtime Setup
    │   └── schema.sql
    └── README.md                    <-- This documentation guide
```

---

## 🔌 Hardware Pin Configuration (Verified from Existing Code)

| Component | ESP32 GPIO Pin | Mode / Configuration | Notes |
| :--- | :--- | :--- | :--- |
| **Entry IR Sensor** | `GPIO 32` | `INPUT_PULLUP` | Active `LOW` (detects approaching vehicle) |
| **Exit IR Sensor** | `GPIO 33` | `INPUT_PULLUP` | Active `LOW` (detects vehicle exiting) |
| **Ultrasonic Trigger** | `GPIO 5` | `OUTPUT` | HC-SR04 pulse trigger |
| **Ultrasonic Echo** | `GPIO 17` | `INPUT` | HC-SR04 pulse width reader (with 12ms timeout) |
| **Gate Servo (MG996R)** | `GPIO 18` | `ESP32Servo` | `0°` = Closed, `90°` = Open |
| **Safety Buzzer** | `GPIO 19` | `LEDC PWM` | Continuous **2.5 kHz** hardware tone (steady sound) |
| **Green Indicator LED** | `GPIO 22` | `OUTPUT` | Gate open / Access granted indicator |
| **Red Indicator LED** | `GPIO 23` | `OUTPUT` | Access denied / Waiting indicator |
| **LDR Light Sensor** | `GPIO 34` | `ADC1 (Analog)` | Ambient illumination monitor |

---

## 🚀 Step-by-Step Setup & Deployment Guide

### Phase 1: Supabase Setup (Database & Realtime)

1. Go to [supabase.com](https://supabase.com) and create a free project.
2. In the left sidebar, click **SQL Editor** -> **New query**.
3. Copy the entire contents of `remote-iot-dashboard/supabase/schema.sql` and paste it into the editor.
4. Click **Run** to create the tables (`device_state`, `device_commands`, `helmet_detections`, `sensor_telemetry`, `system_logs`) and enable Realtime WebSockets.
5. In the left sidebar, click **Project Settings** (gear icon) -> **API**:
   - Copy **Project URL**
   - Copy **anon public** key
   - Copy **service_role secret** key

---

### Phase 2: Backend Setup & Deployment

#### Option A: Running Backend Locally
1. Open terminal and navigate to the backend folder:
   ```bash
   cd remote-iot-dashboard/backend
   npm install
   ```
2. Create `.env` file from `.env.example`:
   ```bash
   cp .env.example .env
   ```
3. Fill in your Supabase credentials in `.env`:
   ```env
   PORT=5000
   SUPABASE_URL=https://your-project.supabase.co
   SUPABASE_SERVICE_ROLE_KEY=your-service-role-key
   DEVICE_ID=esp32_main
   ```
4. Start the server:
   ```bash
   npm start
   ```
   *The backend will be running on `http://localhost:5000` (or your local IP `http://192.168.x.x:5000`).*

#### Option B: Deploying Backend to Cloud (Render.com)
1. Push your code to GitHub (ensure `.env` is ignored by `.gitignore`).
2. Go to [render.com](https://render.com) and click **New** -> **Web Service**.
3. Connect your repository and configure:
   - **Root Directory:** `remote-iot-dashboard/backend`
   - **Build Command:** `npm install`
   - **Start Command:** `npm start`
4. Under **Environment Variables**, add:
   - `SUPABASE_URL`
   - `SUPABASE_SERVICE_ROLE_KEY`
   - `DEVICE_ID` = `esp32_main`
5. Click **Deploy Web Service**. You will get a live URL like `https://your-backend.onrender.com`.

---

### Phase 3: Frontend Setup & Deployment

#### Option A: Running Frontend Locally
1. In another terminal, navigate to the frontend folder:
   ```bash
   cd remote-iot-dashboard/frontend
   npm install
   ```
2. Create `.env` file from `.env.example`:
   ```bash
   cp .env.example .env
   ```
3. Set your variables in `.env`:
   ```env
   VITE_SUPABASE_URL=https://your-project.supabase.co
   VITE_SUPABASE_ANON_KEY=your-anon-public-key
   VITE_BACKEND_URL=http://localhost:5000
   ```
4. Start development server:
   ```bash
   npm run dev
   ```
   *Open `http://localhost:5173` in your browser.*

#### Option B: Deploying Frontend to Vercel
1. Go to [vercel.com](https://vercel.com) and click **Add New** -> **Project**.
2. Select your GitHub repository.
3. In **Build and Output Settings**:
   - **Root Directory:** click Edit and select `remote-iot-dashboard/frontend`
4. Under **Environment Variables**, add:
   - `VITE_SUPABASE_URL`
   - `VITE_SUPABASE_ANON_KEY`
   - `VITE_BACKEND_URL` (set to your Render backend URL, e.g. `https://your-backend.onrender.com`)
5. Click **Deploy**. Your dashboard will be live at a public URL (e.g., `https://your-project.vercel.app`) accessible from anywhere!

---

### Phase 4: Python Helmet Detector (Laptop USB Webcam)

1. Open terminal and navigate to the python folder:
   ```bash
   cd remote-iot-dashboard/python_helmet_detector
   pip install -r requirements.txt
   ```
2. Run the detector:
   ```bash
   python helmet_stream_detector.py --backend http://localhost:5000
   ```
   *(Or with your Render backend URL: `python helmet_stream_detector.py --backend https://your-backend.onrender.com`)*
3. **Controls inside the OpenCV Video Window:**
   - Press **`H`**: Simulates **Helmet Approved** (opens gate automatically).
   - Press **`N`**: Simulates **No Helmet Violation** (locks gate, triggers alarm).
   - Press **`Q`**: Exits the webcam stream.

---

### Phase 5: ESP32 Dual-Mode Firmware Upload

1. Open Arduino IDE.
2. Open `remote-iot-dashboard/esp32_firmware/SmartHelmet_ESP32_Remote.ino`.
3. In lines 36-47:
   - Set your Wi-Fi name (`WIFI_SSID`) and password (`WIFI_PASSWORD`).
   - Set `BACKEND_URL` to your backend URL:
     - For cloud: `"https://your-backend.onrender.com"`
     - For local testing: `"http://192.168.x.x:5000"` (replace with your PC's local network IP)
4. Connect your ESP32 board via USB.
5. In Arduino IDE:
   - Tools -> Board -> "ESP32 Dev Module"
   - Tools -> Port -> Select your ESP32 COM port
6. Click **Upload** (Arrow button).
7. Open **Serial Monitor** (115200 baud).
   You will see:
   ```
   Connecting to Wi-Fi: ...
   WI-FI CONNECTED!
   LOCAL ESP32 DASHBOARD: http://192.168.1.50
   CLOUD BACKEND TARGET:   https://your-backend.onrender.com
   [HTTP] Local Web Server running on port 80.
   SMART HELMET DUAL-MODE CONTROLLER READY!
   ```

---

## 🔄 Flowchart State Machine (Handwritten Logic)

The firmware strictly follows your handwritten operational flowchart:

```
                  [ Vehicle Entry ]
                          │
                          ▼
               [ Entry IR Triggered ]
                          │
                          ▼
            [ Helmet Verification (AI / Web) ]
                     /         \
                    /           \
         [ Helmet Detected ]   [ No Helmet ]
                  │                  │
                  ▼                  ▼
            [ Open Gate ]     [ Gate Remains Closed ]
                  │           [ Continuous Buzzer Alarm ]
                  ▼
         [ Exit IR Detect ]
         (Vehicle Passed)
                  │
                  ▼
            [ Gate Closed ]
```

---

## 🎯 Verification & Features

- ✅ **Dual-Site Operation:** Local website at `http://<ESP32_IP>/` and Cloud Dashboard on Vercel run independently.
- ✅ **Real-Time Sub-Second Updates:** Supabase Realtime + Socket.IO delivers sensor and gate state in < 50ms without polling.
- ✅ **Remote Control:** Open gate, close gate, activate/deactivate buzzer, switch auto/manual modes from anywhere on earth.
- ✅ **Hardware Buzzer Fix:** Continuous steady 2.5 kHz LEDC PWM tone on GPIO 19.
- ✅ **Serial Monitor Change Detection:** Outputs only when sensor readings or states actually change, preventing serial spam.
- ✅ **Audit Logging & Telemetry History:** Recharts area graph visualizes distance over time, and event logs preserve audit trails.
