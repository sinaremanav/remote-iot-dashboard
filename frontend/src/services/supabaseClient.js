import { createClient } from '@supabase/supabase-js';
import { io } from 'socket.io-client';

const SUPABASE_URL = import.meta.env.VITE_SUPABASE_URL || 'https://nzknwzmifomcihprebxf.supabase.co';
const SUPABASE_ANON_KEY = import.meta.env.VITE_SUPABASE_ANON_KEY || 'sb_publishable_lpkGydBmtn5J-u1QwZt4eQ_nTc-9mmW';
const BACKEND_URL = import.meta.env.VITE_BACKEND_URL || 'https://remote-iot-dashboard.onrender.com';

export const supabase = createClient(SUPABASE_URL, SUPABASE_ANON_KEY);

export const socket = io(BACKEND_URL, {
  transports: ['websocket', 'polling'],
  reconnectionAttempts: 20,
  reconnectionDelay: 1000
});
