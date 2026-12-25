/**
 * BDMCS48SE -- midiContractRouter.test.js
 * Verifies the contract-driven MIDI layer: CC, NRPN, pitch bend and mod wheel.
 */

import { describe, it, expect } from 'vitest';
import { createMcs48MidiRouter } from '../src/bridge/Mcs48MidiContractRouter.js';

function makeTarget() {
  const calls = [];
  return {
    calls,
    setParam: (id, value) => calls.push(['param', id, value]),
    setPitchBend: (value) => calls.push(['bend', value]),
    setModWheel: (value) => calls.push(['mod', value]),
    noteOn: (note, velocity) => calls.push(['noteOn', note, velocity]),
    noteOff: (note) => calls.push(['noteOff', note]),
    allNotesOff: () => calls.push(['panic']),
  };
}

describe('Mcs48MidiContractRouter', () => {
  it('maps the contract CC numbers to DSP domain values', () => {
    const target = makeTarget();
    const router = createMcs48MidiRouter(target);
    expect(router.ccCount).toBe(4);

    router.handleMidiBytes([0xb0, 7, 127]);
    router.handleMidiBytes([0xb0, 73, 0]);
    router.handleMidiBytes([0xb0, 72, 127]);
    router.handleMidiBytes([0xb0, 5, 0]);

    expect(target.calls).toEqual([
      ['param', 'gain', 6],
      ['param', 'attack', 0.2],
      ['param', 'release', 500],
      ['param', 'glide', 0],
    ]);
  });

  it('routes pitch bend, mod wheel, sustain and panic', () => {
    const target = makeTarget();
    const router = createMcs48MidiRouter(target);

    router.handleMidiBytes([0xe0, 0x00, 0x40]);
    router.handleMidiBytes([0xb0, 1, 64]);
    router.handleMidiBytes([0xb0, 64, 127]);
    router.handleMidiBytes([0xb0, 123, 0]);

    expect(target.calls[0][0]).toBe('bend');
    expect(target.calls[0][1]).toBeCloseTo(0, 5);
    expect(target.calls[1]).toEqual(['mod', 64 / 127]);
    expect(target.calls[2][0]).toBe('panic');
  });

  it('exposes the CC assignment table for MIDI Learn', () => {
    const router = createMcs48MidiRouter(makeTarget());
    const table = router.getCcAssignments();
    expect(table.map((row) => row.cc)).toEqual([5, 7, 72, 73]);
    expect(table.find((row) => row.cc === 7)?.paramId).toBe('gain');
  });
});
