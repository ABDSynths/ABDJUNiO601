/**
 * ABDJUNiO601 — Source/UI/WebUI/junio-about-host.js
 * Shared AboutDialog (@abdsynths/shared/components) replacing legacy #modal-about.
 * Strictly < 70 lines. 0 #hex/rgb literals.
 */

import '@abdsynths/shared/styles/components/about-dialog.css';
import { createAboutDialog } from '@abdsynths/shared/components';

let _aboutInstance = null;

export function getJunioAboutDialog() {
  if (!_aboutInstance && typeof document !== 'undefined') {
    _aboutInstance = createAboutDialog({
      id: 'about-modal-backdrop',
      appName: 'ABD JUNiO 601',
      subtitle: 'Polyphonic DCO Synthesizer — Native / Web',
      description: 'Emulación de precisión del sintetizador polifónico DCO/VCF con chorus BBD estereofónico y modo híbrido Super Six.',
      version: '1.3.0',
      buildNumber: 100,
      repo: 'ABDSynths/ABDJUNiO601',
      manualUrl: 'https://github.com/ABDSynths/ABDJUNiO601#readme',
    });
  }
  return _aboutInstance;
}

export function openJunioAboutDialog() {
  const dlg = getJunioAboutDialog();
  if (!dlg) return null;
  dlg.open();
  return dlg;
}

export function closeJunioAboutDialog() {
  _aboutInstance?.close?.();
}

if (typeof window !== 'undefined') {
  window.getAboutDialog = getJunioAboutDialog;
  window.openAboutDialog = openJunioAboutDialog;
  window.showAbout = openJunioAboutDialog;
  window.hideAbout = closeJunioAboutDialog;
}
