/**
 * ABDMCS48SE -- ui/stateRender.js
 * Renders the 20 Hz native snapshot into the panel, preset list and firmware lists.
 */

const PROTOCOL_VERSION = 1;

export function createStateRenderer({ engineState, syncParams, panel, notices, t, getLocale, onWheels }) {
  let renderedPresets = '';
  let renderedFirmwares = '';

  function renderPresets(names) {
    const list = document.getElementById('preset-list');
    if (!list) return;
    const signature = `${names.join('\u0000')}#${getLocale()}`;
    if (signature === renderedPresets) return;
    renderedPresets = signature;
    const selected = list.value;
    list.innerHTML = '';
    const empty = document.createElement('option');
    empty.value = '';
    empty.textContent = names.length ? t('messages.presetEmptyList') : t('messages.presetNoList');
    list.appendChild(empty);
    for (const name of names) {
      const option = document.createElement('option');
      option.value = name;
      option.textContent = name;
      list.appendChild(option);
    }
    if (names.includes(selected)) list.value = selected;
  }

  function renderFirmwares(names) {
    const signature = `${names.join('\u0000')}#${getLocale()}`;
    if (signature === renderedFirmwares) return;
    renderedFirmwares = signature;
    for (const id of ['firmware-list', 'dw-fw-select']) {
      const select = document.getElementById(id);
      if (!select) continue;
      const previous = select.value;
      select.innerHTML = '';
      const empty = document.createElement('option');
      empty.value = '';
      empty.textContent = names.length ? t('messages.fwEmptyList') : t('messages.fwNoList');
      select.appendChild(empty);
      for (const name of names) {
        const option = document.createElement('option');
        option.value = name;
        option.textContent = name;
        select.appendChild(option);
      }
      if (names.includes(previous)) select.value = previous;
    }
  }

  function renderState(state) {
    if (!state) return;
    if (state.protocol !== PROTOCOL_VERSION) {
      notices.error(t('messages.contractMismatch', { backend: state.protocol ?? '?', expected: PROTOCOL_VERSION }));
      return;
    }

    engineState.set(state);
    onWheels?.(state.engine?.pitchBend, state.engine?.modWheel);
    syncParams(state);

    const pill = document.getElementById('firmwareStatusPill');
    if (pill && state.firmware) {
      pill.textContent = 'MCS-48';
      if (state.firmware.hash) pill.title = `#${state.firmware.hash}`;
    }

    const fwName = document.getElementById('toolbarFwName');
    if (fwName && state.firmware) {
      fwName.textContent = state.firmware.label || 'MCS-48 Enhanced Mono Voice';
      if (state.firmware.hash) fwName.title = `#${state.firmware.hash}`;
    }

    panel?.syncFromBridge?.();
    renderPresets(engineState.presets());
    renderFirmwares(engineState.firmwares());
  }

  function handleRaw(json) {
    try {
      renderState(typeof json === 'string' ? JSON.parse(json) : json);
    } catch (error) {
      console.warn('Invalid bdmcs48-state payload:', error);
    }
  }

  function invalidate() {
    renderedPresets = '';
    renderedFirmwares = '';
  }

  return { renderState, handleRaw, renderPresets, renderFirmwares, invalidate };
}
