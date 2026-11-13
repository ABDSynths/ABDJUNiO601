# Línea base de render (Gate 0 del Sprint 18)

`render_baseline.csv` es la huella de audio del motor en los **tres modelos**
(`0 = Juno-6`, `1 = Juno-60`, `2 = Juno-106`) para seis escenarios: `init`,
`pwm_man` (PWM 0,75 en MAN), `pwm_env` (PWM 0,75 siguiendo la envolvente),
`lfo` (vibrato con `lfoToDCO = 1` y rate 0,75), `hpf2` y `chorusI`.
Son 18 filas.

La genera y la compara `Source/Core/Tests/RenderFingerprintTests.cpp`, que corre
dentro de `JunoUnitTests`. Columnas:

| columna | qué mide |
|---|---|
| `rms`, `rms1..3` | nivel total y por tercios de tiempo (1,5 s de nota C4) |
| `peak` | pico **en régimen**, tras los primeros 100 ms |
| `impulse` | pico de los primeros 100 ms: es el impulso DC de arranque (F7 del informe del 106), que se suma después del volumen maestro y por eso no escala con él |
| `zcr` | cruces por cero por segundo (detecta cambios de contenido armónico) |
| `centroid` | centroide espectral aproximado con 8 sondas Goertzel |

## Cuándo se regenera

Solo cuando el cambio de sonido es **el buscado** por la fase en curso, y en el
mismo commit que lo provoca, dejando en el mensaje qué filas se movieron y por
qué. Si una fase mueve filas que no le tocan, es una regresión.

## Cómo se regenera

1. `cmake --build <build_dir> --config Release --target JunoUnitTests`
2. ejecutar `JunoUnitTests.exe` **desde la raíz del proyecto** (la ruta de la
   línea base es relativa a ella);
3. copiar las líneas que empiezan por `BASELINE,` **sin ese prefijo** al CSV,
   conservando la cabecera;
4. volver a ejecutar: ahora el test compara y falla si algo se mueve más de
   0,5 % en RMS, 1 % en picos o 2 % en cruces y centroide.

## Lo que documenta esta versión (tras la Fase A)

- **J1 arreglado y visible aquí**: en el modelo 0, `init` y `pwm_man` ya **no**
  son iguales; antes lo eran porque el PWM estaba anulado.
- **Las tres posiciones del PWM MODE se distinguen**: `pwm_man` y `pwm_env`
  dan huellas distintas en los tres modelos (p. ej. en el 6, `zcr` 524 contra
  577), y `init` (LFO con profundidad 0) coincide con el pulso cuadrado.
- **Nota (G6)**: el 12-nov-2026 se re-grabó la línea base entera al mover el siseo de suelo
  **antes** del volumen maestro y del saturador de salida. Todas las filas se movieron un poco
  (rms ≤ 0,02 %, `centroid` hasta 2 %, `zcr` de `1,pwm_env` un 7 %). Fue el cambio de orden, no
  una regresión.
- **El LFO se ve en `lfo`**: el `centroid` baja de 2782 a 1892 en el 6 y de 2770
  a 854 en el 106 respecto a `init`, porque el vibrato mueve la nota por el
  filtro. Es la única fila que cambiaría si se rompiera el LFO global.
- **F7 sigue abierto**: `impulse` = 3,99598 en las 12 filas, constante e
  independiente del volumen y del escenario. Cuando se arregle, esa columna
  bajará y el test lo avisará.
- **El init del 106 sigue siendo más brillante que el del 60** (`zcr` 3.278
  contra 523 con la misma nota): ya no es el PWM, es el filtro/envolvente (N5).
- **El HPF del 106 mueve el timbre más de la cuenta**: `2,hpf2` da `zcr` 22.320
  frente a 3.278 en `2,init` (F4/F5, Fase D).

Para comparar con el estado anterior a la Fase A: `0,init` era 0,02092340 /
`zcr` 523 (idéntico a ahora), y `2,init` era `zcr` 10.764 en vez de 3.278.

## Lo que documenta esta versión (tras el cierre del coro, 13-nov-2026)

- **Coro recalibrado y ahora sí cubierto**: los escenarios `chorusI` de los tres modelos estaban
  **muertos** — el rig trabaja con los defaults de `SynthParams`, que se habían quedado en los
  valores viejos (0,513 / 0,78 / 7,7 Hz y 3,2 ms), así que cambiar la calibración no movía ni una
  fila. Al alinear los dos (0,514 / 0,842 / 7,85 Hz y 3,3 ms, rama activa de KR-106), `chorusI`
  cambia de verdad y las 18 filas se re-grabaron con esa razón.
- **Una sola copia de los números**: centro, dos velocidades y I+II viven en `JunoConstants.h`, y
  `SynthParams`, `CalibrationSettings` y `ChorusBBD` los leen de ahí, así que el rig no puede
  separarse de producción.
- **Lección**: una huella que no se mueve cuando el parámetro cambia no es estabilidad, es falta de
  cobertura.
- **El coro ya no puede volver a anularse en silencio**: además del test de paridad, el banco exige
  que `chorusI` se distinga de `init` en los tres modelos (cruces por cero **o** centroide, más de
  un 1 %; hoy da 2,2–7 %). Si el coro deja de actuar, falla esa aserción con el porcentaje medido,
  aunque no haya línea base con la que comparar.

## Banco de fábrica del Juno-60 (`j60_patches_baseline.csv`)

`Source/Core/Tests/RenderFingerprintTests.cpp` (clase `Juno60PatchBenchTests`) renderiza los **56
patches de fábrica del Juno-60** que trae `Tests/fixtures/Juno60.csv`, nota C4 de 0,9 s por patch,
solo en el modelo 60. Son los patches exportados por **junox-master** (`patches/Juno60.csv`, GPL-3):
se copian como fixture, no se importan en el producto. El modelo es solo el 60 porque los patches
son suyos; pasarlos por el 6/106 mediría esos modelos con material ajeno.

Columnas: `number,name,rms,peak,zcr,centroid`. Tolerancias: las mismas del banco de escenarios
(0,5 % RMS, 1 % pico, 2 % cruces y centroide).

### Mapeo de los 27 campos

Los deslizadores del CSV van 0–10; el motor los consume normalizados 0–1 (÷10). Lo que no es
trivial:

| CSV | campo del motor | conversión y motivo |
|---|---|---|
| `Range` N/D/U | `dcoRange` | 0 = 16′ (`D`), 1 = 8′ (`N`), 2 = 4′ (`U`): la numeración del motor |
| `LFO Trigger` A/M | argumento `lfoTrig` de `JunoEngine::process` | no es parámetro: `M` se pasa como manual en cada bloque |
| `DCO Lfo Mod` L/M/E | `pwmMode` | 0/1/2, el mismo orden del panel |
| `DCO Sub Enabled` + `DCO Sub` | `subOscLevel` | el motor tiene un solo nivel: `habilitado ? Sub/10 : 0` |
| `HPF` 0–3 | `hpfFreq` | el CSV ya viene en pasos 0–3; se redondea y se acota |
| `VCF Dir` N/I | `vcfPolarity` | N → 0, I → 1 |
| `VCA Dir` E/G | `vcaMode` | 0 = envolvente, 1 = gate (`JunoVoice.cpp:522`) |
| `VCA Value` −3…+5 | `vcaLevel` | bipolar alrededor del centro: `0,5 + v/10`, acotado 0–1 |
| `ENV A/D/S/R` 0–10 | `attack`/`decay`/`sustain`/`release` | ÷10 **sin pasar por segundos**: el motor recibe el deslizador (`setAttackRaw`) |
| `Chorus` 0/1/2 | `chorusMode` | misma numeración que `ChorusBBD::Mode` (Off/I/II) |
| `Name` | etiqueta de la fila | — |

El resto es ÷10 directo: `LFO Rate`, `LFO Delay`, `DCO Lfo`, `DCO PWM`, `DCO Noise`, `VCF Freq`,
`VCF Res`, `VCF Env`, `VCF LFO`, `VCF Key`. `DCO Pulse` y `DCO Saw` son booleanos (`≠ 0`).

El test comprueba el mapeo en dos sitios: con la fila real 11 (`Strings 1`) campo a campo, y con
una fila sintética que ejercita las letras contrarias (`U`, `E`, `I`, `G`). Además exige que los 56
patches suenen distintos entre sí (hoy 56/56, por `zcr` y centroide), que ninguno sea mudo ni
desborde: si un campo deja de leerse, la huella de ese patch se cae de la línea base; si dos campos
se confunden, se mueven varias filas a la vez.

Se regenera igual que la otra: ejecutar desde la raíz y copiar las líneas `J60PATCH,` **sin el
prefijo** (con la cabecera `number,name,rms,peak,zcr,centroid`).

La decisión de que esto sea un **fixture de render y no un banco de presets**, el mapeo completo
(27 columnas → 26 de los 84 parámetros del layout) y el destino de los 57 parámetros que un patch
del 60 no puede expresar están en `INFORME_AUDITORIA_J60_J6.md` **§11.4**.

## En qué builds se ejecuta

El banco compara los tres modelos en cualquier directorio de build. No es un descuido:
`COMPILING_JUNO*` está acotado al target del plugin (`CMakeLists.txt:337-345`), y el binario de
tests compila siempre las macros híbridas, así que puede renderizar J6, J60 y J106 aunque el
directorio sea `build_j106`, `build_j60` o `build_j6`.

Comprobado el 2026-11-13, y repetido tras el cierre del coro (con las 18 huellas re-grabadas): los
tres builds compilan el plugin y comparten el mismo resultado, **18 filas comparadas, 0 fallos,
`RUN_EXIT=0` en `build_j106`, `build_j60` y `build_j6`**. El banco de patches del 60 se añadió y
verificó en los tres directorios con el mismo resultado: **18 + 56 filas comparadas, 0 fallos**.
