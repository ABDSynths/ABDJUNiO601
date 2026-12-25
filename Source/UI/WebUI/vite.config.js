import { defineConfig } from 'vite';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const distDir = path.join(__dirname, 'dist');
const sharedRoot = path.resolve(__dirname, '..', '..', '..', 'ABDShared');
const bankManagerWorkspaceRoot = path.resolve(__dirname, '..', '..', '..', '..', 'ABDBankManager', 'packages', 'workspace', 'src');

const CLASSIC_RUNTIME_SCRIPTS = [
  'parts/wasm-backend-data.js',
  'parts/wasm-backend-libs.js',
  'parts/wasm-backend-audio.js',
  'parts/wasm-backend-sysex.js',
  'parts/wasm-backend-preset.js',
  'wasm-backend.js',
  'parts/modals-settings.js',
  'parts/modals-settings2.js',
  'parts/modals-settings3.js',
  'parts/modals-browser.js',
  'parts/modals-smartimport.js',
  'modals.js',
  'parts/bridge-core-globals.js',
  'parts/bridge-core-callnative.js',
  'parts/bridge-core-juce.js',
  'parts/bridge-core-lcd.js',
  'parts/bridge-core-model-visibility.js',
  'parts/bridge-core-ui-product-names.js',
  'parts/bridge-core-init-data.js',
  'parts/bridge-core-init-events1.js',
  'parts/bridge-core-init-ui.js',
  'parts/bridge-core-init-events2.js',
  'parts/bridge-core-init-theme.js',
  'bridge-core.js',
  'parts/ui-sliders-setup.js',
  'parts/ui-sliders-buttons.js',
  'parts/ui-sliders-input.js',
  'parts/ui-sliders-sync1.js',
  'parts/ui-sliders-sync2.js',
  'parts/ui-sliders-lfo.js',
  'ui-sliders.js',
  'ui-modals.js',
  'smart-import.js',
  'ui-keyboard.js',
  'parts/theme-delay.js',
  'parts/theme-nav.js',
  'parts/theme-delay-controls.js',
  'parts/theme-delay-views.js',
  'parts/theme-skins.js',
  'parts/theme-tapes.js',
  'theme-manager.js',
  'parts/service-detect.js',
  'parts/service-constants.js',
  'parts/service-mode-core.js',
  'parts/service-mode-render.js',
  'parts/service-mode-actions.js',
  'service.js',
  'parts/browser-core.js',
  'parts/browser-crud.js',
  'parts/browser-preset.js',
  'parts/browser-saveas.js',
  'parts/browser-file.js',
  'parts/browser-nav.js',
  'parts/browser-render-cat.js',
  'parts/browser-render-lib.js',
  'parts/browser-render-presets.js',
  'parts/browser-render-misc.js',
  'browser.js',
];

function touchRecursive(targetPath, now) {
  if (!fs.existsSync(targetPath)) return;
  const stat = fs.lstatSync(targetPath);
  if (stat.isDirectory()) {
    for (const entry of fs.readdirSync(targetPath)) {
      touchRecursive(path.join(targetPath, entry), now);
    }
  } else {
    fs.utimesSync(targetPath, now, now);
  }
}

const junioStaticCopy = () => ({
  name: 'junio-static-copy',
  apply: 'build',
  closeBundle() {
    fs.mkdirSync(distDir, { recursive: true });
    for (const scriptName of CLASSIC_RUNTIME_SCRIPTS) {
      const src = path.join(__dirname, scriptName);
      const dst = path.join(distDir, scriptName);
      if (fs.existsSync(src)) {
        fs.mkdirSync(path.dirname(dst), { recursive: true });
        fs.copyFileSync(src, dst);
      }
    }

    for (const staticName of ['favicon.ico', 'icon.png']) {
      const s = path.join(__dirname, staticName);
      if (fs.existsSync(s)) fs.copyFileSync(s, path.join(distDir, staticName));
    }

    for (const dirName of ['parts', 'wasm']) {
      const dSrc = path.join(__dirname, dirName);
      const dDst = path.join(distDir, dirName);
      if (fs.existsSync(dSrc)) {
        fs.cpSync(dSrc, dDst, { recursive: true });
      }
    }

    const ledSrc = path.join(__dirname, 'assets', 'led');
    const ledDst = path.join(distDir, 'assets', 'led');
    if (fs.existsSync(ledSrc)) {
      fs.cpSync(ledSrc, ledDst, { recursive: true });
    }

    // Touch outputs so CMake/MSBuild always detects WebUI changes and runs embed_resources.py
    touchRecursive(distDir, new Date());
    console.log('[junio-static-copy] Copied runtime scripts and assets/led/ to dist/');
  },
});

export default defineConfig({
  root: __dirname,
  base: './',
  publicDir: false,
  plugins: [junioStaticCopy()],
  resolve: {
    alias: {
      '@abdsynths/bank-manager-workspace': path.join(bankManagerWorkspaceRoot, 'index.js').replace(/\\/g, '/'),
    },
  },
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    assetsInlineLimit: 0,
    rollupOptions: {
      input: path.resolve(__dirname, 'index.html'),
      output: {
        entryFileNames: 'assets/[name].js',
        chunkFileNames: 'assets/[name].js',
        assetFileNames: 'assets/[name][extname]',
      },
    },
  },
});
