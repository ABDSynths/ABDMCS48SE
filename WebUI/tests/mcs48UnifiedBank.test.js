// @vitest-environment node
/**
 * ABDMCS48SE -- mcs48UnifiedBank.test.js
 * Tests: mcs48WorkspaceDriver (scanWorkspace real), mcs48UnifiedBankModal,
 * openMcs48UnifiedBankModal. Strictly < 200 lines.
 */

import { describe, expect, it, vi } from 'vitest';
import { writeZipStoreEntries, parseAbdbankBytes, bytesToBase64 } from '@abdsynths/bank-manager-workspace';

globalThis.window = globalThis.window || {};
globalThis.window.juce = {
  menuAction: vi.fn(),
  setParameter: vi.fn(),
  loadPreset: vi.fn(),
  selectLibrary: vi.fn(),
  confirmImportFile: vi.fn(),
};

vi.mock('@abdsynths/shared/utils/BanksStorage/index.js', () => ({
  createWorkspaceStorageDriver: (options = {}) => options.driver || {
    kind: 'mock',
    listTree: async () => ({ items: [] }),
    readFile: async () => ({ ok: false }),
    writeFileAtomic: async () => ({ ok: true }),
    pickBanksRootDir: async () => ({}),
  },
}));

vi.mock('@abdsynths/shared/components/BankManager/index.js', () => {
  const UnifiedBankModal = vi.fn(function UnifiedBankModal() {
    this.open = vi.fn();
    this.close = vi.fn();
    this.setWorkspaceData = vi.fn();
  });
  return { UnifiedBankModal, openWorkspaceBackupModal: vi.fn() };
});

import { UnifiedBankModal, openWorkspaceBackupModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createMcs48WorkspaceDriver } from '../src/ui/mcs48WorkspaceDriver.js';
import { openMcs48UnifiedBankModal } from '../src/ui/mcs48UnifiedBankModal.js';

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
        const dot = fname.lastIndexOf('.');
        items.push({ relPath, name: fname, ext: dot >= 0 ? fname.slice(dot) : '', sizeBytes: rec.bytes.length, mtimeMs: rec.mtimeMs, modelId: '' });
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
      files.set(relPath, { bytes, mtimeMs: ++tick });
      return { ok: true, relPath };
    },
    async pickBanksRootDir() { return { ok: true }; },
  };
}

describe('mcs48UnifiedBank', () => {
  describe('mcs48WorkspaceDriver', () => {
    it('listBanks filtra .abdbank con rutas reales y respeta scopeModels', async () => {
      const mem = createMemoryDriver();
      const bank1 = writeZipStoreEntries(new Map([
        ['manifest.json', new TextEncoder().encode(JSON.stringify({ modelId: 'abd_mcs48', bankName: 'Bank1' }))],
        ['patches/p01.json', new TextEncoder().encode('{}')],
      ]));
      await mem.writeFileAtomic('abd_mcs48/Banks/Factory/Test01.abdbank', bytesToBase64(bank1), 'base64');
      const drv = createMcs48WorkspaceDriver({ driver: mem });
      const banks = await drv.listBanks(['abd_mcs48']);
      expect(banks.length).toBe(1);
      expect(banks[0].relPath).toBe('abd_mcs48/Banks/Factory/Test01.abdbank');
      expect(banks[0].modelId).toBe('abd_mcs48');
    });

    it('listBanks devuelve todos los .abdbank del sinte', async () => {
      const mem = createMemoryDriver();
      const bank1 = writeZipStoreEntries(new Map([
        ['manifest.json', new TextEncoder().encode(JSON.stringify({ modelId: 'abd_mcs48', bankName: 'BankA' }))],
        ['patches/p01.json', new TextEncoder().encode('{}')],
      ]));
      await mem.writeFileAtomic('abd_mcs48/Banks/Factory/A.abdbank', bytesToBase64(bank1), 'base64');
      const drv = createMcs48WorkspaceDriver({ driver: mem });
      const banks = await drv.listBanks(['abd_mcs48']);
      expect(banks.length).toBe(1);
    });

    it('readAbdbank / writeAbdbank round-trip y archivo inexistente -> null', async () => {
      const mem = createMemoryDriver();
      const drv = createMcs48WorkspaceDriver({ driver: mem });
      const original = new Uint8Array([0xF0, 0x00, 0x20, 0x33, 0x01, 0x10, 0x10, 0xF7]);
      await expect(drv.writeAbdbank('abd_mcs48/Banks/Factory/T.abdbank', original)).resolves.toBe(true);
      const readBack = await drv.readAbdbank('abd_mcs48/Banks/Factory/T.abdbank');
      expect(readBack).toEqual(original);
      const missing = await drv.readAbdbank('no-existe.abdbank');
      expect(missing).toBeNull();
    });
  });

  describe('openMcs48UnifiedBankModal', () => {
    it('monta modal con scopeModels de familia MCS-48 y cierra limpio', async () => {
      const mod = await import('../src/ui/mcs48UnifiedBankModal.js');
      const handle = mod.openMcs48UnifiedBankModal({ modelId: 'abd_mcs48', locale: 'es' });
      expect(handle.modal).toBeDefined();
      expect(typeof handle.close).toBe('function');
      handle.close();
    });

    it('onOpenBackup existe y respeta scopeModels y models de MCS-48', async () => {
      const mod = await import('../src/ui/mcs48UnifiedBankModal.js');
      const handle = mod.openMcs48UnifiedBankModal({ modelId: 'abd_mcs48', locale: 'es' });
      expect(handle.modal).toBeDefined();
      const opts = UnifiedBankModal.mock.calls[0][0];
      expect(typeof opts.onOpenBackup).toBe('function');
      await opts.onOpenBackup();
      expect(openWorkspaceBackupModal).toHaveBeenCalledWith(expect.objectContaining({
        scopeModels: ['abd_mcs48'],
        models: expect.arrayContaining([
          expect.objectContaining({ modelId: 'abd_mcs48' }),
        ]),
      }));
      handle.close();
    });

    it('carga inicial llama setWorkspaceData tras listBanks', async () => {
      vi.clearAllMocks();
      const mod = await import('../src/ui/mcs48UnifiedBankModal.js');
      const handle = mod.openMcs48UnifiedBankModal({ modelId: 'abd_mcs48', locale: 'es' });
      expect(handle.modal).toBeDefined();
      await new Promise((r) => setTimeout(r, 0));
      expect(handle.modal.setWorkspaceData).toHaveBeenCalled();
      handle.close();
    });
  });
});
