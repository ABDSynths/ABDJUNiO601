# Matriz de sensibilidad del J6: libro de cobertura y auditoría de mutación

Estado: **primera tanda implementada** (HPF, SUB, PWM en MAN, MODE PWM,
CHORUS 0/I/II y PULSO frente a SIERRA), más la guarda de afinación/RANGE y las
dos guardas de comportamiento (polifonía y clics/zipper), 20-nov-2026. El resto
del panel sigue pendiente y está listado abajo con su métrica y su signo, para
que la matriz no parezca completa cuando no lo está. Este documento es el libro de cobertura de
`Source/Core/Tests/Juno6SensitivityTests.cpp`; el plan original vive en
`roadmap.md` §18.21.

> **Compilada y ejecutada** con `JunoUnitTests --only=Juno6Sensitivity`: las diez
> filas cubiertas pasan y los diez mutantes mueren. Los umbrales de esta tanda
> son de *movimiento* (¿la métrica cambia o no?), no números de fidelidad; los
> números medidos quedan en los mensajes de fallo y en el historial de la
> corrida.

## Rig compartido

`Source/Core/Tests/RenderRig.h` es la extracción literal del rig que vivía en
`RenderFingerprintTests.cpp`: `Fingerprint`, `RenderRig`, `measure`,
`spectralCentroid`, el techo de pico y `expectSaneFingerprint`. Mismos tipos,
mismo orden de operaciones y mismas constantes, así que las líneas base de
render no cambian. Lo nuevo es `goertzelMagnitude`/`bandEnergy`, que
factorizan el bucle que ya usaba el centroide y añaden una sonda por banda, y
`lowBandRms`, un polo a 110 Hz para la energía grave del SUB.

Parámetros del rig (los de la huella de siempre, `RenderRig.h`):

| Constante | Valor |
|---|---|
| frecuencia | 48 000 Hz, bloque 512 |
| nota / velocidad | C4 (60) / 0,8 |
| nivel maestro | 0,25 (−12 dB) |
| ventana de las filas | 1,0 s (MODE PWM y CHORUS: 1,5 s) |

Cada variante construye un `RenderRig` nuevo: no hay estado compartido entre
renders. La base neutra de la matriz deja el VCF abierto y estático
(`vcfFreq = 1`, `resonance = 0`, `envAmount = 0`, `kybdTracking = 0`), sin LFO a
DCO/VCF, sin ruido, sin coro y sin eco. La fila HPF baja el VCF a 0,3 para
medir el HPF sin que el filtro abierto imponga armónicos altos; las demás filas
parten de la base neutra. Una fila mueve **un solo** control.

## Libro de cobertura

El libro vive en `Juno6SensitivityTests.cpp` (`kLedger`) y el test lo cruza con
las filas que realmente se ejecutan: una fila declarada `cubierto` que no corre
falla, y una fila que corre sin declarar también. Las pendientes no cuentan como
cobertura.

| id | Control del panel | Métrica | Signo esperado | Estado |
|---|---|---|---|---|
| `hpf` | HPF (escalón y fracción) | `centroid` | sube con el corte y con la fracción | **cubierto** |
| `sub` | SUB (on/off y nivel) | banda de 130,8 Hz, RMS y energía <110 Hz | sube con el nivel y al encenderlo; 261,6 Hz no se mueve | **cubierto** |
| `pwm` | PWM (MAN, anchura) | `centroid` | 0 / 50 / 100 distintos, sin signo fijo | **cubierto** |
| `pwm_mode` | MODE PWM | `zcr` + `centroid` | LFO, MAN y ENV distintos | **cubierto** |
| `pulse` | PULSO frente a SIERRA | `zcr` y `centroid` | `zcr` sube con el pulso; centroide distinto | **cubierto** |
| `range` | RANGE 16'/8'/4' | `f0` en cents | 440 Hz temperado y una octava exacta entre 16', 8' y 4' | **cubierto** |
| `lfo_rate` | LFO RATE | `zcr` y `centroid` | la varianza crece con la tasa | pendiente |
| `lfo_delay` | LFO DELAY | RMS de los primeros 100 ms | baja al subir el delay | pendiente |
| `lfo_mode` | LFO AUTO/MAN | fase y huella tras la 2.ª tecla | MAN rearma, AUTO no | pendiente (ya en `LfoTriggerRetriggerTests`) |
| `lfo_dco` | LFO→DCO | dispersión de `zcr` | crece | pendiente |
| `vcf_freq` | VCF FREQ | `centroid` | sube | pendiente (`VCF_CUTOFF_MAP.md`) |
| `vcf_res` | VCF RES | `peak` | sube | pendiente |
| `vcf_env_pol` | VCF ENV ± | `centroid` en el ataque | invierte el sentido | pendiente |
| `vcf_env` | VCF ENV | `centroid` en el ataque | sube | pendiente |
| `vcf_lfo` | VCF LFO | dispersión de `centroid` | crece | pendiente |
| `vcf_kybd` | VCF KYBD | `zcr` | depende de la nota | pendiente (hace falta otra nota) |
| `vca_mode` | VCA ENV/GATE | RMS de la cola | GATE no deja cola | pendiente |
| `env_attack` | ENV ATTACK | `attackRms` | attack arriba baja el RMS de la subida; decay, sustain y release pendientes | **cubierto** |
| `chorus` | CHORUS 0/I/II | RMS, `centroid` y `zcr` | RMS/`zcr` suben y `centroid` baja en off → I → II; los tres distintos | **cubierto** |
| `noise` | NOISE | RMS y `centroid` | suben | pendiente |
| `octave_transpose` | OCTAVE TRANSPOSE | — | no existe parámetro en el motor | pendiente |
| `vca_level` | VCA LEVEL | — | EXTRA del plugin | fuera del panel |
| `volume` | VOLUME | — | el mapper ignora la columna | fuera del panel |

### Guardas de comportamiento (no son barridos)

`poly` y `clicks` están en `kLedger` como cubiertas y `runTest` las registra con
`ran.add`, igual que las filas, pero **no** entran en la matriz de barrido: no
mueven un control del panel, así que no tienen pares de variantes que pasar por
`sweepDensified` ni emiten `SENS_ROW` (no llevan línea base). Se ejecutan como
bloque propio y el cruce del libro sigue exigiéndolas: declarada y no corrida
falla, y corrida sin declarar también.

| id | Qué mide | Invariante | Estado |
|---|---|---|---|
| `poly` | presencia de la fundamental de cada voz (Goertzel) y conteo de voces | 6 notas dan 6 voces y las seis suenan; con las seis puertas activas la 7.ª roba la más antigua (ROM 8049) y las otras cinco se mantienen; el note-off apaga la suya y devuelve la voz al pool | **cubierto** |
| `clicks` | pico de las muestras (impulso DC), RMS de la cola y `centroid` | note-on entrega impulso DC no nulo; note-off baja el RMS; un cambio en caliente de chorus o VCF mueve el centroide | **cubierto** |

## Filas implementadas

Cada fila devuelve `Outcome` y falla con el valor medido en el mensaje, para que
el log diga cuánto se movió (o cuánto no).

| Fila | Variantes | Qué se exige | Función |
|---|---|---|---|
| `hpf` | HPF 0,00 / 0,34 / 0,67 / 1,00, VCF 0,3 | `centroid` estrictamente creciente (escalones 0→1→2→3) | `checkHpf` |
| `hpf` | HPF 0,34 frente a 0,66 | mismo escalón (1), fracción 0,02 frente a 0,98: `centroid` sube | `checkHpf` |
| `sub` | nivel 0 / 0,4 / 0,8 | banda de 130,8 Hz y RMS estrictamente crecientes; energía <110 Hz sube de 0 a 0,8; 261,6 Hz cambia < 50 % | `checkSub` |
| `pwm` | profundidad 0 / 0,5 / 1,0 en MAN | los tres `centroid` distintos (≥ 0,1 %) | `checkPwmMan` |
| `pwm_mode` | LFO / MAN / ENV con profundidad 0,75 | cada par distinto en `zcr` o `centroid` (≥ 0,1 %) | `checkPwmMode` |
| `chorus` | 0 / I / II, ventana 1,5 s | cada par distinto (≥ 0,1 %); RMS y `zcr` estrictamente crecientes y `centroid` estrictamente decreciente | `checkChorus` |
| `pulse` | sierra sola frente a pulso solo, PWM 0 | `zcr` del pulso > el de la sierra; `centroid` distinto | `checkPulse` |
| `range` | notas 48 / 60 / 72 × 16' / 8' / 4' | `f0` por autocorrelación a ±5 cents del temperado; cada rango una octava | `fundamentalHz` (guarda en `runTest`) |

El umbral de 0,1 % (`kDistinct`) no es una tolerancia de fidelidad: los renders
son deterministas y una variante que no cambia el control da el mismo valor bit
a bit. Solo evita confundir identidad con ruido de coma flotante.

### Por qué la fracción del HPF es una fila propia

El 60 y el 106 conmutan cuatro posiciones; el 6 tiene un potenciometro continuo
y el motor lo reparte en `hpfFreq` + `hpfFreqFine`
(`JunoVoice.cpp:303-314`). Si la matriz solo barriera los cuatro escalones, un
motor que ignorase la fracción pasaría: el 6 sonaría como el 60. El par 0,34 /
0,66 comparte escalón y separa las fracciones 0,02 / 0,98, así que solo la mueve
la parte continua. La PCHIP medida va de 38,6 a 1394,2 Hz
(`future_juno_strategy.md:89`), de ahí que el signo sea subir.

## Auditoría de mutación

`checkMutants()` pasa primero la fila sin mutar (tiene que pasar) y después con
la mutación aplicada sobre los parámetros ya mapeados (tiene que fallar). Un
mutante que sobrevive significa que la fila pasaba sin cubrir el control; si la
fila base ya falla, su "muerte" no demuestra nada y también se reporta.

| Mutante | Bloque | Qué rompe | Fila que lo mata | Estado |
|---|---|---|---|---|
| `hpf_fraccion_ignorada` | HPF | `hpfFreqFine = 0` | `hpf`: el par 0,34/0,66 da el mismo centroide | muerto (auditoría verde) |
| `hpf_corte_fijo` | HPF | `hpfFreq = 3`, fracción 0 | `hpf`: los cuatro puntos dan el mismo centroide | ejecutado |
| `hpf_fraccion_invertida` | HPF | `hpfFreqFine = 1 − fine` | `hpf`: la fracción alta da menos centroide que la baja | ejecutado |
| `sub_nivel_ignorado` | SUB | `subOscLevel = 0` | `sub`: la banda no sube | ejecutado |
| `sub_nivel_fijo` | SUB | `subOscLevel = 0,8` en todas las variantes | `sub`: nivel 0 y 0,4 dan la misma banda | ejecutado |
| `pwm_man_profundidad_ignorada` | PWM | `pwmAmount = 0` | `pwm`: 0 / 50 / 100 dan el mismo centroide | ejecutado |
| `pwm_modo_ignorado` | MODE PWM | `pwmMode = 1` (MAN) | `pwm_mode`: LFO, MAN y ENV dan la misma huella | ejecutado |
| `chorus_modo_ignorado` | CHORUS | `chorusMode = 0` | `chorus`: los tres modos dan la misma huella | ejecutado |
| `env_attack_ignorada` | ENV ATTACK | `attack = 0,005` | `env_attack`: las tres posiciones dan el mismo ataque | ejecutado |
| `pulso_forzado_a_sierra` | PULSO | `pulseOn = false`, `sawOn = true` | `pulse`: no hay más cruces que la sierra | ejecutado |

Mutantes que no se pueden reproducir sin tocar el DSP (quedan como auditoría
estática, no ejecutada):

| Mutante | Qué rompería | Qué lo cazaría |
|---|---|---|
| sub cableado a la frecuencia del DCO (sin divisor ×2) | el sub sonaría una octava arriba | `sub`: la guarda de 261,6 Hz cambia > 50 % |
| PCHIP del HPF sustituida por una tabla de cuatro pasos | el 6 perdería las posiciones intermedias | `hpf`: el par 0,34/0,66 daría el mismo centroide |
| anchura del pulso clavada en 50 % | PWM MAN dejaría de estrechar el pulso | `pwm`: las tres profundidades darían el mismo centroide |
| inversión de la anchura del PWM (`D → 1 − D`) | **no es un mutante útil**: `abs(sin(nπD))` es simétrico, el espectro de magnitudes es el mismo | sobrevive por diseño; ya está documentado en `JunoDCO.cpp:288-299` |

## Hallazgos de esta pasada

1. **El signo de PULSO del plan no se sostiene con la anchura actual.** El
   `roadmap.md` §18.21 dice «pulso más brillante que sierra sola». Con PWM a 0
   la anchura es 50 % (`JunoDCO.cpp:279`), y un cuadrado al 50 % solo tiene
   armónicos impares mientras la sierra tiene todos: el centroide de la sierra
   debería salir **más alto**, no más bajo. La fila exige `zcr` mayor para el
   pulso y centroide distinto, sin fijar el signo. La corrida medida da 524
   cruces para la sierra y 526 para el pulso: no se dobla, solo se mueve, así
   que la invariante comprueba movimiento y no el factor 1,1× que suponía el
   plan.
2. **El sub a C4 está en 130,8 Hz, no en «~110 Hz».** La fila del roadmap habla
   de una banda genérica; a la nota del rig le corresponde C3. La sonda usa
   130,8128 Hz y, para la energía agregada, un polo a 110 Hz (`lowBandRms`). El
   polo deja pasar la banda del sub y la comparación 0 contra 0,8 sigue midiendo
   el peso grave; la guarda de 261,6 Hz distingue un sub una octava abajo de un
   nivel extra en la fundamental.
3. **MODE PWM ya tenía contrato de mapeo, no de audio.** `kContract` fija
   que 0/1/2 lleguen al motor; esta fila exige además que LFO, MAN y ENV suenen
   distintos con la misma profundidad. La rama MAN es
   `targetPWM = pwmCenterDuty + pwmOffset + amount * 0,45`
   (`JunoDCO.cpp:279`): la anchura baja de 0,50 a 0,05 al subir el mando.
4. **El HPF se mide con el VCF a 0,3.** Con el VCF abierto, el centroide no era
   monótono aunque el HPF atenuara la fundamental: el filtro abierto pesa los
   armónicos altos. Con VCF 0,3 los cuatro escalones dan 3063,9 / 3077,3 /
   3078,5 / 3081,4 Hz y el par fino 3077,2 frente a 3078,4 Hz. El VCF no es el
   control de la fila; solo aísla la medida.
5. **CHORUS 0/I/II se distingue en mono.** No se mide anchura estéreo porque el
   rig es mono. La huella (RMS, `centroid`, `zcr`) ya separa los tres modos:
   RMS 0,017392 / 0,018525 / 0,018562, `centroid` 2926,3 / 2833,1 / 2559,9 Hz y
   `zcr` 523,3 / 1253,3 / 1296,0. El orden es estable y el mutante que colapsa
   los modos muere.
6. **Las líneas base no se tocan.** La matriz no guarda números ni CSV: sus
   filas son invariantes. El total de filas comparadas de `Tests/baseline/` no
   cambia y no hay nada que regenerar.

## Cómo se ejecuta

```bash
JunoUnitTests --only=Juno6Sensitivity
```

La salida lleva tres prefijos, pensados para leerse o para un grep del job:

- `SENS_ROW,<id>,ok|fallo,<detalle>`: el resultado de cada fila.
- `SENS_TUNE,<nota>,<rango>,<Hz>,<cents>`: cada punto de la guarda de afinación.
- `SENS_COVERAGE,<id>,<metrica>,<signo>,<estado>`: el libro completo, incluido
  lo pendiente; `SENS_COVERAGE_RESUMEN` cierra con los tres recuentos.
- `SENS_MUTANT,<id>,<bloque>,MUERTO|VIVO`: la auditoría de mutación.

El test no llama a `recordBenchRows`: esas filas son comparaciones contra una
línea base y la matriz no lo es. Su libro es el de `kLedger`, cerrado por el
cruce «declarado cubierto = ejecutado».
