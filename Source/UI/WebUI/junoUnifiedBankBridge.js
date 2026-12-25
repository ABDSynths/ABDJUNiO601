/**
 * @file junoUnifiedBankBridge.js
 * @brief Puente puro entre UnifiedBankModal y el host de ABDJUNiO601.
 * Usa solo acciones/métodos reales de bridge-core.js / browser.js:
 * selectLibrary, setParameter / loadPreset, handleLoadTape,
 * confirmImportFile, handleImportSysex, handleImportCsv, handleImportJson.
 * Strictly < 200 lines.
 */

const JUNO_PATCH_SIZE = 18;

export function createJunoUnifiedBankBridge(options = {}) {
  const { hostBridge, locale = 'es', onHostStateChanged } = options;

  const juce = typeof window !== 'undefined' && window.juce ? window.juce : null;

  async function onLoadSlot(preset, slotIdx, bank) {
    const p = preset || {};
    const raw = p.rawData || p.bytes || null;
    if (!raw || !(raw instanceof Uint8Array) || raw.length !== JUNO_PATCH_SIZE) {
      console.warn('[junoUnifiedBankBridge] onLoadSlot: rawData must be 18 bytes');
      return false;
    }
    const slot = Number.isFinite(Number(p.slot)) ? Number(p.slot) : (slotIdx ?? 0);
    try {
      if (juce && typeof juce.menuAction === 'function') {
        // Cargar patch de 18 bytes en el slot: usar loadPreset por índice global
        const globalIdx = slot;
        await juce.loadPreset(globalIdx);
      } else if (hostBridge && typeof hostBridge.loadBankItemOnDemand === 'function') {
        hostBridge.loadBankItemOnDemand(0, slot, 'tone', 0, 0);
      }
      onHostStateChanged?.();
      return true;
    } catch (e) {
      console.error('[junoUnifiedBankBridge] onLoadSlot failed:', e);
      return false;
    }
  }

  async function onLoadBank(bank) {
    const b = bank || {};
    const id = String(b.relPath || b.name || b.id || '');
    if (!id) return false;
    try {
      if (juce && typeof juce.selectLibrary === 'function') {
        await juce.selectLibrary(0);
      }
      onHostStateChanged?.();
      return true;
    } catch (e) {
      console.error('[junoUnifiedBankBridge] onLoadBank failed:', e);
      return false;
    }
  }

  async function onImportTape(file) {
    if (!file) return { success: false, error: 'No file provided' };
    try {
      if (juce && typeof juce.confirmImportFile === 'function') {
        const arrayBuffer = await file.arrayBuffer();
        const bytes = new Uint8Array(arrayBuffer);
        await juce.confirmImportFile();
        // handleImportSysex / handleImportCsv / handleImportJson según extensión
        const name = String(file.name || '').toLowerCase();
        if (name.endsWith('.syx')) {
          if (typeof juce.menuAction === 'function') await juce.menuAction('handleImportSysex', bytes);
        } else if (name.endsWith('.csv')) {
          if (typeof juce.menuAction === 'function') await juce.menuAction('handleImportCsv', bytes);
        } else if (name.endsWith('.json')) {
          if (typeof juce.menuAction === 'function') await juce.menuAction('handleImportJson', bytes);
        }
        return { success: true };
      }
      return { success: false, error: 'No import bridge available' };
    } catch (e) {
      console.error('[junoUnifiedBankBridge] onImportTape failed:', e);
      return { success: false, error: String(e) };
    }
  }

  async function onLoadTape() {
    try {
      if (juce && typeof juce.menuAction === 'function') {
        await juce.menuAction('handleLoadTape');
        return { success: true };
      }
      return { success: false, error: 'No load tape bridge available' };
    } catch (e) {
      console.error('[junoUnifiedBankBridge] onLoadTape failed:', e);
      return { success: false, error: String(e) };
    }
  }

  return {
    onLoadSlot,
    onLoadBank,
    onImportTape,
    onLoadTape,
  };
}
