/**
 * ABDMCS48SE -- ui/settings.js
 * Shared GlobalSettingsModal: audio output, sample rate, buffer, MIDI, theme, language, workspace.
 */

import { createGlobalSettingsModal } from '@abdsynths/shared/components';

export function createSettingsController({ theme, getLocale, setLocaleAll, callNative } = {}) {
  const host = () => (typeof window !== 'undefined' ? window.__ABD_BRIDGE__ : null);

  let audio = {
    isStandalone: true,
    audioDevices: [],
    currentAudioDevice: 0,
    sampleRates: [44100, 48000],
    currentSampleRate: 48000,
    bufferSizes: [128, 256, 512],
    currentBufferSize: 256,
  };
  let midi = { isStandalone: true, inputs: [], outputs: [] };
  let enabledNames = new Set();

  async function refreshDevices() {
    const dev = await host()?.getAudioMidiDevices?.().catch(() => null);
    if (!dev) return;
    audio = {
      isStandalone: dev.isStandalone !== false,
      audioDevices: Array.isArray(dev.audioDevices) ? dev.audioDevices : [],
      currentAudioDevice: dev.currentAudioDevice ?? 0,
      sampleRates: Array.isArray(dev.sampleRates) && dev.sampleRates.length ? dev.sampleRates : audio.sampleRates,
      currentSampleRate: Number.isFinite(dev.currentSampleRate) ? dev.currentSampleRate : audio.currentSampleRate,
      bufferSizes: Array.isArray(dev.bufferSizes) && dev.bufferSizes.length ? dev.bufferSizes : audio.bufferSizes,
      currentBufferSize: Number.isFinite(dev.currentBufferSize) ? dev.currentBufferSize : audio.currentBufferSize,
    };
    const ports = Array.isArray(dev.midiInputPorts) ? dev.midiInputPorts : [];
    enabledNames = new Set(Array.isArray(dev.enabledMidiInputs) ? dev.enabledMidiInputs : ports.map((p) => p.name));
    midi = {
      isStandalone: dev.isStandalone !== false,
      inputs: ports.map((port) => ({
        id: String(port.name || port.index),
        name: String(port.name || `MIDI In ${port.index}`),
        enabled: enabledNames.has(String(port.name || '')),
      })),
      outputs: [],
    };
  }

  async function applyAudio(config = {}) {
    if (config.audioDevice !== undefined) audio.currentAudioDevice = config.audioDevice;
    if (Number.isFinite(config.sampleRate)) audio.currentSampleRate = config.sampleRate;
    if (Number.isFinite(config.bufferSize)) audio.currentBufferSize = config.bufferSize;
    await host()?.setAudioMidiSettings?.({
      audioDeviceIndex: Number(audio.currentAudioDevice) || 0,
      audioDevice: audio.currentAudioDevice,
      sampleRate: audio.currentSampleRate,
      bufferSize: audio.currentBufferSize,
      enabledMidiInputs: Array.from(enabledNames),
    });
    modal.render();
  }

  const modal = createGlobalSettingsModal({
    id: 'abd-global-settings-dialog',
    initialState: {
      locale: getLocale?.() || 'en',
      colorScheme: theme?.getScheme?.() || 'dark',
      themeFamily: theme?.getFamily?.() || 'audiolab',
    },
    isNative: () => Boolean(host()),
    getAudioConfig: () => ({ ...audio }),
    getMidiDevices: () => midi,
    onLocaleChange: (locale) => setLocaleAll?.(locale),
    onSchemeChange: (scheme) => theme?.setScheme?.(scheme),
    onThemeFamilyChange: (family) => theme?.setFamily?.(family),
    onAudioConfigChange: (config) => { void applyAudio(config); },
    onSelectMidiInput: (portId) => {
      const target = midi.inputs.find((port) => port.id === portId || port.name === portId);
      if (target) {
        if (enabledNames.has(target.name)) enabledNames.delete(target.name);
        else enabledNames.add(target.name);
      } else if (portId) {
        enabledNames.add(portId);
      }
      midi.inputs = midi.inputs.map((port) => ({ ...port, enabled: enabledNames.has(port.name) }));
      void applyAudio({});
    },
    onRefreshMidi: () => { void refreshDevices().then(() => modal.render()); },
    chooseWorkingDir: async () => {
      const res = await callNative?.('browseWorkspaceFolder');
      if (!res || res === 'cancelado') return '';
      const data = typeof res === 'string' ? JSON.parse(res) : res;
      return data?.path || '';
    },
  });

  async function open() {
    await refreshDevices();
    modal.syncFromHost({
      locale: getLocale?.() || 'en',
      colorScheme: theme?.getScheme?.() || 'dark',
      themeFamily: theme?.getFamily?.() || 'audiolab',
    });
    modal.open();
  }

  return { open, destroy: () => modal.destroy() };
}
