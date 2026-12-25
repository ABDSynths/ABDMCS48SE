/**
 * @file mcs48WorkspaceDriver.js
 * @brief Adaptador sobre createWorkspaceStorageDriver + scanWorkspace + parseAbdbankBytes
 *        con decodeFile SÍNCRONO y scopeModels de la familia MCS-48.
 * Strictly < 200 lines.
 */

import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { scanWorkspace, bytesToBase64, base64ToBytes } from '@abdsynths/bank-manager-workspace';

const MCS48_MODEL_IDS = ['abd_mcs48'];
const MCS48_MODEL_NAMES = ['ABD MCS-48 Micro-Synth'];

export function createMcs48WorkspaceDriver(options = {}) {
  const driver = options.driver || createWorkspaceStorageDriver({});

  const mcs48Registry = {
    decodeFile(_bytes, hints) {
      return {
        modelId: hints?.folderModelId || null,
        confidence: hints?.folderModelId ? 'high' : 'none',
        bankName: String(hints?.relPath || '').split('/').pop() || '',
        formatId: 'mcs48',
      };
    },
  };

  const mcs48ModelCatalog = MCS48_MODEL_IDS.map((modelId, i) => ({
    modelId,
    modelName: MCS48_MODEL_NAMES[i],
    brand: 'ABD Synths',
  }));

  async function listBanks(scopeModels = MCS48_MODEL_IDS) {
    const result = await scanWorkspace({
      driver,
      registry: mcs48Registry,
      scopeModels,
      modelCatalog: mcs48ModelCatalog,
    });
    return result.banks.map((b) => ({
      relPath: b.relPath,
      name: b.name,
      modelId: b.modelId || '',
      brand: b.brand || '',
      modelName: b.modelName || '',
      kind: b.kind || 'Banks',
      origin: b.origin || 'user',
      coverHash: b.coverHash,
      coverDataUrl: b.coverDataUrl ?? null,
      revision: b.revision || 1,
      contentHash: b.contentHash,
      outOfPlace: b.outOfPlace,
    }));
  }

  async function readAbdbank(relPath) {
    const res = await driver.readFile?.(relPath, 'base64').catch(() => null);
    if (!res?.ok || !res.content) return null;
    return base64ToBytes(res.content);
  }

  async function writeAbdbank(relPath, bytes) {
    const res = await driver.writeFileAtomic?.(relPath, bytesToBase64(bytes), 'base64').catch(() => null);
    return Boolean(res?.ok);
  }

  async function pickBanksRootDir() {
    await driver.pickBanksRootDir?.().catch(() => null);
  }

  return {
    kind: driver.kind || 'unknown',
    listBanks,
    readAbdbank,
    writeAbdbank,
    pickBanksRootDir,
  };
}
