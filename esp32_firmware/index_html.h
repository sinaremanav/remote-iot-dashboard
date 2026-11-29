#ifndef INDEX_HTML_H
#define INDEX_HTML_H

#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en">

<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
    <meta name="theme-color" content="#080d1a">
    <title>Smart Helmet & Automatic Gate | Real-Time AI Surveillance</title>
    <!-- WebRTC Signaling & Real-time Sockets -->
    <script src="https://cdn.socket.io/4.8.1/socket.io.min.js"></script>
    <!-- ONNX Runtime Web for Local Browser AI Helmet Inference -->
    <script src="https://cdn.jsdelivr.net/npm/onnxruntime-web@1.19.2/dist/ort.min.js"></script>

    <style>
        :root {
            --bg-base: #070b14;
            --bg-panel: #0f172a;
            --bg-panel-hover: #162238;
            --border: #1e293b;
            --border-highlight: #334155;
            --text-main: #f8fafc;
            --text-muted: #94a3b8;
            --cyan: #38bdf8;
            --cyan-glow: rgba(56, 189, 248, 0.2);
            --green: #10b981;
            --green-glow: rgba(16, 185, 129, 0.25);
            --green-dark: #064e3b;
            --red: #ef4444;
            --red-glow: rgba(239, 68, 68, 0.3);
            --red-dark: #7f1d1d;
            --amber: #f59e0b;
            --purple: #a855f7;
            --radius-lg: 16px;
            --radius-md: 10px;
            --radius-sm: 6px;
            --font: system-ui, -apple-system, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
            --font-mono: 'JetBrains Mono', Consolas, 'SF Mono', monospace;
        }

        * {
            box-sizing: border-box;
            margin: 0;
            padding: 0;
        }

        body {
            background-color: var(--bg-base);
            background-image:
                radial-gradient(ellipse at 15% 0%, rgba(56, 189, 248, 0.12), transparent 45%),
                radial-gradient(ellipse at 85% 10%, rgba(168, 85, 247, 0.08), transparent 40%);
            color: var(--text-main);
            font-family: var(--font);
            line-height: 1.5;
            -webkit-font-smoothing: antialiased;
            overflow-x: hidden;
            min-height: 100vh;
        }

        .wrap {
            max-width: 1480px;
            margin: 0 auto;
            padding: 20px;
        }

        /* Top Header */
        .top-nav {
            display: flex;
            justify-content: space-between;
            align-items: center;
            gap: 15px;
            margin-bottom: 20px;
            flex-wrap: wrap;
        }

        .brand-group {
            display: flex;
            flex-direction: column;
        }

        .eyebrow {
            color: var(--cyan);
            font-size: 11px;
            letter-spacing: 2.5px;
            font-weight: 800;
            text-transform: uppercase;
        }

        .brand-title {
            font-size: 22px;
            font-weight: 800;
            letter-spacing: -0.5px;
            display: flex;
            align-items: center;
            gap: 8px;
        }

        .top-badges {
            display: flex;
            align-items: center;
            gap: 8px;
            flex-wrap: wrap;
        }

        .badge {
            border-radius: 9999px;
            padding: 6px 13px;
            font-size: 12px;
            font-weight: 700;
            display: inline-flex;
            align-items: center;
            gap: 6px;
            border: 1px solid transparent;
        }

        .badge-green {
            background: rgba(16, 185, 129, 0.15);
            border-color: rgba(16, 185, 129, 0.35);
            color: var(--green);
        }

        .badge-red {
            background: rgba(239, 68, 68, 0.15);
            border-color: rgba(239, 68, 68, 0.35);
            color: var(--red);
        }

        .badge-amber {
            background: rgba(245, 158, 11, 0.15);
            border-color: rgba(245, 158, 11, 0.35);
            color: var(--amber);
        }

        .badge-cyan {
            background: rgba(56, 189, 248, 0.15);
            border-color: rgba(56, 189, 248, 0.35);
            color: var(--cyan);
        }

        /* Top 4 Metrics Grid */
        .metrics-grid {
            display: grid;
            grid-template-columns: repeat(4, 1fr);
            gap: 14px;
            margin-bottom: 20px;
        }

        /* Handwritten Flowchart Execution Pipeline Visualizer */
        .flowchart-pipeline {
            background: var(--bg-panel);
            border: 1px solid var(--border);
            border-radius: var(--radius-lg);
            padding: 14px 18px;
            margin-bottom: 20px;
            display: flex;
            align-items: center;
            justify-content: space-between;
            gap: 10px;
            flex-wrap: wrap;
        }

        .pipeline-title {
            font-size: 11px;
            font-weight: 800;
            color: var(--cyan);
            letter-spacing: 1.5px;
            text-transform: uppercase;
            display: flex;
            align-items: center;
            gap: 6px;
        }

        .flow-steps-container {
            display: flex;
            align-items: center;
            gap: 8px;
            flex-wrap: wrap;
        }

        .flow-node {
            display: flex;
            align-items: center;
            gap: 6px;
            background: #090e1a;
            border: 1px solid var(--border);
            border-radius: 9999px;
            padding: 5px 12px;
            font-size: 11px;
            font-weight: 700;
            color: var(--text-muted);
            transition: all 0.2s ease;
        }

        .flow-node.active-step {
            background: rgba(56, 189, 248, 0.15);
            border-color: var(--cyan);
            color: var(--cyan);
            box-shadow: 0 0 12px var(--cyan-glow);
        }

        .flow-node.active-success {
            background: rgba(16, 185, 129, 0.15);
            border-color: var(--green);
            color: var(--green);
            box-shadow: 0 0 12px var(--green-glow);
        }

        .flow-node.active-denied {
            background: rgba(239, 68, 68, 0.15);
            border-color: var(--red);
            color: var(--red);
            box-shadow: 0 0 12px var(--red-glow);
        }

        .flow-arrow {
            color: var(--border-highlight);
            font-size: 12px;
            font-weight: 800;
        }

        /* Fullscreen Alert Popup Modal for NO HELMET VIOLATION */
        .modal-backdrop {
            position: fixed;
            top: 0;
            left: 0;
            right: 0;
            bottom: 0;
            background: rgba(0, 0, 0, 0.82);
            backdrop-filter: blur(8px);
            z-index: 9999;
            display: flex;
            align-items: center;
            justify-content: center;
            padding: 20px;
            opacity: 0;
            pointer-events: none;
            transition: opacity 0.25s ease;
        }

        .modal-backdrop.show {
            opacity: 1;
            pointer-events: auto;
        }

        .alert-modal-card {
            background: linear-gradient(145deg, #1f0b0b, #0f0505);
            border: 2px solid #ef4444;
            box-shadow: 0 0 40px rgba(239, 68, 68, 0.5), inset 0 0 20px rgba(239, 68, 68, 0.2);
            border-radius: var(--radius-lg);
            width: 100%;
            max-width: 500px;
            padding: 28px;
            text-align: center;
            animation: modal-shake 0.4s ease;
        }

        @keyframes modal-shake {
            0%, 100% { transform: scale(1); }
            20% { transform: scale(1.03) rotate(-1deg); }
            40% { transform: scale(1.03) rotate(1deg); }
            60% { transform: scale(1.02) rotate(-0.5deg); }
            80% { transform: scale(1.01) rotate(0.5deg); }
        }

        .alert-modal-icon {
            font-size: 56px;
            line-height: 1;
            margin-bottom: 12px;
            animation: pulse-icon 1s infinite alternate;
        }

        @keyframes pulse-icon {
            from { transform: scale(0.9); }
            to { transform: scale(1.1); }
        }

        .alert-modal-title {
            color: #ef4444;
            font-size: 24px;
            font-weight: 800;
            letter-spacing: -0.5px;
            margin-bottom: 8px;
            text-transform: uppercase;
        }

        .alert-modal-desc {
            color: var(--text-main);
            font-size: 14px;
            line-height: 1.6;
            margin-bottom: 22px;
        }

        .alert-modal-actions {
            display: flex;
            gap: 12px;
            justify-content: center;
            flex-wrap: wrap;
        }

        .metric-card {
            background: var(--bg-panel);
            border: 1px solid var(--border);
            border-radius: var(--radius-lg);
            padding: 16px;
            display: flex;
            flex-direction: column;
            justify-content: space-between;
            transition: transform 0.15s, border-color 0.15s;
            position: relative;
            overflow: hidden;
        }

        .metric-card:hover {
            border-color: var(--border-highlight);
            transform: translateY(-1px);
        }

        .metric-label {
            font-size: 12px;
            font-weight: 700;
            color: var(--text-muted);
            text-transform: uppercase;
            letter-spacing: 0.5px;
            display: flex;
            align-items: center;
            gap: 6px;
        }

        .metric-value {
            font-size: 20px;
            font-weight: 800;
            margin: 8px 0 4px;
            letter-spacing: -0.5px;
            display: flex;
            align-items: center;
            gap: 6px;
        }

        .metric-sub {
            font-size: 11px;
            color: var(--text-muted);
        }

        /* Dynamic Helmet Status Colors */
        .helmet-safe {
            border-color: rgba(16, 185, 129, 0.6) !important;
            box-shadow: 0 0 16px var(--green-glow);
        }

        .helmet-safe .metric-value {
            color: var(--green);
        }

        .helmet-violation {
            border-color: rgba(239, 68, 68, 0.7) !important;
            box-shadow: 0 0 16px var(--red-glow);
            animation: pulse-border 1.5s infinite;
        }

        .helmet-violation .metric-value {
            color: var(--red);
        }

        @keyframes pulse-border {
            0%, 100% { border-color: rgba(239, 68, 68, 0.7); }
            50% { border-color: rgba(239, 68, 68, 0.25); }
        }

        /* Main 2-Column Content Layout - Massive Space for Video Stream */
        .content-layout {
            display: grid;
            grid-template-columns: 2.2fr 1fr;
            gap: 22px;
            margin-bottom: 24px;
            align-items: start;
        }

        .panel {
            background: var(--bg-panel);
            border: 1px solid var(--border);
            border-radius: var(--radius-lg);
            padding: 22px;
            margin-bottom: 22px;
        }

        .camera-panel {
            padding: 24px;
            border-color: rgba(56, 189, 248, 0.25);
            box-shadow: 0 8px 32px rgba(0, 0, 0, 0.45);
        }

        .panel-header {
            display: flex;
            justify-content: space-between;
            align-items: center;
            margin-bottom: 16px;
            flex-wrap: wrap;
            gap: 10px;
        }

        .panel-title {
            font-size: 18px;
            font-weight: 800;
            display: flex;
            align-items: center;
            gap: 8px;
            margin: 0;
        }

        /* Pure Camera Footage Viewport - Matches Original Website */
        .footage-container {
            width: 100%;
            background: #000;
            border: 1px solid var(--border-highlight);
            border-radius: var(--radius-md);
            overflow: hidden;
            position: relative;
            aspect-ratio: 16/9;
            min-height: 480px;
            max-height: 720px;
            display: flex;
            align-items: center;
            justify-content: center;
            box-shadow: 0 8px 30px rgba(0, 0, 0, 0.65);
        }

        /* Fullscreen styles for the footage container */
        .footage-container:fullscreen,
        .footage-container:-webkit-full-screen {
            width: 100vw !important;
            height: 100vh !important;
            max-height: none !important;
            min-height: none !important;
            border-radius: 0 !important;
            border: none !important;
            background: #000 !important;
            aspect-ratio: auto !important;
        }

        /* Video element: object-fit: contain ensures 100% full uncropped image just like original website */
        #liveVideo {
            width: 100%;
            height: 100%;
            object-fit: contain;
            display: block;
            background: #000;
        }

        /* Canvas fallback: object-fit: contain ensures 100% full uncropped image */
        #liveCanvas {
            position: absolute;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            object-fit: contain;
            display: none;
            background: #000;
        }

        /* AI Bounding Box Overlay Canvas: matches footage viewport */
        #aiOverlay {
            position: absolute;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            pointer-events: none;
            z-index: 5;
        }

        /* Connecting / Loading Overlay */
        .connecting-overlay {
            position: absolute;
            top: 0;
            left: 0;
            right: 0;
            bottom: 0;
            background: rgba(7, 11, 20, 0.88);
            backdrop-filter: blur(4px);
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            gap: 12px;
            z-index: 8;
            color: var(--text-main);
            text-align: center;
            padding: 20px;
        }

        .spinner {
            width: 36px;
            height: 36px;
            border: 3px solid rgba(56, 189, 248, 0.2);
            border-top-color: var(--cyan);
            border-radius: 50%;
            animation: spin 0.8s linear infinite;
        }

        @keyframes spin {
            to { transform: rotate(360deg); }
        }

        /* Camera Viewport Floating Overlays */
        .footage-overlay-top {
            position: absolute;
            top: 10px;
            left: 10px;
            right: 10px;
            display: flex;
            justify-content: space-between;
            align-items: center;
            pointer-events: none;
            z-index: 10;
        }

        .live-chip {
            background: rgba(0, 0, 0, 0.75);
            backdrop-filter: blur(4px);
            border: 1px solid rgba(255, 255, 255, 0.15);
            color: #fff;
            padding: 4px 10px;
            border-radius: 9999px;
            font-size: 11px;
            font-weight: 700;
            display: inline-flex;
            align-items: center;
            gap: 6px;
        }

        .live-dot {
            width: 8px;
            height: 8px;
            background: #ef4444;
            border-radius: 50%;
            animation: pulse-dot 1s infinite alternate;
        }

        @keyframes pulse-dot {
            from { opacity: 0.4; transform: scale(0.8); }
            to { opacity: 1; transform: scale(1.1); }
        }

        .helmet-live-badge {
            background: rgba(0, 0, 0, 0.8);
            backdrop-filter: blur(4px);
            padding: 4px 12px;
            border-radius: 9999px;
            font-size: 11px;
            font-weight: 800;
            letter-spacing: 0.5px;
            border: 1px solid var(--border);
            text-transform: uppercase;
        }

        /* AI Safety Inspection Bar (Directly below video) */
        .ai-inspection-bar {
            background: #0b1322;
            border: 1px solid var(--border);
            border-radius: var(--radius-md);
            padding: 12px 16px;
            margin-top: 12px;
            display: flex;
            flex-direction: column;
            gap: 12px;
        }

        .ai-inspection-header {
            display: flex;
            justify-content: space-between;
            align-items: center;
            flex-wrap: wrap;
            gap: 10px;
        }

        .ai-stats-row {
            display: grid;
            grid-template-columns: repeat(4, 1fr);
            gap: 10px;
        }

        .ai-stat-box {
            background: var(--bg-panel);
            border: 1px solid var(--border);
            border-radius: var(--radius-sm);
            padding: 8px 12px;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            text-align: center;
        }

        .ai-stat-label {
            font-size: 11px;
            font-weight: 700;
            color: var(--text-muted);
            letter-spacing: 0.5px;
            text-transform: uppercase;
        }

        .ai-stat-value {
            font-size: 20px;
            font-weight: 800;
            font-family: var(--font-mono);
            margin-top: 2px;
        }

        .stat-green {
            color: #10b981;
        }

        .stat-red {
            color: #ef4444;
        }

        .stat-amber {
            color: #f59e0b;
        }

        /* Two Prominent Action Options below video */
        .ai-actions-row {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 12px;
            margin-top: 4px;
        }

        .btn-ai-action {
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            padding: 12px 14px;
            border-radius: var(--radius-md);
            font-size: 14px;
            font-weight: 800;
            cursor: pointer;
            transition: all 0.15s;
            text-align: center;
            border: 1px solid transparent;
            user-select: none;
            text-decoration: none;
            gap: 4px;
        }

        .btn-ai-action:active {
            transform: scale(0.98);
        }

        .btn-ai-action.action-helmet {
            background: rgba(16, 185, 129, 0.15);
            border-color: rgba(16, 185, 129, 0.4);
            color: #10b981;
        }

        .btn-ai-action.action-helmet:hover {
            background: rgba(16, 185, 129, 0.28);
            border-color: #10b981;
            box-shadow: 0 0 16px var(--green-glow);
        }

        .btn-ai-action.action-no-helmet {
            background: rgba(239, 68, 68, 0.15);
            border-color: rgba(239, 68, 68, 0.4);
            color: #ef4444;
        }

        .btn-ai-action.action-no-helmet:hover {
            background: rgba(239, 68, 68, 0.28);
            border-color: #ef4444;
            box-shadow: 0 0 16px var(--red-glow);
        }

        .action-sub {
            font-size: 11px;
            font-weight: 500;
            opacity: 0.85;
        }

        /* Camera Toolbar Buttons */
        .cam-toolbar {
            display: flex;
            gap: 8px;
            align-items: center;
            flex-wrap: wrap;
        }

        .btn-fullscreen {
            background: #0f2744;
            color: var(--cyan);
            border: 1px solid var(--cyan);
        }

        .btn-fullscreen:hover {
            background: var(--cyan);
            color: #04101e;
            box-shadow: 0 0 14px var(--cyan-glow);
        }

        .btn {
            background: #1e293b;
            color: var(--text-main);
            border: 1px solid var(--border-highlight);
            border-radius: var(--radius-sm);
            padding: 8px 14px;
            font-size: 13px;
            font-weight: 700;
            cursor: pointer;
            transition: all 0.15s;
            display: inline-flex;
            align-items: center;
            justify-content: center;
            gap: 6px;
            text-decoration: none;
            user-select: none;
            min-height: 38px;
        }

        .btn:hover {
            background: #334155;
            border-color: #475569;
        }

        .btn:active {
            transform: scale(0.98);
        }

        .btn.primary {
            background: var(--cyan);
            color: #04101e;
            border-color: var(--cyan);
        }

        .btn.primary:hover {
            background: #7dd3fc;
        }

        .btn.success {
            background: var(--green);
            color: #052e16;
            border-color: var(--green);
        }

        .btn.danger {
            background: #450a0a;
            color: #fca5a5;
            border-color: #991b1b;
        }

        .btn.danger:hover {
            background: #7f1d1d;
            color: #fff;
        }

        .btn.purple {
            background: #3b0764;
            color: #e9d5ff;
            border-color: #7e22ce;
        }

        .btn.purple:hover {
            background: #581c87;
            color: #fff;
        }

        /* Direct Links Info Bar */
        .links-strip {
            display: flex;
            justify-content: space-between;
            align-items: center;
            background: rgba(15, 23, 42, 0.6);
            border: 1px solid var(--border);
            border-radius: var(--radius-md);
            padding: 9px 14px;
            margin: 12px 0 0;
            font-size: 12px;
            flex-wrap: wrap;
            gap: 8px;
        }

        .links-strip a {
            color: var(--cyan);
            text-decoration: none;
            font-weight: 600;
        }

        .links-strip a:hover {
            text-decoration: underline;
        }

        /* Rows & Tables for Sensors & Controls */
        .ctrl-row {
            display: flex;
            justify-content: space-between;
            align-items: center;
            padding: 11px 0;
            border-bottom: 1px solid var(--border);
            gap: 12px;
        }

        .ctrl-row:last-child {
            border-bottom: none;
        }

        .ctrl-label {
            font-size: 14px;
            font-weight: 600;
            display: flex;
            align-items: center;
            gap: 8px;
        }

        .btn-group {
            display: flex;
            gap: 6px;
        }

        /* Serial Monitor Messenger Panel */
        .messenger-panel {
            background: linear-gradient(145deg, #0e182a, #0b1322);
            border: 1px solid var(--cyan);
            box-shadow: 0 0 20px rgba(56, 189, 248, 0.1);
        }

        .messenger-input-row {
            display: flex;
            gap: 10px;
            margin-bottom: 12px;
        }

        .msg-input {
            flex: 1;
            min-width: 0;
            padding: 12px 16px;
            background: #060a12;
            border: 1px solid var(--border);
            border-radius: var(--radius-md);
            color: var(--text-main);
            font-size: 14px;
            outline: none;
            transition: border-color 0.15s;
        }

        .msg-input:focus {
            border-color: var(--cyan);
        }

        .preset-chips {
            display: flex;
            gap: 8px;
            flex-wrap: wrap;
            align-items: center;
        }

        .chip {
            background: #1e293b;
            border: 1px solid var(--border);
            color: var(--text-muted);
            border-radius: 9999px;
            padding: 5px 12px;
            font-size: 12px;
            font-weight: 600;
            cursor: pointer;
            transition: all 0.15s;
        }

        .chip:hover {
            color: var(--text-main);
            border-color: var(--cyan);
            background: #0f172a;
        }

        /* Activity Log */
        .log-box {
            font-family: var(--font-mono);
            font-size: 12px;
            color: var(--text-muted);
            max-height: 140px;
            overflow-y: auto;
            background: #050811;
            padding: 10px 14px;
            border-radius: var(--radius-md);
            border: 1px solid var(--border);
        }

        .log-entry {
            padding: 4px 0;
            border-bottom: 1px solid rgba(255, 255, 255, 0.05);
        }

        .log-entry:last-child {
            border-bottom: none;
        }

        /* Responsive Breakpoints (Mobile, Tablet, Desktop) */
        @media (max-width: 900px) {
            .content-layout {
                grid-template-columns: 1fr;
            }

            .metrics-grid {
                grid-template-columns: repeat(2, 1fr);
            }

            .ai-stats-row {
                grid-template-columns: repeat(2, 1fr);
            }
        }

        @media (max-width: 580px) {
            .wrap {
                padding: 10px;
            }

            .metrics-grid {
                grid-template-columns: 1fr 1fr;
                gap: 8px;
            }

            .metric-card {
                padding: 12px;
            }

            .metric-value {
                font-size: 17px;
            }

            .camera-panel {
                padding: 14px;
            }

            .footage-container {
                min-height: 280px;
                max-height: 480px;
            }

            .btn {
                min-height: 42px;
                padding: 8px 12px;
            }

            .cam-toolbar {
                width: 100%;
                justify-content: space-between;
            }

            .cam-toolbar .btn {
                flex: 1;
            }

            .ai-actions-row {
                grid-template-columns: 1fr;
            }

            .ctrl-row {
                flex-direction: column;
                align-items: flex-start;
                gap: 8px;
            }

            .ctrl-row .btn-group {
                width: 100%;
            }

            .ctrl-row .btn-group .btn {
                flex: 1;
            }

            .messenger-input-row {
                flex-direction: column;
            }

            .messenger-input-row .btn {
                width: 100%;
            }
        }
    </style>
</head>

<body>
    <div class="wrap">
        <!-- Top Navigation -->
        <header class="top-nav">
            <div class="brand-group">
                <span class="eyebrow">IOT SMART HELMET & GATE PLATFORM</span>
                <h1 class="brand-title">⛑ Control Center & Surveillance</h1>
            </div>
            <div class="top-badges">
                <span class="badge badge-amber" id="connPill">● Connecting to ESP32...</span>
                <span class="badge badge-cyan" id="streamHealthBadge">⚡ Direct Stream</span>
                <span class="badge badge-cyan" id="clockPill">--:--:--</span>
            </div>
        </header>

        <!-- Top 4 Dynamic Metrics -->
        <section class="metrics-grid">
            <article class="metric-card" id="metricCardHelmet">
                <span class="metric-label">🪖 HELMET SAFETY</span>
                <div class="metric-value" id="valHelmet">Waiting for AI</div>
                <span class="metric-sub" id="subHelmet">Camera stream inspection active</span>
            </article>

            <article class="metric-card" id="metricCardVehicle">
                <span class="metric-label">🚗 VEHICLE PROXIMITY</span>
                <div class="metric-value" id="valVehicle">Checking...</div>
                <span class="metric-sub" id="valDistance">Distance: -- cm</span>
            </article>

            <article class="metric-card" id="metricCardGate">
                <span class="metric-label">🚪 GATE SERVO</span>
                <div class="metric-value" id="valGate">Closed</div>
                <span class="metric-sub" id="subGate">Model Gate Servo (0°)</span>
            </article>

            <article class="metric-card" id="metricCardAlarm">
                <span class="metric-label">🚨 SAFETY ALARM</span>
                <div class="metric-value" id="valAlarm">Inactive</div>
                <div style="display:flex; justify-content:space-between; align-items:center; margin-top:4px;">
                    <span class="metric-sub" id="subAlarm">Buzzer & Red Warning LED</span>
                    <button id="btnQuickAlarmToggle" class="btn danger" style="padding: 2px 8px; font-size: 10px; min-height: 24px;" onclick="quickToggleBuzzer()">🔔 Toggle</button>
                </div>
            </article>
        </section>

        <!-- Live Automatic Gate State Machine Pipeline (From Handwritten Flowchart) -->
        <section class="flowchart-pipeline">
            <div class="pipeline-title">
                <span>⚡ GATE STATE MACHINE</span>
                <span class="badge badge-cyan" id="autoModeBadge" style="font-size:10px; padding:2px 8px;">AUTO FLOWCHART</span>
            </div>
            <div class="flow-steps-container">
                <div class="flow-node" id="nodeEntry">
                    <span>1. Entry IR</span>
                    <span id="subNodeEntry" style="font-size:9px; opacity:0.8;">(Clear)</span>
                </div>
                <span class="flow-arrow">➔</span>
                <div class="flow-node" id="nodeAi">
                    <span>2. Helmet Check</span>
                    <span id="subNodeAi" style="font-size:9px; opacity:0.8;">(AI Video)</span>
                </div>
                <span class="flow-arrow">➔</span>
                <div class="flow-node" id="nodeGate">
                    <span>3. Gate Action</span>
                    <span id="subNodeGate" style="font-size:9px; opacity:0.8;">(Closed)</span>
                </div>
                <span class="flow-arrow">➔</span>
                <div class="flow-node" id="nodeExit">
                    <span>4. Exit IR</span>
                    <span id="subNodeExit" style="font-size:9px; opacity:0.8;">(Clear)</span>
                </div>
            </div>
        </section>

        <!-- Main Content Grid -->
        <div class="content-layout">
            <!-- Left Column: PURE CAMERA FOOTAGE & REAL-TIME HELMET AI -->
            <main>
                <section class="panel camera-panel">
                    <div class="panel-header">
                        <div>
                            <h2 class="panel-title">📹 Live Camera Surveillance Footage</h2>
                            <span style="font-size:12px; color:var(--text-muted);" id="feedLabelText">Real-Time WebRTC Direct Stream (< 150ms)</span>
                        </div>
                        <div class="cam-toolbar">
                            <button class="btn danger" id="btnStreamAlarm" onclick="quickToggleBuzzer()" title="Trigger / Mute Buzzer Alarm">🚨 Buzzer: OFF</button>
                            <button class="btn btn-fullscreen" id="btnFullscreen" onclick="toggleFullscreen()" title="Toggle Full Screen Video">⛶ Full Screen</button>
                            <button class="btn" id="btnReconnectStream" onclick="reconnectStream()">🔄 Reconnect</button>
                            <a href="https://camerastreamingsite-frontend.vercel.app/?role=broadcaster" target="_blank" class="btn purple">📹 Broadcast Webcam ↗</a>
                        </div>
                    </div>

                    <!-- Pure Camera Footage Viewport (No Cloud Stream Option) -->
                    <div class="footage-container" id="footageBox">
                        <!-- Floating Live Overlays -->
                        <div class="footage-overlay-top">
                            <span class="live-chip"><span class="live-dot"></span> LIVE SURVEILLANCE</span>
                            <div style="display:flex; align-items:center; gap:6px;">
                                <span class="helmet-live-badge badge-amber" id="liveHelmetBadge">🪖 AI SCANNING...</span>
                                <button onclick="toggleFullscreen()" style="pointer-events:auto; background:rgba(0,0,0,0.65); border:1px solid rgba(255,255,255,0.25); color:#fff; border-radius:6px; padding:3px 8px; font-size:12px; cursor:pointer;" title="Full Screen">⛶</button>
                            </div>
                        </div>

                        <!-- WebRTC Video Output (Zero Latency UDP) -->
                        <video id="liveVideo" autoplay playsinline muted></video>

                        <!-- WebSocket Canvas Fallback Output -->
                        <canvas id="liveCanvas" width="640" height="360"></canvas>

                        <!-- Real-Time AI Bounding Boxes Overlay Canvas -->
                        <canvas id="aiOverlay"></canvas>

                        <!-- Connecting Splash Overlay -->
                        <div class="connecting-overlay" id="connectingOverlay">
                            <div class="spinner"></div>
                            <div style="font-weight:700;" id="connectingTitle">Connecting to Live Camera Stream...</div>
                            <div style="font-size:12px; color:var(--text-muted);" id="connectingSub">Waiting for webcam broadcaster on room: main-hub</div>
                        </div>
                    </div>

                    <!-- AI Helmet Recognition Inspection Bar (Directly Below Video) -->
                    <div class="ai-inspection-bar">
                        <div class="ai-inspection-header">
                            <div style="display:flex; align-items:center; gap:8px;">
                                <span style="font-size:14px; font-weight:800; color:var(--cyan);">🪖 AI HELMET RECOGNITION</span>
                                <span id="aiEngineBadge" class="badge badge-cyan" style="font-size:10px; padding:3px 8px;">YOLOv8 AI</span>
                            </div>
                            <span id="aiFpsBadge" style="font-size:11px; font-family:var(--font-mono); color:var(--text-muted);">AI: -- FPS</span>
                        </div>

                        <!-- AI Statistics Group matching original website -->
                        <div class="ai-stats-row">
                            <div class="ai-stat-box">
                                <span class="ai-stat-label">HELMETS</span>
                                <span id="statHelmetsCount" class="ai-stat-value stat-green">0</span>
                            </div>
                            <div class="ai-stat-box">
                                <span class="ai-stat-label">NO HELMET</span>
                                <span id="statViolationsCount" class="ai-stat-value stat-red">0</span>
                            </div>
                            <div class="ai-stat-box">
                                <span class="ai-stat-label">COMPLIANCE</span>
                                <span id="statComplianceRate" class="ai-stat-value stat-amber">100%</span>
                            </div>
                            <div class="ai-stat-box">
                                <span class="ai-stat-label">SAFETY STATUS</span>
                                <span id="statSafetyBadge" class="ai-stat-value" style="font-size:13px; font-weight:800; color:var(--green);">SAFE</span>
                            </div>
                        </div>

                        <!-- Two Clear Action Options with Proper Green & Red Colors -->
                        <div class="ai-actions-row">
                            <button class="btn-ai-action action-helmet" onclick="setDetectionState(1)">
                                <span>🪖 HELMET DETECTED</span>
                                <span class="action-sub">Open Gate & Authorize Entry (Green)</span>
                            </button>
                            <button class="btn-ai-action action-no-helmet" onclick="setDetectionState(0)">
                                <span>⚠️ NO HELMET DETECTED</span>
                                <span class="action-sub">Lock Gate & Trigger Alarm (Red)</span>
                            </button>
                        </div>
                    </div>

                    <!-- Direct Links & Server Status Strip -->
                    <div class="links-strip">
                        <div>
                            <span>🌐 <b>Frontend:</b> <a href="https://camerastreamingsite-frontend.vercel.app" target="_blank">camerastreamingsite-frontend.vercel.app ↗</a></span>
                            <span style="margin-left: 12px;">⚡ <b>Backend:</b> <a href="https://camerastreamingsite.onrender.com" target="_blank">camerastreamingsite.onrender.com ↗</a></span>
                        </div>
                        <span id="renderStatusBadge" style="color:var(--text-muted); font-size:11px;">● Checking Render...</span>
                    </div>
                </section>

                <!-- Dedicated Serial Monitor Messenger (Mobile & Desktop Friendly) -->
                <section class="panel messenger-panel">
                    <div class="panel-header">
                        <h2 class="panel-title" style="color:var(--cyan);">💬 Send Message to ESP32 Serial Monitor</h2>
                        <div style="font-size:12px; color:var(--text-muted);">Baud: 115200</div>
                    </div>
                    <div class="messenger-input-row">
                        <input type="text" id="serialInput" class="msg-input" placeholder="Type message to print on Arduino Serial Monitor (e.g. 'Driver Alert', 'Gate Open')...">
                        <button class="btn primary" onclick="sendSerialText()">Send to Serial ✈</button>
                    </div>
                    <div class="preset-chips">
                        <span style="font-size:11px; font-weight:700; color:var(--text-muted);">QUICK PRESETS:</span>
                        <span class="chip" onclick="quickSend('HELMET ON - SAFE TO PROCEED')">⛑ Helmet On</span>
                        <span class="chip" onclick="quickSend('VIOLATION: NO HELMET DETECTED')">⚠ No Helmet</span>
                        <span class="chip" onclick="quickSend('MANUAL GATE OPEN COMMAND')">🚪 Open Gate</span>
                        <span class="chip" onclick="quickSend('BUZZER ALERT TRIGGERED')">🔔 Buzzer Alert</span>
                        <span class="chip" onclick="quickSend('SYSTEM STATUS: HEALTHY')">✓ System OK</span>
                    </div>
                    <div id="sentBanner" style="display:none; margin-top:10px; padding:8px 12px; border-radius:6px; background:#064e3b; color:#6ee7b7; font-size:12px;"></div>
                </section>
            </main>

            <!-- Right Column: DEVICE CONTROLS, SENSORS & LOGS -->
            <aside>
                <!-- Hardware Actuator Controls -->
                <section class="panel">
                    <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:12px;">
                        <h2 class="panel-title" style="margin:0;">⚙️ Device Controls</h2>
                        <button class="btn" style="padding:4px 10px; font-size:11px;" onclick="sendCmd('/auto')">🔄 Resume Auto</button>
                    </div>

                    <div class="ctrl-row">
                        <span class="ctrl-label">🚪 Model Gate / Servo</span>
                        <div class="btn-group">
                            <button class="btn primary" onclick="sendCmd('/open')">Open</button>
                            <button class="btn" onclick="sendCmd('/close')">Close</button>
                        </div>
                    </div>

                    <div class="ctrl-row" style="background: rgba(239, 68, 68, 0.08); padding: 12px; border-radius: var(--radius-sm); border: 1px solid rgba(239, 68, 68, 0.25);">
                        <div>
                            <span class="ctrl-label" style="color: var(--red); font-weight: 800;">🚨 Buzzer & Audio Alarm</span>
                            <div style="font-size: 11px; color: var(--text-muted); margin-top: 2px;" id="buzzerStateLabel">Status: OFF</div>
                        </div>
                        <div class="btn-group">
                            <button class="btn danger" id="btnBuzzerOn" onclick="toggleBuzzerAlarm(true)">🔔 Alarm ON</button>
                            <button class="btn" id="btnBuzzerOff" onclick="toggleBuzzerAlarm(false)">🔇 Mute / OFF</button>
                        </div>
                    </div>

                    <div class="ctrl-row">
                        <span class="ctrl-label">🔴 Red Warning LED</span>
                        <div class="btn-group">
                            <button class="btn danger" onclick="sendCmd('/led/on')">On</button>
                            <button class="btn" onclick="sendCmd('/led/off')">Off</button>
                        </div>
                    </div>

                    <div class="ctrl-row">
                        <span class="ctrl-label">🟢 Green Status LED</span>
                        <div class="btn-group">
                            <button class="btn success" onclick="sendCmd('/green/on')">On</button>
                            <button class="btn" onclick="sendCmd('/green/off')">Off</button>
                        </div>
                    </div>
                </section>

                <!-- Live Sensor Readings -->
                <section class="panel">
                    <h2 class="panel-title" style="margin-bottom:12px;">📡 Sensor Readings</h2>
                    <div class="ctrl-row">
                        <span class="ctrl-label">Ultrasonic Distance</span>
                        <b id="valDistanceDetail" style="font-family:var(--font-mono); color:var(--cyan);">-- cm</b>
                    </div>
                    <div class="ctrl-row">
                        <span class="ctrl-label">Entry IR Sensor</span>
                        <b id="valEntrySensor" style="font-family:var(--font-mono);">--</b>
                    </div>
                    <div class="ctrl-row">
                        <span class="ctrl-label">Exit IR Sensor</span>
                        <b id="valExitSensor" style="font-family:var(--font-mono);">--</b>
                    </div>
                    <div class="ctrl-row">
                        <span class="ctrl-label">ESP32 IP Address</span>
                        <b id="valEspIp" style="font-family:var(--font-mono); color:var(--green);">--</b>
                    </div>
                </section>

                <!-- Activity Event Log -->
                <section class="panel">
                    <h2 class="panel-title" style="margin-bottom:12px;">📋 Activity Log</h2>
                    <div class="log-box" id="logConsole">
                        <div class="log-entry">Waiting for ESP32 & AI stream events...</div>
                    </div>
                </section>
            </aside>
        </div>

        <footer style="text-align:center; padding:16px 0; font-size:12px; color:var(--text-muted); border-top:1px solid var(--border);">
            Smart Helmet & Automatic Gate IoT Platform · ESP32 + Real-Time AI Surveillance
        </footer>
    </div>

    <!-- Fullscreen Alert Popup for NO HELMET VIOLATION (Mobile & Laptop Friendly) -->
    <div id="noHelmetModal" class="modal-backdrop">
        <div class="alert-modal-card">
            <div class="alert-modal-icon">⚠️🪖</div>
            <h2 class="alert-modal-title">NO HELMET DETECTED!</h2>
            <p class="alert-modal-desc">
                <b>SAFETY VIOLATION ALERT:</b> Rider is attempting to pass without wearing a safety helmet.<br>
                <b>Gate Status:</b> <span style="color:#ef4444; font-weight:800;">LOCKED</span> · <b>Buzzer & Alarm:</b> <span style="color:#ef4444; font-weight:800;">ACTIVE</span>
            </p>
            <div class="alert-modal-actions">
                <button class="btn danger" style="padding:10px 20px; font-size:14px;" onclick="dismissAlertModal(true)">🔇 Mute Alarm & Dismiss</button>
                <button class="btn" style="padding:10px 16px; font-size:14px;" onclick="dismissAlertModal(false)">✕ Close Popup</button>
            </div>
        </div>
    </div>

    <!-- Application Script -->
    <script>
        const $ = id => document.getElementById(id);
        const CLOUD_FRONTEND = 'https://camerastreamingsite-frontend.vercel.app';
        const CLOUD_BACKEND  = 'https://camerastreamingsite.onrender.com';
        const ROOM_ID        = 'main-hub';
        const ROOM_PASSWORD  = 'cctv123';

        // WebRTC STUN Server Configuration
        const RTC_CONFIG = {
            iceServers: [
                { urls: 'stun:stun.l.google.com:19302' },
                { urls: 'stun:stun1.l.google.com:19302' },
                { urls: 'stun:stun2.l.google.com:19302' }
            ]
        };

        function log(msg) {
            const box = $('logConsole');
            if (!box) return;
            const entry = document.createElement('div');
            entry.className = 'log-entry';
            entry.textContent = `[${new Date().toLocaleTimeString()}] ${msg}`;
            box.prepend(entry);
        }

        // Full Screen Toggle for Camera Viewport
        function toggleFullscreen() {
            const container = $('footageBox');
            if (!container) return;

            if (!document.fullscreenElement && !document.webkitFullscreenElement) {
                if (container.requestFullscreen) {
                    container.requestFullscreen().catch(err => console.warn(err));
                } else if (container.webkitRequestFullscreen) {
                    container.webkitRequestFullscreen();
                }
            } else {
                if (document.exitFullscreen) {
                    document.exitFullscreen().catch(err => console.warn(err));
                } else if (document.webkitExitFullscreen) {
                    document.webkitExitFullscreen();
                }
            }
        }

        document.addEventListener('fullscreenchange', updateFullscreenUi);
        document.addEventListener('webkitfullscreenchange', updateFullscreenUi);

        function updateFullscreenUi() {
            const isFull = !!(document.fullscreenElement || document.webkitFullscreenElement);
            const btn = $('btnFullscreen');
            if (btn) {
                btn.innerHTML = isFull ? '✕ Exit Full Screen' : '⛶ Full Screen';
            }
            // Trigger AI canvas resizing immediately
            const rect = $('footageBox').getBoundingClientRect();
            if (aiOverlay) {
                aiOverlay.width = rect.width;
                aiOverlay.height = rect.height;
            }
        }

        // Live Clock
        setInterval(() => {
            const now = new Date();
            $('clockPill').textContent = now.toLocaleTimeString();
        }, 1000);

        // API URL Helper
        function getBaseUrl() {
            if (window.location.protocol === 'file:') {
                return localStorage.getItem('esp32_host') || '';
            }
            return '';
        }

        // ==========================================
        // 1. ESP32 Non-Blocking Status Polling (Real-Time Sync)
        // ==========================================
        let isRefreshing = false;
        async function refresh() {
            if (isRefreshing) return;
            isRefreshing = true;
            try {
                const url = getBaseUrl() + '/api/status';
                const ctrl = new AbortController();
                const timeoutId = setTimeout(() => ctrl.abort(), 600);
                const r = await fetch(url, { cache: 'no-store', signal: ctrl.signal });
                clearTimeout(timeoutId);
                if (!r.ok) throw Error('HTTP ' + r.status);
                const s = await r.json();

                // Connectivity
                $('connPill').textContent = '● ESP32 ONLINE';
                $('connPill').className = 'badge badge-green';
                $('valEspIp').textContent = s.ip || window.location.hostname;

                // Helmet Detection Status
                updateHelmetCard(s.detectionKnown, s.helmetDetected);

                // Vehicle & Distance
                const hasVehicle = s.vehicleDetected;
                $('valVehicle').textContent = hasVehicle ? 'Vehicle Detected' : 'Clear';
                $('valVehicle').style.color = hasVehicle ? 'var(--amber)' : 'var(--green)';
                const distText = s.distanceCm !== null ? `${s.distanceCm} cm` : 'No echo';
                $('valDistance').textContent = `Distance: ${distText}`;
                $('valDistanceDetail').textContent = distText;

                // Gate Status
                const isOpen = s.gateOpen;
                $('valGate').textContent = isOpen ? 'OPEN' : 'CLOSED';
                $('valGate').style.color = isOpen ? 'var(--cyan)' : 'var(--text-muted)';
                $('subGate').textContent = isOpen ? 'Model Gate Servo (90°)' : 'Model Gate Servo (0°)';

                // Alarm Status & Sound Sync
                const isAlarm = s.buzzerOn || s.redLedOn;
                currentBuzzerState = !!s.buzzerOn;
                $('valAlarm').textContent = isAlarm ? 'ACTIVE ALERT' : 'INACTIVE';
                $('valAlarm').style.color = isAlarm ? 'var(--red)' : 'var(--green)';
                $('subAlarm').textContent = isAlarm ? 'Buzzer & Red Warning LED ON' : 'All quiet & safe';

                // Sync Buzzer Buttons & Indicators
                if ($('buzzerStateLabel')) {
                    $('buzzerStateLabel').textContent = s.buzzerOn ? 'Status: 🔔 ON (ALARMING)' : 'Status: 🔇 OFF (MUTED)';
                    $('buzzerStateLabel').style.color = s.buzzerOn ? 'var(--red)' : 'var(--text-muted)';
                }
                if ($('btnStreamAlarm')) {
                    $('btnStreamAlarm').textContent = s.buzzerOn ? '🚨 Buzzer: ON' : '🔔 Buzzer: OFF';
                    $('btnStreamAlarm').className = s.buzzerOn ? 'btn danger' : 'btn';
                }

                // Browser Audio Alarm Sync: Play alert sound in browser if buzzer is on
                if (s.buzzerOn) {
                    playWebAlarmBeep();
                } else {
                    stopWebAlarmBeep();
                }

                // IR Sensors
                $('valEntrySensor').textContent = s.entryBlocked ? 'BLOCKED' : 'CLEAR';
                $('valEntrySensor').style.color = s.entryBlocked ? 'var(--red)' : 'var(--green)';
                $('valExitSensor').textContent = s.exitBlocked ? 'BLOCKED' : 'CLEAR';
                $('valExitSensor').style.color = s.exitBlocked ? 'var(--red)' : 'var(--green)';

                // Update Flowchart State Machine Visualizer
                updateFlowchartVisualizer(s);

            } catch (e) {
                $('connPill').textContent = '● ESP32 OFFLINE';
                $('connPill').className = 'badge badge-red';
            } finally {
                isRefreshing = false;
                // High-speed real-time polling (every 300ms) ensures instant real-time sync
                setTimeout(refresh, 300);
            }
        }
        refresh();

        // Update Handwritten Flowchart Visualizer Nodes
        function updateFlowchartVisualizer(s) {
            const nodeEntry = $('nodeEntry');
            const nodeAi = $('nodeAi');
            const nodeGate = $('nodeGate');
            const nodeExit = $('nodeExit');

            // 1. Entry Step
            if (s.entryBlocked || s.vehicleAtEntry) {
                nodeEntry.className = 'flow-node active-step';
                $('subNodeEntry').textContent = '(Vehicle Detected)';
            } else {
                nodeEntry.className = 'flow-node';
                $('subNodeEntry').textContent = '(Clear)';
            }

            // 2. Helmet Step
            if (!s.detectionKnown) {
                nodeAi.className = s.vehicleAtEntry ? 'flow-node active-step' : 'flow-node';
                $('subNodeAi').textContent = s.vehicleAtEntry ? '(Waiting for AI)' : '(AI Ready)';
            } else if (s.helmetDetected) {
                nodeAi.className = 'flow-node active-success';
                $('subNodeAi').textContent = '(Helmet ✓)';
            } else {
                nodeAi.className = 'flow-node active-denied';
                $('subNodeAi').textContent = '(No Helmet ✕)';
            }

            // 3. Gate Action Step
            if (s.gateOpen) {
                nodeGate.className = 'flow-node active-success';
                $('subNodeGate').textContent = '(Gate OPEN 90°)';
            } else if (s.detectionKnown && !s.helmetDetected) {
                nodeGate.className = 'flow-node active-denied';
                $('subNodeGate').textContent = '(Locked & Alarm)';
            } else {
                nodeGate.className = 'flow-node';
                $('subNodeGate').textContent = '(Closed 0°)';
            }

            // 4. Exit Step
            if (s.exitBlocked) {
                nodeExit.className = 'flow-node active-step';
                $('subNodeExit').textContent = '(Vehicle Passing)';
            } else if (s.waitingForExit) {
                nodeExit.className = 'flow-node';
                $('subNodeExit').textContent = '(Awaiting Exit)';
            } else {
                nodeExit.className = 'flow-node';
                $('subNodeExit').textContent = '(Clear)';
            }
        }

        // Update Helmet Status Cards & Live Badges
        function updateHelmetCard(isKnown, isDetected) {
            const card = $('metricCardHelmet');
            const val = $('valHelmet');
            const sub = $('subHelmet');
            const liveBadge = $('liveHelmetBadge');

            if (!isKnown) {
                card.className = 'metric-card';
                val.textContent = 'Waiting for AI';
                val.style.color = 'var(--amber)';
                sub.textContent = 'Camera stream AI inspecting...';
                if (liveBadge) {
                    liveBadge.textContent = '🪖 AI SCANNING...';
                    liveBadge.className = 'helmet-live-badge badge-amber';
                }
            } else if (isDetected) {
                card.className = 'metric-card helmet-safe';
                val.textContent = '🪖 HELMET DETECTED';
                sub.textContent = 'Safe · Gate Open Authorized';
                if (liveBadge) {
                    liveBadge.textContent = '🪖 HELMET DETECTED (SAFE)';
                    liveBadge.className = 'helmet-live-badge badge-green';
                }
            } else {
                card.className = 'metric-card helmet-violation';
                val.textContent = '⚠️ NO HELMET';
                sub.textContent = 'Violation · Gate Locked & Alarm';
                if (liveBadge) {
                    liveBadge.textContent = '⚠️ NO HELMET (VIOLATION)';
                    liveBadge.className = 'helmet-live-badge badge-red';
                }
                // Trigger Popup Message on screen + System Notification + Background Alarm
                showNoHelmetAlertPopup();
            }
        }

        // ==========================================
        // No Helmet Popup Modal & Notification Manager
        // ==========================================
        let isModalVisible = false;
        let lastNotificationTime = 0;

        function showNoHelmetAlertPopup() {
            const modal = $('noHelmetModal');
            if (modal && !isModalVisible) {
                isModalVisible = true;
                modal.classList.add('show');
                // Haptic vibration on mobile devices (if supported)
                if (navigator.vibrate) {
                    navigator.vibrate([300, 150, 300, 150, 500]);
                }
            }

            // System OS Level Notification (Shows even when browser is minimized or in background)
            triggerBackgroundNotification("⚠️ NO HELMET DETECTED!", "Gate locked & alarm sounding. Helmet violation detected.");
        }

        function dismissAlertModal(muteAlarm) {
            const modal = $('noHelmetModal');
            if (modal) {
                modal.classList.remove('show');
                isModalVisible = false;
            }
            if (muteAlarm) {
                toggleBuzzerAlarm(false);
            }
        }

        function triggerBackgroundNotification(title, body) {
            const now = Date.now();
            if (now - lastNotificationTime < 4000) return; // Cooldown 4s
            lastNotificationTime = now;

            if ('Notification' in window) {
                if (Notification.permission === 'granted') {
                    try {
                        new Notification(title, {
                            body: body,
                            icon: 'https://camerastreamingsite-frontend.vercel.app/favicon.ico',
                            vibrate: [300, 100, 300]
                        });
                    } catch (e) {}
                } else if (Notification.permission !== 'denied') {
                    Notification.requestPermission();
                }
            }
        }

        // Request notification permissions on user interaction
        document.addEventListener('click', () => {
            if ('Notification' in window && Notification.permission === 'default') {
                Notification.requestPermission();
            }
        }, { once: true });

        // ==========================================
        // 2. Hardware Actuator Commands & Audio Alarm
        // ==========================================
        let currentBuzzerState = false;
        let audioCtx = null;
        let alarmOscillator = null;
        let alarmGainNode = null;

        function getAudioContext() {
            if (!audioCtx) {
                const AudioContextClass = window.AudioContext || window.webkitAudioContext;
                if (AudioContextClass) {
                    audioCtx = new AudioContextClass();
                }
            }
            if (audioCtx && audioCtx.state === 'suspended') {
                audioCtx.resume().catch(() => {});
            }
            return audioCtx;
        }

        // Synthesize an active warning siren in the web browser
        function playWebAlarmBeep() {
            try {
                const ctx = getAudioContext();
                if (!ctx) return;
                if (alarmOscillator) return; // Already alarming

                alarmGainNode = ctx.createGain();
                alarmGainNode.gain.setValueAtTime(0.2, ctx.currentTime);
                alarmGainNode.connect(ctx.destination);

                alarmOscillator = ctx.createOscillator();
                alarmOscillator.type = 'sawtooth';
                alarmOscillator.frequency.setValueAtTime(880, ctx.currentTime);

                // Siren modulation: alternate between 880Hz and 660Hz
                let high = true;
                const interval = setInterval(() => {
                    if (!alarmOscillator) {
                        clearInterval(interval);
                        return;
                    }
                    high = !high;
                    alarmOscillator.frequency.setValueAtTime(high ? 880 : 660, ctx.currentTime);
                }, 200);

                alarmOscillator.connect(alarmGainNode);
                alarmOscillator.start();
            } catch (e) {
                console.warn('Web audio error:', e);
            }
        }

        function stopWebAlarmBeep() {
            if (alarmOscillator) {
                try {
                    alarmOscillator.stop();
                    alarmOscillator.disconnect();
                } catch (e) {}
                alarmOscillator = null;
            }
            if (alarmGainNode) {
                try {
                    alarmGainNode.disconnect();
                } catch (e) {}
                alarmGainNode = null;
            }
        }

        // Toggle Buzzer Alarm from Website (Turns physical buzzer ON/OFF + web audio alarm)
        async function toggleBuzzerAlarm(turnOn) {
            getAudioContext(); // Enable web audio on user interaction
            if (turnOn) {
                await sendCmd('/buzzer/on');
                playWebAlarmBeep();
            } else {
                await sendCmd('/buzzer/off');
                stopWebAlarmBeep();
            }
        }

        // Quick Toggle Buzzer
        async function quickToggleBuzzer() {
            await toggleBuzzerAlarm(!currentBuzzerState);
        }

        async function sendCmd(path) {
            try {
                const url = getBaseUrl() + path;
                const r = await fetch(url);
                const t = await r.text();
                if (!r.ok) throw Error(t);
                log(`Command executed: ${path}`);
                refresh();
            } catch (e) {
                log(`Command failed: ${e.message}`);
                alert(`ESP32 command failed: ${e.message}`);
            }
        }

        // Manual / Option Helmet State Trigger
        async function setDetectionState(val) {
            try {
                const url = `${getBaseUrl()}/api/detection?helmet=${val}`;
                const r = await fetch(url);
                const j = await r.json();
                if (!r.ok) throw Error(j.error || 'Failed');
                log(val === 1 ? 'Option selected: 🪖 HELMET DETECTED (Gate Open)' : 'Option selected: ⚠️ NO HELMET (Alarm Triggered)');
                updateHelmetCard(true, val === 1);
                refresh();
            } catch (e) {
                alert(`Detection update failed: ${e.message}`);
            }
        }

        // ==========================================
        // 3. Serial Monitor Messenger
        // ==========================================
        async function sendSerialText() {
            const input = $('serialInput');
            const msg = input.value.trim();
            if (!msg) {
                alert('Please type a message first.');
                return;
            }
            await postSerial(msg);
            input.value = '';
        }

        async function quickSend(msg) {
            $('serialInput').value = msg;
            await postSerial(msg);
        }

        async function postSerial(msg) {
            try {
                const url = `${getBaseUrl()}/api/message?text=${encodeURIComponent(msg)}`;
                const r = await fetch(url, { cache: 'no-store' });
                const j = await r.json();
                if (!r.ok) throw Error(j.error || 'Failed');

                const banner = $('sentBanner');
                banner.textContent = `✓ Printed to Serial Monitor (${new Date().toLocaleTimeString()}): "${msg}"`;
                banner.style.display = 'block';
                log(`Printed to Serial: "${msg}"`);
            } catch (e) {
                alert(`Failed to send message: ${e.message}`);
            }
        }

        $('serialInput').addEventListener('keydown', (e) => {
            if (e.key === 'Enter') sendSerialText();
        });

        // ==========================================
        // 4. Real-Time Direct Stream (WebRTC UDP)
        // ==========================================
        let socket = null;
        let peerConnection = null;
        let activeFeedId = null;
        let activeBroadcasterId = null;
        let candidateQueue = [];
        let activeRenderer = 'none'; // 'video' or 'canvas'

        const liveVideo = $('liveVideo');
        const liveCanvas = $('liveCanvas');
        const canvasCtx = liveCanvas.getContext('2d');
        const frameImgLoader = new Image();

        function reconnectStream() {
            log('Reconnecting stream...');
            if (peerConnection) {
                peerConnection.close();
                peerConnection = null;
            }
            if (socket) {
                socket.disconnect();
                socket = null;
            }
            candidateQueue = [];
            $('connectingOverlay').style.display = 'flex';
            $('connectingTitle').textContent = 'Reconnecting to Live Camera Stream...';
            setTimeout(initDirectStream, 300);
        }

        function initDirectStream() {
            if (typeof io === 'undefined') {
                log('Socket.io not ready. Retrying in 1s...');
                setTimeout(initDirectStream, 1000);
                return;
            }

            log('Connecting to signaling server: ' + CLOUD_BACKEND);
            socket = io(CLOUD_BACKEND, {
                transports: ['websocket', 'polling'],
                reconnectionAttempts: 20,
                reconnectionDelay: 1500
            });

            socket.on('connect', () => {
                log('Connected to signaling server (ID: ' + socket.id + ')');
                socket.emit('join-room', {
                    roomId: ROOM_ID,
                    role: 'viewer',
                    password: ROOM_PASSWORD,
                    clientInfo: { label: 'ESP32 Dashboard' }
                }, (res) => {
                    if (res && res.broadcasters && res.broadcasters.length > 0) {
                        const b = res.broadcasters[0];
                        if (b.feeds && b.feeds.length > 0) {
                            activeBroadcasterId = b.broadcasterId;
                            activeFeedId = b.feeds[0].feedId;
                            requestFeedStream(b.broadcasterId, b.feeds[0].feedId);
                        }
                    }
                });
            });

            socket.on('disconnect', () => {
                log('Signaling server disconnected');
                $('streamHealthBadge').textContent = '⚠️ Stream Disconnected';
                $('streamHealthBadge').className = 'badge badge-red';
            });

            socket.on('broadcaster-joined', ({ broadcasterId, label, feeds }) => {
                log(`Broadcaster detected: ${label || broadcasterId}`);
                if (feeds && feeds.length > 0) {
                    activeBroadcasterId = broadcasterId;
                    activeFeedId = feeds[0].feedId;
                    requestFeedStream(broadcasterId, feeds[0].feedId);
                }
            });

            socket.on('broadcaster-updated', ({ broadcasterId, feeds }) => {
                if (feeds && feeds.length > 0) {
                    activeBroadcasterId = broadcasterId;
                    activeFeedId = feeds[0].feedId;
                    requestFeedStream(broadcasterId, feeds[0].feedId);
                }
            });

            socket.on('active-broadcasters', ({ broadcasters }) => {
                if (broadcasters && broadcasters.length > 0) {
                    const b = broadcasters[0];
                    if (b.feeds && b.feeds.length > 0) {
                        activeBroadcasterId = b.broadcasterId;
                        activeFeedId = b.feeds[0].feedId;
                        requestFeedStream(b.broadcasterId, b.feeds[0].feedId);
                    }
                } else if (!activeBroadcasterId) {
                    $('connectingOverlay').style.display = 'flex';
                    $('connectingTitle').textContent = 'No Camera Broadcast Active';
                    $('connectingSub').textContent = 'Click "Broadcast Webcam ↗" above or open CameraStreamingSite to start camera.';
                }
            });

            socket.on('webrtc-offer', async (data) => {
                const bId = data.broadcasterId || data.senderId;
                const fId = data.feedId;
                const sdp = data.sdp;
                log('Received WebRTC offer for feed: ' + fId);
                await handleWebRtcOffer(bId, fId, sdp);
            });

            socket.on('ice-candidate', async (data) => {
                const cand = data.candidate;
                if (!cand) return;
                if (peerConnection && peerConnection.remoteDescription) {
                    try {
                        await peerConnection.addIceCandidate(new RTCIceCandidate(cand));
                    } catch (e) {
                        console.warn('ICE Candidate error:', e);
                    }
                } else {
                    candidateQueue.push(cand);
                }
            });

            // WebSocket Frame Fallback (Zero delay dropped frames)
            socket.on('video-frame', ({ feedId, frame }) => {
                handleWebSocketFrame(feedId, frame);
            });
        }

        function requestFeedStream(broadcasterId, feedId) {
            log(`Requesting WebRTC stream for feed: ${feedId}`);
            $('connectingTitle').textContent = 'Negotiating WebRTC Direct Stream (< 150ms)...';
            socket.emit('request-feed', { broadcasterId, feedId });
        }

        async function handleWebRtcOffer(broadcasterId, feedId, sdp) {
            if (peerConnection) {
                peerConnection.close();
            }

            peerConnection = new RTCPeerConnection(RTC_CONFIG);

            peerConnection.ontrack = (event) => {
                log('WebRTC track received (Zero latency UDP stream active)');
                const stream = event.streams[0] || new MediaStream([event.track]);
                liveVideo.srcObject = stream;
                liveVideo.muted = true;
                liveVideo.play().catch(e => console.log('Video play:', e));
                liveVideo.style.display = 'block';
                liveCanvas.style.display = 'none';
                activeRenderer = 'video';
                $('connectingOverlay').style.display = 'none';
                $('streamHealthBadge').textContent = '⚡ WebRTC UDP (< 150ms)';
                $('streamHealthBadge').className = 'badge badge-green';
                $('feedLabelText').textContent = 'Live WebRTC Zero-Lag Video Feed';
            };

            peerConnection.onicecandidate = (event) => {
                if (event.candidate) {
                    socket.emit('ice-candidate', {
                        targetId: broadcasterId,
                        feedId: feedId,
                        candidate: event.candidate
                    });
                }
            };

            await peerConnection.setRemoteDescription(new RTCSessionDescription(sdp));

            // Drain queued candidates
            for (const cand of candidateQueue) {
                try {
                    await peerConnection.addIceCandidate(new RTCIceCandidate(cand));
                } catch (e) {
                    console.warn('Queued ICE error:', e);
                }
            }
            candidateQueue = [];

            const answer = await peerConnection.createAnswer();
            await peerConnection.setLocalDescription(answer);

            socket.emit('webrtc-answer', {
                targetId: broadcasterId,
                feedId: feedId,
                sdp: peerConnection.localDescription
            });
        }

        let pendingFrame = null;
        let isFramePainting = false;

        function handleWebSocketFrame(feedId, frameData) {
            // When WebRTC video track is active, discard WS frames immediately
            if (activeRenderer === 'video' && liveVideo.videoWidth > 0) return;

            // Prevent bufferbloat/lag: always keep only the newest frame
            if (isFramePainting) {
                pendingFrame = frameData;
                return;
            }

            isFramePainting = true;
            frameImgLoader.onload = () => {
                if (liveCanvas.width !== frameImgLoader.naturalWidth) {
                    liveCanvas.width = frameImgLoader.naturalWidth;
                    liveCanvas.height = frameImgLoader.naturalHeight;
                }
                canvasCtx.drawImage(frameImgLoader, 0, 0);

                if (activeRenderer !== 'video') {
                    activeRenderer = 'canvas';
                    liveVideo.style.display = 'none';
                    liveCanvas.style.display = 'block';
                    $('connectingOverlay').style.display = 'none';
                    $('streamHealthBadge').textContent = '⚡ WebSocket Direct';
                    $('streamHealthBadge').className = 'badge badge-green';
                }

                isFramePainting = false;
                if (pendingFrame) {
                    const next = pendingFrame;
                    pendingFrame = null;
                    handleWebSocketFrame(feedId, next);
                }
            };
            frameImgLoader.src = frameData;
        }

        // ==========================================
        // 5. In-Browser YOLOv8 AI Helmet Detection
        // ==========================================
        let aiSession = null;
        let isAiInferring = false;
        let aiFrameCount = 0;
        let lastAiFpsCheck = Date.now();
        const aiOffscreen = document.createElement('canvas');
        aiOffscreen.width = 640;
        aiOffscreen.height = 640;
        const aiOffCtx = aiOffscreen.getContext('2d', { willReadFrequently: true });
        const aiOverlay = $('aiOverlay');
        const aiCtx = aiOverlay.getContext('2d');

        async function initAI() {
            if (typeof ort === 'undefined') {
                $('aiEngineBadge').textContent = 'AI LOADING CDN...';
                setTimeout(initAI, 1500);
                return;
            }

            try {
                $('aiEngineBadge').textContent = 'LOADING YOLOv8...';
                ort.env.wasm.numThreads = 1;
                ort.env.wasm.simd = true;

                // Load YOLOv8 model from the original frontend app
                const modelUrl = 'https://camerastreamingsite-frontend.vercel.app/models/best.onnx';
                aiSession = await ort.InferenceSession.create(modelUrl, { executionProviders: ['wasm'] });
                $('aiEngineBadge').textContent = 'YOLOv8 ACTIVE';
                $('aiEngineBadge').className = 'badge badge-green';
                log('YOLOv8 Helmet Detection Model loaded successfully');

                setInterval(runAiInference, 130); // ~7-8 FPS AI inference
            } catch (err) {
                console.warn('AI Model load fallback to cloud bridge:', err);
                $('aiEngineBadge').textContent = 'AI ACTIVE (BRIDGE)';
            }
        }

        async function runAiInference() {
            if (!aiSession || isAiInferring) return;

            let sourceEl = null;
            if (activeRenderer === 'video' && liveVideo.videoWidth > 0) {
                sourceEl = liveVideo;
            } else if (activeRenderer === 'canvas' && liveCanvas.width > 0) {
                sourceEl = liveCanvas;
            }

            if (!sourceEl) return;
            isAiInferring = true;

            try {
                aiOffCtx.drawImage(sourceEl, 0, 0, 640, 640);
                const imgData = aiOffCtx.getImageData(0, 0, 640, 640);
                const pixels = imgData.data;

                const float32Data = new Float32Array(3 * 640 * 640);
                const channelSize = 640 * 640;
                for (let i = 0; i < channelSize; i++) {
                    const pIdx = i * 4;
                    float32Data[i] = pixels[pIdx] / 255.0;
                    float32Data[i + channelSize] = pixels[pIdx + 1] / 255.0;
                    float32Data[i + channelSize * 2] = pixels[pIdx + 2] / 255.0;
                }

                const inputTensor = new ort.Tensor('float32', float32Data, [1, 3, 640, 640]);
                const inputName = aiSession.inputNames[0];
                const outputMap = await aiSession.run({ [inputName]: inputTensor });
                const outputTensor = outputMap[aiSession.outputNames[0]];
                const outData = outputTensor.data;

                const numAnchors = 8400;
                const confThresh = 0.40;
                const boxes = [];

                for (let col = 0; col < numAnchors; col++) {
                    const s0 = outData[4 * numAnchors + col]; // Helmet
                    const s1 = outData[5 * numAnchors + col]; // NoHelmet
                    let clsId = s0 > s1 ? 0 : 1;
                    let score = s0 > s1 ? s0 : s1;

                    if (score >= confThresh) {
                        const xc = outData[0 * numAnchors + col];
                        const yc = outData[1 * numAnchors + col];
                        const w  = outData[2 * numAnchors + col];
                        const h  = outData[3 * numAnchors + col];
                        boxes.push({ clsId, score, x: xc - w / 2, y: yc - h / 2, w, h });
                    }
                }

                // NMS
                boxes.sort((a, b) => b.score - a.score);
                const nmsBoxes = [];
                const active = new Array(boxes.length).fill(true);
                for (let i = 0; i < boxes.length; i++) {
                    if (!active[i]) continue;
                    nmsBoxes.push(boxes[i]);
                    for (let j = i + 1; j < boxes.length; j++) {
                        if (!active[j]) continue;
                        const x1 = Math.max(boxes[i].x, boxes[j].x);
                        const y1 = Math.max(boxes[i].y, boxes[j].y);
                        const x2 = Math.min(boxes[i].x + boxes[i].w, boxes[j].x + boxes[j].w);
                        const y2 = Math.min(boxes[i].y + boxes[i].h, boxes[j].y + boxes[j].h);
                        const inter = Math.max(0, x2 - x1) * Math.max(0, y2 - y1);
                        const union = (boxes[i].w * boxes[i].h) + (boxes[j].w * boxes[j].h) - inter;
                        if (union > 0 && inter / union > 0.45) active[j] = false;
                    }
                }

                renderAIDetections(nmsBoxes);

                aiFrameCount++;
                const now = Date.now();
                if (now - lastAiFpsCheck >= 1000) {
                    $('aiFpsBadge').textContent = `AI: ${aiFrameCount} FPS`;
                    aiFrameCount = 0;
                    lastAiFpsCheck = now;
                }
            } catch (err) {
                console.warn('AI inference error:', err);
            } finally {
                isAiInferring = false;
            }
        }

        function renderAIDetections(boxes) {
            const container = $('footageBox');
            const rect = container.getBoundingClientRect();
            if (aiOverlay.width !== rect.width || aiOverlay.height !== rect.height) {
                aiOverlay.width = rect.width;
                aiOverlay.height = rect.height;
            }

            aiCtx.clearRect(0, 0, aiOverlay.width, aiOverlay.height);

            // Compute letterboxing offsets for object-fit: contain so bounding boxes line up perfectly
            let sourceEl = (activeRenderer === 'video' && liveVideo.videoWidth > 0) ? liveVideo : liveCanvas;
            const srcW = (sourceEl && (sourceEl.videoWidth || sourceEl.width)) || 640;
            const srcH = (sourceEl && (sourceEl.videoHeight || sourceEl.height)) || 360;

            const scale = Math.min(rect.width / srcW, rect.height / srcH);
            const displayedW = srcW * scale;
            const displayedH = srcH * scale;
            const offsetX = (rect.width - displayedW) / 2;
            const offsetY = (rect.height - displayedH) / 2;

            let helmetCount = 0;
            let violationCount = 0;

            boxes.forEach(box => {
                const isHelmet = box.clsId === 0;
                if (isHelmet) helmetCount++;
                else violationCount++;

                // Map 640x640 model coordinates to the letterboxed displayed video image
                const bx = offsetX + (box.x / 640) * displayedW;
                const by = offsetY + (box.y / 640) * displayedH;
                const bw = (box.w / 640) * displayedW;
                const bh = (box.h / 640) * displayedH;

                const boxColor = isHelmet ? '#10b981' : '#ef4444';
                const fillBg = isHelmet ? 'rgba(16, 185, 129, 0.15)' : 'rgba(239, 68, 68, 0.25)';
                const labelText = isHelmet
                    ? `🪖 HELMET ${(box.score * 100).toFixed(0)}%`
                    : `⚠️ NO HELMET ${(box.score * 100).toFixed(0)}%`;

                // Box
                aiCtx.fillStyle = fillBg;
                aiCtx.fillRect(bx, by, bw, bh);
                aiCtx.lineWidth = 3;
                aiCtx.strokeStyle = boxColor;
                aiCtx.strokeRect(bx, by, bw, bh);

                // Label
                aiCtx.font = 'bold 12px "JetBrains Mono", monospace';
                const textWidth = aiCtx.measureText(labelText).width;
                const tagY = Math.max(0, by - 22);
                aiCtx.fillStyle = boxColor;
                aiCtx.fillRect(bx, tagY, textWidth + 10, 22);
                aiCtx.fillStyle = '#ffffff';
                aiCtx.fillText(labelText, bx + 5, tagY + 15);
            });

            // Update Statistics
            $('statHelmetsCount').textContent = helmetCount;
            $('statViolationsCount').textContent = violationCount;
            const total = helmetCount + violationCount;
            const compliance = total > 0 ? Math.round((helmetCount / total) * 100) : 100;
            $('statComplianceRate').textContent = `${compliance}%`;

            if (violationCount > 0) {
                $('statSafetyBadge').textContent = 'VIOLATION DETECTED';
                $('statSafetyBadge').style.color = 'var(--red)';
                updateHelmetCard(true, false);
                syncHardwareDetection(false);
            } else if (helmetCount > 0) {
                $('statSafetyBadge').textContent = 'SAFE';
                $('statSafetyBadge').style.color = 'var(--green)';
                updateHelmetCard(true, true);
                syncHardwareDetection(true);
            } else {
                $('statSafetyBadge').textContent = 'SCANNING';
                $('statSafetyBadge').style.color = 'var(--cyan)';
            }
        }

        // Bridge detection events from broadcast tabs if any
        window.addEventListener('message', (event) => {
            if (event.data && event.data.type === 'HELMET_DETECTION') {
                const isDetected = event.data.helmetDetected;
                $('statHelmetsCount').textContent = event.data.helmetCount || 0;
                $('statViolationsCount').textContent = event.data.violationCount || 0;
                $('statComplianceRate').textContent = `${event.data.compliance || 100}%`;
                $('statSafetyBadge').textContent = event.data.status === 'NO_HELMET' ? 'VIOLATION DETECTED' : 'SAFE';
                $('statSafetyBadge').style.color = event.data.status === 'NO_HELMET' ? 'var(--red)' : 'var(--green)';
                updateHelmetCard(true, isDetected);
                syncHardwareDetection(isDetected);
            }
        });

        let lastHardwareSyncTime = 0;
        let lastSyncedState = null;
        async function syncHardwareDetection(detected) {
            const now = Date.now();
            if (lastSyncedState === detected && (now - lastHardwareSyncTime) < 5000) return;
            if (now - lastHardwareSyncTime < 2500) return;

            lastHardwareSyncTime = now;
            lastSyncedState = detected;
            try {
                await fetch(`${getBaseUrl()}/api/detection?helmet=${detected ? '1' : '0'}`);
            } catch (e) {}
        }

        // Backend Health Check
        async function checkBackend() {
            const badge = $('renderStatusBadge');
            try {
                const ctrl = new AbortController();
                const t = setTimeout(() => ctrl.abort(), 4000);
                const res = await fetch(`${CLOUD_BACKEND}/health`, { signal: ctrl.signal });
                clearTimeout(t);
                if (res.ok) {
                    const d = await res.json();
                    badge.textContent = `● Render Online (${d.uptimeSeconds}s up)`;
                    badge.style.color = 'var(--green)';
                }
            } catch (e) {
                badge.textContent = '◌ Render waking up...';
                badge.style.color = 'var(--amber)';
            }
        }
        checkBackend();
        setInterval(checkBackend, 12000);

        // ==========================================
        // Background Execution & Screen Wake Lock
        // Keeps website active, polling, & alarming even when tab is backgrounded
        // ==========================================
        let wakeLock = null;

        async function requestScreenWakeLock() {
            if ('wakeLock' in navigator) {
                try {
                    wakeLock = await navigator.wakeLock.request('screen');
                    wakeLock.addEventListener('release', () => {
                        wakeLock = null;
                    });
                } catch (err) {
                    console.log('WakeLock not granted:', err);
                }
            }
        }

        // Re-request wake lock if visibility changes back
        document.addEventListener('visibilitychange', () => {
            if (document.visibilityState === 'visible') {
                requestScreenWakeLock();
            }
        });

        // Background Web Worker Timer (Prevents browser from throttling poll loops in background)
        const workerBlob = new Blob([`
            setInterval(function() {
                postMessage('TICK');
            }, 300);
        `], { type: 'application/javascript' });

        const backgroundWorker = new Worker(URL.createObjectURL(workerBlob));
        backgroundWorker.onmessage = function(e) {
            // Heartbeat keeps refresh active regardless of browser background throttling
            if (!isRefreshing) {
                refresh();
            }
        };

        // User engagement hooks
        ['click', 'touchstart', 'keydown'].forEach(evt => {
            document.addEventListener(evt, () => {
                requestScreenWakeLock();
                getAudioContext();
            }, { once: true });
        });

        // Start Direct Stream & AI
        initDirectStream();
        initAI();
        requestScreenWakeLock();
    </script>
</body>

</html>
)rawliteral";

#endif
