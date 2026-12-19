import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

export default defineConfig({
  base: '/Kairo/',
  plugins: [svelte()],
  server: { port: 5188 },
});
