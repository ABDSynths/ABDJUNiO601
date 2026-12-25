// WebUI/src/app/junoHistory.js — Historial de JUNiO 601 (Undo/Redo + Compare A/B).
// < 80 L.
import { createHistoryManager } from '@abdsynths/shared/utils';

export function createJunoHistory(opts = {}) {
  return createHistoryManager({
    maxSteps: 50,
    coalesceMs: 350,
    ...opts,
  });
}
