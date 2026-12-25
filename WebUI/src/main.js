/**
 * ABDMCS48SE -- main.js
 * Thin orchestrator: native bridge, shared ParamStore/HistoryManager, SynthNavBar,
 * ThemeManager, NoticeService, FileDropRouter, GlobalSettingsModal and MIDI Learn.
 */

import './style.css';

import { createNativeBridge } from './bridge/nativeBridge.js';
import { createMcs48MidiRouter } from './bridge/Mcs48MidiContractRouter.js';
import { applyI18n, getLocale, initI18n, onLocaleChange, setLocale, t } from './i18n/index.js';
import { createNotices } from './ui/notices.js';
import { createThemeController } from './ui/theme.js';
import { createEngineState } from './ui/engineState.js';
import { createParamHistory } from './ui/paramHistory.js';
import { mountEnginePanel } from './ui/enginePanel.js';
import { createStateRenderer } from './ui/stateRender.js';
import { createFileIntake } from './ui/fileIntake.js';
import { mountKeyboard } from './ui/keyboard.js';
import { mountNavShell } from './ui/mountNavShell.js';
import { createFirmwareDrawer } from './ui/firmwareDrawer.js';
import { createSettingsController } from './ui/settings.js';
import { createMidiLearnDrawer, loadCcOverrides } from './ui/midiLearnDrawer.js';

(() => {
  initI18n();

  const { callNative, on } = createNativeBridge();
  const engineState = createEngineState();
  const notices = createNotices({ t });
  let hud = null;
  let setLocaleAll = () => {};
  const theme = createThemeController({ onChange: () => hud?.sync?.() });
  theme.apply();

  const history = createParamHistory({
    bridge: {
      setParameter: (id, norm) => callNative('setParameter', id, norm),
      beginGesture: (id) => callNative('beginParameterGesture', id),
      endGesture: (id) => callNative('endParameterGesture', id),
      callNative,
    },
    getRows: () => engineState.rows(),
    applyRows: async (rows) => {
      for (let i = 0; i < rows.length; i++) await callNative('setRow', i, JSON.stringify(rows[i]));
    },
    onRestore: () => { void refresh(); },
  });
  const store = history.store;

  let renderer = null;
  let firmwareDrawer = null;

  async function refresh() {
    const json = await callNative('getState');
    if (!json) return;
    const state = typeof json === 'string' ? JSON.parse(json) : json;
    // The snapshot has the parameter and matrix values but no preset names, so the
    // preset list stayed empty. Ask the engine for them and merge them in.
    const presets = await callNative('listPresets');
    const names = Array.isArray(presets?.presets) ? presets.presets : [];
    renderer?.renderState({ ...state, presets: names });
  }

  const panel = mountEnginePanel(document.getElementById('synthStage'), {
    store,
    engineState,
    callNative,
    notices,
    getLocale,
    onLocaleChange,
    openFirmwareDrawer: () => firmwareDrawer?.open(),
  });

  const keyboard = mountKeyboard({
    callNative,
    onCollapseChange: (collapsed) => {
      document.getElementById('synth-keyboard-footer')?.classList.toggle('collapsed', collapsed);
    },
  });

  renderer = createStateRenderer({
    engineState,
    syncParams: history.syncFromState,
    panel: panel.panel,
    notices,
    t,
    getLocale,
    // MIDI de hardware: el motor publica el pitch bend y el CC1; el keybed
    // mueve sus ruedas sin reenviar el cambio al motor.
    onWheels: (pitchBend, modWheel) => {
      if (typeof pitchBend === 'number') keyboard.setPitchBend(pitchBend);
      if (typeof modWheel === 'number') keyboard.setModWheel(modWheel);
    },
  });

  firmwareDrawer = createFirmwareDrawer({ callNative, notices, t, refresh });

  const fileIntake = createFileIntake({
    targetEl: document.getElementById('app'),
    callNative,
    notices,
    t,
    onImported: refresh,
  });

  const settings = createSettingsController({ theme, getLocale, setLocaleAll: (locale) => setLocaleAll(locale), callNative });

  const buildRouter = (overrides) => createMcs48MidiRouter({
    setParam: (id, value) => store.setParam(id, value, { label: `MIDI ${id}` }),
    noteOn: (note, velocity) => callNative('noteOn', note, velocity),
    noteOff: (note) => callNative('noteOff', note),
    allNotesOff: () => callNative('allNotesOff'),
    setPitchBend: (value) => callNative('setPitchBend', value),
    setModWheel: (value) => callNative('setModWheel', value),
  }, { ccOverrides: overrides });

  let midiRouter = buildRouter(loadCcOverrides());
  const midiLearn = createMidiLearnDrawer({
    getAssignments: () => midiRouter.getCcAssignments(),
    onOverridesChanged: (overrides) => { midiRouter = buildRouter(overrides); },
    t,
    notices,
  });

  ({ hud, setLocaleAll } = mountNavShell({
    callNative, store, history, notices, t, theme, keyboard, fileIntake,
    settings, midiLearn, firmwareDrawer, panelApi: panel.panel, renderer,
    engineState, refresh, getLocale, setLocale, applyI18n, onLocaleChange,
  }));

  on('bdmcs48-state', renderer.handleRaw);

  applyI18n();
  refresh()
    .then(() => history.initBaseline())
    .catch((error) => notices.error(error));
})();
