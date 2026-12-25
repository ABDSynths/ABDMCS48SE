/**
 * ABDMCS48SE -- ui/paramHistory.js
 * Shared ParamStore + HistoryManager: Undo/Redo and Compare A/B over params and matrix rows.
 */

import { createHistoryManager, createParamStore } from '@abdsynths/shared/utils';
import { PARAMETERS_SPEC } from '../contracts/registry.gen.js';

const SPEC_BY_ID = new Map(PARAMETERS_SPEC.parameters.map((param) => [param.id, param]));

/** The store sends 0..1 to the bridge; the engine wants the plain value (dB, ms). */
function toPlain(paramId, normValue) {
  const norm = Math.max(0, Math.min(1, Number(normValue) || 0));
  const spec = SPEC_BY_ID.get(paramId);
  const min = Number(spec?.min);
  const max = Number(spec?.max);
  if (!spec || !Number.isFinite(min) || !Number.isFinite(max) || max <= min) return norm;
  const plain = min + norm * (max - min);
  return spec.isDiscrete ? Math.round(plain) : plain;
}

export function createParamHistory({ bridge, getRows, applyRows, onRestore } = {}) {
  const plainBridge = bridge
    ? { ...bridge, setParameter: (paramId, normValue) => bridge.setParameter(paramId, toPlain(paramId, normValue)) }
    : bridge;
  const history = createHistoryManager({ maxSteps: 60, coalesceMs: 350 });
  const historyAdapter = {
    push: (params, label, meta) => history.push({ params, rows: getRows?.() ?? [] }, label, meta),
  };
  const store = createParamStore({
    parameters: PARAMETERS_SPEC.parameters,
    bridge: plainBridge,
    history: historyAdapter,
  });

  const snapshot = () => ({ params: store.getSnapshot(), rows: getRows?.() ?? [] });

  async function restore(state) {
    store.applySnapshot(state?.params || {}, { notifyBridge: true, recordHistory: false });
    if (Array.isArray(state?.rows) && typeof applyRows === 'function') await applyRows(state.rows);
    onRestore?.();
  }

  async function undo() {
    const result = history.undo();
    if (!result) return false;
    await restore(result.state);
    return true;
  }

  async function redo() {
    const result = history.redo();
    if (!result) return false;
    await restore(result.state);
    return true;
  }

  async function compare() {
    const result = history.toggleCompare(snapshot());
    if (!result) return null;
    await restore(result.state);
    return result.mode;
  }

  function syncFromState(state) {
    if (!state) return;
    const values = {};
    for (const param of PARAMETERS_SPEC.parameters) {
      if (state[param.id] !== undefined) values[param.id] = Number(state[param.id]);
    }
    store.applySnapshot(values, { notifyBridge: false, recordHistory: false });
  }

  function initBaseline() {
    history.init(snapshot());
  }

  return {
    store,
    history,
    undo,
    redo,
    compare,
    syncFromState,
    initBaseline,
    snapshot,
    getStatus: () => history.getStatus(),
  };
}
