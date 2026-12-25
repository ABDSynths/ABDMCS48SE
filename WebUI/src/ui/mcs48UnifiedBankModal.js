/**
 * @file mcs48UnifiedBankModal.js
 * @brief Función openMcs48UnifiedBankModal: monta UnifiedBankModal con scopeModels
 *        de la familia MCS-48 y metadatos reales de abd_mcs48.json.
 * Strictly < 200 lines.
 */

import { openWorkspaceBackupModal, UnifiedBankModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { createWorkspaceBackup, inspectBackupRestorePlan, applyWorkspaceBackup } from '@abdsynths/bank-manager-workspace';
import { createMcs48WorkspaceDriver } from './mcs48WorkspaceDriver.js';

const MCS48_MODEL_IDS = ['abd_mcs48'];
const MCS48_MODEL_NAMES = ['ABD MCS-48 Micro-Synth'];

export function openMcs48UnifiedBankModal({ modelId = 'abd_mcs48', locale = 'es', onClose } = {}) {
  const storageDriver = createWorkspaceStorageDriver({});
  const wsDriver = createMcs48WorkspaceDriver({ driver: storageDriver });
  const modelCatalog = MCS48_MODEL_IDS.map((mid, i) => ({
    modelId: mid,
    modelName: MCS48_MODEL_NAMES[i],
    brand: 'ABD Synths',
  }));

  const modal = new UnifiedBankModal({
    modelId,
    locale,
    badge: 'MCS48',
    title: 'ABDMCS48SE — BANK MANAGER',
    size: 'xl',
    mode: 'modal',
    closedby: 'any',
    closeLabel: locale === 'es' ? 'Cerrar' : 'Close',
    scopeModels: MCS48_MODEL_IDS,
    modelCatalog,
    banks: [],
    onLoadSlot: () => false,
    onLoadBank: () => false,
    onOpenBackup: () => openWorkspaceBackupModal({
      banks: [],
      scopeModels: MCS48_MODEL_IDS,
      models: modelCatalog,
      locale,
      onCreateBackup: ({ selectedModels }) => createWorkspaceBackup({ driver: storageDriver, scopeModels: MCS48_MODEL_IDS, selectedModels }),
      onInspectBackupPlan: (backupBytes) => inspectBackupRestorePlan({ driver: storageDriver, backupBytes, scopeModels: MCS48_MODEL_IDS }),
      onApplyBackup: ({ backupBytes, selectedRelPaths, conflictStrategy }) => applyWorkspaceBackup({ driver: storageDriver, backupBytes, selectedRelPaths, conflictStrategy, scopeModels: MCS48_MODEL_IDS }),
      onRestored: async () => {
        const b = await wsDriver.listBanks(MCS48_MODEL_IDS);
        modal.setWorkspaceData({ banks: b });
      },
    }),
    onClose: () => { onClose?.(); },
  });

  wsDriver.listBanks(MCS48_MODEL_IDS).then((b) => modal.setWorkspaceData({ banks: b })).catch(() => modal.setWorkspaceData({ banks: [] }));

  modal.open();

  return {
    modal,
    close: () => modal.close(),
  };
}
