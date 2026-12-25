/**
 * ABDMCS48SE -- ui/keyboard.js
 * Shared @abdsynths/midi-keyb mount with collapsible footer and Pitch/Mod wheels.
 */

import { createKeyboard } from '@abdsynths/midi-keyb';

export function mountKeyboard({ callNative, onCollapseChange } = {}) {
  const instance = createKeyboard({
    containerId: 'piano-keyboard',
    wheelPitchId: 'pitch-wheel-container',
    wheelModId: 'mod-wheel-container',
    octUpId: 'oct-up',
    octDownId: 'oct-down',
    ledUpId: 'led-up',
    ledDownId: 'led-down',
    sustainBtnId: 'sustain-btn',
    panicBtnId: 'panic-btn',
    onNoteOn: (note, velocity) => callNative('noteOn', note, velocity),
    onNoteOff: (note) => callNative('noteOff', note),
    onPanic: () => callNative('allNotesOff'),
    onPitchBend: (value) => callNative('setPitchBend', value),
    onModWheel: (value) => callNative('setModWheel', value),
    onCollapseChange: (collapsed) => onCollapseChange?.(collapsed),
    config: {
      numOctaves: 2,
      startNote: 48,
      fixedOctaves: true,
      maxOctaveShift: 2,
      velocitySource: 'fixed',
      fixedVelocity: 0.9,
      velocityCurve: 'linear',
      enableQwerty: true,
      showQwertyLabels: true,
      enableTouch: true,
      enableAccessibility: true,
      enableHold: false,
      enableRetrig: false,
      enableCollapse: true,
    },
  });

  const footer = document.getElementById('synth-keyboard-footer');
  if (footer) {
    footer.addEventListener('click', (event) => {
      if (event.target.closest('.kbd-collapse-btn')) return;
      if (footer.classList.contains('collapsed')) {
        if (typeof instance?.expand === 'function') instance.expand();
        else footer.classList.remove('collapsed');
      }
    });
  }

  function toggle() {
    if (typeof instance?.toggleCollapse === 'function') instance.toggleCollapse();
    else footer?.classList.toggle('collapsed');
  }

  return {
    instance,
    toggle,
    setPitchBend: (value) => instance?.setPitchBend?.(value),
    setModWheel: (value) => instance?.setModWheel?.(value),
    destroy: () => instance?.destroy?.(),
  };
}
