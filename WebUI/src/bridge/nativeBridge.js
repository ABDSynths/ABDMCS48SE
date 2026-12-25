/**
 * ABDMCS48SE -- bridge/nativeBridge.js
 * Native bridge (PluginWrapper CHOC host via window.__ABD_BRIDGE__) with a dev-mode stub.
 */

function createDevBackend() {
  const listeners = new Map();
  return {
    isNative: false,
    callEngine: async () => null,
    setParameter: async () => null,
    pianoNoteOn: async () => null,
    pianoNoteOff: async () => null,
    panic: async () => null,
    on: (evt, cb) => {
      if (!listeners.has(evt)) listeners.set(evt, new Set());
      listeners.get(evt).add(cb);
      return () => listeners.get(evt)?.delete(cb);
    },
  };
}

function parseBridgeResult(raw) {
  // The engine answers a request with a JSON string that is itself JSON-encoded
  // once more by the CHOC bridge. Parse until the value stops being JSON text.
  let value = raw ?? null;
  for (let depth = 0; depth < 3 && typeof value === 'string'; depth += 1) {
    const text = value.trim();
    if (!text || !(text.startsWith('{') || text.startsWith('[') || text.startsWith('"'))) break;
    try {
      const next = JSON.parse(text);
      if (next === value) break;
      value = next;
    } catch {
      break;
    }
  }
  return value;
}

export function createNativeBridge(win = typeof window !== 'undefined' ? window : null) {
  const backend = win?.__ABD_BRIDGE__ || createDevBackend();

  async function callNative(name, ...args) {
    if (name === 'setParameter' && typeof backend.setParameter === 'function') {
      return backend.setParameter(args[0], args[1]);
    }
    if (name === 'noteOn' && typeof backend.pianoNoteOn === 'function') {
      const rawVel = Number(args[1] ?? 1.0);
      const vel = rawVel > 1.0 ? rawVel / 127.0 : rawVel;
      return backend.pianoNoteOn(args[0], vel);
    }
    if (name === 'noteOff' && typeof backend.pianoNoteOff === 'function') {
      return backend.pianoNoteOff(args[0]);
    }
    if ((name === 'allNotesOff' || name === 'panic') && typeof backend.panic === 'function') {
      return backend.panic();
    }
    if (typeof backend.callEngine === 'function') {
      const raw = await backend.callEngine(name, args);
      return parseBridgeResult(raw);
    }
    return null;
  }

  function on(event, cb) {
    if (typeof backend.on === 'function') return backend.on(event, cb);
    return () => {};
  }

  return { backend, callNative, on };
}
