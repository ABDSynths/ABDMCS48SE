/**
 * ABDMCS48SE -- bridge/Mcs48MidiContractRouter.js
 * Contract-driven MIDI layer: CC / NRPN / SysEx -> MidiTranslationEngine -> DSP.
 * The parameter spec is the single source of truth; no CC numbers live here.
 */

import { MidiTranslationEngine } from '@abdsynths/shared/contracts/MidiTranslationEngine.ts';
import mcs48Spec from '@abdsynths/shared/contracts/abdmcs48_parameter_spec.json';

const CC_MOD_WHEEL = 1;
const CC_DATA_ENTRY = 6;
const CC_NRPN_LSB = 98;
const CC_NRPN_MSB = 99;
const CC_SUSTAIN = 64;
const CC_ALL_NOTES_OFF = 123;

export function createMcs48MidiRouter(target = {}) {
  const ccMap = new Map();
  const nrpnMap = new Map();
  let nrpnMsb = 0;
  let nrpnLsb = 0;

  for (const raw of mcs48Spec.parameters || []) {
    const meta = MidiTranslationEngine.normalizeEntry(raw);
    if (Number.isInteger(meta.cc)) ccMap.set(meta.cc, meta);
    if (Number.isInteger(meta.nrpnMsb) && Number.isInteger(meta.nrpnLsb)) {
      nrpnMap.set((meta.nrpnMsb << 7) | meta.nrpnLsb, meta);
    }
  }

  const applyMeta = (meta, wireValue) => {
    if (!meta || typeof target.setParam !== 'function') return false;
    target.setParam(meta.id, MidiTranslationEngine.evalWireToDomain(meta, wireValue));
    return true;
  };

  function handleMidiBytes(data) {
    if (!data || !data.length) return false;
    if (data[0] === 0xf0) return typeof target.handleSysEx === 'function' ? target.handleSysEx(data) : false;
    if (data.length < 2) return false;

    const status = data[0] & 0xf0;
    const d1 = data[1] & 0x7f;
    const d2 = data.length > 2 ? (data[2] & 0x7f) : 0;

    if (status === 0x90 && d2 > 0) {
      target.noteOn?.(d1, d2 / 127);
      return true;
    }
    if (status === 0x80 || (status === 0x90 && d2 === 0)) {
      target.noteOff?.(d1);
      return true;
    }
    if (status === 0xe0) {
      const raw = ((d2 << 7) | d1) - 8192;
      target.setPitchBend?.(Math.max(-1, Math.min(1, raw / 8192)));
      return true;
    }
    if (status !== 0xb0) return false;

    if (d1 === CC_MOD_WHEEL) {
      target.setModWheel?.(d2 / 127);
      return true;
    }
    if (d1 === CC_SUSTAIN) {
      target.setSustainPedal?.(d2 >= 64);
      return true;
    }
    if (d1 === CC_ALL_NOTES_OFF) {
      target.allNotesOff?.();
      return true;
    }
    if (d1 === CC_NRPN_MSB) {
      nrpnMsb = d2;
      return true;
    }
    if (d1 === CC_NRPN_LSB) {
      nrpnLsb = d2;
      return true;
    }
    if (d1 === CC_DATA_ENTRY) return applyMeta(nrpnMap.get((nrpnMsb << 7) | nrpnLsb), d2);

    return applyMeta(ccMap.get(d1), d2);
  }

  function getCcAssignments() {
    return [...ccMap.entries()]
      .map(([cc, meta]) => ({ cc, paramId: meta.id, name: meta.name || meta.id, unit: meta.unit || '' }))
      .sort((a, b) => a.cc - b.cc);
  }

  return { handleMidiBytes, getCcAssignments, ccCount: ccMap.size, nrpnCount: nrpnMap.size };
}
