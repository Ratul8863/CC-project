import { defineConfig } from 'vitest/config';
import react from '@vitejs/plugin-react';

export default defineConfig({
  plugins: [react()],
  server: {
    host: '127.0.0.1',
    port: 5173,
    proxy: {
      '/api': {
        // Override with STUDIO_API_TARGET to point the dev UI at another backend port.
        target:
          (globalThis as { process?: { env: Record<string, string | undefined> } }).process?.env
            .STUDIO_API_TARGET || 'http://127.0.0.1:3001',
        changeOrigin: true,
        // Forward browser aborts (the Stop button) to the backend so it can kill the
        // running program; by default the proxy keeps the upstream request alive.
        configure: (proxy) => {
          proxy.on('proxyReq', (proxyReq, _req, res) => {
            res.on('close', () => {
              if (!res.writableEnded) proxyReq.destroy();
            });
          });
        },
      },
    },
  },
  preview: {
    host: '127.0.0.1',
    port: 5173,
  },
  test: {
    environment: 'jsdom',
    globals: true,
    // e2e/ holds Playwright specs (run with `npm run test:e2e`), not vitest tests.
    exclude: ['e2e/**', 'node_modules/**', 'dist/**'],
  },
});
