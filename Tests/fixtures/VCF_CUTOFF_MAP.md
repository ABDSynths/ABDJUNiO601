# Mapa de corte del VCF (vcfFreq y envAmount)

Tabla de referencia para las filas `vcfFreq` y `envAmount` de la matriz de sensibilidad
(`roadmap.md` §18.21). Sin esto, esas dos filas solo podían afirmar monotonía; con la tabla
tienen umbrales con fuente: el corte que el motor calcula para cada valor, derivado de la ley del
código y de la tabla DAC del firmware.

**Estado:** valores calculados desde la implementación, no medidos en audio. La primera pasada
del banco debe confirmarlos y congelarlos en la línea base. Ver «Pendiente» al final.

## De dónde sale cada número

La cadena completa, con las líneas que la fijan hoy:

| Paso | Qué hace | Fuente |
|---|---|---|
| 1 | `cutoff01` (0..1, el slider `vcfFreq` ya suavizado) → EA de 14 bits: `cutoff01 × 16256` (`0x3F80`) | `Source/Synth/JunoVCF.cpp:78` |
| 2 | Envolvente: el motor pasa `envAmount × vcfEnvRange` y `computeCutoffHz` divide por `vcfEnvRange`, cuantiza a 254 y multiplica por `envVal × 16383` y por `envRange × 0,5` | `Source/Synth/JunoVoice.cpp:503`, `JunoVCF.cpp:89-92,112-114` |
| 3 | Teclado: `keyDelta = mul8x16_hi(kybdTracking, pitch × 0,375 − 0x1680)`, con `0x1680` = MIDI 60 | `JunoVCF.cpp:120-130` |
| 4 | Clamp de EA a `0x3FFF` | `JunoVCF.h:161-164` |
| 5 | `code = internal_cv >> 2` (12 bits, 0..4095); `internal_cv = EA × vcfWidth + vcfFrqTrim` | `JunoVCF.cpp:136-141` |
| 6 | Hz = `getDacHzTable()[code]` (tabla V4 del firmware, 4096 doubles) | `JunoVCF.cpp:145-146`, `Source/Synth/J106DACHzTable.h:34` |
| 7 | Techo efectivo: `jlimit(10 Hz, 0,45 × fs)` | `JunoVCF.cpp:190-191` |

Propiedades que conviene tener a mano:

- La tabla V4 está calibrada con `DAC 1568 = 248,000 Hz`; llega hasta `52 216 Hz` en el código
  4095 (`J106DACHzTable.h:3-10`). El techo real no lo pone la tabla, lo pone `0,45 × fs`:
  **21 600 Hz a 48 kHz** y 19 845 Hz a 44,1 kHz. Las filas por encima de `vcfFreq ≈ 0,82` se
  igualan en el techo.
- `vcfEnvRange` **no se cancela**: la suma neta es `envAmount · vcfEnvRange/2 · 16383` EA. Con el
  default 2,0 (registrado en `CalibrationSettings.cpp:186`) el recorrido es el completo.
- `vcfWidth = 1,0` y `vcfFrqTrim = 0,0` (`JunoVCF.h:120-121`). Cualquier trim corre *todos* los
  cortes de la tabla.
- La resonancia no entra en esta cuenta (solo en `k`), así que la fila `vcfRes` de la matriz no
  puede anclarse aquí.

## Tabla A — `vcfFreq` (env = 0, C4, kybd = 0, 48 kHz)

| `vcfFreq` | EA (14 bits) | Código DAC | Corte de tabla (Hz) | Corte efectivo (Hz) |
|---|---|---|---|---|
| 0,00 | 0 | 0 | 5,7 | 10,0 |
| 0,05 | 812 | 203 | 9,4 | 10,0 |
| 0,10 | 1625 | 406 | 15,3 | 15,3 |
| 0,15 | 2438 | 609 | 24,9 | 24,9 |
| 0,20 | 3251 | 812 | 40,6 | 40,6 |
| 0,25 | 4064 | 1016 | 66,1 | 66,1 |
| 0,30 | 4876 | 1219 | 107,3 | 107,3 |
| 0,35 | 5689 | 1422 | 174,5 | 174,5 |
| 0,40 | 6502 | 1625 | 284,5 | 284,5 |
| 0,45 | 7315 | 1828 | 463,2 | 463,2 |
| 0,50 | 8128 | 2032 | 755,8 | 755,8 |
| 0,55 | 8940 | 2235 | 1246,4 | 1246,4 |
| 0,60 | 9753 | 2438 | 2029,3 | 2029,3 |
| 0,65 | 10566 | 2641 | 3311,4 | 3311,4 |
| 0,70 | 11379 | 2844 | 5399,0 | 5399,0 |
| 0,75 | 12192 | 3048 | 8799,9 | 8799,9 |
| 0,80 | 13004 | 3251 | 14116,7 | 14116,7 |
| 0,85 | 13817 | 3454 | 21848,2 | **21 600 (techo)** |
| 0,90 | 14630 | 3657 | 31471,2 | **21 600 (techo)** |
| 0,95 | 15443 | 3860 | 41538,7 | **21 600 (techo)** |
| 1,00 | 16256 | 4064 | 50792,1 | **21 600 (techo)** |

Saltos útiles: 0,25→0,50 = **3,51 octavas** (66,1→755,8 Hz); 0,50→0,75 = **3,54 octavas**
(755,8→8 799,9 Hz); 0,25→0,75 = 7,06 octavas.

## Tabla B — `envAmount` (envolvente a fondo, `envVal = 1`, `vcfEnvRange = 2`)

| Base `vcfFreq` | `envAmount` 0 | 0,25 | 0,50 | 0,75 | 1,00 |
|---|---|---|---|---|---|
| 0,25 (66,1 Hz) | 66,1 Hz | 739,6 Hz (+3,48 oct) | 8 778,9 Hz (+7,05 oct) | 21 600 (techo) | 21 600 (techo) |
| 0,40 (284,5 Hz) | 284,5 Hz | 3 247,6 Hz (+3,51 oct) | 21 600 (techo) | 21 600 | 21 600 |
| 0,50 (755,8 Hz) | 755,8 Hz | 8 612,0 Hz (+3,51 oct) | 21 600 (techo) | 21 600 | 21 600 |

Sensibilidad a `vcfEnvRange` (base 0,25, `envAmount` 1): 0,5 → 754 Hz; 1,0 → 8 779 Hz;
2,0 → 21 600 Hz; 4,0 → 21 600 Hz. Las filas del banco deben fijar el default 2,0 o declarar
el valor usado.

## Umbrales para la matriz de §18.21

| Fila | Umbral y fuente |
|---|---|
| `vcfFreq` 0,25→0,50 | El corte sube **3,51 octavas** (tabla A). En el banco, exigir al `centroid` **≥ 1 octava** por salto: margen de 2,5 octavas para la pendiente de 24 dB/oct y el ruido del fixture, sin permitir que un cambio de ley pase por «monótono» |
| `vcfFreq` 0,50→0,75 | **3,54 octavas** de corte; mismo umbral de ≥ 1 octava en el `centroid` |
| `vcfFreq` ≥ 0,85 | **No usar para umbrales**: el techo `0,45·fs` iguala 0,85/0,90/0,95/1,00 en 21 600 Hz a 48 kHz. Para esas filas, solo «no baja» |
| `envAmount` 0→0,50 (base 0,25) | **+7,05 octavas** de corte al pico del ataque. Umbral de banco: ≥ 4 octavas de `centroid` entre el mismo patch con 0 y con 0,5 |
| `envAmount` ≥ 0,75 | **Saturado** contra el techo en todas las bases de la tabla: no distingue 0,75 de 1,00. El banco debe quedarse en ≤ 0,50 si quiere resolución |
| `vcfEnvRange` | No se cancela (véase arriba); fijar 2,0 en la fila o anotar el valor |
| `vcfRes` | Sin efecto sobre el corte (solo sobre `k`): su umbral no sale de esta tabla |

## Pendiente

- **Confirmar en audio.** Los números son la ley del código, no una medida. La primera pasada
  con el rig (`RenderFingerprintTests`, 48 kHz) debe dar la separación esperada y congelarla en
  la línea base; si no la da, el desajuste es del motor, no de la tabla.
- **Aserciones exactas de motor.** Hoy `computeCutoffHz` es privado (`JunoVCF.h:129`), así que un
  test no puede comparar directamente contra la tabla; solo puede mirar el `centroid`. Para
  fijar los Hz exactos haría falta exponerlo (o un `getLastCutoffHz()` de diagnóstico), que es
  una decisión de API aparte.
- **Notas de uso:** A4 = 440 Hz (`JunoVCF.cpp:96`) y el término de teclado se anula
  en C4; un escenario con otra nota tiene que recalcular la tabla, no reutilizarla.
