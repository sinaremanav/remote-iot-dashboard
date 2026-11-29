import React, { useEffect, useRef, useState } from 'react';
import { io } from 'socket.io-client';
import {
  Video, Maximize2, RotateCcw, Camera, ExternalLink,
  RefreshCw, ShieldAlert
} from 'lucide-react';

const CLOUD_BACKEND = 'https://camerastreamingsite.onrender.com';
const CLOUD_FRONTEND = 'https://camerastreamingsite-frontend.vercel.app';
const ROOM_ID = 'main-hub';
const ROOM_PASSWORD = 'cctv123';

const RTC_CONFIG = {
  iceServers: [
    { urls: 'stun:stun.l.google.com:19302' },
    { urls: 'stun:stun1.l.google.com:19302' },
    { urls: 'stun:stun2.l.google.com:19302' }
  ]
};

export default function CameraStream({
  doubleSpace = true,
  onToggleSpace,
  onAiUpdate,
  onAiDetection,
  confThreshold = 0.40,
  buzzerState = false,
  onToggleBuzzer,
  helmetStatus = 'UNKNOWN'
}) {
  const [streamMode, setStreamMode] = useState('direct'); // 'direct' | 'portal'
  const [streamStatus, setStreamStatus] = useState('connecting'); // 'connecting' | 'live' | 'no-broadcaster' | 'disconnected'
  const [protocolLabel, setProtocolLabel] = useState('Connecting...');
  const [resolution, setResolution] = useState('1280x720');
  const [aiStatus, setAiStatus] = useState('Loading YOLOv8...');
  const [aiFps, setAiFps] = useState('--');

  const containerRef = useRef(null);
  const videoRef = useRef(null);
  const canvasRef = useRef(null);
  const aiOverlayRef = useRef(null);

  const socketRef = useRef(null);
  const pcRef = useRef(null);
  const candidateQueueRef = useRef([]);
  const activeRendererRef = useRef('none'); // 'video' | 'canvas' | 'none'
  const confThresholdRef = useRef(confThreshold);

  useEffect(() => {
    confThresholdRef.current = confThreshold;
  }, [confThreshold]);

  // Initialize Native WebRTC & WebSocket Stream (Exact Match to SmartHelmet_ESP32/index.html)
  useEffect(() => {
    if (streamMode !== 'direct') return;

    let isMounted = true;
    let pendingFrame = null;
    let isFramePainting = false;
    const frameImgLoader = new Image();

    const requestFeedStream = (socket, broadcasterId, feedId) => {
      setProtocolLabel('Negotiating WebRTC (< 150ms)...');
      socket.emit('request-feed', { broadcasterId, feedId });
    };

    const handleOffer = async (socket, broadcasterId, feedId, sdp) => {
      if (pcRef.current) {
        pcRef.current.close();
      }

      const pc = new RTCPeerConnection(RTC_CONFIG);
      pcRef.current = pc;

      pc.ontrack = (event) => {
        if (!isMounted) return;
        const stream = event.streams[0] || new MediaStream([event.track]);
        const video = videoRef.current;
        const canvas = canvasRef.current;
        if (video) {
          video.srcObject = stream;
          video.muted = true;
          video.onloadedmetadata = () => {
            if (video.videoWidth && video.videoHeight) {
              setResolution(`${video.videoWidth}x${video.videoHeight}`);
            }
          };
          video.play().catch(() => {});
          video.style.display = 'block';
          if (canvas) canvas.style.display = 'none';
          activeRendererRef.current = 'video';
          setStreamStatus('live');
          setProtocolLabel('WebRTC UDP (< 150ms)');
        }
      };

      pc.onicecandidate = (event) => {
        if (event.candidate) {
          socket.emit('ice-candidate', {
            targetId: broadcasterId,
            feedId,
            candidate: event.candidate
          });
        }
      };

      await pc.setRemoteDescription(new RTCSessionDescription(sdp));

      for (const cand of candidateQueueRef.current) {
        try {
          await pc.addIceCandidate(new RTCIceCandidate(cand));
        } catch (e) {
          console.warn('Queued ICE error:', e);
        }
      }
      candidateQueueRef.current = [];

      const answer = await pc.createAnswer();
      await pc.setLocalDescription(answer);

      socket.emit('webrtc-answer', {
        targetId: broadcasterId,
        feedId,
        sdp: pc.localDescription
      });
    };

    const connectStream = () => {
      setStreamStatus('connecting');
      setProtocolLabel('Connecting to Signaling Server...');

      const socket = io(CLOUD_BACKEND, {
        transports: ['websocket', 'polling'],
        reconnectionAttempts: 20,
        reconnectionDelay: 1500
      });
      socketRef.current = socket;

      socket.on('connect', () => {
        if (!isMounted) return;
        setProtocolLabel('Joining CCTV Room...');

        socket.emit('join-room', {
          roomId: ROOM_ID,
          role: 'viewer',
          password: ROOM_PASSWORD,
          clientInfo: { label: 'Remote IoT Dashboard' }
        }, (res) => {
          if (!isMounted) return;
          if (res?.broadcasters?.length > 0) {
            const b = res.broadcasters[0];
            if (b.feeds?.length > 0) {
              requestFeedStream(socket, b.broadcasterId, b.feeds[0].feedId);
            }
          } else {
            setStreamStatus('no-broadcaster');
            setProtocolLabel('Waiting for Broadcaster');
          }
        });
      });

      socket.on('disconnect', () => {
        if (!isMounted) return;
        setStreamStatus('disconnected');
        setProtocolLabel('Signaling Disconnected');
      });

      socket.on('active-broadcasters', ({ broadcasters }) => {
        if (!isMounted) return;
        if (broadcasters && broadcasters.length > 0) {
          const b = broadcasters[0];
          if (b.feeds && b.feeds.length > 0) {
            requestFeedStream(socket, b.broadcasterId, b.feeds[0].feedId);
          }
        } else {
          setStreamStatus('no-broadcaster');
          setProtocolLabel('No Broadcaster Active');
        }
      });

      socket.on('broadcaster-joined', ({ broadcasterId, feeds }) => {
        if (!isMounted) return;
        if (feeds && feeds.length > 0) {
          requestFeedStream(socket, broadcasterId, feeds[0].feedId);
        }
      });

      socket.on('broadcaster-updated', ({ broadcasterId, feeds }) => {
        if (!isMounted) return;
        if (feeds && feeds.length > 0) {
          requestFeedStream(socket, broadcasterId, feeds[0].feedId);
        }
      });

      socket.on('broadcaster-left', () => {
        if (!isMounted) return;
        activeRendererRef.current = 'none';
        setStreamStatus('no-broadcaster');
        setProtocolLabel('Broadcaster Offline');
      });

      socket.on('webrtc-offer', async (data) => {
        if (!isMounted) return;
        const bId = data.broadcasterId || data.senderId;
        await handleOffer(socket, bId, data.feedId, data.sdp);
      });

      socket.on('ice-candidate', async (data) => {
        const cand = data.candidate;
        if (!cand) return;
        const pc = pcRef.current;
        if (pc && pc.remoteDescription) {
          try {
            await pc.addIceCandidate(new RTCIceCandidate(cand));
          } catch (e) {
            console.warn('ICE error:', e);
          }
        } else {
          candidateQueueRef.current.push(cand);
        }
      });

      // WebSocket Frame Dropping Fallback (Zero Lag)
      socket.on('video-frame', ({ frame }) => {
        if (!isMounted) return;
        if (activeRendererRef.current === 'video' && videoRef.current?.videoWidth > 0) {
          return;
        }
        if (isFramePainting) {
          pendingFrame = frame;
          return;
        }

        isFramePainting = true;
        frameImgLoader.onload = () => {
          if (!isMounted) return;
          const canvas = canvasRef.current;
          if (canvas) {
            if (canvas.width !== frameImgLoader.naturalWidth) {
              canvas.width = frameImgLoader.naturalWidth;
              canvas.height = frameImgLoader.naturalHeight;
              setResolution(`${frameImgLoader.naturalWidth}x${frameImgLoader.naturalHeight}`);
            }
            const ctx = canvas.getContext('2d');
            ctx.drawImage(frameImgLoader, 0, 0);

            if (activeRendererRef.current !== 'video') {
              activeRendererRef.current = 'canvas';
              if (videoRef.current) videoRef.current.style.display = 'none';
              canvas.style.display = 'block';
              setStreamStatus('live');
              setProtocolLabel('WebSocket Direct');
            }
          }
          isFramePainting = false;
          if (pendingFrame) {
            const next = pendingFrame;
            pendingFrame = null;
            frameImgLoader.src = next;
          }
        };
        frameImgLoader.src = frame;
      });
    };

    connectStream();

    return () => {
      isMounted = false;
      if (pcRef.current) {
        pcRef.current.close();
        pcRef.current = null;
      }
      if (socketRef.current) {
        socketRef.current.disconnect();
        socketRef.current = null;
      }
    };
  }, [streamMode]);

  // In-Browser YOLOv8 AI Helmet Detection Loop (Matches SmartHelmet_ESP32/index.html)
  useEffect(() => {
    if (streamMode !== 'direct') return;

    let isMounted = true;
    let aiSession = null;
    let isInferring = false;
    let intervalId = null;
    let frameCount = 0;
    let lastFpsCheck = Date.now();
    let lastHardwareSyncTime = 0;

    const offscreen = document.createElement('canvas');
    offscreen.width = 640;
    offscreen.height = 640;
    const offCtx = offscreen.getContext('2d', { willReadFrequently: true });

    const drawBoxes = (boxes) => {
      const overlay = aiOverlayRef.current;
      const container = containerRef.current;
      if (!overlay || !container) return;

      const rect = container.getBoundingClientRect();
      if (overlay.width !== rect.width || overlay.height !== rect.height) {
        overlay.width = rect.width;
        overlay.height = rect.height;
      }

      const ctx = overlay.getContext('2d');
      ctx.clearRect(0, 0, overlay.width, overlay.height);

      const sourceEl = (activeRendererRef.current === 'video' && videoRef.current?.videoWidth > 0)
        ? videoRef.current
        : canvasRef.current;

      const srcW = (sourceEl && (sourceEl.videoWidth || sourceEl.width)) || 640;
      const srcH = (sourceEl && (sourceEl.videoHeight || sourceEl.height)) || 360;

      const scale = Math.min(rect.width / srcW, rect.height / srcH);
      const displayedW = srcW * scale;
      const displayedH = srcH * scale;
      const offsetX = (rect.width - displayedW) / 2;
      const offsetY = (rect.height - displayedH) / 2;

      let helmetCount = 0;
      let violationCount = 0;

      boxes.forEach((box) => {
        const isHelmet = box.clsId === 0;
        if (isHelmet) helmetCount++;
        else violationCount++;

        const bx = offsetX + (box.x / 640) * displayedW;
        const by = offsetY + (box.y / 640) * displayedH;
        const bw = (box.w / 640) * displayedW;
        const bh = (box.h / 640) * displayedH;

        const boxColor = isHelmet ? '#10b981' : '#ef4444';
        const fillBg = isHelmet ? 'rgba(16, 185, 129, 0.15)' : 'rgba(239, 68, 68, 0.25)';
        const labelText = isHelmet
          ? `HELMET ${(box.score * 100).toFixed(0)}%`
          : `NO HELMET ${(box.score * 100).toFixed(0)}%`;

        ctx.fillStyle = fillBg;
        ctx.fillRect(bx, by, bw, bh);
        ctx.lineWidth = 3;
        ctx.strokeStyle = boxColor;
        ctx.strokeRect(bx, by, bw, bh);

        ctx.font = 'bold 12px "JetBrains Mono", monospace';
        const textWidth = ctx.measureText(labelText).width;
        const tagY = Math.max(0, by - 22);
        ctx.fillStyle = boxColor;
        ctx.fillRect(bx, tagY, textWidth + 10, 22);
        ctx.fillStyle = '#ffffff';
        ctx.fillText(labelText, bx + 5, tagY + 15);
      });

      const total = helmetCount + violationCount;
      const compliance = total > 0 ? Math.round((helmetCount / total) * 100) : 100;
      const safetyStatus = violationCount > 0 ? 'VIOLATION' : helmetCount > 0 ? 'SAFE' : 'SCANNING';

      if (onAiUpdate) {
        onAiUpdate({ helmetCount, violationCount, compliance, safetyStatus });
      }

      const now = Date.now();
      if (onAiDetection && (violationCount > 0 || helmetCount > 0) && now - lastHardwareSyncTime > 2500) {
        lastHardwareSyncTime = now;
        onAiDetection(violationCount === 0);
      }
    };

    const runInference = async () => {
      if (!aiSession || isInferring || !isMounted) return;

      const sourceEl = (activeRendererRef.current === 'video' && videoRef.current?.videoWidth > 0)
        ? videoRef.current
        : (activeRendererRef.current === 'canvas' && canvasRef.current?.width > 0)
        ? canvasRef.current
        : null;

      if (!sourceEl) return;
      isInferring = true;

      try {
        const ort = window.ort;
        offCtx.drawImage(sourceEl, 0, 0, 640, 640);
        const imgData = offCtx.getImageData(0, 0, 640, 640);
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
        const confThresh = confThresholdRef.current ?? 0.40;
        const boxes = [];

        for (let col = 0; col < numAnchors; col++) {
          const s0 = outData[4 * numAnchors + col];
          const s1 = outData[5 * numAnchors + col];
          const clsId = s0 > s1 ? 0 : 1;
          const score = s0 > s1 ? s0 : s1;

          if (score >= confThresh) {
            const xc = outData[0 * numAnchors + col];
            const yc = outData[1 * numAnchors + col];
            const w = outData[2 * numAnchors + col];
            const h = outData[3 * numAnchors + col];
            boxes.push({ clsId, score, x: xc - w / 2, y: yc - h / 2, w, h });
          }
        }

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

        drawBoxes(nmsBoxes);

        frameCount++;
        const now = Date.now();
        if (now - lastFpsCheck >= 1000) {
          setAiFps(`${frameCount}`);
          frameCount = 0;
          lastFpsCheck = now;
        }
      } catch (err) {
        console.warn('AI inference error:', err);
      } finally {
        isInferring = false;
      }
    };

    const initAI = async () => {
      if (typeof window.ort === 'undefined') {
        setAiStatus('AI CDN Standby');
        return;
      }
      try {
        setAiStatus('Loading YOLOv8...');
        window.ort.env.wasm.numThreads = 1;
        window.ort.env.wasm.simd = true;
        const modelUrl = `${CLOUD_FRONTEND}/models/best.onnx`;
        aiSession = await window.ort.InferenceSession.create(modelUrl, { executionProviders: ['wasm'] });
        if (!isMounted) return;
        setAiStatus('YOLOv8 ACTIVE');
        intervalId = setInterval(runInference, 140);
      } catch (err) {
        console.warn('YOLOv8 load fallback:', err);
        if (isMounted) setAiStatus('AI Cloud Bridge');
      }
    };

    initAI();

    return () => {
      isMounted = false;
      if (intervalId) clearInterval(intervalId);
    };
  }, [streamMode, onAiUpdate, onAiDetection]);

  // Bridge detection events from broadcast tabs if any (matches SmartHelmet_ESP32)
  useEffect(() => {
    const handleMsg = (event) => {
      if (event.data && event.data.type === 'HELMET_DETECTION') {
        const isDetected = event.data.helmetDetected;
        if (onAiUpdate) {
          onAiUpdate({
            helmetCount: event.data.helmetCount || 0,
            violationCount: event.data.violationCount || 0,
            compliance: event.data.compliance || 100,
            safetyStatus: event.data.status === 'NO_HELMET' ? 'VIOLATION' : 'SAFE'
          });
        }
        if (onAiDetection) {
          onAiDetection(isDetected);
        }
      }
    };
    window.addEventListener('message', handleMsg);
    return () => window.removeEventListener('message', handleMsg);
  }, [onAiUpdate, onAiDetection]);

  // Screen WakeLock: Keeps screen active and prevents background video freeze
  useEffect(() => {
    let wakeLock = null;
    const requestLock = async () => {
      if ('wakeLock' in navigator) {
        try {
          wakeLock = await navigator.wakeLock.request('screen');
        } catch (e) {}
      }
    };
    requestLock();
    const handleVis = () => {
      if (document.visibilityState === 'visible') requestLock();
    };
    document.addEventListener('visibilitychange', handleVis);
    return () => {
      document.removeEventListener('visibilitychange', handleVis);
      if (wakeLock) wakeLock.release().catch(() => {});
    };
  }, []);

  const handleReconnect = () => {
    if (pcRef.current) {
      pcRef.current.close();
      pcRef.current = null;
    }
    if (socketRef.current) {
      socketRef.current.disconnect();
      socketRef.current = null;
    }
    setStreamStatus('connecting');
    setProtocolLabel('Reconnecting...');
    setStreamMode('portal');
    setTimeout(() => setStreamMode('direct'), 100);
  };

  const toggleFullscreen = () => {
    const el = containerRef.current;
    if (!el) return;
    if (!document.fullscreenElement) {
      el.requestFullscreen?.() || el.webkitRequestFullscreen?.();
    } else {
      document.exitFullscreen?.() || document.webkitExitFullscreen?.();
    }
  };

  return (
    <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-4 md:p-5 shadow-2xl relative overflow-hidden space-y-4">
      {/* Header with Camera Details & Mode Selectors */}
      <div className="flex flex-wrap items-center justify-between gap-3 border-b border-slate-800 pb-3.5">
        <div className="flex items-center gap-3">
          <div className="p-2 bg-rose-500/10 border border-rose-500/30 rounded-xl text-rose-400">
            <Video className="w-5 h-5 animate-pulse" />
          </div>
          <div>
            <div className="flex items-center gap-2">
              <span className="relative flex h-2 w-2">
                <span className={`animate-ping absolute inline-flex h-full w-full rounded-full ${
                  streamStatus === 'live' ? 'bg-emerald-400 opacity-75' : 'bg-rose-400 opacity-75'
                }`} />
                <span className={`relative inline-flex rounded-full h-2 w-2 ${
                  streamStatus === 'live' ? 'bg-emerald-500' : 'bg-rose-500'
                }`} />
              </span>
              <span className="text-[11px] uppercase tracking-widest font-mono text-rose-400 font-bold">
                {streamStatus === 'live' ? 'LIVE SURVEILLANCE FEED' : 'CAMERA SURVEILLANCE'}
              </span>
              <span className="text-[10px] px-2 py-0.5 rounded-full bg-cyan-500/10 border border-cyan-500/30 text-cyan-300 font-mono">
                {aiStatus} {aiFps !== '--' ? `• ${aiFps} FPS` : ''}
              </span>
            </div>
            <h2 className="text-base md:text-lg font-bold tracking-tight text-white flex items-center gap-2 mt-0.5">
              CAM-01 Entrance Barrier Footage
              <span className={`text-[11px] px-2 py-0.5 rounded-full font-mono border ${
                streamStatus === 'live'
                  ? 'bg-emerald-500/10 border-emerald-500/30 text-emerald-400'
                  : 'bg-slate-900 border-slate-700 text-cyan-300'
              }`}>
                {protocolLabel}
              </span>
            </h2>
          </div>
        </div>

        {/* Video Mode & Action Toolbar */}
        <div className="flex items-center gap-2 flex-wrap">
          <div className="bg-slate-900 border border-slate-700/80 rounded-xl p-1 flex items-center gap-1">
            <button
              onClick={() => setStreamMode('direct')}
              className={`px-2.5 py-1 rounded-lg text-xs font-bold transition-all ${
                streamMode === 'direct'
                  ? 'bg-cyan-500/20 text-cyan-400 border border-cyan-500/40'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Direct Stream
            </button>
            <button
              onClick={() => setStreamMode('portal')}
              className={`px-2.5 py-1 rounded-lg text-xs font-bold transition-all ${
                streamMode === 'portal'
                  ? 'bg-purple-500/20 text-purple-400 border border-purple-500/40'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
            >
              Cloud Portal
            </button>
          </div>

          {onToggleBuzzer && (
            <button
              onClick={onToggleBuzzer}
              className={`px-3 py-1.5 rounded-xl text-xs font-bold transition-all flex items-center gap-1.5 border ${
                buzzerState
                  ? 'bg-rose-600 hover:bg-rose-500 text-white border-rose-500 shadow-md shadow-rose-600/30 animate-pulse'
                  : 'bg-slate-900 hover:bg-slate-800 border-slate-700 text-slate-300'
              }`}
              title="Toggle Hardware Buzzer & Alarm"
            >
              <ShieldAlert className="w-3.5 h-3.5" />
              {buzzerState ? 'Buzzer: ALARM ON' : 'Buzzer: OFF'}
            </button>
          )}

          {onToggleSpace && (
            <button
              onClick={onToggleSpace}
              className="px-2.5 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
            >
              <Maximize2 className="w-3.5 h-3.5 text-cyan-400" />
              {doubleSpace ? 'Double Space' : 'Standard'}
            </button>
          )}

          <button
            onClick={toggleFullscreen}
            className="px-2.5 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
          >
            <Maximize2 className="w-3.5 h-3.5 text-slate-400" />
            Full Screen
          </button>

          <button
            onClick={handleReconnect}
            className="px-2.5 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
          >
            <RotateCcw className="w-3.5 h-3.5 text-slate-400" />
            Reconnect
          </button>

          <a
            href={`${CLOUD_FRONTEND}/?role=broadcaster`}
            target="_blank"
            rel="noopener noreferrer"
            className="px-3 py-1.5 rounded-xl text-xs font-bold bg-cyan-600 hover:bg-cyan-500 text-white flex items-center gap-1.5 shadow-md shadow-cyan-600/20 transition-all"
          >
            <Camera className="w-3.5 h-3.5" />
            Broadcast Webcam <ExternalLink className="w-3 h-3" />
          </a>
        </div>
      </div>

      {/* Main Video Viewport (Exact Match to SmartHelmet_ESP32/index.html) */}
      <div
        ref={containerRef}
        className={`w-full rounded-2xl overflow-hidden border border-slate-700/80 bg-black relative shadow-2xl flex items-center justify-center transition-all duration-300 ${
          doubleSpace ? 'h-[460px] md:h-[560px]' : 'h-[340px] md:h-[400px]'
        }`}
      >
        {/* Floating Top Surveillance Overlay */}
        <div className="absolute top-3.5 left-3.5 right-3.5 z-30 flex items-center justify-between pointer-events-none">
          <div className="flex items-center gap-2">
            <div className="px-2.5 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-xs font-mono font-bold flex items-center gap-2">
              <span className="w-2 h-2 rounded-full bg-rose-500 animate-ping" />
              <span className="text-white">LIVE SURVEILLANCE</span>
            </div>
            <div className="hidden sm:block px-3 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-xs font-mono text-cyan-300 font-semibold tracking-wider">
              CAM-01: ENTRANCE BARRIER
            </div>
          </div>

          <div className="flex items-center gap-2">
            <span className={`px-2.5 py-1 rounded-md text-xs font-mono font-bold border backdrop-blur-md ${
              helmetStatus === 'HELMET'
                ? 'bg-emerald-950/85 border-emerald-500/60 text-emerald-300'
                : helmetStatus === 'NO_HELMET'
                ? 'bg-rose-950/85 border-rose-500/60 text-rose-300 animate-pulse'
                : 'bg-amber-950/85 border-amber-500/60 text-amber-300'
            }`}>
              {helmetStatus === 'HELMET'
                ? 'HELMET DETECTED (SAFE)'
                : helmetStatus === 'NO_HELMET'
                ? 'NO HELMET (VIOLATION)'
                : 'AI SCANNING...'}
            </span>
          </div>
        </div>

        {/* Floating Bottom Telemetry Overlay */}
        <div className="absolute bottom-3.5 left-3.5 z-30 flex items-center gap-2 flex-wrap pointer-events-none">
          <span className="px-2.5 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-[11px] font-mono text-slate-300">
            {resolution}
          </span>
          <span className="px-2.5 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-[11px] font-mono text-slate-300">
            30 FPS
          </span>
          <span className="px-2.5 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-[11px] font-mono text-emerald-400 font-bold">
            {protocolLabel}
          </span>
        </div>

        {/* MODE 1: Direct WebRTC / Canvas Video Element + AI Overlay Canvas */}
        {streamMode === 'direct' && (
          <>
            <video
              ref={videoRef}
              autoPlay
              playsInline
              muted
              className="w-full h-full object-contain bg-black z-10"
              style={{ display: 'none' }}
            />
            <canvas
              ref={canvasRef}
              className="w-full h-full object-contain bg-black z-10"
              style={{ display: 'none' }}
            />
            <canvas
              ref={aiOverlayRef}
              className="absolute inset-0 w-full h-full pointer-events-none z-20"
            />

            {streamStatus !== 'live' && (
              <div className="absolute inset-0 z-20 bg-slate-950/95 flex flex-col items-center justify-center p-6 text-center space-y-4">
                <div className="w-14 h-14 rounded-full border-4 border-cyan-500/20 border-t-cyan-500 animate-spin flex items-center justify-center">
                  <Video className="w-6 h-6 text-cyan-400 animate-pulse" />
                </div>

                <div className="space-y-1">
                  <h3 className="text-base md:text-lg font-bold text-white">
                    {streamStatus === 'connecting'
                      ? 'Connecting to Live Camera Stream...'
                      : streamStatus === 'no-broadcaster'
                      ? 'No Camera Broadcast Active on Room "main-hub"'
                      : 'Stream Signal Standby'}
                  </h3>
                  <p className="text-xs text-slate-400 max-w-md">
                    {streamStatus === 'no-broadcaster'
                      ? 'Click "Start Broadcaster Webcam" below or open camerastreamingsite-frontend.vercel.app/?role=broadcaster to stream your camera.'
                      : 'Negotiating direct zero-latency WebRTC stream with camerastreamingsite.onrender.com...'}
                  </p>
                </div>

                <div className="flex items-center gap-3 pt-2">
                  <a
                    href={`${CLOUD_FRONTEND}/?role=broadcaster`}
                    target="_blank"
                    rel="noopener noreferrer"
                    className="px-5 py-2.5 bg-gradient-to-r from-cyan-600 to-blue-600 hover:from-cyan-500 hover:to-blue-500 text-white rounded-xl text-xs font-bold shadow-lg shadow-cyan-600/20 flex items-center gap-2 transition-all active:scale-95"
                  >
                    <Camera className="w-4 h-4" /> Start Broadcaster Webcam
                  </a>

                  <button
                    onClick={handleReconnect}
                    className="px-4 py-2.5 bg-slate-800 hover:bg-slate-700 border border-slate-700 text-slate-200 rounded-xl text-xs font-semibold flex items-center gap-2 transition-all"
                  >
                    <RefreshCw className="w-3.5 h-3.5" /> Retry
                  </button>
                </div>
              </div>
            )}
          </>
        )}

        {/* MODE 2: Cloud Portal Embedded Frame (Clean Embedded View) */}
        {streamMode === 'portal' && (
          <iframe
            src={`${CLOUD_FRONTEND}/?role=viewer&embedded=1`}
            title="Cloud Camera Portal"
            className="w-full h-full border-0 z-10"
            allow="camera; microphone; display-capture; autoplay"
          />
        )}
      </div>
    </div>
  );
}
