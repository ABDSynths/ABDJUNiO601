// WebUI/src/app/junoNotices.js — Servicio de avisos de JUNiO 601.
// < 40 L.
import { createNoticeService } from '@abdsynths/shared/components';

export function createJunoNotices(opts = {}) {
  return createNoticeService({
    doc: typeof document !== 'undefined' ? document : null,
    autoHideMs: 4500,
    maxVisible: 3,
    ...opts,
  });
}
