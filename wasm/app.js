// app.js - arranque del motor WASM y salida de audio del navegador.
//
// Primer paso: ScriptProcessorNode en el hilo principal. Es simple y suena en
// todos los navegadores, pero esta obsoleto; el siguiente paso es AudioWorklet.

import createAbdmcs48 from './dist/abdmcs48se.js';

const statusEl = document.getElementById('status');
const levelEl = document.getElementById('level');

let module = null;
let engine = 0;
let ctx = null;
let node = null;

async function start() {
  if (ctx) return;
  statusEl.textContent = 'Cargando motor…';
  module = await createAbdmcs48();
  ctx = new AudioContext({ latencyHint: 'interactive' });
  await ctx.resume();
  engine = module._bdmcs48_create(Math.round(ctx.sampleRate), 1024);
  if (!engine) throw new Error('no se pudo crear el motor');

  // Una fuente silenciosa mantiene el nodo tirando del grafo aunque no haya
  // entrada de microfono.
  const silent = ctx.createConstantSource();
  silent.offset.value = 0;
  silent.start();

  node = ctx.createScriptProcessor(1024, 0, 2);
  silent.connect(node);
  node.onaudioprocess = (event) => {
    const frames = event.outputBuffer.length;
    const ptr = module._bdmcs48_render(engine, frames);
    if (!ptr) return;
    const data = module.HEAPF32.subarray(ptr >> 2, (ptr >> 2) + frames * 2);
    const left = event.outputBuffer.getChannelData(0);
    const right = event.outputBuffer.getChannelData(1);
    for (let i = 0; i < frames; i++) {
      left[i] = data[i * 2];
      right[i] = data[i * 2 + 1];
    }
    levelEl.textContent = module._bdmcs48_level(engine).toFixed(4);
  };
  node.connect(ctx.destination);
  statusEl.textContent = `Motor listo a ${module._bdmcs48_sample_rate(engine)} Hz.`;
}

function noteOn(note, velocity = 0.9) {
  if (engine) module._bdmcs48_note_on(engine, note, velocity);
}

function noteOff(note) {
  if (engine) module._bdmcs48_note_off(engine, note);
}

document.getElementById('start').addEventListener('click', () => {
  start().catch((error) => { statusEl.textContent = `Error: ${error.message}`; });
});

for (const button of document.querySelectorAll('[data-note]')) {
  const note = Number(button.dataset.note);
  button.addEventListener('pointerdown', () => noteOn(note));
  button.addEventListener('pointerup', () => noteOff(note));
  button.addEventListener('pointerleave', () => noteOff(note));
}

document.getElementById('test').addEventListener('click', async () => {
  await start();
  noteOn(60);
  setTimeout(() => noteOff(60), 900);
});

// Gancho para la comprobacion automatica del navegador.
window.__bdmcs48 = {
  start,
  noteOn,
  noteOff,
  level: () => (engine ? module._bdmcs48_level(engine) : 0),
  ready: () => engine !== 0,
};
