/**
 * ABDMCS48SE -- ui/enginePanel.js
 * Mounts the shared MCS-48 engine panel and adapts it to the native bridge.
 */

import { createMcs48EnginePanel } from '@abdsynths/shared/components/synth-engines';

export function mountEnginePanel(hostEl, deps) {
  const { store, engineState, callNative, notices, getLocale, onLocaleChange, openFirmwareDrawer } = deps;
  const listeners = new Set();

  const nativeBridge = {
    getDescriptor: () => ({ typeId: 'mcs48_synth', displayName: 'MCS-48 Micro-Synth' }),
    getParam: (key) => store.get(key),
    setParam: (key, value) => store.setParam(key, value, { label: `Set ${key}` }),
    beginGesture: (key) => store.beginGesture(key),
    endGesture: (key) => store.endGesture(key),
    listFactoryPresets: () => [],
    loadFactoryPreset: (index) => callNative('loadPreset', index),
    setMatrixRow: (rowIndex, payload) => {
      callNative('setRow', rowIndex, JSON.stringify(payload)).then((error) => {
        if (error) notices.error(error);
      });
    },
    getState: () => ({
      ...engineState.engine(),
      ...store.getSnapshot(),
      rows: engineState.rows(),
      tuningA4: store.get('tuningA4') || 440,
    }),
    onStateChange: (cb) => {
      listeners.add(cb);
      return () => listeners.delete(cb);
    },
    onRequestBankBrowser: () => openFirmwareDrawer?.(),
  };

  const panel = createMcs48EnginePanel(hostEl, nativeBridge, {
    locale: getLocale(),
    showHeaderBar: false,
  });

  const offLocale = onLocaleChange?.((locale) => panel.setLocale?.(locale));

  return {
    panel,
    notifyStateChange: () => listeners.forEach((cb) => cb()),
    destroy: () => {
      offLocale?.();
      listeners.clear();
      panel.destroy?.();
    },
  };
}
