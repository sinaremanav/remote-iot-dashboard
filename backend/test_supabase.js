require('dotenv').config();
const { createClient } = require('@supabase/supabase-js');

const SUPABASE_URL = process.env.SUPABASE_URL;
const SUPABASE_KEY = process.env.SUPABASE_SERVICE_ROLE_KEY || process.env.SUPABASE_ANON_KEY;

console.log('Testing Supabase Connection to:', SUPABASE_URL);

const supabase = createClient(SUPABASE_URL, SUPABASE_KEY, {
  auth: { persistSession: false }
});

async function check() {
  try {
    const { data, error } = await supabase.from('device_state').select('*').limit(1);
    if (error) {
      console.log('Query result error:', error.message);
      if (error.code === '42P01' || error.message.includes('relation "public.device_state" does not exist')) {
        console.log('TABLES_NOT_FOUND: The tables have not been created yet in SQL Editor.');
      }
    } else {
      console.log('SUCCESS: Connected to Supabase! device_state table exists. Rows:', data.length);
    }
  } catch (err) {
    console.error('Connection exception:', err);
  }
}

check();
