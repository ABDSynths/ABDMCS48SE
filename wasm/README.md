# Frontend WASM

Primer paso del bloque WASM: el motor puro (`abdmcs48se_core_pure`) compila a
WebAssembly y suena en el navegador con el firmware demo en memoria.

## Compilar

```bash
source .tools/emsdk/emsdk_env.sh
bash wasm/build.sh
```

Salida: `wasm/dist/abdmcs48se.js` y `wasm/dist/abdmcs48se.wasm`.

## Probar

```bash
python -m http.server 8123 --directory wasm
```

Abre `http://127.0.0.1:8123/`, pulsa «Encender audio» y luego una nota.

## Limites de este paso

- `ScriptProcessorNode` (obsoleto) en el hilo principal. El siguiente paso es
  `AudioWorklet`.
- Sin UI completa: solo tres notas y el nivel. La WebUI de `WebUI/` no se ha
  conectado a este motor.
- Sin MIDI, sin carga de ROMs y sin presets en el navegador.
