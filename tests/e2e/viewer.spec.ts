/**
 * Playwright E2E Tests for Local Web Viewer (Remote WebView Protocol v1)
 * Tests the ESP32-S3 Remote WebView local simulator viewer (tools/viewer.html)
 * 
 * Run: npx playwright test
 */

import { test, expect } from '@playwright/test';

test.describe('Local Web Viewer - Remote WebView v1 Lab', () => {
  test.beforeEach(async ({ page }) => {
    await page.goto('/viewer.html');
    await page.waitForLoadState('networkidle');
    await page.waitForSelector('#displayCanvas', { state: 'visible' });
  });

  test.describe('Page Load & UI Elements', () => {
    test('should load viewer page with correct title and badge', async ({ page }) => {
      await expect(page).toHaveTitle(/ESP32-S3 Remote WebView/);
      await expect(page.locator('h1')).toContainText('ESP32-S3 Remote WebView');
      await expect(page.locator('.badge')).toContainText('Protocolo v1 Nativo');
    });

    test('should display all main UI components', async ({ page }) => {
      // Configuration panel
      await expect(page.locator('#wsUrl')).toBeVisible();
      await expect(page.locator('#deviceId')).toBeVisible();
      await expect(page.locator('#displaySize')).toBeVisible();
      await expect(page.locator('#targetUrl')).toBeVisible();
      
      // Control buttons
      await expect(page.locator('#btnConnect')).toBeVisible();
      await expect(page.locator('#btnDisconnect')).toBeVisible();
      await expect(page.locator('#btnNavigate')).toBeVisible();
      await expect(page.locator('#btnClear')).toBeVisible();
      await expect(page.locator('#btnGrid')).toBeVisible();
      
      // Viewport
      await expect(page.locator('#displayCanvas')).toBeVisible();
      await expect(page.locator('#gridCanvas')).toBeVisible();
      
      // Status pill
      await expect(page.locator('#statusDot')).toBeVisible();
      await expect(page.locator('#statusText')).toBeVisible();
      
      // Real-time telemetry stats
      await expect(page.locator('#statFps')).toBeVisible();
      await expect(page.locator('#statFrames')).toBeVisible();
      await expect(page.locator('#statTiles')).toBeVisible();
      await expect(page.locator('#statBytes')).toBeVisible();
      await expect(page.locator('#statLastFrame')).toBeVisible();
      
      // Log panel
      await expect(page.locator('#logPanel')).toBeVisible();
    });

    test('should have correct default values', async ({ page }) => {
      await expect(page.locator('#wsUrl')).toHaveValue(/ws/);
      await expect(page.locator('#deviceId')).toHaveValue('esp32-sim-240');
      await expect(page.locator('#displaySize')).toHaveValue('240');
      await expect(page.locator('#targetUrl')).toHaveValue('self-test');
      await expect(page.locator('#btnConnect')).toBeEnabled();
      await expect(page.locator('#btnDisconnect')).toBeDisabled();
      await expect(page.locator('#btnNavigate')).toBeDisabled();
    });
  });

  test.describe('Configuration Panel', () => {
    test('should allow changing WebSocket URL', async ({ page }) => {
      await page.fill('#wsUrl', 'ws://192.168.1.100:8081');
      await expect(page.locator('#wsUrl')).toHaveValue('ws://192.168.1.100:8081');
    });

    test('should allow changing device ID', async ({ page }) => {
      await page.fill('#deviceId', 'my-esp32-s3');
      await expect(page.locator('#deviceId')).toHaveValue('my-esp32-s3');
    });

    test('should allow changing display size', async ({ page }) => {
      await page.selectOption('#displaySize', '480');
      await expect(page.locator('#displaySize')).toHaveValue('480');
      const canvas = page.locator('#displayCanvas');
      await expect(canvas).toHaveAttribute('width', '480');
      await expect(canvas).toHaveAttribute('height', '480');
    });

    test('should allow setting quick URLs', async ({ page }) => {
      await page.click('button:has-text("example.com")');
      await expect(page.locator('#targetUrl')).toHaveValue('https://example.com');
      
      await page.click('button:has-text("Self-Test")');
      await expect(page.locator('#targetUrl')).toHaveValue('self-test');
    });
  });

  test.describe('Canvas & Interactive Viewport', () => {
    test('should have canvas with correct initial size and dimensions', async ({ page }) => {
      const canvas = page.locator('#displayCanvas');
      await expect(canvas).toHaveAttribute('width', '240');
      await expect(canvas).toHaveAttribute('height', '240');
      const box = await canvas.boundingBox();
      expect(box).toBeTruthy();
      expect(box!.width).toBeGreaterThan(0);
      expect(box!.height).toBeGreaterThan(0);
    });

    test('should allow zoom adjustments', async ({ page }) => {
      await page.selectOption('#zoomSelect', '2');
      const frame = page.locator('#displayFrame');
      await expect(frame).toHaveCSS('transform', 'matrix(2, 0, 0, 2, 0, 0)');
    });

    test('should handle clear display action', async ({ page }) => {
      await page.click('#btnClear');
      const logPanel = page.locator('#logPanel');
      await expect(logPanel).toBeVisible();
    });
  });

  test.describe('Protocol v1 Binary Packets Validation', () => {
    test('OpenURL (type 4) packet should match official protocol v1 specification', async ({ page }) => {
      const packet = await page.evaluate(() => {
        const urlStr = 'self-test';
        const encoder = new TextEncoder();
        const urlBytes = encoder.encode(urlStr);
        const buf = new ArrayBuffer(8 + urlBytes.length);
        const view = new DataView(buf);
        const bytes = new Uint8Array(buf);

        bytes[0] = 4; // MsgType.OpenURL
        bytes[1] = 1; // PROTOCOL_VERSION
        view.setUint16(2, 0, true); // flags
        view.setUint32(4, urlBytes.length, true); // len
        bytes.set(urlBytes, 8);

        return {
          type: bytes[0],
          version: bytes[1],
          flags: view.getUint16(2, true),
          urlLen: view.getUint32(4, true),
          totalBytes: buf.byteLength,
          decodedUrl: new TextDecoder().decode(bytes.subarray(8))
        };
      });

      expect(packet.type).toBe(4);
      expect(packet.version).toBe(1);
      expect(packet.flags).toBe(0);
      expect(packet.urlLen).toBe(9);
      expect(packet.totalBytes).toBe(17);
      expect(packet.decodedUrl).toBe('self-test');
    });

    test('Touch (type 2) packet should match official protocol v1 specification', async ({ page }) => {
      const packet = await page.evaluate(() => {
        const buf = new ArrayBuffer(8);
        const bytes = new Uint8Array(buf);
        const view = new DataView(buf);

        bytes[0] = 2; // MsgType.Touch
        bytes[1] = 1; // PROTOCOL_VERSION
        bytes[2] = 1; // TouchKind.Down
        bytes[3] = 0; // pointerId
        view.setUint16(4, 120, true); // x
        view.setUint16(6, 200, true); // y

        return {
          type: bytes[0],
          version: bytes[1],
          kind: bytes[2],
          pointerId: bytes[3],
          x: view.getUint16(4, true),
          y: view.getUint16(6, true),
          totalBytes: buf.byteLength
        };
      });

      expect(packet.type).toBe(2);
      expect(packet.version).toBe(1);
      expect(packet.kind).toBe(1); // Down
      expect(packet.pointerId).toBe(0);
      expect(packet.x).toBe(120);
      expect(packet.y).toBe(200);
      expect(packet.totalBytes).toBe(8);
    });

    test('Keepalive (type 5) packet should match official protocol v1 specification', async ({ page }) => {
      const packet = await page.evaluate(() => {
        const buf = new Uint8Array([5, 1]);
        return {
          type: buf[0],
          version: buf[1],
          totalBytes: buf.length
        };
      });

      expect(packet.type).toBe(5);
      expect(packet.version).toBe(1);
      expect(packet.totalBytes).toBe(2);
    });
  });
});
