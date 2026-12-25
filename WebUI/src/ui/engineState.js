/**
 * ABDMCS48SE -- ui/engineState.js
 * Holds the last state snapshot pushed by the native host.
 */

export function createEngineState() {
  let last = null;

  return {
    set(state) {
      if (state && typeof state === 'object') last = state;
      return last;
    },
    get() {
      return last;
    },
    rows() {
      return Array.isArray(last?.rows) ? last.rows : [];
    },
    presets() {
      return Array.isArray(last?.presets) ? last.presets : [];
    },
    firmwares() {
      return Array.isArray(last?.firmwares) ? last.firmwares : [];
    },
    firmware() {
      return last?.firmware || null;
    },
    engine() {
      return last?.engine || {};
    },
  };
}
