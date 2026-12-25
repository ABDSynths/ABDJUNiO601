/**
 * ABDJUNiO601 — Source/UI/WebUI/junio-navbar-host.js
 * Mounts canonical ABDShared SynthNavBar inside #top-bar while preserving HUD IDs.
 * Strictly < 130 lines. 0 #hex/rgb literals.
 */

import '@abdsynths/shared/styles/components/navbar.css';
import './junio-navbar-host.css';
import { createSynthNavBar } from '@abdsynths/shared/components';
import { openJunioAboutDialog } from './junio-about-host.js';
import { openJunoUnifiedBankModal } from './junoUnifiedBankModal.js';
import { initJunoTapeImport, openJunoTapeImportPicker } from './junoTapeImport.js';

function buildJunioNavMenus() {
  return [
    {
      name: 'File',
      items: [
        { label: 'Preset Browser...', action: 'showBrowser' },
        { label: 'Unified Bank Manager (Workspace)...', action: 'openUnifiedBankManager' },
        { separator: true },
        {
          label: 'Import',
          labelEs: 'Importar',
          submenu: [
            { label: 'Import SysEx / Syx...', labelEs: 'Importar SysEx / Syx...', action: 'menu:handleImportSysex' },
            { label: 'Import CSV...', labelEs: 'Importar CSV...', action: 'menu:handleImportCsv' },
            { label: 'Import JSON / JNO...', labelEs: 'Importar JSON / JNO...', action: 'menu:handleImportJson' },
            { separator: true },
            { label: 'Load Tape (.WAV)...', labelEs: 'Cargar Cinta (.WAV)...', action: 'menu:handleLoadTape' },
          ],
        },
        { separator: true },
        { label: 'Exit', action: 'menu:exit' },
      ],
    },
    {
      name: 'Edit',
      items: [
        { label: 'Undo', action: 'menu:undo' },
        { label: 'Redo', action: 'menu:redo' },
        { separator: true },
        { label: 'Copy SysEx Data', action: 'copySysEx' },
        { label: 'Randomize Sound', action: 'menu:handleRandomize' },
        { label: 'Panic (All Notes Off)', action: 'menu:panic' },
        { separator: true },
        { label: 'MIDI TX', action: 'menu:toggleMidiOut' },
        { separator: true },
        { label: 'General Settings...', action: 'settings:general' },
      ],
    },
    {
      name: 'Service',
      nameEs: 'Servicio',
      items: [
        { label: 'Calibration Settings...', labelEs: 'Calibración...', action: 'settings:calibration' },
        { label: 'Voice Diagnostics...', labelEs: 'Diagnóstico de Voces...', action: 'settings:diagnostics' },
      ],
    },
    {
      name: 'Help',
      nameEs: 'Ayuda',
      items: [
        { label: 'Check for Updates...', labelEs: 'Buscar Actualizaciones...', action: 'checkForUpdates' },
        { separator: true },
        { label: 'About ABD JUNiO 601...', labelEs: 'Acerca de ABD JUNiO 601...', action: 'about' },
      ],
    },
    {
      name: 'Browser',
      items: [
        { label: 'Open Preset Browser...', action: 'showBrowser' },
        { label: 'Unified Bank Manager (Workspace)...', action: 'openUnifiedBankManager' },
      ],
    },
  ];
}

function handleNavAction(action) {
  if (!action) return;
  if (action === 'menu:handleLoadTape' || action === 'loadTape') { openJunoTapeImportPicker(); return; }
  if (action === 'showBrowser') { window.showBrowser?.(); return; }
  if (action === 'copySysEx') { window.copySysExToClipboard?.(); return; }
  if (action === 'about') { openJunioAboutDialog(); return; }
  if (action === 'openUnifiedBankManager') { openJunoUnifiedBankModal({ modelId: 'roland-juno106', locale: 'es' }); return; }
  if (action.startsWith('settings:')) {
    const tab = action.slice('settings:'.length);
    window.switchTab?.(tab);
    window.showGlobalSettings?.(tab);
    return;
  }
  if (action.startsWith('menu:')) {
    window.juce?.menuAction?.(action.slice('menu:'.length));
  }
}

export function initJunioNavBar() {
  const topBar = document.getElementById('top-bar');
  if (!topBar || topBar.dataset.navMounted === '1') return null;
  topBar.dataset.navMounted = '1';
  initJunoTapeImport();

  const hud = document.createElement('div');
  hud.className = 'abd-navbar-hud-group';

  const tapeBtn = document.createElement('button');
  tapeBtn.type = 'button';
  tapeBtn.id = 'junio-load-tape-btn';
  tapeBtn.className = 'junio-nav-hud-btn junio-nav-tape-btn';
  tapeBtn.textContent = 'TAPE (.WAV)';
  tapeBtn.title = 'Load Roland Juno-60 / Juno-106 FSK Cassette Tape (.WAV)';
  tapeBtn.addEventListener('click', () => openJunoTapeImportPicker());
  hud.appendChild(tapeBtn);

  const hudClasses = {
    'wasm-audio-toggle-btn': 'junio-nav-hud-btn',
    'model-profile-select': 'junio-nav-hud-select',
    'active-model-spec': 'junio-nav-hud-spec',
  };
  for (const [id, cls] of Object.entries(hudClasses)) {
    const el = document.getElementById(id);
    if (el) {
      el.removeAttribute('style');
      el.classList.add(cls);
      hud.appendChild(el);
    }
  }

  topBar.replaceChildren();
  return createSynthNavBar({
    container: topBar,
    brand: { title: 'ABD JUNiO', subtitle: '601' },
    brandPosition: 'right',
    menus: buildJunioNavMenus(),
    aboutDialog: false,
    enableGlobalShortcuts: false,
    rightSlot: hud,
    onAction: handleNavAction,
  });
}

if (typeof document !== 'undefined') {
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', initJunioNavBar);
  else initJunioNavBar();
}
