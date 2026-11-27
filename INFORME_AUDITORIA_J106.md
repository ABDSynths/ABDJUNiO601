# Auditoría JUNiO 601 — Juno-106: parámetros y cadena de audio

**Fecha:** 2026-11-12
**Alcance:** sólo el modelo **Juno-106** (build `JUNO_TARGET_MODEL=1`, macro `COMPILING_JUNO106`). Los modelos J6/J60 se mencionan sólo cuando comparten código con el 106.
**Método:** lectura estática del código del repo. **No se ha compilado, no se ha ejecutado audio y no se ha modificado ningún fichero de código.**
**Objetivo:** saber, parámetro por parámetro, (a) si el control del panel llega al DSP, (b) si llega al sitio correcto, (c) si la cadena de audio tiene el orden de un 106 real. Los efectos que el 106 no tiene se auditan como "extras", no como canon.

Cada afirmación lleva `ruta:línea`. Donde no hay línea es porque la afirmación es de conjunto (orden de llamadas).
Niveles de confianza usados: **[CIERTO]** = se deduce sin ambigüedad del código; **[A CONFIRMAR]** = depende de una medición.

**Vigencia de las citas (18-nov-2026).** Las tablas y los hallazgos se conservan tal como se
escribieron el 12-nov-2026. Las citas `ruta:línea` se han revisado contra el árbol actual: las que
apuntan a código que sigue existiendo llevan hoy la línea vigente, y las que describen código que ya
no existe (corregido en el Sprint 18 o refactorizado) conservan la línea original y van marcadas
*(histórico)*. Las citas a `_RESOURCES` (KR-106, FM-106), a `docs/` y a JUCE no se han tocado: no son
código de este repositorio.
**Documento hermano:** `INFORME_AUDITORIA_J60_J6.md` (Juno-60 y Juno-6, misma plantilla). El HPF del 106 quedó verificado contra `ABDShared/Code/DspCore/DspJunoHPF.h` (ver §5.1).

---

## 0. Resumen ejecutivo

La **topología** de la cadena del 106 es correcta (DCO → HPF → VCF → VCA → suma polifónica → coro BBD → etapa de salida → DC block). El problema no es el orden de los bloques, sino **cinco conexiones defectuosas** y varios parámetros que llegan a un destino equivocado o a ninguno:

| # | Defecto | Efecto audible | Gravedad |
|---|---------|----------------|----------|
| F1 | Interruptor **PWM MODE invertido** (LFO↔MAN) | MAN hace LFO y LFO hace MAN | Alta |
| F2 | **LFO global muerto**; cada voz usa su propio LFO y comparte un acumulador `static` | Vibrato/delay por nota en vez de global; rate errático; voces que se pisan | **Crítica** |
| F3 | Profundidad **LFO→DCO aplicada dos veces** (curva cuadrática) | Vibrato casi nulo en la mitad del recorrido | Alta |
| F4 | Carga de presets sin convertir **denormalizado→normalizado** | `dcoRange` 8'→4' (+1 octava), `hpfFreq` 1/2→3, `tune` 0→−50 cents | **Crítica** |
| F5 | **Drift del DCO muerto** (`driftAmount` nunca se asigna) | Los knobs Master/Voice Drift no hacen nada | Media |
| F6 | **Ruido de fondo después del volumen maestro** y del DC blocker | El siseo no baja al bajar VOLUME | Media |
| F7 | Impulso DC de **+4.0** al arrancar | Golpe sordo al cargar el plugin | Baja |
| F8 | Sag del VCA a ritmo de bloque (no por muestra) | Escalones al cambiar de acorde | Baja |

Y en el terreno de los **extras** (no canónicos del 106, pero presentes): tape echo RE-201 (correctamente **bypasseado** en el 106), arpegiador (**no** se desactiva en el build 106), modo `ChorusBoth` a 7,7 Hz, `chorusMix`, saturación de master, `stereoBleed`, unison estéreo, velocity, aftertouch, portamento.

---

## 1. Cadena de audio real

### 1.1 Orden de llamadas

`JunoEngine::process` — `Source/Core/JunoEngine.cpp:240-266`:

```
1. renderAudio()          → voces: DCO → HPF → VCF → VCA → tanh por voz → pan/unison → suma
2. applyChorus()          → ChorusBBD (2 líneas BBD, antiphase)
3. processMasterEffects() → sag+masterVol, tanh de master, stereoBleed, click de power-on, DC blocker
4. applyTapeEcho()        → sólo si isSuperSix() (en el 106: return inmediato)
5. applyNoiseFloor()      → ruido rosa + ripple de red, sumados al final
```

### 1.2 Cadena por voz

`Voice::renderNextBlock` — `Source/Synth/JunoVoice.cpp:341-363` y `renderVoiceCycles` `:440-...`:

```
DCO (saw+pulse+sub+noise, 8253 quantization, drift)
  ↓  + bleed VCA + crosstalk + ripple
HPF   (pos 0..3, freqs de calibración)               JunoVoice.cpp:499
  ↓
VCF   (IR3109/80017A, tabla DAC medida, env + lfo + kybd + bend)   JunoVoice.cpp:505-514
  ↓
VCA   (env o gate, curva J106, vel, resComp, bias)   JunoVoice.cpp:519-537
  ↓
tanh() por voz + pan/unison                           JunoVoice.cpp:541-566 (processFinalOutput)
  ↓
suma de voces × 0.42 (headroom)                       JunoVoiceManager.cpp:59,80
```

### 1.3 Veredicto de la cadena

- **Posición del coro: correcta.** Va después de la suma de VCA y antes del volumen maestro, como en el hardware (el 106 suma el BBD en IC6 a la salida de los VCA).
- **HPF antes del VCF: correcta.**
- **Ruido de fondo: mal colocado.** `applyNoiseFloor` se ejecuta **después** de `processMasterEffects` (`JunoEngine.cpp:240-242` *(histórico)*), así que el `masterVolume` no lo escala y el DC blocker tampoco lo filtra (`JunoEngine.cpp:482`). En el 106 el siseo nace en las etapas analógicas y el potenciómetro de volumen lo atenúa con todo lo demás.
- **Impulso de power-on mal colocado.** `processMasterEffects` suma **4.0** (un valor enorme) a la muestra 0 (`JunoEngine.cpp:411-414`) *antes* del `tanh` y del DC blocker, y mantiene `powerOnDelaySamples` 80 ms. Es un "thump" modelado, pero se inyecta como DC y se satura en el tanh: conviene revisar amplitud y hacerlo pasar por el DC blocker.
- **Sag a ritmo de bloque.** `smoothedSagGain.getNextValue()` se llama **una vez por bloque** y el resultado se aplica como ganancia constante (`JunoEngine.cpp:371-373`), no por muestra: el "sag" del VCA avanza a saltos de bloque.
- **Etapas extra siempre activas:** `tanh(x*1.1)` sobre la mezcla completa (`JunoEngine.cpp:388-391`), `stereoBleed` (0.03) y el `tanh` por voz. No son del 106; colorean el sonido "limpio" incluso con todo a cero.

---

## 2. Parámetro por parámetro (panel del 106)

Leyenda de estado: **OK** = llega y en el sitio correcto · **PARCIAL** = llega pero con matiz · **MAL** = llega al destino equivocado · **MUERTO** = no llega a nada · **EXTRA** = no existe en el 106 pero está cableado.

Los valores por defecto son los del APVTS (`Source/Core/ParameterLayout.h:16-126`), que es lo que lee el motor (`getMirrorParameters`, `Source/Core/ProcessorState.cpp:12`).

### DCO

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| RANGE 16'/8'/4' | `dcoRange` | 0..2 / **1** (8') | `dco.setRange` → `rangeMultiplier` + divisor del 8253 (`JunoVoice.cpp:227`, `JunoDCO.cpp:44-60,155`) | OK en uso normal · **MAL al cargar preset** (F4) |
| LFO (a DCO) | `lfoToDCO` | 0..1 / 0 | `dco.setLFODepth` **×** `dcoLfoPitchDepth` (`JunoVoice.cpp:236` *(histórico)*, `JunoDCO.cpp:105` *(histórico)*) | **MAL** — doble aplicación (F3) |
| PWM (slider) | `pwm` | 0..1 / 0 | `dco.setPWM` → duty (MAN) o profundidad (LFO) (`JunoDCO.cpp:256-286`) | OK |
| MODE LFO/MAN | `pwmMode` | 0..1 / **0** | `static_cast<JunoDCO::PWMMode>` (`JunoVoice.cpp:235` *(histórico)*) | **MAL** — enums invertidos (F1) |
| SAW on/off | `sawOn` | bool / **true** | `dco.setSawLevel` (`JunoVoice.cpp:228`) | OK |
| PULSE on/off | `pulseOn` | bool / false | `dco.setPulseLevel` (`:231`) | OK |
| SUB | `subOsc` | 0..1 / 0 | `dco.setSubLevel(nivel × subGainScale)` (`:493`) | PARCIAL — `setSubLevel` recorta a 1.0, así que `subGainScale=1.25` sólo actúa hasta 0.8 de slider |
| NOISE | `noise` | 0..1 / 0 | taper exponencial × `noiseMixAmp` × `noiseGainScale` × `noiseGain` (`JunoDCO.cpp:328-345`) | OK |
| Drift (cal.) | `dcoGlobalDrift`, `dcoVoiceDrift`, `dcoDriftRate` | cents | `JunoDCO.cpp:106-132` | **MUERTO** — todo va multiplicado por `driftAmount`, que nunca se asigna (F5) |

### HPF

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| FREQ 3-2-1-0 | `hpfFreq` | 0..3 / **0** | `hpf.setPosition(pos, hpfFreq1..3, hpfBassBoostGain)` (`JunoVoice.cpp:324`, `:310-330`) | OK en uso · **MAL al cargar preset** (F4) · pos 0 = Bass Boost, pos 1 = FLAT, pos 2 = 236 Hz, pos 3 = 754 Hz (verificado en `ABDShared/Code/DspCore/DspJunoHPF.h:63-83,259-293`); ojo: el FLAT de la pos 1 depende de que `hpfFreq1_J106` valga 0 (§5.1) |

### VCF

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| FREQ | `vcfFreq` | 0..1 / **1.0** | `smoothedCutoff` → CV 14 bit → tabla DAC medida (`JunoVCF.cpp:64-152`) | OK |
| RES | `resonance` | 0..1 / 0 | `computeResonanceFeedback` + polinomio `ResK_J106` (`JunoVCF.cpp:154-166`) | OK |
| ENV | `envAmount` | 0..1 / **0.5** | `envMod = envAmount × vcfEnvRange` → `computeCutoffHz` (`JunoVoice.cpp:503-510`) | OK (el `×envRange` y el `/envRange` interno se cancelan: el slider mapea 1:1) |
| ENV ± | `vcfPolarity` | 0..1 / 0 (POS) | `envInverted` → resta en vez de sumar (`JunoVCF.cpp:112-116`) | OK |
| LFO | `lfoToVCF` | 0..1 / 0 | `lfoVCF = lfoToVCF × vcfLfoDepth(0.3)` (`JunoVoice.cpp:505`) | OK, pero modulado por el LFO defectuoso (F2) |
| KYBD | `kybdTracking` | 0..1 / 0 | `mul8x16_hi(vcfKeyTrack, pScaled)` (`JunoVCF.cpp:94,120-132`) | PARCIAL — con `vcfWidth=1.0` el máximo da ~24 códigos DAC por semitono y la tabla mide ~25,95 códigos/semitone ⇒ ~92 % de tracking. Se corrige con `vcfWidth≈1.09` o ajustando el factor 0.375. **[A CONFIRMAR]** midiendo |
| — | `vcfFbScale` | 4.20 | `JunoVCF.cpp:196` calcula `fbScaleVal` y **no lo usa**; `processSampleInternal` lleva `4.20f` literal (`:285`) | **MUERTO** (calibración sin lector) |

### ENV y VCA

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| A D S R | `attack/decay/sustain/release` | 0..1 / 0·0·1·0 | `adsr.set*Raw` modo `kJ106` (`JunoVoice.cpp:241-268`) | OK |
| VCA ENV/GATE | `vcaMode` | 0..1 / 0 (ENV) | `vcaRaw = gate ? 1 : env` (`JunoVoice.cpp:520`) | OK |
| VCA LEVEL | `vcaLevel` | 0..1 / **1.0** | `smoothedVCALevel` con retardo escalonado tipo DAC (`JunoVoice.cpp:458-478`, `:520-532`) | OK · control canónico del 106 |

### LFO

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| RATE | `lfoRate` | 0..1 / 0.5 | **dos** LFO: `masterLFO` (muerto) y `voiceLFO` por voz (`JunoEngine.cpp:252-277` *(histórico)*, `JunoVoice.cpp:451-466` *(histórico)*) | **MAL** (F2) |
| DELAY | `lfoDelay` | 0..1 / 0 | `masterLFO.setDelay` (muerto) y `voiceLFO.setDelay` por voz (`JunoVoice.cpp:298` *(histórico)*) | **MAL** (F2) |
| LFO TRIG | `lfoTrig` | bool | sólo `masterLFO.updateGateState` (`JunoEngine.cpp:300`) | **MUERTO** |
| — | `lfoMaxRate`, `lfoMinRate` | Hz | se copian a `SynthParams` (`ProcessorState.cpp:207-208`) y **nadie las lee** (la velocidad sale de tablas de firmware) | **MUERTO** |
| — | `lfoResolution` | 7.5 | sólo se aplica al `masterLFO` muerto (`JunoEngine.cpp:317-321`) | **MUERTO** |

### CHORUS

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| CHORUS I | `chorus1` | bool | `chorusMode` derivado (`ProcessorState.cpp:196-204`) → `ChorusBBD::Mode` | OK |
| CHORUS II | `chorus2` | bool | idem | OK |
| OFF (botón) | — | — | pone ambos a 0 desde el UI (`ui-sliders.js:273-282`) | OK |
| I+II a la vez | `chorus1&&chorus2` | — | `Mode::ChorusBoth` con rate 7,7 Hz y depth 0,236 ms (`ChorusBBD.cpp:91-116`, `:157`) | **EXTRA / no canónico**: sustituye las dos velocidades reales por un LFO rápido único. Además **no es representable en SysEx** (2 bits: off/I/II, `JunoProtocol.h:41-47`), así que se pierde al exportar |
| — | `chorusMix` | 0..1 / 1.0 | `dryMix = 1 − mix(1−0.863)`, `wet = mix×1.257` (`ChorusBBD.cpp:208-209`) | EXTRA (mix fijo, sin control en panel) |
| — | `chorusHiss` (APVTS 0..2) y `chorusHissLvl` (cal. dB) | — | dos controles para el mismo siseo, uno como multiplicador y otro en dB (`JunoEngine.cpp:339-340`) | Duplicado / confuso |
| — | `chorusFilterCutoff` | 8000 | se pasa a `lineL.Init()` **sólo en `prepare`**, antes de que exista la calibración (`ChorusBBD.cpp:13-14`) ⇒ el filtro queda a 9661 Hz (default de clase) y el knob no hace nada al moverlo | **MUERTO** |
| — | `bbdClockTrim` | 0.015 | `constexpr` en el bucle (`ChorusBBD.cpp:127-129`) | **MUERTO** (calibración sin lector) |
| — | `JunoChorusConstants` | 14,5 ms | declarado en `SynthParams.h:343-363` y **sin usar**; el valor real sale de `chorusDelayI/II` (3,2/3,3 ms entonces; hoy 3,3/3,3) | Duplicidad de fuentes de verdad |

### Performance / globales

| Control | id | Rango / def. | Destino DSP | Estado |
|---|---|---|---|---|
| VOLUME | `masterVolume` | 0..1 / 1.0 | `masterVolume × masterOutputGain(dB)` (`JunoEngine.cpp:367`) | OK (posición correcta, pero ver F6) |
| TUNE | `tune` | −50..50 / 0 | `pow(2,(tune+masterPitchCents)/1200)` (`JunoVoice.cpp:433`) | **MAL al cargar preset** (F4) |
| BENDER | `bender` | −1..1 / 0 | pitch wheel → APVTS → `updatePitch` (`PluginProcessor.cpp:361-364`) | OK |
| BENDER DCO | `benderToDCO` | 0..1 / **0** | `pow(2, bend×toDCO×range/12)` (`JunoVoice.cpp:436-438`) | OK |
| BENDER VCF | `benderToVCF` | 0..1 / 0 | `vcfBendAmt` (`JunoVCF.cpp:84-91`) | OK |
| BENDER LFO | `benderToLFO` | 0..1 / 0 | **no va al bender**: se suma al mod wheel sobre `lfoToDCO` (`ProcessorState.cpp:267`) | **MAL** (nombre y función no coinciden) |
| PORTA on/time/legato | `portamentoOn/Time/Legato` | — | glide por tramos 127 en `updatePitch` (`JunoVoice.cpp:366-408`), sólo si `GET_MODEL_PORTA==2` | EXTRA (el 106 no tiene portamento) |
| POLY 1/2/UNISON | `polyMode` | 1..3 / **1** | `JunoVoiceManager` (robo, unison) | OK en DSP · **MAL en el panel** (F14) |
| VOICES | `numVoices` | 1..16 / **6** | `currentActiveVoices`, se fuerza a par si ≥6 (`JunoVoiceManager.cpp:18-26`) | OK |
| UNISON WIDTH/DETUNE | `unisonWidth`, `unisonDetune` | 0..1 / 0 · 0.15 | pan por voz (`JunoVoice.cpp:544-545`) y detune (`JunoVoice.cpp:110-113`) | EXTRA; sin control en panel; `unisonWidth>0` afecta también al modo POLY (el pan usa `currentActiveVoices` siempre) |
| VELOCITY | `velocitySens` | 0..1 / **0.5** | sólo ganancia de VCA (`JunoVoice.cpp:529`) | EXTRA (el 106 no es sensible a velocidad) y **activo por defecto** |
| AFTERTOUCH | `aftertouchToVCF` | 0..1 / **0.5** | se **suma a `envAmount`** (`ProcessorState.cpp:269`) | EXTRA y con destino discutible: modula la profundidad del ENV, no el corte directo |
| MIDI CHANNEL | `midiChannel` | 1..16 / 1 | sólo se usa para la cabecera del SysEx saliente (`PluginProcessor.cpp:...`) | **MUERTO como filtro**: `noteOn` recibe el canal y lo ignora (`PluginProcessor.cpp:374`, `JunoEngine.cpp:135`) |
| SUSTAIN INVERT | `sustainInverted` (APVTS) / `sustainPedalInvert` (calibración) | bool | el DSP lee el del APVTS (`PluginProcessor.cpp:354`); el UI escribe el de calibración (`modals.js:86` → `ui-modals.js:74-82`) | **MAL**: el selector del menú no llega al DSP |
| MEMORY PROTECT | `memoryProtect` | bool | sólo pinta el LCD (`PluginEditor.cpp:103` *(histórico)*); `saveCurrentPresetFromState` / `writeToInternalSlot` **no lo comprueban** (`PresetManager.cpp:563` *(histórico)*, `:1019`) | **MUERTO** |
| LOW CPU | `lowCpuMode` | bool | cambia `tanh` por polinomio en master (`JunoEngine.cpp:377-387`) | OK (extra) |

---

## 3. Fallos detallados

### F1 — PWM MODE invertido **[CIERTO, alta]**

- `SynthParams::pwmMode` documenta (y el panel usa) **0 = LFO, 1 = MAN** (`SynthParams.h:15`; `index.html:669-677` con LFO arriba / MAN abajo; el `sw-unit` pone el valor 1 abajo, `ui-sliders.js:283-296`).
- `JunoDCO::PWMMode` declara **`Manual = 0`, `LFO = 1`** (`JunoDCO.h:32-37`).
- `Voice::updateParams` hace un `static_cast` directo (`JunoVoice.cpp:235` *(histórico)*).

⇒ Seleccionar **MAN** ejecuta PWM por LFO y seleccionar **LFO** ejecuta PWM manual. El SysEx (`JunoProtocol.h:91-98`, bit 0 = 1 → MAN) sí es coherente con el panel, así que el error está sólo en la frontera `SynthParams → JunoDCO`.
**Verificación:** patch con PULSE on, PWM alto, MODE=MAN y LFO RATE muy alto: debe oírse anchura fija, y hoy se oye modulación (y al revés).

### F2 — LFO: el global está muerto y el de voz comparte un `static` **[CIERTO, crítica]**

1. `JunoEngine::renderAudio` calcula el LFO maestro muestra a muestra, lo cuantiza con `lfoResolution` y lo guarda en `lfoBuffer` (`JunoEngine.cpp:252-277` *(histórico)*).
2. Ese buffer se pasa a las voces… y **se ignora**: `renderVoiceCycles` empieza con `juce::ignoreUnused(lfoBuffer);` (`JunoVoice.cpp:443` *(histórico)*).
3. Cada voz usa su propio `JunoLFO voiceLFO` (`JunoVoice.cpp:451-466` *(histórico)*), con su propio delay y su propio gate (`:451`).
4. El contador de ticks es **`static double voiceLfoTimeAccumulator = 0.0;`** dentro de la función (`JunoVoice.cpp:455` *(histórico)*): **una sola variable para las 6/16 voces y para todas las instancias del plugin**. Cada voz consume ticks de la misma cuenta, así que el LFO de cada voz avanza a saltos irregulares y las voces se roban ticks entre sí.

Consecuencias: el vibrato no es único y global como en el 106; el `DELAY` del LFO se reinicia por nota (en un acorde cada nota arranca su propio fade); la velocidad efectiva depende de cuántas voces suenen; el botón **LFO TRIG no hace nada** (sólo alimenta el LFO muerto, `JunoEngine.cpp:300`).
**Verificación:** acorde de 6 notas con `lfoToDCO` alto y `lfoDelay` alto → debería entrar un vibrato único; hoy entra por voces y con rate irregular. Y `grep -n "voiceLfoTimeAccumulator" Source/Synth/JunoVoice.cpp`.

### F3 — LFO→DCO aplicado dos veces **[CIERTO, alta]**

`Voice::updateParams` → `dco.setLFODepth(p.lfoToDCO)` (`JunoVoice.cpp:236` *(histórico)*).
`applyPerformanceModulations` → `p.dcoLfoPitchDepth = taper(lfoToDCO) × dcoLfoMaxSemitones` (`Source/Core/JunoEngine.cpp:285-288`).
`JunoDCO::getNextSample` → `lfoSemitones = lfoValue * lfoDepth * dcoLfoPitchDepth` (`JunoDCO.cpp:105` *(histórico)*).

⇒ El mismo slider entra como factor lineal y como taper. A slider 0.5 la profundidad resultante es ≈0.22×4 st × 0.5 = **0.44 st** en vez de ≈0.89 st (curva casi cuadrática). En el máximo coincide (1.0×4 st), por eso no se nota "roto", se nota "sin recorrido".
**Corrección conceptual:** dejar **una** de las dos rutas (o `lfoDepth` como interrupcion on/off o `dcoLfoPitchDepth` como profundidad calibrada).

### F4 — Carga de presets: falta normalizar **[CIERTO el mecanismo; confirmar el síntoma]**

`APVTS` guarda en el `ValueTree` el valor **físico/denormalizado** (JUCE: `ParameterAdapter::flushToTree` escribe `unnormalisedValue`, `juce_AudioProcessorValueTreeState.cpp:126-146`; al leer usa `setDenormalisedValue`, `:406-415`). Los presets del proyecto se construyen igual: continuos normalizados a 0..1 y **enteros en crudo** (`JunoFormatConverter.cpp:73-105`: `dcoRange` = 0/1/2, `hpfFreq` = 0..3; `PresetManager.cpp:115-122`).

`applyPresetState` mete esos valores directamente en `setValueNotifyingHost`, que **espera 0..1**, con una única compensación (`ProcessorState.cpp:333-352` *(histórico)*):

```cpp
if (range.end > 3.1f && val > 1.001f) val /= range.end;   // :343
else if (propName == "tune" && (val < -1.0f || val > 1.0f)) val = range.convertTo0to1(val); // :347
```

Consecuencias en el 106 (rangos con `end ≤ 3.1`, que **no** entran en la compensación):

| Parámetro | Guardado | Se aplica como | Resultado |
|---|---|---|---|
| `dcoRange` (0..2) | 1 (8') | normalizado 1.0 | **2 = 4' → una octava arriba** |
| `dcoRange` | 2 (4') | 1.0 | 2 (correcto por casualidad) |
| `hpfFreq` (0..3) | 1 ó 2 | 1.0 | **3 = 754 Hz** (sonido fino) |
| `polyMode` (1..3) | 1 | 0.333→1.0 | 2 (POLY 1 se convierte en POLY 2) |
| `tune` (−50..50) | 0 | 0.0 | **−50 cents**: el valor 0 cae en el extremo (la rama `:347` es inalcanzable porque 50 > 3.1) |
| `bender` (−1..1) | 0 | 0.0 | −1 (bend abajo; inocuo porque `benderToDCO` está a 0) |

Los parámetros 0..1 (todos los sliders del 106) **no** se ven afectados: denormalizado = normalizado.
**Verificación (2 min):** cargar "A12 Brass Swell" (en `FactoryPresets.h`, `sw1=0x52` → bit1 ⇒ 8') y leer el switch de RANGE / el valor de `dcoRange`; o poner un log temporal en `applyPresetState` con `propName + " raw=" + val`.
**Nota:** los parámetros de calibración y preferencias sí están protegidos por la lista `calibrationParams` (`ProcessorState.cpp:323-337`), entre ellos `numVoices`, `benderRange`, `midiChannel`, `masterVolume`, `unison*` y todos los `chorus*`; por eso el bug se concentra en los controles de panel.

### F5 — Drift del DCO muerto **[CIERTO, media]**

`JunoDCO::totalDriftCents` multiplica **todo** por `driftAmount` (`JunoDCO.cpp:106-132`) y `driftAmount` sólo se escribe en `setDrift` (`:80`), que **no se llama en ningún sitio** (`grep -rn "setDrift(" Source/` → sólo la definición).
⇒ Los tres knobs de calibración (`dcoGlobalDrift`, `dcoVoiceDrift`, `dcoDriftRate`, `masterClockHz` sí se usa) y el `voiceVariance` estático no producen deriva por esta vía. La única deriva audible viene de otra ruta: `Voice::updatePitch` (`JunoVoice.cpp:420-445`), que usa `params.thermalDrift` (slider 0..1 × 0.01) × `thermalIntensity` × `driftWalkIntensity`.

### F6 — Ruido de fondo después del volumen **[CIERTO, media]**

`applyNoiseFloor` (`JunoEngine.cpp:482)` suma el ruido **después** de `processMasterEffects` (que aplica `masterVolume`, `tanh`, bleed y DC blocker). Bajar VOLUME a 0 deja el siseo audible y sin filtrar.
**Corrección conceptual:** inyectar el ruido antes del volumen maestro y antes del DC blocker (el del BBD ya está bien, dentro del coro, antes del volumen).

### F7 — Impulso DC de arranque **[CIERTO, baja]**

`buffer.addSample(ch, 0, 4.0f)` en la primera muestra (`JunoEngine.cpp:411-414`). Con el `tanh(x*1.1)` posterior y el DC blocker detrás, se traduce en un "pop" de baja frecuencia. Revisar amplitud/duración.

### F8 — Sag a ritmo de bloque **[CIERTO, baja]**

`smoothedSagGain.getNextValue()` una vez por bloque + `applyGain` constante (`JunoEngine.cpp:370-373`). Debería ser `applyGainRamp` con el valor inicial/final del bloque o aplicarse por muestra.

### F9 — Coro: calibraciones que no llegan **[CIERTO, media]**

- `chorusFilterCutoff` se usa sólo en `prepare` (`ChorusBBD.cpp:13-14`), antes de `setCalibrationParams` (`JunoEngine.cpp:346-354`): mover el knob no reinstancia los filtros ⇒ **sin efecto** hasta reiniciar el audio.
- `bbdClockTrim` es `constexpr` (`ChorusBBD.cpp:127-129`) ⇒ calibración sin lector.
- `chorusHiss` (multiplicador 0..2, `JunoEngine.cpp:340`) y `chorusHissLvl` (dB, `:339`) son dos controles para lo mismo.
- `JunoChorusConstants` (14,5 ms, 0,47/0,78 Hz) no se usa en ningún sitio; los valores reales son 3,3/3,3 ms desde el 13-nov-2026 (`SynthParams.h:111-112`) ⇒ dos fuentes de verdad para el mismo dato.
- El `Modo Both` (7,7 Hz) no es del 106 y además no sobrevive a un dump SysEx (2 bits).

### F10 — Matriz de ruteo modular (qué selectores hacen algo)

`SynthParams` define `GET_MODEL_*` por sección (`SynthParams.h:255-290`). En el build 106 todas las macros valen 2, así que lo que importa es el build híbrido, pero conviene saberlo:

| Selector | ¿Llega al DSP? | Evidencia |
|---|---|---|
| `modelDCO` | Sí | `JunoVoice.cpp:240` `dco.setModel(GET_MODEL_DCO(p))` |
| `modelHPF` | Sí | `JunoVoice.cpp:314-325` |
| `modelVCF` | Sí | `JunoVoice.cpp:272-282` |
| `modelADSR` | Sí | `JunoVoice.cpp:249-262` |
| `modelChorus` | **No** | `JunoEngine.cpp:333` `juce::ignoreUnused(GET_MODEL_CHORUS(params))`; sólo cambia los valores de calibración leídos |
| `modelArp` | Sí, pero por campo, no por macro | `JunoEngine.cpp:216` usa `params.modelArp`, no `GET_MODEL_ARP` |
| `modelPoly` | **No** | `GET_MODEL_POLY` no aparece en ningún `.cpp` del DSP (sólo en `Tests/ModelRoutingTests.cpp`) |
| `modelPorta` | Sí, como puerta (`==2`) | `JunoVoice.cpp:114`, `:371` |
| `modelUnison` | Sí, como puerta (`==2`) | `JunoVoice.cpp:106` |

### F11 — Arpegiador en el build 106 **[CIERTO, media]**

`arpEnabledCache = params.arpEnabled && (params.modelArp != 2)` (`JunoEngine.cpp:216`). En un build 106 `params.modelArp` viene del APVTS (defecto **0**), así que el arpegiador **queda habilitado** si el usuario lo enciende, aunque `GET_MODEL_ARP` valga −1 en ese build (`SynthParams.h:255` *(histórico)*).
Además, en modo arp `JunoEngine::noteOff` manda el note-off al arpegiador y **no** a `performanceState.handleNoteOff` (`JunoEngine.cpp:157-170`), pero `noteOn` sí llama siempre a `performanceState.handleNoteOn` (`:137`): el estado de sustain/held se desincroniza con el arp encendido.

### F12 — `midiChannel` no filtra la entrada **[CIERTO, media]**

`engine->noteOn(message.getChannel(), ...)` y `JunoEngine::noteOn` ignora el canal (`PluginProcessor.cpp:374`, `JunoEngine.cpp:135-147`). El parámetro sólo interviene en la cabecera del SysEx saliente. En el 106 el canal MIDI es un ajuste real de recepción.

### F13 — Controles de UI que no llegan al DSP **[CIERTO, media]**

- **SUSTAIN INVERT:** el menú escribe `sustainPedalInvert` (`modals.js:86`) que es una clave de **calibración**; el DSP lee `sustainInverted` del APVTS (`PluginProcessor.cpp:354`). La calibración `sustainPedalInvert` no tiene lector en el DSP (`CalibrationSettings.cpp:88` *(histórico)*).
- **MEMORY PROTECT:** sólo se pinta (`PluginEditor.cpp:103` *(histórico)*); ni `writeToInternalSlot` (`PresetManager.cpp:1162`) ni `saveCurrentPresetFromState` (`:563`) lo consultan.
- **LFO TRIG:** ver F2.

### F14 — Etiquetas POLY **[CIERTO, baja-media]**

`polyMode` es 1..3, así que normalizado es 0 / 0.5 / 1. Los botones mandan `0.5` y `1.0` (`index.html:337-348`) y se iluminan comparando con `|val−0.5|<0.2` (`ui-sliders.js:459-464`). Resultado: "I" enciende **POLY 2**, "II" enciende **UNISON (3)** y **POLY 1** sólo se alcanza pulsando otra vez el botón activo. No hay etiqueta ni control de UNISON en el panel.

### F15 — Otros puntos menores **[CIERTO]**

- `subGainScale` (1,25) se recorta en `setSubLevel` (`JunoDCO.cpp:76-79`) ⇒ escala inefectiva por encima de 0.8.
- `ParameterManager.h` es una **copia completa** del mapeo APVTS (`getCurrentParams`) que **no se usa** (sólo aparece en `Instrument.h` como declaración). Contiene además un error que, si alguien la activa, duplica el volumen: `p.masterOutputGain = fmtMasterVolume->load()` (`ParameterManager.h:137`) mientras `processMasterEffects` multiplica `masterVolume × masterOutputGain`.
- `TalImporter` invierte el rango: `talOct < 0.4 → dcoRange 2` con comentario "16'" (`TalImporter.cpp:87-90`), pero `Range16 = 0` (`JunoDCO.h:22-27`).
- `applyPerformanceModulations` calcula `vcfLFOAmount` (`ProcessorState.cpp:268`) y `portamentoRateST` (`:279`) que nadie lee (el glide se recalcula dentro de `Voice::updatePitch`).
- `processFinalOutput` aplica `tanh` por voz y el pan depende de `currentActiveVoices` también en POLY (`JunoVoice.cpp:541-566`, pan en `:546-547`), de modo que `unisonWidth>0` "ensancha" también el modo polifónico.

---

## 4. Efectos: qué es canónico y qué no

| Bloque | ¿Existe en el 106? | Dónde vive | Estado de conexión |
|---|---|---|---|
| Chorus BBD I / II (dos líneas, antiphase, MN3009) | Sí | `ChorusBBD` (`JunoEngine.cpp:329-363`) | **Bien conectado** y bien colocado (post-VCA, pre-volumen) |
| Chorus I+II simultáneo ("Both", 7,7 Hz) | No (el protocolo del 106 sólo codifica off/I/II) | `ChorusBBD::Mode::ChorusBoth` | Conectado, pero **no canónico** y se pierde en SysEx |
| Hiss/clicks/ripple del BBD | Sí (es parte del sonido) | `ChorusBBD` | OK, con doble control (F9) |
| Tape echo RE-201 (`JunoTapeEcho`) | **No** | `JunoEngine::applyTapeEcho` | **Bien bypasseado** en el 106: `if (!isSuperSix()) return;` (`JunoEngine.cpp:423-429`) |
| Arpegiador | **No** | `JunoArpeggiator` | **No** se desactiva en el build 106 (F11) |
| Saturación de master (`tanh x*1.1`) | No | `JunoEngine.cpp:388-391` | Siempre activa |
| `stereoBleed` | No | `JunoEngine.cpp:397-408` | Siempre activa |
| Ruido de fondo global + ripple de red | Parcial (el 106 tiene siseo, no "noise floor" sumado) | `JunoEngine.cpp:482` | Mal colocado (F6) |

Si el objetivo es "106 limpio", la ruta mínima es: voces → coro (I/II/off) → volumen → salida, con el ruido analógico **antes** del volumen y sin saturación ni bleed de master. Los extras deberían quedar detrás de un interruptor de modo, no siempre encendidos.

---

## 5. Lo que NO he podido verificar

1. **HPF — verificado (2026-11-12)**: `Source/Synth/JunoHPF.h` es un *shim* a `ABDShared/Code/DspCore/DspJunoHPF.h`. En modo J106: pos 0 aplica un **Bass Boost** real (biquad derivado del circuito, `:127-208`), pos 1 = FLAT, pos 2 = 236 Hz, pos 3 = 754 Hz (`:63-83`). El *bass boost* no es el del 60, es el del propio 106 (Roland describe ese "bass bump" como característico del 106). **Punto frágil:** el FLAT de la pos 1 sale de `if (currentPos == 1 && freq1Hz >= 0.f)` con `hpfFreq1_J106 = 0`. El 0 es intencionado: la tripleta se registra como (J6 122, J60 122, **J106 0**) en `regTripleWithDefaults("hpfFreq1", …)` (`CalibrationSettings.cpp:195`). Pero el *tooltip* de esa misma calibración dice "Hardware: 122 Hz" (valor del 60): si alguien lo copia al 106, la posición 1 deja de ser plana.
2. **Audición / medidas**: no se ha compilado ni ejecutado nada. Todos los síntomas están deducidos del código; F4 y el tracking de KYBD merecen una comprobación empírica.
3. **Densidad del VCF**: la tabla `J106DACHzTable.h` es medida real (4096 puntos, 5,73 Hz → 52,2 kHz, 25,95 códigos/semitono en 248 Hz) y el mapeo CV la usa correctamente; no he auditado la calibración fina de resonancia/autooscilación. La tabla es **idéntica byte a byte** a la de KR-106 (§7.1).
4. **Referencias cruzadas (§7)**: HPF, tabla de pitch, número de posiciones de PWM MODE y tasa del LFO quedan contrastados contra KR-106 y FM-106. Queda abierto, y ahora con tres valores distintos, la **velocidad del coro** (F9): no tocarla sin medir.

---

## 6. Lista de verificación para el siguiente LLM

Orden recomendado (de más audible a menos), **sin tocar código hasta confirmar**:

1. `grep -n "static double voiceLfoTimeAccumulator" Source/Synth/JunoVoice.cpp` → confirmar F2.4.
2. `grep -rn "setDrift(" Source/` y `grep -n "driftAmount" Source/Synth/JunoDCO.cpp` → confirmar F5.
3. `grep -n "setPWMMode\|PWMMode" Source/Synth/JunoDCO.h Source/Synth/JunoVoice.cpp` → confirmar F1.
4. `grep -n "setLFODepth\|dcoLfoPitchDepth" Source/Synth/JunoVoice.cpp Source/Synth/JunoDCO.cpp Source/Core/ProcessorState.cpp` → confirmar F3.
5. Cargar un preset con 8' y otro con HPF 1 y leer `dcoRange`/`hpfFreq` tras `applyPresetState` (`Source/Core/ProcessorState.cpp:303-365`) → confirmar F4.
6. `grep -n "applyNoiseFloor\|processMasterEffects" Source/Core/JunoEngine.cpp` → confirmar F6 (orden de llamadas en `:238-242`).
7. `grep -rn "lfoMaxRate\|vcfFbScale\|chorusFilterCutoff\|bbdClockTrim\|sustainPedalInvert" Source/ --include=*.cpp | grep -v CalibrationSettings` → confirmar la lista de calibraciones sin lector (F9/F10/F13).
8. Para cada fila de la tabla de §2, comprobar el `file:line` indicado y marcar OK/MAL.

**Criterio de aceptación del 106 canónico** (para cuando se corrija): con chorus OFF, sin arp, sin delay, `velocitySens=0`, `aftertouch=0`, `stereoBleed=0`, sin saturación de master, un único LFO global con delay global, PWM MODE y RANGE respondiendo como el panel, y el siseo escalando con VOLUME.

---

## 7. Contraste con implementaciones de referencia (2026-11-12)

Referencias locales en `D:/desarrollos/ABDSynths/_RESOURCES/juno/`: `ultramaster_kr106-main` (KR-106, modela el firmware D7811G) y `fm-106-main` (FM-106). Se han usado para comprobar los valores que en §5 aparecían como no verificados.

### 7.1 Lo que confirma

- **HPF del 106** — `KR106_HPF.h:52-62` da exactamente lo mismo que `ABDShared/Code/DspCore/DspJunoHPF.h`: pos 0 = −1 (bass boost), pos 1 = 0 (FLAT), pos 2 = 236 Hz, pos 3 = 754 Hz. El `BassBoostFilter` de KR-106 tiene los mismos componentes que el de ABDShared (R1 47k, C1 47n, CA 10n, Rf 100k/Cf 22n, verano R43/R44/R45 = 47k/220k/47k) y su ganancia DC es `1 + (R45/R44)·(1+Rf/Rg)` = **3,35 → +10,5 dB**, que es justo lo que dice el tooltip de `hpfBassBoostGain`. FM-106 lo resume como "+9.4 dB shelf @ 103 Hz": misma curva, medida como plateau en vez de como ganancia DC. **No es una discrepancia.**
- **Tabla de pitch** — `Source/Synth/J106DACHzTable.h` es **idéntica byte a byte** a `KR-106/Source/DSP/J106DACHzTable.h` (`diff` vacío, 517 entradas). Confirma que la tabla DAC empleada en §2 es la buena.
- **PWM MODE del 106 = 2 posiciones** — la ficha de Roland lista "PWM Mode Switch (LFO/MANUAL)" y el manual solo describe MAN y LFO. **Ojo:** KR-106 le añade una tercera posición (ENV, `KR106Voice.h:65`, `case 1: pw = mDcoPwm * env`) que el hardware del 106 no tiene. No es canónica; F1 se queda como está (2 posiciones, invertidas).
- **LFO del 106** — KR-106 usa la misma tabla ROM de 128 entradas (`kLfoSpeedTbl`, `KR106LFO.h:222-240`) y el mismo modelo de pasos enteros (`ceil(8192/coeff)`, 4 pasadas por periodo audible), validado contra hardware (2,686 / 4,840 / 11,666 / 11,759 Hz, error < 1 %). El plugin tiene la tabla transcrita del ROM en `Source/Core/LfoTables.h` ("re-verified 128/128") y el mismo esquema en `JunoLFO::tick106` (`JunoLFO.cpp:144-211`), con tick 4,2335 ms frente a los 4,27 ms de KR-106 (−0,9 %). ⇒ **la tasa del LFO del 106 está bien**; F2 sigue siendo un problema de *ruteo* (el global no se usa), no de cálculo.

### 7.2 Lo que queda en conflicto [A CONFIRMAR]

> **Actualización (13-nov-2026):** esta sección es del 2026-11-12. El coro quedó en **0,514 / 0,842 /
> 7,85 Hz** y **3,3 ms** de centro en los tres modos (informe J60/J6, §12.1-§12.3); los números de la
> tabla y del «delay base» son los que había entonces.

- **Velocidad del coro**: tres fuentes, tres números.

  | Fuente | Chorus I | Chorus II | I+II |
  |---|---|---|---|
  | Plugin (`CalibrationSettings.cpp:153-154`) | 0,513 Hz | 0,78 Hz | 7,7 Hz |
  | KR-106 (`KR106Chorus.h:59-63`) | **0,393 Hz** (medido en hardware: 2,543 / 2,552 s) | 0,797 Hz | 8,00 Hz |
  | FM-106 (`README.md`) | 0,51 Hz | 0,86 Hz | 9,75 Hz |

  El plugin coincide con FM-106 en el I y con nadie en I+II. Matiz importante: el **análisis previo del propio repo** (`ANALISIS_KR106.md:381,706`) también da **0,514 Hz** para el coro I y lo marca solo como "forma de onda incorrecta" (triángulo vs seno), así que el 0,513 del plugin no es inventado: viene de esa lectura de KR-106. La **0,393 Hz es una revisión posterior** de KR-106 y es la única con medida documentada (autocorrelación de la envolvente de un seno de 137 Hz y de 1 kHz sobre una unidad real, 2,543 / 2,552 s). **No cambiar `chorusLfoRate` sin medir**: lo que hay que decidir es qué lectura es la buena, no corregir un número obvio. Esto convierte F9 en algo más que un problema de cableado: aunque se arregle el ruteo de la calibración, el valor de partida está en duda.
- **Delay base del coro**: plugin 3,3 / 3,3 ms (I / II, mismo centro desde el 13-nov-2026, informe J60/J6 §12.3); KR-106 describe centro ~3 ms con recorrido 4,66 ms pico-pico para el I. Diferencia pequeña, sin confirmar.
- **Resolución del DAC de envolvente**: actualizada a `adsrDacSteps = 256` (8 bits, `CalibrationSettings.cpp:136`) el 14-nov-2026. KR-106 describe la salida como "**8-bit DAC** a ~200 µs, ciclo de 4,2 ms para todos los canales CV" (`docs/ADSR_SPEC.md:11,113`). El acumulador interno sigue siendo de **14 bits** (`kEnvMax = 0x3FFF`) y el tick de 4,2335 ms: los 256 pasos cuantizan la **salida**, no el acumulador. Los 1024 anteriores (≈10 bits) eran una aproximación sin medida propia. El cambio es por especificación, **no por captura del escalonado real**, que sigue sin medirse. Las cinco líneas base se regeneraron y el detalle de filas movidas está en `Tests/baseline/README.md`.

---

## 8. Segunda pasada (2026-11-12, con las referencias delante)

Barrido automático de los 65 parámetros del APVTS y de los 189 campos de `SynthParams`, más comparación de escalados con KR-106. Resultado: **el port es fiel en lo grande** (PolyBLEP de 4º orden copiado de `KR106Oscillators.h`, VCF sobremuestreado, tabla DAC idéntica, amplitudes saw/pulse/sub/noise idénticas a las de KR-106, aritmética CV de 14 bits del 106 en `JunoVCF::computeCutoffHz`). Las divergencias son del port, no del diseño. Lo nuevo:

### N1 — Tres calibraciones más sin lector **[CIERTO, media]**

Se suman a la lista de F9. Registradas en `CalibrationSettings.cpp`, copiadas a `SynthParams` por `ProcessorState` y **nunca leídas** por el DSP (0 apariciones fuera de esos dos ficheros):

| id | Valor por defecto | Qué debería hacer |
|---|---|---|
| `dcoLfoShuntK` (`CalibrationSettings.cpp:116`) | 5.0 (Rpot/Rshunt = 50K/10K) | Taper del mando LFO→DCO |
| `dcoLfoMaxSemitones` (`:113`) | **4.0 st** | Profundidad máxima del vibrato. Es el valor de la ficha de servicio del 106 ("LFO MOD. ±400 cents") y no se usa: el máximo real del vibrato no está anclado a 4 st |
| `portamentoRateST` (`SynthParams.h:198`) | 0.0 | Tasa de portamento que calcula algún camino y nadie consume |

### N2 — El rango de PWM manual no era el del hardware, y el preset de inicio salía con pulso estrecho **[RESUELTO]**

- **Estado actual.** Las tres ramas parten de `pwmCenterDuty = 0,5` y suman como máximo `0,45`:
  manual `0,50 + 0,45·pwm`; LFO `0,50 + 0,45·pwm·lfoNorm`, con `lfoNorm = 0,5·(1+lfo)` unipolar en
  `[0,1]` (`JunoDCO.cpp:256-286`); ENV `0,50 + 0,45·pwm·env`. El resultado es **50–95 %**, no 5–95 %.
  El `jlimit(pwmMinDuty, pwmMaxDuty, …)` de LFO/ENV no cambia ese mínimo con la calibración por defecto.
- **Histórico.** Antes de la Fase A, la fórmula manual era `center + (pwm − 0,5)·2·(max − center)` con
  `min = 0,05`: daba `0,05 … 0,95` y el `init` (`pwm = 0`, MAN) salía con pulso del 5 %. Se corrigió a
  `0,5 + 0,45·pwm`; el `init` actual sale cuadrado. El síntoma descrito en la versión anterior de este
  informe es histórico.
- **KR-106** (`KR106Voice.h:1227-1229`): `pwMin = 0,5`, `pwMax = 0,95`,
  `pw = pwMin + pw·(pwMax − pwMin)` ⇒ `pw = 0,5 + 0,45 · pwm` ⇒ **0,50 (cuadrada) … 0,95**, de un
  solo lado. En el hardware, el mando PWM al mínimo da **cuadrada**, no un pulso del 5 %.
- **`pwmMinDuty`**: es un **clamp inferior de seguridad** para LFO/ENV, no un objetivo de 5 %.
  Con `pwmCenterDuty = 0,5` y `pwmOffset = 0`, ninguna rama lo alcanza; no hay un 5 % que confirmar
  contra hardware.

### N3 — `currentAftertouch` del espejo no se usa **[CIERTO, baja]**

`ProcessorState.cpp:259` asigna `currentParams.currentAftertouch` y nadie lo lee; el aftertouch real entra por el `std::atomic` global en `:257`, donde se suma **a `envAmount` de todas las voces por igual**. Es decir: el aftertouch no es por voz (en el 106 no existe de todas formas, así que es un extra, no un fallo de fidelidad).

### N4 — Falsos positivos que conviene dejar escritos **[CIERTO]**

`SynthParams::sawMixAmp`, `pulseMixAmp`, `subMixAmp`, `noiseMixAmp`, `audioTaperScale`, `oscSwitchRampMs`, `lfoAccumMax` y `lfoHoldoffThresh` **no se leen desde `SynthParams`**, pero el DSP los toma directamente de `CalibrationSettings` (`cal->getValue("…")`, p. ej. `JunoDCO.cpp:187,243-244,255,313,333,341` y `JunoLFO.cpp:126,150,175,180`). Funcionan. Es duplicación cosmética: quien "arregle" el campo del espejo no cambiará nada.

### N5 — `vcfEnvRange` hace algo distinto de lo que dice su tooltip **[CIERTO, baja]**

`JunoVoice.cpp:503` multiplica `envAmount · vcfEnvRange` y `JunoVCF.cpp:89-90` vuelve a dividir por `vcfEnvRange`; la división se cancela y al final queda `scaledEnv ·= vcfEnvRange · 0,5` (`JunoVCF.cpp:112-114`). Funciona, pero el factor 0,5 no está documentado: con el valor por defecto (2,0) el recorrido del ENV sobre el CV es exactamente el de fondo de escala, y con 1,0 es la mitad. El tooltip ("Maximum sweep range") invita a pensar que 1,0 es el máximo.

---

## 9. Antes de corregir: solapamiento con los builds 60 y 6

Casi todo lo que hay que arreglar aquí vive en código común a los tres builds, así que **una corrección pensada para el 106 puede empeorar el 60 o el 6**. La matriz completa, con dependencias de orden, está en `INFORME_AUDITORIA_J60_J6.md` §9. Resumen de lo que afecta a este informe:

- **No arreglar F1 ni F2 por separado.** F1 sobre el enum de 2 posiciones congela el modelo equivocado justo cuando el 60/6 necesitan 3 (J4), y F2 cablea en esos builds la curva del LFO del 106 (×2,3 a mitad de mando). Van con J4 y J2 respectivamente.
- **N2 (rango de PWM)**: el 50–95 % está documentado para el 106 y el manual de servicio del 60 lo confirma para el 60; el rango 50–95 % es correcto para ambos. junox (50→5 %) es el outlier.
- **N1 (4 st) es dato del 106.** Cablearlo global deja corto el vibrato del 60/6; usar `regTripleWithDefaults`.
- **F11 es seguro** solo si se fuerza `modelArp = 2` cuando `targetModel == J106`: `modelArp` es un parámetro, no una macro (`SynthParams.h:224`), y `ModelRoutingTests.cpp:62-71` exige que la macro devuelva el valor del parámetro.
- **No cambiar el tipo de `hpfFreq`** para dar continuidad al Juno-6 (J3): no hay migración de estado y el 106/60 deben seguir siendo 4 posiciones.
- **`ABDShared` lo comparten siete proyectos**; el HPF, el arpegiador y el perfil de coro no son "de este plugin".
- **Orden sugerido:** N2 → J1 → F1+J4 → F2+J2 → F3+N1 → F4 → J3 (sin cambiar el tipo) → resto.

---

## 9. Estado de los [A CONFIRMAR] tras el Sprint 18 (2026-11-13)

Ninguno se borra. Esta tabla dice qué ha cambiado en el sprint y qué sigue haciendo falta.

| Punto | Qué pasó en el sprint | Estado |
|---|---|---|
| §3 `kybdTracking` ~92 % | Sin tocar: el arreglo (`vcfWidth≈1,09` o el factor 0,375) mueve el timbre de los tres modelos y no hay medida que lo respalde. | **Abierto** — hace falta barrido de frecuencia contra una unidad real. |
| §7.2 Velocidad del coro | F9 arregló el **ruteo** (la calibración del coro ya se aplica tras `prepare`), pero el valor no se ha tocado: sigue en 0,513 / 0,78 / 7,7 Hz. | **Abierto** — hay que decidir qué lectura de KR-106 es la buena. |
| §7.2 Delay base del coro | Sin tocar. | **Abierto** — diferencia pequeña, sin confirmar. |
| §7.2 Resolución del DAC de ADSR | Actualizado a `adsrDacSteps = 256` (8 bits) por la spec del 106; líneas base regeneradas. | **Actualizado por spec** — falta la captura del escalonado real. |
| §2 `pwmMinDuty = 0,05` | **Aclarado**: las tres ramas actuales producen 50–95 %; `pwmMinDuty` es solo el clamp de LFO/ENV y con el centro al 50 % no se alcanza. No hay un 5 % operativo que confirmar. | **Resuelto (aclarado)**. |
| §8 N1 (profundidad LFO) | **Cerrado**: el deslizador se aplica una sola vez, en `JunoEngine::renderAudio`, con curva por modelo (`JunoDcoLfoDepth.h`). | **Resuelto y con test**. |
| §8 N2 (rango de PWM por modelo) | **Cerrado**: un solo lado para los tres modelos, sin el `dcoModel == 0` que metía el comportamiento del 6 en el 106. | **Resuelto y con test**. |
| F3 (doble profundidad) | **Cerrado**: `lfoDepth` eliminado del DCO. | **Resuelto**. |
| F4 (carga de presets) | **Cerrado**: `PresetValueMapping.h`; los 128 patches se verifican por aserción. | **Resuelto**. |
| F9 / F10 / F11 / F13 | **Cerrados** en la Fase G (coro, modelo derivado del build, arp del 106, memory protect). | **Resueltos**. |

### Nota sobre el contrato de parámetros (H3)

`ABDShared/Contracts/roland_juno106_parameter_spec.json` **no sirve como fuente de verdad** de este
plugin y no se ha tocado:

- declara `totalParameters: 37` pero contiene **14** entradas;
- sus parámetros son de otro sintetizador: `osc1Waveform`, `osc2Waveform`, `osc1Pitch`,
  `osc2Pitch`… el Juno-106 tiene **un** DCO, no dos, y no tiene "osc2";
- no hay ninguna entrada de PWM, HPF, chorus, VCF ni envolvente.

Meter PWM y HPF ahí habría consolidado un esquema equivocado y compartido por siete proyectos. Antes
de tocar la UI conviene decidir si el contrato del Juno se escribe de nuevo (con el APVTS real como
origen) o si este fichero se retira.
