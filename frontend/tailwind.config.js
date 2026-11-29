/** @type {import('tailwindcss').Config} */
export default {
  content: [
    "./index.html",
    "./src/**/*.{js,ts,jsx,tsx}",
  ],
  darkMode: 'class',
  theme: {
    extend: {
      colors: {
        iotDark: {
          900: '#060a12',
          800: '#0b1322',
          700: '#111c30',
          600: '#1e2c47'
        }
      }
    },
  },
  plugins: [],
}
