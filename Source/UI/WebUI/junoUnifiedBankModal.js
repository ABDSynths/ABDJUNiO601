/**
 * @file junoUnifiedBankModal.js
 * @brief Función openJunoUnifiedBankModal: monta UnifiedBankModal con scopeModels
 *        de la familia Juno y metadatos reales de roland-juno.ts.
 * Strictly < 200 lines.
 */

import { openWorkspaceBackupModal, UnifiedBankModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { createWorkspaceBackup, inspectBackupRestorePlan, applyWorkspaceBackup } from '@abdsynths/bank-manager-workspace';
import { createJunoWorkspaceDriver } from './junoWorkspaceDriver.js';
import { createJunoUnifiedBankBridge } from './junoUnifiedBankBridge.js';

const JUNO_MODEL_IDS = ['roland-juno106', 'roland-juno60', 'roland-juno6', 'roland-hs60'];
const JUNO_MODEL_NAMES = ['Roland Juno-106', 'Roland Juno-60', 'Roland Juno-6', 'Roland HS-60'];

export function openJunoUnifiedBankModal({ modelId = 'roland-juno106', hostBridge, locale = 'es', onClose } = {}) {
  const storageDriver = createWorkspaceStorageDriver({});
  const wsDriver = createJunoWorkspaceDriver({ driver: storageDriver, bridge: hostBridge });
  const bridge = createJunoUnifiedBankBridge({ hostBridge, locale, onHostStateChanged: undefined });

  const modal = new UnifiedBankModal({
    modelId,
    locale,
    badge: 'JUNO',
    title: 'ABD JUNiO 601 — BANK MANAGER',
    size: 'xl',
    mode: 'modal',
    closedby: 'any',
    closeLabel: locale === 'es' ? 'Cerrar' : 'Close',
    scopeModels: JUNO_MODEL_IDS,
    modelCatalog: JUNO_MODEL_IDS.map((mid, i) => ({
      modelId: mid,
      modelName: JUNO_MODEL_NAMES[i],
      brand: 'Roland',
    })),
    banks: [],
    onLoadSlot: bridge.onLoadSlot,
    onLoadBank: bridge.onLoadBank,
    onOpenBackup: () => openWorkspaceBackupModal({
      banks: [],
      scopeModels: JUNO_MODEL_IDS,
      models: JUNO_MODEL_IDS.map((mid, i) => ({
        modelId: mid,
        modelName: JUNO_MODEL_NAMES[i],
        brand: 'Roland',
      })),
      locale,
      onCreateBackup: ({ selectedModels, scopeModels }) => createWorkspaceBackup({ driver: storageDriver, scopeModels: JUNO_MODEL_IDS, selectedModels }),
      onInspectBackupPlan: (backupBytes) => inspectBackupRestorePlan({ driver: storageDriver, backupBytes, scopeModels: JUNO_MODEL_IDS }),
      onApplyBackup: ({ backupBytes, selectedRelPaths, conflictStrategy }) => applyWorkspaceBackup({ driver: storageDriver, backupBytes, selectedRelPaths, conflictStrategy, scopeModels: JUNO_MODEL_IDS }),
      onRestored: async () => {
        const b = await wsDriver.listBanks(JUNO_MODEL_IDS);
        modal.setWorkspaceData({ banks: b });
      },
    }),
    onClose: () => { onClose?.(); },
  });

  wsDriver.listBanks(JUNO_MODEL_IDS).then((b) => modal.setWorkspaceData({ banks: b })).catch(() => modal.setWorkspaceData({ banks: [] }));

  modal.open();

  return {
    modal,
    close: () => modal.close(),
  };
}
