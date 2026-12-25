/**
 * ABDMCS48SE -- ui/fileIntake.js
 * Unified smart importer for .syx, .hex, .bin and .rom plus the shared FileDropRouter.
 */

import { createFileDropRouter } from '@abdsynths/shared/utils';

export function parseIntelHex(text) {
  const memory = new Map();
  let maxAddr = 0;
  let baseAddr = 0;

  for (const rawLine of String(text ?? '').split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line.startsWith(':')) continue;
    const byteCount = parseInt(line.substring(1, 3), 16);
    const address = parseInt(line.substring(3, 7), 16);
    const recordType = parseInt(line.substring(7, 9), 16);

    if (recordType === 0) {
      const fullAddr = baseAddr + address;
      for (let i = 0; i < byteCount; i++) {
        memory.set(fullAddr + i, parseInt(line.substring(9 + i * 2, 11 + i * 2), 16));
        if (fullAddr + i > maxAddr) maxAddr = fullAddr + i;
      }
    } else if (recordType === 1) {
      break;
    } else if (recordType === 2) {
      baseAddr = parseInt(line.substring(9, 13), 16) << 4;
    } else if (recordType === 4) {
      baseAddr = parseInt(line.substring(9, 13), 16) << 16;
    }
  }

  if (memory.size === 0) return new Uint8Array(0);
  let size = 1024;
  if (maxAddr >= 2048) size = 4096;
  else if (maxAddr >= 1024) size = 2048;

  const result = new Uint8Array(size);
  for (const [addr, value] of memory.entries()) {
    if (addr < size) result[addr] = value;
  }
  return result;
}

export function bytesToHex(bytes) {
  let hex = '';
  for (let i = 0; i < bytes.length; i++) hex += bytes[i].toString(16).padStart(2, '0');
  return hex;
}

export function uint8ArrayToBase64(bytes) {
  let binary = '';
  for (let i = 0; i < bytes.byteLength; i++) binary += String.fromCharCode(bytes[i]);
  return btoa(binary);
}

export function downloadSysExFile(hexStr, filename = 'patch.syx') {
  const clean = String(hexStr ?? '').replace(/[^0-9A-Fa-f]/g, '');
  const bytes = new Uint8Array(clean.length / 2);
  for (let i = 0; i < clean.length; i += 2) bytes[i / 2] = parseInt(clean.substring(i, i + 2), 16);
  const url = URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' }));
  const anchor = document.createElement('a');
  anchor.href = url;
  anchor.download = filename;
  document.body.appendChild(anchor);
  anchor.click();
  document.body.removeChild(anchor);
  URL.revokeObjectURL(url);
}

export function createFileIntake({ targetEl, callNative, notices, t, onImported } = {}) {
  const done = () => onImported?.();

  async function importSysExBytes(bytes, label) {
    const error = await callNative('importSysExDump', bytesToHex(bytes));
    if (error && typeof error === 'string' && error.length > 0) {
      notices.error(error);
      return false;
    }
    notices.success(t('messages.sysexImportSuccess', { name: label }));
    done();
    return true;
  }

  async function importRomBytes(bytes, name) {
    const error = await callNative('loadRawRomData', name, uint8ArrayToBase64(bytes));
    if (error && typeof error === 'string' && error.length > 0) {
      notices.error(error);
      return false;
    }
    notices.success(t('messages.dropRomSuccess', { name }));
    done();
    return true;
  }

  async function importSmartFile(file) {
    if (!file) return false;
    const name = String(file.name || '').toLowerCase();
    try {
      if (name.endsWith('.syx')) return await importSysExBytes(new Uint8Array(await file.arrayBuffer()), file.name);
      if (name.endsWith('.hex')) {
        const bytes = parseIntelHex(await file.text());
        if (bytes.length === 0) throw new Error(t('messages.hexInvalid'));
        return await importRomBytes(bytes, file.name);
      }
      if (name.endsWith('.bin') || name.endsWith('.rom')) {
        return await importRomBytes(new Uint8Array(await file.arrayBuffer()), file.name);
      }
      notices.warn(t('messages.unsupportedFile', { name: file.name }));
      return false;
    } catch (error) {
      notices.error(error?.message || error);
      return false;
    }
  }

  function pickFile() {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.syx,.hex,.bin,.rom';
    input.onchange = (event) => {
      const file = event.target.files && event.target.files[0];
      if (file) void importSmartFile(file);
    };
    input.click();
  }

  const router = createFileDropRouter(targetEl, {
    dragOverClass: 'drag-active',
    onDropError: (error) => notices.error(error?.message || error),
    onUnhandled: (file) => notices.warn(t('messages.unsupportedFile', { name: file?.name || '' })),
    routes: [
      { id: 'sysex', extensions: ['.syx'], handle: (file) => importSmartFile(file) },
      { id: 'rom', extensions: ['.hex', '.bin', '.rom'], handle: (file) => importSmartFile(file) },
    ],
  });

  return { router, importSmartFile, pickFile, destroy: () => router.destroy() };
}
