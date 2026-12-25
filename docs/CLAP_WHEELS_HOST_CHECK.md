# Comprobación de las ruedas Pitch y Mod en un host CLAP

Objetivo: ver que el `.clap` cambia la afinación al mover Pitch y Mod dentro de
un host real. Esta prueba no usa la sonda headless ni el standalone.

## Qué cargar

- **Plugin:** `ABDMCS48SE.clap`, el que queda en la raíz del build, junto a
  `ABDMCS48SE.exe`. Ejemplos: `%TEMP%\mcs48-dry-clean\ABDMCS48SE.clap` o
  `build\Release\ABDMCS48SE.clap`. No cargues el `.exe` ni el `.vst3`.
- **Host:** REAPER 7.82 o posterior. REAPER 7 admite CLAP. También vale otro
  host con soporte CLAP, por ejemplo Bitwig Studio.
- **Afinador:** ReaTune de REAPER, o cualquier afinador que muestre la
  frecuencia detectada. Va **después** del sintetizador en la misma pista.
- **Fuente MIDI:** el teclado de la UI del plugin, o un teclado MIDI por
  hardware. Para la prueba de hardware, el host debe enviar el pitch bend y el
  CC1 al plugin.
- **Nota:** A4 (MIDI 69), sostenida. Usa un preset simple, por ejemplo `Init`,
  y espera a que termine el glide antes de leer.

## Preparar el host

1. Copia `ABDMCS48SE.clap` a una carpeta local, por ejemplo
   `C:\Users\<usuario>\AppData\Local\Programs\REAPER-CLAP\`.
2. En REAPER: `Options > Preferences > Plug-ins > CLAP`. Añade esa carpeta y
   pulsa `Re-scan` o `Scan for new plug-ins`.
3. Inserta el plugin en una pista: `FX > Add FX > CLAP > ABDMCS48SE`.
4. Añade ReaTune después del sintetizador. La cadena queda
   `ABDMCS48SE` → `ReaTune`.
5. Rutea el MIDI: elige el teclado en la entrada de la pista, arma la pista y
   activa la monitorización. Si usas el teclado de la UI, no hace falta entrada
   MIDI externa.
6. Abre la UI del plugin. Las ruedas Pitch y Mod están en la parte inferior.

## Qué medir

| Rueda | Posición | Frecuencia esperada | Cambio |
|---|---|---|---|
| Pitch | centro | 440,0 Hz (A4) | 0 semitonos |
| Pitch | arriba (+1) | 493,9 Hz (B4) | +2 semitonos |
| Pitch | abajo (-1) | 392,0 Hz (G4) | -2 semitonos |
| Mod | 0 | 440,0 Hz estable | sin vibrato |
| Mod | arriba (1) | 427,5–452,9 Hz | vibrato de 5,5 Hz, ±0,5 semitono (recorrido máximo) |

- El pitch bend cubre **±2 semitonos**. La relación es 1,122462 arriba y
  0,890899 abajo.
- El CC1 controla la profundidad del vibrato. A fondo, el vibrato es de
  **5,5 Hz** y **±0,5 semitono**. El recorrido total es de 1 semitono
  (unos 25,4 Hz alrededor de 440 Hz).
- La pantalla de frecuencia del plugin muestra la nota base, no la nota
  desafinada. Para ver el pitch bend, lee el afinador.
- La rueda Pitch de la UI vuelve al centro al soltar el ratón. Mantenla pulsada
  o usa una rueda de hardware, que conserva el valor. La rueda Mod se queda
  donde la dejas.

## Procedimiento

1. Toca A4 y mantén la nota. Lee el afinador: **440,0 Hz**. Esta es la base.
2. Sube Pitch al máximo y mantenlo. Lee el afinador: **493,9 Hz**. Debe marcar
   +2 semitonos.
3. Baja Pitch al mínimo. Lee el afinador: **392,0 Hz**. Debe marcar
   -2 semitonos.
4. Vuelve Pitch al centro. El afinador debe volver a **440,0 Hz**.
5. Sube Mod al máximo. El afinador debe oscilar alrededor de **440 Hz**; el
   recorrido máximo es **427,5–452,9 Hz**. Si el afinador no muestra la tasa,
   graba unos segundos y cuenta los ciclos: deben ser unos 5,5 por segundo.
6. Baja Mod a 0. El afinador debe quedar estable en **440,0 Hz**.
7. Repite los pasos 2 y 5 con un teclado MIDI por hardware. La rueda de pitch
   del teclado debe mantener el valor al soltarla. El CC1 debe llegar al
   plugin sin filtros del host.

## Criterio de paso

- Pitch arriba: 493,9 Hz ±1 Hz, o +2,0 semitonos ±0,1.
- Pitch abajo: 392,0 Hz ±1 Hz, o -2,0 semitonos ±0,1.
- Pitch centro: 440,0 Hz ±1 Hz.
- Mod a fondo: el afinador oscila alrededor de 440 Hz. El recorrido máximo es
  427,5–452,9 Hz. La tasa es 5,5 Hz ±0,5.
- Mod a 0: 440,0 Hz ±1 Hz, sin oscilación.

Si el afinador no sigue la nota, usa un analizador de espectro y lee el pico
fundamental. No cambies el preset ni el rango de pitch bend del host para
forzar el resultado.

## Registro

Completa esta tabla con lo que veas. Escribe `no medido` si no lo comprobaste.

| Caso | Fuente MIDI | Frecuencia medida | Semitonos | Captura |
|---|---|---|---|---|
| Pitch centro | UI / hardware | | | |
| Pitch +1 | UI / hardware | | | |
| Pitch -1 | UI / hardware | | | |
| Mod 0 | UI / hardware | | | |
| Mod 1 | UI / hardware | | | |

Anota también: versión del host, ruta y SHA-256 del `.clap`, sample rate, tamaño
de bloque, afinador usado y versión del plugin.

## Qué no usar

- No uses la sonda headless ni el CDP como prueba de este caso. La prueba es
  dentro del host.
- No uses el standalone como sustituto del `.clap` en el host.
- No leas la pantalla de frecuencia del plugin como prueba del pitch bend.
  Muestra la nota base.
