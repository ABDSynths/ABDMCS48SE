/**
 * ABDMCS48SE -- ui/midiLearnDrawer.js
 * MIDI Learn drawer: shows the contract CC table and stores per-parameter CC overrides.
 */

import { createDrawer } from '@abdsynths/shared/components';

const STORAGE_KEY = 'abdmcs48.ccOverrides';

export function loadCcOverrides() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    const parsed = raw ? JSON.parse(raw) : {};
    return parsed && typeof parsed === 'object' ? parsed : {};
  } catch {
    return {};
  }
}

export function saveCcOverrides(overrides) {
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(overrides || {}));
  } catch {
    /* storage unavailable */
  }
}

export function createMidiLearnDrawer({ getAssignments, onOverridesChanged, t, notices } = {}) {
  const drawer = createDrawer({
    id: 'midi-learn-drawer',
    title: t('midiLearn.title'),
    badge: 'MIDI',
  });

  let overrides = loadCcOverrides();
  let listening = null;

  const hint = document.createElement('p');
  hint.className = 'drawer-hint';
  hint.textContent = t('midiLearn.hint');

  const table = document.createElement('div');
  table.className = 'drawer-section';

  drawer.body.append(hint, table);

  function commit() {
    saveCcOverrides(overrides);
    onOverridesChanged?.(overrides);
    render();
  }

  function stopListening() {
    if (!listening) return;
    listening.inputs.forEach((input) => {
      try { input.removeEventListener('midimessage', listening.handler); } catch { /* ignore */ }
    });
    listening = null;
  }

  async function learn(paramId) {
    stopListening();
    if (typeof navigator === 'undefined' || !navigator.requestMIDIAccess) {
      notices?.warn(t('midiLearn.unsupported'));
      return;
    }
    try {
      const access = await navigator.requestMIDIAccess({ sysex: false });
      const inputs = Array.from(access.inputs.values());
      if (!inputs.length) {
        notices?.warn(t('midiLearn.noInputs'));
        return;
      }
      const handler = (event) => {
        const data = event.data || [];
        if ((data[0] & 0xf0) !== 0xb0) return;
        overrides = { ...overrides, [paramId]: data[1] & 0x7f };
        stopListening();
        commit();
        notices?.success(t('midiLearn.saved', { cc: data[1] & 0x7f }));
      };
      inputs.forEach((input) => input.addEventListener('midimessage', handler));
      listening = { inputs, handler, paramId };
      notices?.info(t('midiLearn.waiting'));
      render();
    } catch (error) {
      notices?.error(error?.message || error);
    }
  }

  function render() {
    table.replaceChildren();
    const title = document.createElement('h3');
    title.className = 'drawer-section-title';
    title.textContent = t('midiLearn.tableTitle');
    table.appendChild(title);

    const rows = getAssignments?.() || [];
    for (const row of rows) {
      const line = document.createElement('div');
      line.className = 'drawer-field-row midi-learn-row';

      const label = document.createElement('span');
      label.className = 'drawer-label';
      label.textContent = `${row.name} (${row.paramId})`;

      const cc = document.createElement('span');
      cc.className = 'midi-learn-cc';
      cc.textContent = `CC ${overrides[row.paramId] ?? row.cc}`;

      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'btn btn-sm';
      button.textContent = listening && listening.paramId === row.paramId ? t('midiLearn.listening') : t('midiLearn.learn');
      button.addEventListener('click', () => { void learn(row.paramId); });

      line.append(label, cc, button);
      table.appendChild(line);
    }
  }

  render();

  return {
    open: () => { render(); drawer.open(); },
    getOverrides: () => ({ ...overrides }),
    destroy: () => { stopListening(); drawer.destroy?.(); },
  };
}
