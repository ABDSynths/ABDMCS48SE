/**
 * ABDMCS48SE -- ui/navActions.js
 * SynthNavBar action handlers. Every legacy command keeps its behaviour.
 */

import { downloadSysExFile } from './fileIntake.js';
import { openMcs48UnifiedBankModal } from './mcs48UnifiedBankModal.js';

export function createNavActions(deps) {
  const {
    callNative, store, history, notices, t, theme, keyboard, fileIntake, settings,
    midiLearn, firmwareDrawer, panelApi, refresh, getLocale, setLocaleAll,
  } = deps;

  const presetName = () => document.getElementById('preset-name')?.value.trim() || '';

  async function savePreset() {
    const error = await callNative('savePreset', presetName());
    if (error) notices.error(error);
    await refresh();
  }

  async function loadPreset() {
    const name = document.getElementById('preset-list')?.value || '';
    if (!name) return;
    const error = await callNative('loadPreset', name);
    if (error) notices.error(error);
    const input = document.getElementById('preset-name');
    if (input) input.value = name;
    await refresh();
  }

  async function exportSysEx() {
    try {
      const hex = await callNative('exportSysExDump');
      if (!hex || String(hex).startsWith('error') || String(hex).startsWith('Error')) {
        notices.error(hex || t('messages.sysexExportError'));
        return;
      }
      const base = presetName() || 'patch';
      downloadSysExFile(hex, `${base.toLowerCase().replace(/[^a-z0-9_-]+/g, '_')}.syx`);
      notices.success(t('messages.sysexExportSuccess'));
    } catch (error) {
      notices.error(error);
    }
  }

  async function undo() {
    if (!(await history.undo())) notices.warn(t('messages.noUndo'));
  }

  async function redo() {
    if (!(await history.redo())) notices.warn(t('messages.noRedo'));
  }

  async function compare() {
    const mode = await history.compare();
    if (mode) notices.info(t('messages.compareMode', { mode }));
  }

  async function resetMachine() {
    await callNative('resetMachine');
    await refresh();
  }

  async function panic() {
    await callNative('allNotesOff');
    await refresh();
  }

  async function openWorkspaceSettings() {
    const result = await callNative('browseWorkspaceFolder');
    if (result !== 'cancelado') await refresh();
  }

  async function refreshFirmwares() {
    await refresh();
    firmwareDrawer?.refresh?.();
  }

  const actions = {
    savePreset,
    loadPreset,
    exportSysEx,
    importSmart: () => fileIntake.pickFile(),
    importSysEx: () => fileIntake.pickFile(),
    importRom: () => fileIntake.pickFile(),
    importHex: () => fileIntake.pickFile(),
    resetMachine,
    panic,
    undo,
    redo,
    compare,
    randomizeMatrix: () => panelApi?.randomizeMatrix?.(),
    resetMatrix: () => panelApi?.resetMatrix?.(),
    openMidiLearn: () => midiLearn?.open?.(),
    openFirmwareDrawer: () => firmwareDrawer?.open?.(),
    refreshFirmwares,
    openWorkspaceSettings,
    openSettings: () => settings?.open?.(),
    openUnifiedBankManager: () => void openMcs48UnifiedBankModal({ locale: getLocale() }),
    toggleKeyboard: () => keyboard.toggle(),
    setThemeFamily: (family) => theme.setFamily(family),
    setColorMode: (mode) => theme.setScheme(mode),
    toggleMode: () => theme.toggleScheme(),
    setLocale: (locale) => setLocaleAll(locale),
    about: null,
  };

  return { actions, store, getLocale };
}
