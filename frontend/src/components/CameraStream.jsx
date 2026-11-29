import React, { useEffect, useRef, useState } from 'react';
import { io } from 'socket.io-client';
import { 
  Video, Maximize2, RotateCcw, Camera, ExternalLink, 
  Wifi, ShieldCheck, AlertCircle, RefreshCw 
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

export default function CameraStream({ doubleSpace = true, onToggleSpace }) {
  const [streamMode, setStreamMode] = useState('direct'); // 'direct' (WebRTC/WS like ESP32 site), 'portal' (Vercel iframe)
  const [streamStatus, setStreamStatus] = useState('connecting'); // 'connecting', 'live', 'no-broadcaster', 'disconnected'
  const [protocolLabel, setProtocolLabel] = useState('Connecting...');
  const [resolution, setResolution] = useState('1280x720');
  const [isBroadcasterActive, setIsBroadcasterActive] = useState(false);

  const containerRef = useRef(null);
  const videoRef = useRef(null);
  const canvasRef = useRef(null);

  const socketRef = useRef(null);
  const pcRef = useRef(null);
  const candidateQueueRef = useRef([]);
  const activeRendererRef = useRef('none'); // 'video' | 'canvas'

  // Initialize Native WebRTC & WebSocket Stream (Exact Match to ESP32 Firmware Site)
  useEffect(() => {
    if (streamMode !== 'direct') return;

    let isMounted = true;
    let pendingFrame = null;
    let isFramePainting = false;
    const frameImgLoader = new Image();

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
          clientInfo: { label: 'Remote IoT Dashboard React' }
        }, (res) => {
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
          setIsBroadcasterActive(true);
          const b = broadcasters[0];
          if (b.feeds && b.feeds.length > 0) {
            requestFeedStream(socket, b.broadcasterId, b.feeds[0].feedId);
          }
        } else {
          setIsBroadcasterActive(false);
          setStreamStatus('no-broadcaster');
          setProtocolLabel('No Broadcaster Active');
        }
      });

      socket.on('broadcaster-joined', ({ broadcasterId, feeds }) => {
        if (!isMounted) return;
        setIsBroadcasterActive(true);
        if (feeds && feeds.length > 0) {
          requestFeedStream(socket, broadcasterId, feeds[0].feedId);
        }
      });

      socket.on('webrtc-offer', async (data) => {
        if (!isMounted) return;
        const bId = data.broadcasterId || data.senderId;
        const fId = data.feedId;
        const sdp = data.sdp;
        await handleOffer(socket, bId, fId, sdp);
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

      // WebSocket Frame Dropping Fallback
      socket.on('video-frame', ({ feedId, frame }) => {
        if (!isMounted) return;
        if (activeRendererRef.current === 'video' && videoRef.current && videoRef.current.videoWidth > 0) {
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
          video.play().catch(() => {});
          video.style.display = 'block';
          if (canvas) canvas.style.display = 'none';
          activeRendererRef.current = 'video';
          setStreamStatus('live');
          setProtocolLabel('WebRTC UDP (< 150ms)');
          if (video.videoWidth) {
            setResolution(`${video.videoWidth}x${video.videoHeight}`);
          }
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

      // Flush queued candidates
      for (const cand of candidateQueueRef.current) {
        try {
          await pc.addIceCandidate(new RTCIceCandidate(cand));
        } catch (e) {
          console.warn('Queued ICE candidate error:', e);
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
    setProtocolLabel('Reconnecting stream...');
    // Toggle mode momentarily to retrigger effect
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
    <div className="bg-iotDark-800 border border-slate-800 rounded-3xl p-5 md:p-6 shadow-2xl relative overflow-hidden space-y-5">
      {/* Header with Camera Details & Mode Selectors */}
      <div className="flex flex-wrap items-center justify-between gap-4 border-b border-slate-800 pb-4">
        <div className="flex items-center gap-3">
          <div className="p-2.5 bg-rose-500/10 border border-rose-500/30 rounded-2xl text-rose-400">
            <Video className="w-5 h-5 animate-pulse" />
          </div>
          <div>
            <div className="flex items-center gap-2">
              <span className="relative flex h-2.5 w-2.5">
                <span className={`animate-ping absolute inline-flex h-full w-full rounded-full ${
                  streamStatus === 'live' ? 'bg-emerald-400 opacity-75' : 'bg-rose-400 opacity-75'
                }`} />
                <span className={`relative inline-flex rounded-full h-2.5 w-2.5 ${
                  streamStatus === 'live' ? 'bg-emerald-500' : 'bg-rose-500'
                }`} />
              </span>
              <span className="text-xs uppercase tracking-widest font-mono text-rose-400 font-bold">
                {streamStatus === 'live' ? 'LIVE SURVEILLANCE FEED' : 'CAMERA SURVEILLANCE'}
              </span>
            </div>
            <h2 className="text-lg md:text-xl font-bold tracking-tight text-white flex items-center gap-2 mt-0.5">
              CAM-01 Entrance Barrier Footage
              <span className={`text-xs px-2.5 py-0.5 rounded-full font-mono border ${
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
          {/* Engine Selector */}
          <div className="bg-slate-900 border border-slate-700/80 rounded-xl p-1 flex items-center gap-1">
            <button
              onClick={() => setStreamMode('direct')}
              className={`px-3 py-1.5 rounded-lg text-xs font-bold transition-all ${
                streamMode === 'direct'
                  ? 'bg-cyan-500/20 text-cyan-400 border border-cyan-500/40 shadow-sm'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
              title="Native Zero-Latency WebRTC Stream (Matches ESP32 Site)"
            >
              Direct Stream (WebRTC)
            </button>
            <button
              onClick={() => setStreamMode('portal')}
              className={`px-3 py-1.5 rounded-lg text-xs font-bold transition-all ${
                streamMode === 'portal'
                  ? 'bg-purple-500/20 text-purple-400 border border-purple-500/40 shadow-sm'
                  : 'text-slate-400 hover:text-slate-200'
              }`}
              title="Embedded Cloud Portal Frame"
            >
              Cloud Portal
            </button>
          </div>

          {onToggleSpace && (
            <button
              onClick={onToggleSpace}
              className="px-3 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
              title="Toggle Double Viewport Space"
            >
              <Maximize2 className="w-3.5 h-3.5 text-cyan-400" />
              {doubleSpace ? 'Double Space (580px)' : 'Standard (400px)'}
            </button>
          )}

          <button
            onClick={toggleFullscreen}
            className="px-3 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
            title="Full Screen Video"
          >
            <Maximize2 className="w-3.5 h-3.5 text-slate-400" />
            Full Screen
          </button>

          <button
            onClick={handleReconnect}
            className="px-3 py-1.5 rounded-xl text-xs font-semibold bg-slate-900 hover:bg-slate-800 border border-slate-700 text-slate-300 flex items-center gap-1.5 transition-all"
            title="Reconnect Live Video Stream"
          >
            <RotateCcw className="w-3.5 h-3.5 text-slate-400" />
            Reconnect
          </button>

          <a
            href={`${CLOUD_FRONTEND}/?role=broadcaster`}
            target="_blank"
            rel="noopener noreferrer"
            className="px-3.5 py-1.5 rounded-xl text-xs font-bold bg-cyan-600 hover:bg-cyan-500 text-white flex items-center gap-1.5 shadow-md shadow-cyan-600/20 transition-all"
          >
            <Camera className="w-3.5 h-3.5" />
            Broadcast Webcam <ExternalLink className="w-3 h-3" />
          </a>
        </div>
      </div>

      {/* Main Video Viewport (Exact Look & Feel of ESP32 Website) */}
      <div 
        ref={containerRef}
        className={`w-full rounded-2xl overflow-hidden border border-slate-700/80 bg-slate-950 relative shadow-2xl flex items-center justify-center transition-all duration-300 ${
          doubleSpace ? 'h-[500px] md:h-[580px]' : 'h-[360px] md:h-[420px]'
        }`}
      >
        {/* Floating Top Surveillance Overlay */}
        <div className="absolute top-4 left-4 z-20 flex items-center gap-2">
          <div className="px-2.5 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-xs font-mono font-bold flex items-center gap-2">
            <span className="w-2 h-2 rounded-full bg-rose-500 animate-ping" />
            <span className="text-white">LIVE</span>
          </div>
          <div className="px-3 py-1 rounded-md bg-black/75 backdrop-blur-md border border-slate-700/60 text-xs font-mono text-cyan-300 font-semibold tracking-wider">
            CAM-01: ENTRANCE BARRIER
          </div>
        </div>

        {/* Floating Bottom Telemetry Overlay */}
        <div className="absolute bottom-4 left-4 z-20 flex items-center gap-2 flex-wrap">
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

        {/* MODE 1: Direct WebRTC / Canvas Video Element (Exact Match to ESP32 Firmware) */}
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

            {/* Standby & Connecting Overlay (Identical to ESP32 Site) */}
            {streamStatus !== 'live' && (
              <div className="absolute inset-0 z-10 bg-slate-950/95 flex flex-col items-center justify-center p-6 text-center space-y-4">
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
                      ? 'Click the button below to turn on your laptop/phone webcam as the security camera for this gate.'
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

        {/* MODE 2: Cloud Portal Embedded Frame */}
        {streamMode === 'portal' && (
          <iframe
            src={`${CLOUD_FRONTEND}/?role=viewer`}
            title="Cloud Camera Portal"
            className="w-full h-full border-0 z-10"
            allow="camera; microphone; display-capture; autoplay"
          />
        )}
      </div>
    </div>
  );
}
