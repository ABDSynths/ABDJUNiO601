// @vitest-environment node
/**
 * @file Tests/junoUnifiedBank.test.js
 * Tests: junoWorkspaceDriver (scanWorkspace real), junoUnifiedBankBridge, openJunoUnifiedBankModal.
 * Strictly < 200 lines.
 */

import { describe, expect, it, vi, beforeEach } from 'vitest';
import { writeZipStoreEntries, parseAbdbankBytes, bytesToBase64 } from '@abdsynths/bank-manager-workspace';

globalThis.window = globalThis.window || {};
globalThis.window.juce = {
  menuAction: vi.fn(),
  setParameter: vi.fn(),
  loadPreset: vi.fn(),
  selectLibrary: vi.fn(),
  confirmImportFile: vi.fn(),
};

vi.mock('@abdsynths/shared/utils/BanksStorage/index.js', () => {
  return {
    createWorkspaceStorageDriver: () => ({
      kind: 'mock',
      listTree: async () => ({ items: [] }),
      readFile: async () => ({ ok: false }),
      writeFileAtomic: async () => ({ ok: true }),
      pickBanksRootDir: async () => ({}),
    }),
  };
});

vi.mock('@abdsynths/shared/components/BankManager/index.js', () => {
  const UnifiedBankModal = vi.fn(function UnifiedBankModal() {
    this.open = vi.fn();
    this.close = vi.fn();
    this.setWorkspaceData = vi.fn();
  });
  return { UnifiedBankModal, openWorkspaceBackupModal: vi.fn() };
});

import { UnifiedBankModal, openWorkspaceBackupModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createJunoWorkspaceDriver } from '../Source/UI/WebUI/junoWorkspaceDriver.js';
import { createJunoUnifiedBankBridge } from '../Source/UI/WebUI/junoUnifiedBankBridge.js';

const enc = new TextEncoder();

beforeEach(() => { vi.clearAllMocks(); });

function makeJunoAbdbank(modelId, revision, contentHash, baseContentHash) {
  const manifest = { schemaVersion: 2, modelId, revision, contentHash, baseContentHash, bankName: 'Juno Bank' };
  return writeZipStoreEntries(new Map([
    ['manifest.json', enc.encode(JSON.stringify(manifest))],
    ['patches/bank.json', enc.encode('[]')],
  ]));
}

function createMemoryDriver() {
  const files = new Map();
  let tick = 1000;
  return {
    kind: 'memory',
    files,
    async listTree({ scopeModels = [] } = {}) {
      const items = [];
      for (const [relPath, rec] of files.entries()) {
        if (relPath.startsWith('_meta/')) continue;
        const fname = relPath.split('/').pop();
        if (fname === 'library.json' || fname.endsWith('.webp') || fname.endsWith('.meta.json')) continue;
        const parts = relPath.split('/');
        const modelId = parts.length >= 2 ? parts[1] : '';
        if (scopeModels.length && modelId && !scopeModels.includes(modelId)) continue;
        const dot = fname.lastIndexOf('.');
        items.push({ relPath, name: fname, ext: dot >= 0 ? fname.slice(dot) : '', sizeBytes: rec.bytes.length, mtimeMs: rec.mtimeMs, modelId });
      }
      return { ok: true, items };
    },
    async readFile(relPath, encoding = 'base64') {
      const rec = files.get(relPath);
      if (!rec) return { ok: false, error: 'Not found' };
      const content = encoding === 'utf8' ? new TextDecoder().decode(rec.bytes) : bytesToBase64(rec.bytes);
      return { ok: true, relPath, encoding, content };
    },
    async writeFileAtomic(relPath, content, encoding = 'utf8') {
      const bytes = encoding === 'utf8' ? new TextEncoder().encode(String(content)) : Uint8Array.from(atob(content), (c) => c.charCodeAt(0));
      files.set(relPath, { bytes, mtimeMs: ++tick, modelId: relPath.split('/')[1] || '' });
      return { ok: true, relPath };
    },
    async pickBanksRootDir() { return { ok: true }; },
  };
}

describe('junoUnifiedBank', () => {
  describe('junoWorkspaceDriver', () => {
    it('listBanks filtra .abdbank con rutas reales y respeta scopeModels', async () => {
      const mem = createMemoryDriver();
      const bank1 = makeJunoAbdbank('roland-juno106', '1', 'hash-A', '');
      await mem.writeFileAtomic('Roland/roland-juno106/Banks/Factory/Test01.abdbank', bytesToBase64(bank1), 'base64');
      const bank2 = makeJunoAbdbank('roland-juno60', '1', 'hash-B', '');
      await mem.writeFileAtomic('Roland/roland-juno60/Banks/User/Test02.abdbank', bytesToBase64(bank2), 'base64');
      const drv = createJunoWorkspaceDriver({ driver: mem });
      const banks = await drv.listBanks(['roland-juno106']);
      expect(banks.length).toBe(1);
      expect(banks[0].relPath).toBe('Roland/roland-juno106/Banks/Factory/Test01.abdbank');
      expect(banks[0].modelId).toBe('roland-juno106');
    });

    it('listBanks con scopeModels vacío devuelve todos los .abdbank Juno', async () => {
      const mem = createMemoryDriver();
      const bank1 = makeJunoAbdbank('roland-juno106', '1', 'hash-A', '');
      await mem.writeFileAtomic('Roland/roland-juno106/Banks/Factory/A.abdbank', bytesToBase64(bank1), 'base64');
      const bank2 = makeJunoAbdbank('roland-juno60', '1', 'hash-B', '');
      await mem.writeFileAtomic('Roland/roland-juno60/Banks/User/B.abdbank', bytesToBase64(bank2), 'base64');
      const drv = createJunoWorkspaceDriver({ driver: mem });
      const banks = await drv.listBanks([]);
      expect(banks.length).toBe(2);
    });

    it('readAbdbank / writeAbdbank round-trip y archivo inexistente -> null', async () => {
      const mem = createMemoryDriver();
      const drv = createJunoWorkspaceDriver({ driver: mem });
      const original = new Uint8Array([0xF0, 0x41, 0x30, 0x01, 1, 2, 3, 0xF7]);
      await expect(drv.writeAbdbank('Roland/roland-juno106/Banks/Factory/T.abdbank', original)).resolves.toBe(true);
      const readBack = await drv.readAbdbank('Roland/roland-juno106/Banks/Factory/T.abdbank');
      expect(readBack).toEqual(original);
      const missing = await drv.readAbdbank('no-existe.abdbank');
      expect(missing).toBeNull();
    });
  });

  describe('junoUnifiedBankBridge', () => {
    it('onLoadSlot envía patch de 18 bytes vía loadPreset y retorna true', async () => {
      globalThis.window.juce.loadPreset.mockResolvedValue(undefined);
      const bridge = createJunoUnifiedBankBridge({ hostBridge: {} });
      const raw = new Uint8Array(18);
      raw[0] = 0x40; raw[17] = 0x01;
      const ok = await bridge.onLoadSlot({ rawData: raw, slot: 3 }, 3, {});
      expect(ok).toBe(true);
      expect(globalThis.window.juce.loadPreset).toHaveBeenCalledWith(3);
    });

    it('onLoadSlot rechaza payload que no sea 18 bytes', async () => {
      const bridge = createJunoUnifiedBankBridge({ hostBridge: {} });
      const ok = await bridge.onLoadSlot({ rawData: new Uint8Array([1, 2, 3]) }, 0, {});
      expect(ok).toBe(false);
    });

    it('onLoadBank llama selectLibrary del host', async () => {
      globalThis.window.juce.selectLibrary.mockResolvedValue(undefined);
      const bridge = createJunoUnifiedBankBridge({ hostBridge: {} });
      const ok = await bridge.onLoadBank({ relPath: 'Roland/roland-juno106/Banks/Factory/T.abdbank', name: 'Test' });
      expect(ok).toBe(true);
      expect(globalThis.window.juce.selectLibrary).toHaveBeenCalledWith(0);
    });

    it('onImportTape y onLoadTape disparan bridge nativo real', async () => {
      globalThis.window.juce.confirmImportFile.mockResolvedValue(undefined);
      globalThis.window.juce.menuAction.mockResolvedValue(undefined);
      const bridge = createJunoUnifiedBankBridge({ hostBridge: {} });
      const file = new File([new Uint8Array([0xF0, 0x41, 0x30, 0xF7])], 'tape.syx', { type: 'application/octet-stream' });
      const r1 = await bridge.onImportTape(file);
      expect(r1.success).toBe(true);
      expect(globalThis.window.juce.menuAction).toHaveBeenCalledWith('handleImportSysex', expect.any(Uint8Array));
      const r2 = await bridge.onLoadTape();
      expect(r2.success).toBe(true);
      expect(globalThis.window.juce.menuAction).toHaveBeenCalledWith('handleLoadTape');
    });
  });

  describe('openJunoUnifiedBankModal', () => {
    it('monta modal con scopeModels de familia Juno y cierra limpio', async () => {
      const mod = await import('../Source/UI/WebUI/junoUnifiedBankModal.js');
      const handle = mod.openJunoUnifiedBankModal({ modelId: 'roland-juno106', hostBridge: {}, locale: 'es' });
      expect(handle.modal).toBeDefined();
      expect(typeof handle.close).toBe('function');
      handle.close();
    });

    it('onOpenBackup existe y respeta scopeModels de familia Juno', async () => {
      const mod = await import('../Source/UI/WebUI/junoUnifiedBankModal.js');
      const handle = mod.openJunoUnifiedBankModal({ modelId: 'roland-juno106', hostBridge: {}, locale: 'es' });
      expect(handle.modal).toBeDefined();
      const opts = UnifiedBankModal.mock.calls[0][0];
      expect(typeof opts.onOpenBackup).toBe('function');
      await opts.onOpenBackup();
      expect(openWorkspaceBackupModal).toHaveBeenCalledWith(expect.objectContaining({ scopeModels: ['roland-juno106', 'roland-juno60', 'roland-juno6', 'roland-hs60'] }));
      handle.close();
    });

    it('openWorkspaceBackupModal recibe models con 4 modelos Juno y carga inicial llama setWorkspaceData', async () => {
      vi.clearAllMocks();
      const mod = await import('../Source/UI/WebUI/junoUnifiedBankModal.js');
      const handle = mod.openJunoUnifiedBankModal({ modelId: 'roland-juno106', hostBridge: {}, locale: 'es' });
      expect(handle.modal).toBeDefined();
      await new Promise((r) => setTimeout(r, 0));
      expect(handle.modal.setWorkspaceData).toHaveBeenCalled();
      const opts = UnifiedBankModal.mock.calls[0][0];
      expect(typeof opts.onOpenBackup).toBe('function');
      await opts.onOpenBackup();
      const backupOpts = openWorkspaceBackupModal.mock.calls[0][0];
      expect(Array.isArray(backupOpts.models)).toBe(true);
      expect(backupOpts.models.length).toBe(4);
      expect(backupOpts.models.map((m) => m.modelId)).toEqual(['roland-juno106', 'roland-juno60', 'roland-juno6', 'roland-hs60']);
      handle.close();
    });
  });
});
