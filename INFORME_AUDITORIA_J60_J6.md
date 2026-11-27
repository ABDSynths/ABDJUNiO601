# Auditoría JUNiO 601 — Juno-60 y Juno-6: parámetros y cadena de audio

**Fecha:** 2026-11-12
**Alcance:** builds `JUNO_TARGET_MODEL=2` (Juno-60, macro `COMPILING_JUNO60`) y `JUNO_TARGET_MODEL=3` (Juno-6, macro `COMPILING_JUNO6`).
**Método:** lectura estática del código del repo **más** `D:/desarrollos/ABDSynths/ABDShared` (autorizado en esta sesión) y fichas técnicas de Roland para fijar qué es canónico. **No se ha compilado, no se ha ejecutado audio y no se ha modificado código.**
**Documento hermano:** `INFORME_AUDITORIA_J106.md` (misma plantilla). Aquí sólo se detalla lo que **cambia** respecto del 106; lo compartido no se repite.

Cada afirmación lleva `ruta:línea`. Niveles: **[CIERTO]** deducible del código · **[A CONFIRMAR]** hardware o medición.

### Fuentes de hardware usadas

- Juno-60: <https://support.roland.com/hc/en-us/articles/201955179-JUNO-60-Technical-Specifications>
- Juno-6: <https://support.roland.com/hc/en-us/articles/201927199-Juno-6-Technical-Specifications>
- Juno-6 manual: <http://cdn.roland.com/assets/media/pdf/JUNO-6_OM.pdf>
- Manual de servicio del Juno-60: esquema del DCO y ajuste de PWM (VR6/VR7), citado en §10.2.

### Corrección verificada: PWM del Juno-6 (2026-11-13)

El **Juno-6 sí tiene PWM** y su **PWM MODE tiene tres posiciones: ENV / MANUAL / LFO**. Lo
documentan el manual del JUNO-6 y su ficha técnica («PWM mode switch (ENV/MANUAL/LFO)»).
Cualquier afirmación de que el Juno-6 no tiene PWM o de que su conmutador es de dos posiciones es
**falsa**: J1 describe un defecto del **build** (el DSP anulaba el control), no una limitación del
hardware. El build actual ya no fuerza esos valores y expone las tres posiciones; J1, J2 y J4 se
conservan como historial de la auditoría del 2026-11-12, no como estado vigente.

### Correcciones a supuestos previos (importante)

Antes de leer las fichas asumí tres cosas **falsas** que conviene dejar escritas porque cambian la auditoría:

1. **El Juno-6 SÍ tiene chorus** (OFF / I / II) y **SÍ tiene arpegiador** (Mode / Range / Rate / On-Off / Hold). La ficha lista "CHORUS Mode Switch (OFF, I, II)" y el manual de servicio incluye el ajuste de "BBD BIAS … CONTROLS: CHORUS 1".
2. **El Juno-60 SÍ tiene arpegiador** (Mode UP / UP&DOWN / DOWN, Range 1/2/3, Rate 1.5–50 Hz, On/Off, Hold, entrada de clock).
3. **El Juno-60 SÍ tiene LFO→VCF y polaridad de ENV en el VCF.** La ficha resumida de Roland (`support.roland.com`, listado de VCF) los omite, pero el **manual de servicio** del 60 los documenta explícitamente: bloque "ENV POLARITY" y "VCF LFO DEPTH" en el esquema (IC21 BA662 → `VCF LFO`), tabla de potenciómetros con "2 VCF LFO Depth", y en las REMARKS del manual de usuario "VCF ENV Polarity switch N = NORMAL / I = INVERTED". Es decir: **los tres modelos comparten el mismo juego de controles de VCF** (FREQ, RES, ENV, LFO, KYBD + polaridad), así que el panel actual del plugin es correcto en esa sección. La hipótesis inicial de este informe (J5) se retira; ver §4.

La diferencia real entre los tres está en **PWM MODE** (el 60 y el 6 tienen 3 posiciones ENV/MAN/LFO; el 106 tiene 2, LFO/MAN), en el **LFO** (analógico, 0,3–20 Hz nominales, 0,14–21,1 Hz medidos, y trigger AUTO/MAN en 6/60; firmware 0,04–29,8 Hz en el 106) y en **POLY/UNISON/PORTA** (sólo el 106).

---

## 0. Resumen ejecutivo

Los builds 60 y 6 comparten el 95 % del motor con el 106, así que **heredan todos los defectos del informe del 106** (F1 PWM invertido, F2 LFO, F3 doble profundidad, F4 carga de presets, F5 drift muerto, F6 ruido, etc.) sin repetirlos aquí. Lo específico de estos dos modelos:

| # | Defecto | Modelo | Gravedad |
|---|---------|--------|----------|
| J1 | `dcoModel == 0` (J6) **anulaba el sub-osc y el PWM** (histórico, corregido) | J6 | **Crítica → resuelto** |
| J2 | LFO del 6/60: usaba el firmware del 106 (histórico, resuelto en Fase C) | J6/J60 | **Alta → resuelto** |
| J3 | HPF del Juno-6 reducido a **4 escalones** (histórico, resuelto con `hpfFreqFine`) | J6 | **Alta → resuelto** |
| J4 | Faltaba el modo **PWM = ENV** en el build (el 6 y el 60 tienen 3 posiciones, no 2); histórico, corregido | J6/J60 | **Alta → resuelto** |
| J6 | Envolvente: kJ6 y kJ60 son **la misma tabla** y se les aplica la **cuantización DAC del 106** | J6/J60 | Media |
| J7 | El coro del 60 y del 6 es el **perfil del 106** (documentado como idéntico por diseño) | J60/J6 | Media |
| J8 | Etiquetas del arpegiador desordenadas en el panel; sin HOLD | J6/J60 | Baja |
| J9 | `polyMode` 2/3 (POLY II / UNISON) disponible en los tres builds, aunque el 60 y el 6 no lo tienen | J60/J6 | Baja |

---

## 1. Cómo está montado el multi-modelo

- Un ejecutable por modelo; `targetModel` se hornea en compilación (`Source/Core/JunoEngine.h`: `int targetModel = JUNO_TARGET_MODEL;`).
- Las macros `GET_MODEL_*` fijan cada sección al modelo del build (`Source/Core/SynthParams.h:254-296`: bloques J106 `:254-264`, J60 `:265-274`, J6 `:275-284`).
- La calibración se resuelve por sufijo con `getValueForModel(id, model)` → `_J6` / `_J60` / `_J106`, con **fallback al id base** (`Source/Core/CalibrationSettings.cpp:276-292`).
- **Trampa de numeración [CIERTO]:** conviven dos escalas. Para `modelXxx` y `getValueForModel`, **0=J6, 1=J60, 2=J106**. Para `JUNO_TARGET_MODEL`, **0=SuperSix, 1=J106, 2=J60, 3=J6** (`CMakeLists.txt:14-27`). Cualquier `switch` nuevo sobre "modelo" es una fuente de bug asegurada.

---

## 2. Qué cambia en la cadena de audio

El orden de bloques es idéntico al del 106 (§1 del informe hermano). Lo que cambia es el contenido de tres etapas:

### 2.1 HPF (verificado en ABDShared)

`D:/desarrollos/ABDSynths/ABDShared/Code/DspCore/DspJunoHPF.h`

| Modo | pos 0 | pos 1 | pos 2 | pos 3 | Implementación |
|---|---|---|---|---|---|
| **J106** | Bass Boost (biquad derivado del circuito) | FLAT | 236 Hz | 754 Hz | `getJuno106HPFFreq` (`:63-83`) + `BassBoostFilter` (`:127-208`) |
| **J60** | FLAT (bypass) | 122 Hz | 269 Hz | 571 Hz | `getJuno60HPFFreq` (`:41-61`), conmutación CD4051B |
| **J6** | 38,6 Hz | 405,6 Hz | 537,3 Hz | 1394,2 Hz | PCHIP de 11 puntos medidos, 38,6–1394,2 Hz (`:85-123`); los 4 valores son los que salen de pos/3 (calculado con la misma fórmula del fichero) |

- El 106 y el 60 comparten el 1-polo TPT (`JunoHPFSwitched::process`, `:317-338`); el J6 entra por `setContinuousPosition` (`:296-301`).
- **[HISTÓRICO] En la versión auditada, el HPF del Juno-6 sólo tenía 4 escalones**, porque el parámetro `hpfFreq` era un entero 0..3 (`Source/Core/PluginProcessor.cpp:658` en la versión auditada) y `setPosition` llamaba a `setContinuousPosition(static_cast<float>(pos) / 3.0f, bbGain)` (`DspJunoHPF.h:267`). El hardware del 6 es un mando continuo de 11 puntos medidos: los 4 escalones quedaban en 38,6 / 405,6 / 537,3 / 1394,2 Hz, así que **el tramo útil del mando (400–600 Hz, donde están 6 de los 11 puntos) se comprimía en un solo paso** y luego saltaba a 1394 Hz. Corregido con `hpfFreqFine`: `hpfFreq` sigue siendo el escalón y la fracción continua se reparte sobre la misma curva PCHIP.
- **[CIERTO] Posición FLAT del 106 = calibrar a 0:** `setPosition` usa `freq1Hz >= 0.f` para pos 1 (`DspJunoHPF.h:284`; el 60 usa `> 0.f` en `:274`). La tripleta `hpfFreq1` está registrada con defaults **J6=122, J60=122, J106=0** (`regTripleWithDefaults`, `CalibrationSettings.cpp:71` y `:195`), así que el 0 del 106 es intencionado. Sigue siendo frágil: el *tooltip* de esa misma calibración dice "Hardware: 122 Hz" (el valor del 60), y si alguien lo copia al 106, la posición 1 deja de ser plana y aparece un HPF de 122 Hz.
- **[CIERTO]** `setPosition` recalcula coeficientes cada bloque (`Source/Synth/JunoVoice.cpp` → `updateHPF`) pero **no resetea `hpState`** al cambiar de posición: pequeño transitorio al conmutar.

### 2.2 VCF

- J6 y J60 usan la curva de resonancia `ResK_J6` + `SoftClipK`, no el polinomio del 106 (`Source/Synth/JunoVCF.cpp:195-200`, controlado por `mJ106Res`). Coherente: los tres usan IR3109/80017A de la misma familia. **[A CONFIRMAR]** si el 60 necesita su propia curva (el proyecto no la tiene).
- Los tres tienen **LFO→VCF y polaridad de ENV** (el 60 con switch NORM/INV y pot "VCF LFO Depth", ver manual de servicio; la ficha resumen los omite). El DSP no distingue por modelo y hace bien: `lfoToVCF` y `vcfPolarity` funcionan en los tres builds (`JunoVoice.cpp:504-519`).

### 2.3 Envolvente

Contexto de hardware (KR-106, `docs/ADSR_SPEC.md:9-11,113`): el 6 y el 60 usan el **IR3R01**, un generador de envolvente **analógico** (47 nF, referencia +7,5 V, tau 2 ms–3 s en ataque y 2 ms–12 s en decay/release) con salida **continua, sin escalones**. El 106 sustituyó el IR3R01 por una envolvente calculada por el D7811G y sacada por un **DAC de 8 bits** cada ~4,2 ms. Esa es la razón de fondo de J6: el plugin aplica la cuantización del 106 a un circuito que en el 6/60 no la tiene.

- `ADSRMode::kJ6` y `kJ60` comparten **exactamente** el mismo camino y las **mismas tablas medidas del Juno-6**: `AttackTauJ6` (11 puntos, interpolación logarítmica) y `DecRelTauJ6` (ajuste exponencial) en `Source/Synth/JunoADSR.cpp:71-86`, usadas en las tres ramas `else // kJ6 or kJ60` de `setAttackRaw/setDecayRaw/setReleaseRaw` (`:100-134`). No hay tabla del 60, y las calibraciones `_J60` de ADSR no se consultan para las curvas. **[A CONFIRMAR]** si el 60 difiere lo suficiente como para justificar tabla propia.
- **[CIERTO] La cuantización de DAC se aplica también a las envolventes analógicas:** `adsrDacSteps` vale ahora **256** (8 bits) por defecto (`CalibrationSettings.cpp:136`), se pasa a cada voz (`JunoVoice.cpp:270`) y se aplica **sin condición de modelo** (`JunoADSR.cpp:321-324`). El valor ya coincide con el DAC de salida del 106, pero en un 6/60 la envolvente del IR3R01 es continua: cualquier número de escalones es un artefacto digital, y lo correcto sería `0`. Este cambio no aborda esa diferencia; solo sustituye la aproximación de 1024 por la resolución de 8 bits documentada.
- **[CIERTO] Calibraciones muertas:** `attackFactor` sólo se asigna (`JunoADSR.cpp:181`) y `overshoot` sólo existe en la cabecera (`JunoADSR.h:66,105`); ningún `process()` los lee. No afectan a nada en ningún modo.

### 2.4 LFO

**Estado actual (Fase C):** el 6/60 tiene un LFO analógico compartido. `JunoLFO::setModel()` selecciona `LfoAnalog` con `JunoLfoProfile` para los modelos 6/60 (triángulo, rate continuo y delay RC) y la tabla ROM del firmware para el 106; `JunoEngine` usa un único LFO global y recibe el modo AUTO/MAN ya separado del pulsador (`Source/Core/JunoEngine.cpp:240-241,290-300`, `Source/Synth/JunoLFO.cpp:212-236`).

**Resuelto (16-nov-2026).** El límite era que el switch no llegaba como modo al motor: `PluginProcessor` leía `lfoTrig` y lo consumía en el mismo bloque (el 6/60 lo recibía como **pulsador momentáneo**, un bloque a 1) y `JunoLFO::updateGateState` solo rearmaba en el **flanco de subida** de `gated || trigger`, con lo que MAN no rearmaba en las teclas siguientes. Ahora el modo y el pulso van separados: `JunoEngine::process` recibe el estado sostenido y el pulso por argumentos distintos (`JunoEngine.cpp:240-241`); el processor entrega el pulso solo en el 106 y en el 6/60 el estado del switch sin borrarlo (`PluginProcessor.cpp:536-546`, igual en `WasmBridge.cpp:190-195`); y `trigger` es un evento en `JunoLFO::updateGateState` (`Source/Synth/JunoLFO.cpp:81-103`). El motor marca la tecla que empieza (`startVoice` → flag consumido en el bloque, `JunoEngine.cpp:149-155,277-280`) y la pasa como evento, así que en MAN la fase se rearma aunque ya hubiera otra tecla pulsada; en AUTO el delay se rearma por tecla (condensador) pero la fase sigue libre. Medido en `LfoTriggerRetriggerTests` (dos teclas, modelos 6 y 60): fase tras la segunda tecla **0,4853** en AUTO contra **0,0136** en MAN, y la ventana posterior da 949,4 contra 1001,6 cruces/s (centroide 1736 contra 841). Las 402 filas de huellas existentes **no se movieron**: los bancos llaman al motor en AUTO y sin pulso, así que ninguna línea base cambió.

**Hallazgo original (auditoría de 2026-11-12):** entonces `JunoLFO` era siempre el modelo de firmware del 106: triángulo por acumulador de 14 bits, tick a `lfoTickRateMs`/`adsrMcuRate` (4,2335 ms) y tablas ROM de 7 bits (`Source/Synth/JunoLFO.cpp:144-210`). En los builds 6 y 60 la velocidad salía de la tabla del 106, el delay usaba el holdoff del firmware y el TRIGGER AUTO/MAN no existía. Se conserva como historial; J2 está corregido.

### 2.5 Coro

- El motor es el mismo `ChorusBBD` en los tres builds y **el modelo no lo desactiva**: comentario explícito en `Source/Core/JunoEngine.cpp:331-332` ("J6, J60 y J106 tienen chorus hardware: el modelo no lo desactiva"). El parámetro `modelChorus` no interviene en el audio.
- La calibración del coro **sí** está escalada por modelo (`getValueForModel("chorusDelayI", p.modelChorus)`, `ProcessorState.cpp:187-188`): el mecanismo existe; lo que falta son datos distintos. Hoy los valores son idénticos para los tres (lo documenta el módulo compartido, punto siguiente).
- **El propio módulo compartido lo documenta**: `ABDShared/Code/DspEffects/profiles/JunoBbdProfile.h:26-45` explica que `ChorusModel{J60,J106}` existe, que `process()` **nunca lo lee**, y que las calibraciones por triplicado dan hoy los mismos números, así que **J60 y J106 suenan igual**. Es una decisión consciente ("no inventar una diferencia que no existe"), no un olvido.
- Para el Juno-6 el coro sí es canónico (lo tiene), pero hereda los mismos números y el modo `I+II` a 7,7 Hz del 106.

### 2.6 Arpegiador

- Sí es canónico en el 6 y en el 60. La curva de velocidad es la del circuito RC del 60 (`ABDShared/Code/SynthCore/ArpeggiatorJuno.h:94-101`): 1,55–48,5 Hz, que **coincide con la ficha** (1,5–50 Hz). `arpRate` 0,5 → ~3 Hz.
- Modos: `mMode` 0=Up, 1=Up/Down, 2=Down (`ArpeggiatorJuno.h:71`), igual que `SynthParams::arpMode` (`SynthParams.h:231`).
- **[CIERTO] Etiquetas del panel desordenadas:** el UI pinta `UP / DN / U/D` por índice (`Source/UI/WebUI/index.html:365-371`) y el DSP interpreta 0=Up, 1=Up/Down, 2=Down ⇒ el centro dice "DN" cuando suena Up/Down y la derecha dice "U/D" cuando suena Down.
- **Falta HOLD:** el 6 y el 60 tienen switch HOLD; el panel sólo tiene `arpEnabled` y `arpSync` (`index.html:349-362`) y el motor compartido no implementa hold (no hay `mHold` en `ArpeggiatorJuno.h`).
- `arpDivision` (0..8, def. 6 = 1/16) sólo se usa con `arpSync` encendido (`JunoEngine.cpp:220-229`); sin sync manda `mRate` = `arpRate(params.arpRate)` (`:220`) ✓.

---

## 3. Parámetro por parámetro: lo que cambia respecto del 106

Sólo las filas con diferencia o con una corrección histórica que conviene dejar trazada. El resto se comporta como en el informe del 106.

| Control | id | J106 | J60 | J6 | Estado en 60/6 |
|---|---|---|---|---|---|
| RANGE 16'/8'/4' | `dcoRange` | ✓ | ✓ | ✓ | OK (mismo bug F4 al cargar preset) |
| **SUB** | `subOsc` | slider | slider | ✓ | **J1 corregido**: el build ya no aplica `(dcoModel == 0) ? 0.0f : subLevel`; el Juno-6 tiene Sub Osc Level (ficha). |
| **PWM** | `pwm` | ✓ | ✓ | ✓ | **J1 corregido**: el build ya no aplica `(dcoModel == 0) ? 0.5f : pwmValue`; el slider PWM funciona en el 6. |
| MODE PWM | `pwmMode` | LFO/MAN (2) | ENV/MAN/LFO (3) | ENV/MAN/LFO (3) | **J4 corregido**: el parámetro ya es 0..2 y el DSP tiene la rama ENV; el 106 conserva dos posiciones. |
| LFO (a DCO) | `lfoToDCO` | ✓ | ✓ | ✓ | OK (con F3) |
| LFO RATE/DELAY | `lfoRate`, `lfoDelay` | firmware 0,04–29,8 Hz | analógico 0,3–20 Hz (nom.) | analógico | **J2 corregido**: 6/60 analógico; el 106 conserva la ROM |
| Trigger LFO | `lfoTrig` | botón | AUTO/MAN | AUTO/MAN | **J2 cerrado** (16-nov-2026): rama analógica en el 6/60 y MAN rearma la fase por tecla (ver §2.4) |
| HPF | `hpfFreq` | 4 pos. (pos0 bass boost) | 4 pos. (pos0 flat) | **continuo** | **J3 corregido**: `hpfFreqFine` añade la fracción continua; `hpfFreq` sigue siendo el escalón 0..3. |
| VCF LFO | `lfoToVCF` | ✓ | ✓ | ✓ | OK en los tres (manual de servicio del 60) |
| VCF ENV ± | `vcfPolarity` | ✓ | ✓ | ✓ | OK en los tres (switch NORM/INV del 60) |
| VCF ENV/KYBD | `envAmount`, `kybdTracking` | ✓ | ✓ | ✓ | OK |
| VCA ENV/GATE | `vcaMode` | ✓ | ✓ | ✓ | OK |
| VCA LEVEL | `vcaLevel` | ✓ | ✓ | **EXTRA** | Canónico en el 60 y el 106 (ficha); la ficha del 6 sólo lista el selector de señal. **Decisión:** se mantiene visible como extra del plugin, no como control del panel del 6 (ver nota) |
| CHORUS I/II | `chorus1/2` | ✓ | ✓ | ✓ | OK; el motor es el del 106 (J7) |
| POLY 1/2/UNISON | `polyMode` | ✓ (POLY1/2/UNISON) | sólo POLY | sólo POLY | **J9**: `polyMode` 2 y 3 siguen activos en 60/6 (`Core/JunoVoiceManager.cpp:85-97,131-190`); `modelPoly` no se usa en el DSP |
| PORTA | `portamentoOn` | ✓ | **no existe** | **no existe** | Correctamente desactivado: `GET_MODEL_PORTA(params) == 2` (`JunoVoice.cpp:114,371`) |
| UNISON W/D | `unisonWidth/Detune` | ✓ | **no existe** | **no existe** | Correctamente desactivado: `GET_MODEL_UNISON == 2` (`JunoVoice.cpp:106`) |
| VELOCITY | `velocitySens` | no existe | no existe | no existe | Activo por defecto (0,5) en los tres; ver informe del 106 |
| AFTERTOUCH | `aftertouchToVCF` | no existe | no existe | no existe | Ídem |
| TUNE | `tune` | ±50 cents | ±50 cents (TUNE) | +50 cents | OK de rango (con F4 al cargar) |
| ARP | `arpEnabled/Mode/Range/Rate` | **no existe** | ✓ | ✓ | Funciona (J8 por etiquetas/HOLD) |
| OCTAVE TRANSPOSE | — | — | DOWN/NORMAL/UP | DOWN/NORMAL/UP | **Falta**: no hay parámetro; `dcoRange` es otra cosa (16'/8'/4') |
| MEMORY PROTECT | `memoryProtect` | ✓ | ✓ | **no existe** | Muerto en los tres (ver informe del 106) |

**Decisión sobre `vcaLevel` en el Juno-6 (14-nov-2026):** se mantiene visible y etiquetado como
**EXTRA**, no se oculta. La ficha del 6 sólo lista el selector de señal de VCA; el mando de nivel es
un extra del plugin. Se conserva porque ya está cableado, forma parte del estado guardado y no cambia
el sonido por defecto (`1.0`); ocultarlo exigiría una rama de UI por modelo sin ganancia de
fidelidad. No se presenta como control del panel del 6.

---

## 4. Hallazgos con evidencia

### J1 — El build Juno-6 apagaba el sub-osc y el PWM **[HISTÓRICO; CORREGIDO]**

Comentario antiguo del forzado, restaurado literalmente (era falso para el hardware; ya corregido):

`Source/Synth/JunoDCO.cpp:186-189` (versión auditada, commit `a9f96e9`):

```cpp
    // J6: no sub-oscillator, no PWM (fixed pulse width ~50% duty)
    // J60/J106: sub-osc and PWM as controlled by sliders
    float effectiveSubLevel = (dcoModel == 0) ? 0.0f : subLevel;
    float effectivePWM = (dcoModel == 0) ? 0.5f : pwmValue;
```

La ficha del Juno-6 lista **"Sub Oscillator Level"** y **"PWM Mode Switch (ENV/MANUAL/LFO)"** con su deslizador PWM. **Aquel comentario era falso para el hardware** y además contradecía el propio panel del plugin, que en el build 6 ya mostraba SUB, PWM y MODE (`Source/UI/WebUI/index.html:645-680`).
**Contradicción interna [CIERTO]:** la calibración `subMixAmp` ya está registrada por modelo como (J6 **0.5942**, J60 0.5942, J106 0.75) (`CalibrationSettings.cpp:113`) y el comentario de esa tabla viene de una medida del Juno-6 ("SUB at +1.5 dB over saw"). Es decir: el proyecto guardaba un nivel de sub del J6 que el DSP anulaba con un `? 0.0f`.
**Referencia:** KR-106 mantiene el sub del J6 (`KR106Oscillators.h:24,74`) y además invierte el comparador del pulso entre J6 y J106 (`:80-108`), otra diferencia que el plugin no modela (usa el mismo comparador en los tres).
**Verificación (build auditado):** en un build 6, subir SUB y PWM con PULSE on no cambiaba nada.
**Corrección aplicada:** el bloque actual asigna `subLevel` y `pwmValue` sin rama de modelo (`Source/Synth/JunoDCO.cpp:237-238`).

### J2 — LFO del 6/60 usaba el firmware del 106 **[HISTÓRICO; RESUELTO en Fase C]**

**Estado auditado (2026-11-12):** `JunoLFO` no ramificaba por modelo y el LFO global del motor tampoco se usaba (F2 del informe del 106).
**Cuantificado (§7.1):** el 6/60 va de 0,14 a 21,1 Hz con curva logarítmica (pot A 50K) y el 106 de 0,04 a 29,8 Hz con curva lineal a tramos (ROM). A mitad de mando el plugin daba **4,76 Hz donde el 60/6 da 2,04 Hz** (×2,3), y la diferencia cambia de signo a lo largo del recorrido: no se corrige con un factor.
**Corrección aplicada:** LFO analógico (triángulo por integrador, rate continuo, delay RC, trigger AUTO/MAN) seleccionable por modelo, como KR-106 (`KR106LFO.h:126-167`); `JunoLFO::setModel()` usa `LfoAnalog` y `JunoLfoProfile` para el 6/60 y deja la ROM al 106. J2 queda resuelto en Fase C.

### J3 — HPF del Juno-6 con 4 escalones **[HISTÓRICO; CORREGIDO]**

Ver §2.1. El motor PCHIP ya estaba bien implementado en ABDShared; en la versión auditada faltaba que el parámetro fuera continuo (`hpfFreq` era `params.push_back(makeIntParam("hpfFreq", "HPF Freq", 0, 3, 0));`, `PluginProcessor.cpp:658` en el commit auditado, y `setPosition` hacía `static_cast<float>(pos) / 3.0f`). Con 4 escalones los cortes quedaban en 38,6 / 405,6 / 537,3 / 1394,2 Hz: medio mando recorría 130 Hz y el último paso multiplicaba por 2,6. Corregido con `hpfFreqFine`, sin cambiar el tipo de `hpfFreq`.

### J4 — Faltaba PWM = ENV **[HISTÓRICO; CORREGIDO]**

`pwmMode` era `params.push_back(makeIntParam("pwmMode", "PWM Mode", 0, 1, 0));` (`PluginProcessor.cpp:654` en la versión auditada) y el DSP
sólo distinguía `Manual` / `LFO` (`JunoDCO.cpp:206-209`, versión auditada). El 6 y el 60 tienen
**tres** posiciones (ENV / MANUAL / LFO) según ficha y manual: era un hueco del build, no del
hardware. Corregido: el layout declara 0..2 (`Source/Core/ParameterLayout.h:35`),
`pwmModeFromPanel()` mapea 0/1/2 (`Source/Synth/JunoDCO.cpp:91-99`) y la rama `Env` usa `envValue`
(`Source/Synth/JunoDCO.cpp:265-271`), que llega desde `Source/Synth/JunoVoice.cpp:481-491`.
El 106 conserva dos posiciones (LFO/MAN); el ENV es exclusivo del 6/60.

### J5 — RETIRADO: el VCF del 60 sí tiene LFO y polaridad **[verificado, no es un defecto]**

Hipótesis inicial: el 60 no tendría LFO→VCF ni switch de polaridad, y el panel los ofrecería de más. **Es falsa.** El manual de servicio del Juno-60 incluye el bloque `ENV POLARITY` y el `VCF LFO` (IC21 BA662, pot "VCF LFO Depth"), y el manual de usuario lista el switch "VCF ENV Polarity N/I". Los tres modelos comparten, por tanto, los mismos cinco controles de VCF más la polaridad, y el cableado del plugin (`JunoVoice.cpp:504-519`) es correcto para los tres.
**Lección para el siguiente LLM:** la ficha resumen de Roland omite esos dos controles; para el 60 hay que usar el manual de servicio, no el listado de especificaciones.

### J6 — Envolventes: misma tabla y cuantización DAC del 106 **[CIERTO, media]**

Ver §2.3. Además, `adsrAttackFactor` y `adsrOvershoot` no se leen.

### J7 — Coro del 60/6 = perfil del 106 **[CIERTO, media, decisión consciente]**

Documentado en `ABDShared/.../JunoBbdProfile.h:26-45`. Si se quiere diferenciar el 60 (MN3004, otro retardo) hay que cambiar **una fila** del perfil y grabar la calibración por modelo; el mecanismo ya está.
**Aviso (§7.2):** antes de "diferenciar" el coro hay que fijar la velocidad base, porque las tres fuentes (plugin, KR-106, FM-106) no coinciden ni en el modo I.

### J8 — Arpegiador: etiquetas y HOLD **[CIERTO, baja]**

Ver §2.6.

### J9 — `polyMode` en 60/6 **[CIERTO, baja]**

`modelPoly` no interviene en el DSP (`grep "GET_MODEL_POLY"` sólo aparece en `SynthParams.h` y en tests). En los builds 60 y 6 el panel sigue ofreciendo POLY II y, vía API/SysEx, UNISON — que ninguno de los dos tiene.

---

## 5. Lista de verificación para el siguiente LLM

1. `grep -n "effectiveSubLevel\|effectivePWM" Source/Synth/JunoDCO.cpp` → J1 histórico (no debe reaparecer el forzado por `dcoModel`).
2. `grep -rn "setModel\|processAnalog\|adsrAttackFactor\|setOvershoot" Source/ --include=*.cpp --include=*.h` → J2 (rama por modelo) / J6 (sin lectores).
3. `grep -n "hpfFreq" Source/Core/ParameterLayout.h Source/UI/WebUI/index.html` + `DspJunoHPF.h:259-301` → J3 histórico (`hpfFreqFine`).
4. `grep -n "pwmMode" Source/Core/ParameterLayout.h Source/Synth/JunoDCO.cpp` → J4 histórico (0..2 y rama ENV).
5. ~~Comparar la ficha del 60 con el panel~~ → **J5 retirado**: el manual de servicio del 60 confirma LFO y polaridad en el VCF. No hay nada que corregir en esa sección.
6. `grep -n "dacSteps" Source/Synth/JunoADSR.cpp` → J6.
7. `sed -n '20,50p' ../ABDShared/Code/DspEffects/profiles/JunoBbdProfile.h` → J7.
8. `sed -n '363,375p' Source/UI/WebUI/index.html` (etiquetas UP/DN/U/D) contra `ArpeggiatorJuno.h:70` (0=Up, 1=Up/Down, 2=Down) → J8.

**Criterio de aceptación del 60/6** (cuando se corrija): en un build 60, con el juego completo de VCF (que ya es correcto), arp completo (incluido HOLD), PWM ENV disponible y coro del 60; en un build 6, con HPF continuo, sub y PWM vivos, arp completo y coro; en ambos, LFO analógico continuo (0,3–20 Hz nominales) con trigger AUTO/MAN y sin cuantización DAC en la envolvente.

---

## 6. Correcciones que este trabajo introduce en el informe del 106

- **HPF: ya no es "no verificado"**. Queda documentado en §2.1: pos 0 = Bass Boost del 106 (biquad derivado del circuito), pos 1 = FLAT **sólo porque** `hpfFreq1_J106` vale 0 por defecto, pos 2 = 236 Hz, pos 3 = 754 Hz. El `BassBoostFilter` está implementado en `ABDShared/Code/DspCore/DspJunoHPF.h:127-208`.
- **Coro: la igualdad J60/J106 no es un bug del consumidor**, es una decisión documentada en el módulo compartido. El defecto real del 106 sigue siendo que `modelChorus` se ignora y que las calibraciones del filtro BBD no se aplican después de `prepare`.
- **Arpegiador:** el 60 y el 6 lo tienen; por tanto el defecto no es "que exista en el build 106" (ahí sí sobra) sino que el campo `modelArp` no se derive del build. Ver F11 del informe del 106.

---

## 7. Contraste con implementaciones de referencia (2026-11-12)

Referencias locales en `D:/desarrollos/ABDSynths/_RESOURCES/juno/`:

| Proyecto | Qué es | Qué aporta aquí |
|---|---|---|
| `ultramaster_kr106-main` | KR-106, emulación del Juno-106 con modelado del firmware D7811G | HPF de los tres modelos, LFO por modelo, coro, ADSR, osciladores |
| `fm-106-main` | FM-106, firmware estilo 106 para M-VAVE FM-1 | HPF, coro, ADSR 14 bits, VCF |

### 7.1 Confirma los hallazgos

- **J1 (sub y PWM del J6)** — `KR106Oscillators.h:24` define `kSubAmpJ6 = 0.5942f` ("SUB at +1.5 dB over saw (J6 measurement)"), existe `mSubState` como flip-flop del sub (`:74`) y el pulso del J6 se genera con el comparador **invertido** respecto al 106 (`:80-108`, "J6: saw on (−), PWM on (+)" vs "J106: saw on (+), PWM on (−)"). Es decir: la referencia sí modela sub y PWM en el Juno-6. Y el propio plugin ya tiene la calibración correcta: `subMixAmp` está registrado como (J6 0.5942, J60 0.5942, J106 0.75) (`CalibrationSettings.cpp:113`) — el dato del sub del J6 está en la tabla y el DSP lo multiplica por 0. **Contradicción interna**, no solo discrepancia con el hardware.
- **J2 (LFO)** — KR-106 ramifica por modelo (`KR106LFO.h:126-133`: `lfoFreq()` → `lfoFreqJ106` / `lfoFreqJ60` / `lfoFreqJ6`) y deriva el del 6 del circuito real (TA75558 + Schmitt, `:147-167`). Tabla comparativa del propio fichero (`:128-144`), en Hz según posición del mando 0–10:

  | pos | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
  |---|---|---|---|---|---|---|---|---|---|---|---|
  | J6/J60 (1982, pot A) | 0,14 | 0,27 | 0,47 | 0,78 | 1,28 | **2,04** | 3,23 | 5,07 | 7,93 | 12,55 | 21,11 |
  | J106 (1984, ROM) | 0,04 | 1,07 | 1,99 | 2,91 | 3,84 | **4,76** | 6,26 | 7,73 | 10,95 | 18,67 | 29,76 |

  En un build 60/6, con el mando a la mitad, el plugin da **4,76 Hz donde el hardware da 2,04 Hz** (×2,3). Además la curva es distinta (log del pot vs. tramos lineales del ROM), así que no se corrige con un factor de escala.
- **J3 (HPF del J6)** — KR-106 lo documenta igual: "J6 HPF — continuous pot (measured PCHIP interpolation)" (`KR106_HPF.h:64-66`), con la misma tabla de 11 puntos. El plugin tiene el motor correcto pero le pasa un entero 0..3.
- **HPF del 106** — `KR106_HPF.h:52-62`: pos0 = −1 (bass boost), pos1 = 0 (FLAT), 236, 754 Hz, idéntico a `ABDShared`. El `BassBoostFilter` de KR-106 usa los mismos componentes que el de ABDShared y su ganancia DC es 1 + (R45/R44)·(1+Rf/Rg) = 3,35 → **+10,5 dB**, que es lo que dice el tooltip del plugin. FM-106 lo cita como "+9.4 dB shelf @ 103 Hz"; son la misma curva medida de dos maneras.
- **PWM del 106 = 2 posiciones** — la ficha de Roland dice "PWM Mode Switch (LFO/MANUAL)". KR-106 le añade una tercera (ENV, `KR106Voice.h:65`), que **no** es canónica en el 106. Confirmaba que la J4 (PWM ENV) era un hueco **exclusivo** de los builds 60 y 6, ya corregido.

### 7.2 Lo que estaba en conflicto y ya no lo está

- **Velocidad del coro → RESUELTO (2026-11-13).** El número bueno es el de la rama **activa** de
  KR-106 (`KR106Chorus.h:424-431`), no el del comentario de cabecera:

  | Fuente | Chorus I | Chorus II | I+II | Nota |
  |---|---|---|---|---|
  | **KR-106 (activo)** | 0,514 Hz | **0,842 Hz** | **7,85 Hz** | I: medida «lfrancis J106». II y I+II: «verified J6» |
  | KR-106 (histórico) | 0,393 Hz | 0,797 Hz | 8,00 Hz | I medido en un **J6**; II y I+II «inherited, not re-verified» |
  | junox / junologue | 0,513 | 0,863 | 9,75 | el I+II no cuadra con nada |
  | FM-106 | 0,51 | 0,86 | 9,75 | ídem |
  | Plugin (antes) | 0,513 | 0,78 | 7,7 | port de una versión anterior de KR-106 |
  | **Plugin (ahora)** | **0,514** | **0,842** | **7,85** | + retardo base I **3,30 ms** (medido) |

  Detalle en §12. Queda **cerrado** salvo reverificar II y I+II sobre otra unidad, que es deuda del
  propio KR-106, no nuestra.

- **ADSR del 60**: ni KR-106 ni FM-106 traen tabla propia del Juno-60; KR-106 usa la del 6 para ambos modelos. La sospecha de §2.3 (que el 60 merezca tabla propia) sigue sin resolver por falta de medidas.

---

## 8. Segunda pasada (2026-11-12)

Barrido de los 65 parámetros del APVTS y de los 189 campos de `SynthParams` buscando controles que lleguen al espejo y no al DSP. **No aparece ninguna calibración muerta nueva específica del 60/6**; los builds 60 y 6 heredan los tres hallazgos del §8 del informe del 106, con este matiz:

- **Rango de PWM manual (N2 del 106)**: el motor actual usa el mapeo 50→95 % en las tres ramas
  (`JunoDCO.cpp:252-279`); el 5 % pertenece a la fórmula simétrica anterior y ya no se produce. En
  el 60 y en el 106 el mando va de **cuadrada a 95 %**. `pwmMinDuty` es un clamp de LFO/ENV, no un
  suelo operativo del 5 % (N2 del 106).
- **`dcoLfoMaxSemitones = 4 st` (N1)**: ese ±400 cents es el dato del **106** (ficha de servicio) y solo afecta al 106. El 6 usa la tabla medida en el J6 (máx. 2,526 st); el 60 la comparte por asignación de KR-106, pendiente de medida propia.
- **Falsos positivos (N4)**: `sawMixAmp`/`subMixAmp`/`audioTaperScale`/`lfoAccumMax`/… no se leen desde `SynthParams` pero sí desde `CalibrationSettings` en el DSP. No son bugs.

---

## 9. Si se corrige el 106, ¿qué le pasa al 60 y al 6?

Esta sección responde a una pregunta concreta: de todo lo que hay que arreglar en el 106, **qué correcciones pueden empeorar los builds 60 y 6** si se aplican tal cual.

### 9.0 Tres hechos que enmarcan todo

1. **No hay DSP por modelo.** `JunoDCO.cpp`, `JunoVCF.cpp`, `JunoADSR.cpp`, `ChorusBBD.*` y `JunoEngine.cpp` son únicos; el modelo entra como parámetro (`dcoModel`) o por las macros `GET_MODEL_*`. Toda corrección es, por defecto, para los tres builds.
2. **`ABDShared` lo comparten siete proyectos** (`ABDShared/README.md:5`: ABDCZ101, ABDMS2000, ABDEep, ABDJUNiO601, ABDNeural, ABDOmegaUnified, ABDPro008). Tocar `Code/DspCore/DspJunoHPF.h`, `Code/SynthCore/ArpeggiatorJuno.h` o `Code/DspEffects/profiles/JunoBbdProfile.h` saca el cambio del proyecto y afecta a los otros seis.
3. **No hay migración de estado.** `getStateInformation` escribe `session.setProperty("version", 2, nullptr);` (`PluginProcessor.cpp:604`) pero `setStateInformation` hace `apvts.replaceState(tree)` sin leer esa propiedad (`:624-630`). Si una corrección cambia el **significado** de un valor (no su rango), los proyectos ya guardados suenan distintos y no hay red.

### 9.1 Tabla de riesgo

> **Nota (16-nov-2026):** esta tabla es el **plan previo** a las correcciones. Se escribió contra la
> versión auditada del 12-nov-2026 (commit `a9f96e9`) y, salvo que se indique otra cosa, las rutas y
> líneas son las de esa versión. Se conserva como registro del orden y del riesgo. **J1, J3 y J4 ya
> están ejecutadas**: su estado actual vive en §4 y en las filas de §3, y se dejan aquí porque explican
> por qué no podían hacerse antes que N2 y F1 (§9.2).

| Corrección | Dónde | Efecto en 60/6 | Riesgo |
|---|---|---|---|
| **F1** PWM MODE invertido | `JunoDCO.h:26-29`, `JunoDCO.cpp:206-209` | Arreglarlo sobre el enum de 2 valores **congela la suposición equivocada** justo cuando el 60/6 necesitan 3 (J4). Y como no hay migración, invertir el enum cambia el sentido de los patches guardados (hoy 0 = MAN en el DSP, LFO en el panel) | **ALTO** |
| **F2** LFO global muerto | `JunoVoice.cpp:443-455`, `JunoEngine.cpp:290-300` | Si se cablea el global tal cual, el 60/6 heredan la curva del 106 (**×2,3 a mitad de mando**, §7.1) y el delay de 3 s. Si además no se quita el LFO de voz, doble modulación en los tres | **ALTO** |
| **F3** LFO→DCO aplicado dos veces | `JunoDCO.cpp:105`, `JunoVoice.cpp` | El vibrato cae a la mitad **en los tres builds**: patches ya hechos cambian | MEDIO |
| **F4** Normalización al cargar presets | `ProcessorState.cpp:303-365` | **No hay bancos de presets del 60/6 en el producto** (solo `J106_Factory_Bank.csv`), así que no rompe fábrica. Pero el cargador es común: los patches *de usuario* del 60/6 se re-normalizarán al abrirlos | MEDIO-BAJO |
| **F5** Drift del DCO muerto | `JunoDCO.cpp:80,91-99` | Inestabilidad de afinado en los tres. Es canónica también en el 6/60, pero cambia todos los patches | BAJO-MEDIO |
| **F6** Ruido después del volumen | `JunoEngine.cpp:261-265` | El siseo deja de escalar con VOLUME en los tres | BAJO |
| **F9** Coro: calibraciones que no llegan | `ChorusBBD.cpp`, `JunoEngine.cpp:346-353` | Si es solo **ruteo**, seguro. Si se tocan **valores**, el coro es canónico en el 6 y el 60 y hoy usan los números del 106 | BAJO / MEDIO si se tocan valores |
| **F10** `modelChorus` ignorado | `JunoEngine.cpp:331-333` | Que el modelo seleccione perfil no cambia nada hoy: el 60 ya usa los números del 106 a propósito | BAJO |
| **F11** Arp en el build 106 | `JunoEngine.cpp:212-216` | Seguro **si** se fuerza `modelArp = 2` solo cuando `targetModel == J106`. **Ojo:** `modelArp` ya no es macro, es un parámetro (`Source/Core/ParameterLayout.h:95`, registro `makeIntParam("modelArp", ...)`; campo en `Source/Core/SynthParams.h:224`; `GET_MODEL_ARP` lo lee en `Source/Core/SynthParams.h:292`) y hay test que lo exige (`ModelRoutingTests.cpp:62-71,2169-2179`) | BAJO con cuidado |
| **F13** `lfoTrig` (histórico) | `PluginProcessor.cpp:536-546` (+ UI) | El 6/60 tiene rama analógica y el **TRIG llega como modo sostenido**; MAN rearma por tecla y el 106 conserva su pulsador (ver §2.4) | **Cerrado** (16-nov-2026) |
| **J3** HPF continuo del 6 (hecho) | `PluginProcessor.cpp:658` (tipo, versión auditada; hoy `Source/Core/ParameterLayout.h:39`) | Cambiar `hpfFreq` de `Int` a `Float` cambia el parámetro **para los tres** y sin migración; además el 106 y el 60 deben seguir siendo 4 posiciones conmutadas | **ALTO** |
| **J1** Sub y PWM del 6 (hecho) | `JunoDCO.cpp:188-189` (versión auditada; hoy `Source/Synth/JunoDCO.cpp:237-238`) | Quitar el forzado sin arreglar **N2** antes hace que el PWM del 6 arranque a *duty* 5 % (pulso casi cerrado) en lugar de cuadrada | **ALTO (por orden)** |
| **J4** PWM = ENV (hecho) | `PluginProcessor.cpp:654` 0..1 → 0..2 (versión auditada; hoy `Source/Core/ParameterLayout.h:35`, 0..2) | Ampliar el rango cambia el dominio del parámetro: si el orden nuevo no conserva 0=LFO y 1=MAN, los presets guardados cambian de sonido | **ALTO** |
| **N1** `dcoLfoMaxSemitones` (4 st) | calibración | Solo afecta al 106; el 6 usa la tabla medida en el J6 y el 60 la comparte, pendiente de medida propia | **Resuelto en el J6; 60 pendiente** |
| **N2** PWM 50–95 % | `JunoDCO.cpp:206-208` | **Cerrado**: el manual de servicio del 60 confirma el mismo 50→95 % (sierra en (−) del comparador; VR6/VR7 a 50/95 %); el valor actual es correcto para el 60 y el 106. junox (50→5 %) es el outlier; el 6 sigue pendiente de polaridad, no de rango | **BAJO (cerrado)** |
| **N5** `vcfEnvRange` ×0,5 | `JunoVCF.cpp:112-114` | Hoy funciona. "Arreglar" el factor cambia el brillo de **todos** los patches | MEDIO si se toca |
| **`adsrDacSteps`** | `CalibrationSettings.cpp:136` | Ahora 256 (8 bits) en los tres; el 6/60 sigue cuantizado. Poner `dacSteps = 0` en 6/60 sigue siendo lo correcto y no afecta al 106 | BAJO |
| Cualquier cosa en **ABDShared** | HPF / arp / perfil de coro | Siete proyectos | **ALTO (alcance)** |

### 9.2 Dependencias de orden

Dos correcciones **no pueden ir solas**:

- **F1 antes de J4** dejaría el PWM en 2 posiciones y el panel del 60/6 con 3. Van juntas, y el orden debe conservar los valores existentes: `0 = LFO`, `1 = MAN`, `2 = ENV`.
- **F2 antes de J2** cablearía el LFO del 106 en los builds 60/6. Van juntas, con rama por modelo como `KR106LFO.h:126-167`.
- **N2 antes de J1**: sin el rango correcto, "arreglar" el sub/PWM del 6 lo hace sonar peor que ahora (pulso cerrado en vez de cuadrada).
- **F3 junto con N1**: al quitar la doble aplicación el vibrato baja a la mitad; si además el máximo por modelo no está fijado, el rango queda sin referencia.

Orden recomendado: **N2 → J1 → F1+J4 → F2+J2 → F3+N1 → F4 → J3 (sin cambiar el tipo) → resto**.

### 9.3 Lo que no tocaría sin medir

- **N5** (`vcfEnvRange`): funciona; el ×0,5 es cosmético/documental.
- **Velocidad del coro**: tres fuentes, tres números (§7.2).
- **`adsrDacSteps`**: ya en 256 (8 bits) por la spec del 106; siguen pendientes la captura del escalonado y el `0` en 6/60.
- **`hpfFreq` de tipo**: cualquier cambio de tipo rompe el estado de los tres builds sin migración.

### 9.4 Lo que sale gratis

- **F4** no toca ningún banco de presets del 60/6 en el producto porque no existe ninguno: solo hay `J106_Factory_Bank.csv`.
- **F11** se puede arreglar sin tocar al 60/6 forzando `modelArp = 2` únicamente en el build 106.
- **F5, F6, F10, F12**: mismo comportamiento en los tres, sin riesgo específico de modelo.
- Existen tests que cubren el DSP compartido (`Source/Core/Tests/`: `ADSRTests`, `ChorusTests`, `DCOTests`, `LfoTablesTests`, `ModelRoutingTests`); cualquier cambio en `GET_MODEL_*` o en las tablas los rompe y avisa.

---

## 9. Estado de los [A CONFIRMAR] tras el Sprint 18 (2026-11-13)

| Punto | Qué pasó en el sprint | Estado |
|---|---|---|
| §2.3 ADSR del 60 con tablas del 6 | Sin tocar: `kJ60` sigue usando `AttackTauJ6` / `DecRelTauJ6`. | **Abierto** — falta medida del 60. |
| §4 resonancia del 60 con la curva del 6 | Sin tocar (`ResK_J6` + `SoftClipK`). | **Abierto** — no hay tabla propia del 60. |
| §3 `vcaLevel` en el 6 | **Decidido**: se mantiene visible y etiquetado como **EXTRA**; la ficha del 6 sólo lista el selector de señal y el 60/106 sí tienen nivel. No se oculta para no perder un control ya cableado ni añadir una rama de UI por modelo. | **Resuelto (extra visible)**. |
| §10.2 PWM del 60 (50–95 %) | **Cerrado**: el manual de servicio del 60 pone la sierra en (−) del comparador, la tensión del (+) fija el duty y calibra VR6/VR7 a 50/95 %; nuestro 50→95 % es correcto y junox es el outlier. | **Resuelto**. |
| §7.2 Velocidad del coro | **Cerrado**: 0,514 / 0,842 / 7,85 Hz, los valores de la rama activa de KR-106 (§12); el 0,393 era una medida en J6 que ellos mismos desactivaron. Retardo base I a 3,30 ms. | **Resuelto**. |
| §7.2 Profundidad del LFO (N1) | **Resuelto en el J6**: tabla medida de 11 puntos (máx. 2,526 st) en `JunoDcoLfoDepth.h`; el 60 la comparte por asignación de KR-106, pendiente de medida propia. | **J6 resuelto y con test; 60 pendiente**. |
| J3 HPF continuo del 6 | **Cerrado sin cambiar el tipo de `hpfFreq`**: parámetro nuevo `hpfFreqFine` y reparto escalón + fracción sobre la curva PCHIP. | **Resuelto y con test**. |
| F11 arp en builds sin arp | **Cerrado**: la puerta mira el modelo de destino, no solo el parámetro. | **Resuelto**. |
| F4 presets del 60/6 | **Cerrado**: el mapeo valor→0..1 es independiente del modelo; no había nada que migrar. | **Resuelto**. |

---

## 10. Comparación con junox / junologue (fuente externa, 2026-11-13)

Referencia local: `_RESOURCES/juno/juno 60/juno-60-main/` — el UGen de SuperCollider que reimplementa
**junox** (Daniele Zannotti, continuado por Andy Harman), el mismo motor de
<https://dzannotti.github.io/junox/>. Su coro viene de **junologue-chorus** (Peter Allwin, sobre la
investigación de Harman y Cimalando). Licencias GPL-3.0 y MIT: aquí se usa **solo como lectura**, no
se copia código ni se añade dependencia.

### 10.1 Coro: los retardos coinciden, las velocidades no

| Parámetro | Plugin | junox | Diferencia (plugin − junox) |
|---|---|---|---|
| I | 0,513 Hz | 0,513 Hz | igual |
| II | 0,78 Hz | **0,863 Hz** | −9,6 % |
| I+II | 7,7 Hz | **9,75 Hz** | **−21 %** |
| Retardo I (centro / media excursión) | 3,3 / 2,13 ms | 3,345 / 1,805 ms | −0,05 / +0,33 ms |
| Retardo II | 3,3 / 1,71 ms | 3,455 / 1,945 ms | −0,16 / −0,24 ms |
| Retardo I+II | 3,3 / 0,236 ms | 3,39 / 0,17 ms | −0,09 / +0,07 ms |
| Filtro previo | no hay | 7 237 Hz LP | — |
| Filtro posterior | 8 kHz (`chorusFilterCutoff`) | 10 644 Hz LP | −2,6 kHz |
| Mezcla | suma IC6: seco 0,863 / húmedo 1,257 | seco 0,44 / húmedo 0,56 (√) | concepto distinto |

Los tres modos del plugin usan hoy **3,3 ms** de centro. En la columna Diferencia (plugin − junox),
las diferencias de tasa están en % de junox y las de retardo/filtro en unidades absolutas; un valor
negativo significa que el plugin queda por debajo.

Fuentes en el plugin: `Source/Synth/ChorusBBD.cpp:88-98` (profundidades y `calBothRate`),
`Source/Core/CalibrationSettings.cpp:141-158` (retardos, ganancias, corte). En junox:
`sc-plugin/include/Chorus.hpp:161-171` (las tres marchas) y `:23-24` (los dos LP).

Lectura: **los retardos y la excursión están en el mismo orden** — difieren décimas de milisegundo, y
la I+II es casi idéntica (0,236 contra 0,17 ms de media excursión) —, pero **las dos velocidades que
el plugin no copia de FM-106 se quedan cortas**, y el I+II ya no lo sostiene nadie. No se retoca nada
aquí: §7.2 quedó cerrado el 13-nov-2026 a favor de la terna actual (0,514 / 0,842 / 7,85) y solo
una medida propia la revisaría (§12.4), pero el peso de la evidencia cambia (cuatro fuentes, y el
único número sin respaldo es el 7,7 Hz del plugin).

### 10.2 PWM: junox cierra el pulso, nosotros lo abrimos **[CERRADO]**

`Juno60DCO.hpp:44-45`: `pulseWidth = 0,5 − 0,45·pwm` con el rail positivo saturando a
`1 − 0,95·pwm`, o sea **de cuadrada a 5 %**, de un solo lado. Nuestro motor hace el recorrido
contrario: `pwmCenterDuty 0,5` + `0,45·pwm` acotado a `[0,05, 0,95]` (`JunoDCO.h:155-157`,
`JunoDCO.cpp:256,279`), es decir **de 50 % a 95 %** en el motor actual (N2).

**El manual de servicio del Juno-60 cierra el punto.** En el esquema del DCO, el diente de sierra
entra por la entrada **(−)** del comparador y la tensión continua del **(+)** fija el umbral, y con
él el ciclo de trabajo. El procedimiento de calibración pide ajustar **VR6/VR7 a 50 % y 95 %**. Es
el mismo recorrido 50→95 % que ya usa el motor, también para el 60: no hace falta un rango
propio; `pwmOffset` sigue siendo el ajuste fino de calibración, no una rama de modelo. Para el 106 el manual de servicio ya documentaba 50–95 %; el 60 coincide,
así que el rango común no es una extrapolación. junox, con su `0,5 − 0,45·pwm` que termina en 5 %,
es el **outlier**: invierte el sentido que impone la sierra en la entrada negativa del comparador.
No queda **[A CONFIRMAR]** para el 60 en este punto.

### 10.3 LFO del 60: junox usa rampa lineal, nosotros RC

`LFOWithEnvelope.hpp:56-75`: espera `delayDuration` a nivel 0 y sube en **rampa lineal** durante
`attackDuration`, con onda seno. Nuestro 6/60 usa el **RC del perfil** (`JunoLfoProfile.h:9-10`,
ADR-007), que es lo que hace el circuito. **No se cambia**: el ADR ya cubre la decisión y lo que
aporta junox es la confirmación de que no hay una fuente publicada del perfil exacto (su rampa lineal
es una aproximación, no una medida).

### 10.4 Envolvente del 60: tercera referencia numérica

`Juno60Envelope.hpp:36-42` trae sus propias curvas de cinco puntos: ataque **1 ms – 3,25 s**, decay y
release **2 ms – 19,78 s**. Nosotros usamos las curvas del 6 también para el 60
(`JunoADSR.cpp:106,120,134`, «kJ6 or kJ60», con τ de ataque máximo 1,674 s en `:71`). No es la misma
magnitud (τ frente a duración), pero en el extremo largo junox está al doble: un indicio más de que
el 60 no debería compartir la tabla del 6 (§2.3, sigue **[A CONFIRMAR]**).

### 10.5 Filtro: aquí no se toma nada

`LadderFilter.hpp` es un ladder Moog de 4 polos. El 60 lleva IR3109 (OTA en cascada, como el 106), así
que nuestro filtro derivado del 106 es más fiel en topología que el de junox. **No se copia nada.**

### 10.6 Qué se hace con esto

- **Nada de código**: §7.2, §2.3 y ADR-007 siguen esperando medida propia; una emulación no es
  hardware. El N2 del 60 ya no: el manual de servicio lo cierra como 50→95 % (§10.2).
- Se registra porque cambia el peso de la evidencia en §7.2; en PWM, junox es el outlier: el manual
  de servicio del 60 confirma 50→95 % y su dirección 50→5 % no se sigue (§10.2).
- La referencia vive en `_RESOURCES/`, fuera del repo: **ningún build depende de ella**.

---

## 11. Los manuales de Roland y el banco de fábrica del 60 (2026-11-13)

### 11.1 Los manuales desmienten un supuesto del sprint 18

| Dato | Manual de Roland | Nuestro modelo | Veredicto |
|---|---|---|---|
| PWM MODE | **ENV / MANUAL / LFO** en el 60 **y en el 6**: `JUNO-60_OM` («DCO PWM mode selector switch L - LFO M - MANUAL E = ENV»), ficha del 60 («PWM Mode Switch (ENV / MANUAL / LFO)»), `JUNO-6_OM` («When it is set to LFO or ENV…») y ficha del 6 («PWM mode switch (ENV/MANUAL/LFO)») | antes de corregir: tres topes solo en el 106 y el híbrido | **corregido**: tres topes en el 6 y el 60; el 106 tiene dos (LFO/MAN) y oculta ENV (su ficha da dos) |
| ENV del 60 | ataque **1 ms–3 s**; decay y release **2 ms–12 s** | `AttackTauJ6` (τ máx. 1,674 s) y `DecRelTauJ6` (τ máx. 9,49 s), las del 6 (`JunoADSR.cpp:71,83`) | mismo orden de magnitud; junox (19,8 s) se pasa |
| LFO del 60 | **0,3–20 Hz**; delay **0–2 s** (manual de usuario) / **0–1,5 s** (servicio) | perfil del circuito del J6 (0,14–21,1 Hz, compartido por el 60; falta medida propia del 60) (`JunoLfoProfile.h:9-10`); `lfoDelayMax` **2,0 s** (elección global) | el rango del circuito es más ancho que el folleto; el delay es una elección documentada, no una medida (§12.5) |
| HPF del 60 | 4 posiciones (off/1/2/3) | igual | coincide |
| VCF ENV del 60 | **NORMAL / INVERTED** | POS/NEG en la UI | cosmético: solo etiqueta |
| DCO RANGE · arp · octava | 16'/8'/4' · 1,5–50 Hz, rango 1/2/3, up / up-down / down · DOWN/NORMAL/UP | igual | coincide |

Fuentes: `JUNO-60_OM.pdf`, `JUNO-6_OM.pdf` y la ficha técnica del 60 en support.roland.com
(«PWM Mode Switch (ENV / MANUAL / LFO)», «Attack Time Knob (1ms~3s) Decay Time Knob (2ms~12s) …
Release Time Knob (2ms~12s)», «LFO RATE Knob (0.3Hz~20Hz) … DELAY TIME Knob (0~2s)»). Son
especificaciones del producto: no se copia texto ni código.

### 11.2 Banco de fábrica del 60: 56 patches con sus nombres

`junox-master/patches/Juno60.csv` trae los **56 patches de fábrica** del 60 con nombres reales
(Strings 1, Brass, Phase Brass, Piano 1, Celesta…) y los 27 campos del panel; `patches/Juno60.js`
documenta cómo los lee junox:

- `Range`: N = 8', D = 16', U = 4'. · `LFO Trigger`: A = auto, M = manual.
- `DCO Lfo Mod`: **L / M / E** — la tercera posición del PWM MODE, justo lo que corrige §11.1.
- `VCF Dir`: N = normal (positivo), I = invertido. · `VCA Dir`: E / G. · `Chorus`: 0 / 1 / 2.
- Reparto del PWM en el banco: **8 patches en L, 39 en M, 9 en E**.

Es **dato, no código** (el repo es GPL-3.0, pero el contenido es la tabla de patches de Roland) y
**ya está importado como fixture de render**: `Tests/fixtures/Juno60.csv`, en el modelo 60 y, desde
el 15-nov-2026, también en el 6 como material de panel compartido. La decisión, el mapeo completo y lo
que se hace con lo que no tiene equivalente están en §11.4.

### 11.3 Lo que no aporta

`parameterReader.js` (suavizado de parámetros), `biquad.js`, `ladderFilter.js` y el resto del motor
JS son el mismo código que el port de SuperCollider revisado en §10: sin números nuevos de coro ni de
DCO. El filtro sigue siendo un ladder Moog, no el IR3109 del 60 (§10.5).

### 11.4 Decisión (13-nov-2026): fixture de render, no banco de presets

**Decidido**: los 56 patches se importan como **fixture de render** (`Tests/fixtures/Juno60.csv`,
commit `b41ad79`), en el modelo 60 y, desde el 15-nov-2026, también en el 6 como valores de panel
compartidos; **no** como presets del producto.

Dos precisiones antes de la tabla, porque el encargo hablaba de «campos SysEx» y de «45 parámetros»:

1. **El banco no es SysEx.** Es un CSV de 27 columnas de panel (26 parámetros + el nombre), exportado
   por junox. El único camino SysEx del plugin es el del **106** (`Importers/JunoSysexImporter.h:11`,
   volcado de 23 bytes en `JunoSysEx.h:51`); para el 60 no hay ni importador ni tabla que mapear.
2. **No son 45 parámetros.** Era una estimación de §11.2. El layout de APVTS expone **84**
   (`Source/Core/ParameterLayout.h:16-126`), de los que **27 son de patch** para el 60 (los 26 del panel más
   `hpfFreqFine`). El banco describe **26**. Los otros **57** no existen en un patch del 60.

   El contrato está cubierto por `ParameterLayoutTests` (`Source/Core/Tests/ParameterLayoutTests.cpp`):
   `JunoUnitTests` falla si el layout no declara **exactamente** los 84 IDs de esta sección —ni uno de
   menos ni uno de más, también entre los 57 que no son de patch—, si falta cualquiera de los 27 IDs de
   patch del 60 o si el recuento de los otros 57 deja de cuadrar.
   El layout no se duplica en el test: `createLayout()` vive en `Source/Core/ParameterLayout.h`
   como `JunoParameters::createLayout()` y el plugin construye su APVTS con esa misma función
   (`PluginProcessor.cpp:38` y `:577-579`). Los 27 IDs de patch del 60 sí se listan en el test, porque
   el layout no distingue cuáles lo son: es una copia literal de esta sección (los 26 de la columna
   APVTS más `hpfFreqFine`) y el test la contrasta contra el layout. Antes se parseaba la tabla del
   informe, lo que ataba el contrato a la prosa y expandía `attack`…`release` con el propio orden
   esperado, de modo que un reordenamiento se daba por bueno. Y el cableado tiene
   guarda: `ParameterLayoutTests` lee la fuente de `PluginProcessor.cpp`, le quita los comentarios
   (un texto que mencione `addParameter(` no puede hacerla fallar) y exige que
   `createParameterLayout()` devuelva `JunoParameters::createLayout()`, que se use de verdad y que
   no quede ningún `addParameter(` fuera del layout.

   El banco de escenarios del mismo fixture añade dos guardas más (16-nov-2026): cada escenario se renderiza dos
   veces y las dos huellas tienen que coincidir bit a bit (determinismo ejecutado, no prometido), y
   cada fila de escenario guarda en `render_baseline.csv` su banda de deriva (`drift_min`/`drift_max`,
   ±10 % sobre la deriva medida al generar la línea base), de modo que una regresión parcial que deje
   el escenario vivo pero movido también falla: 21 comparaciones, mínimo medido 4,52 % en
   `2,pwm_env` y 0,45 % de holgura al borde en el par más justo.

   **Estado de implementación (16-nov-2026).**

   - Layout extraído a `Source/Core/ParameterLayout.h` y compartido con el plugin: **hecho**.
   - Contrato de los 84 IDs en orden, con los 27 de patch leídos de este informe: **hecho**
     (`ParameterLayoutTests`).
   - Guarda de cableado sobre la fuente de `PluginProcessor.cpp` sin comentarios: **hecho**.
   - Determinismo del banco de escenarios con doble render bit a bit: **hecho** (21 aserciones).
   - Banda de deriva por fila en `render_baseline.csv` (`drift_min`/`drift_max`, ±10 %): **hecho**;
     el par más justo es `2,pwm_env`, a 0,45 % de su borde.
   - Banco local del 6 y su arnés `scripts/test_local_bank.py` (cuatro escenarios de entorno): **hecho**.
   - Bancos de línea base (20-nov-2026, `build_supersix`): **406 filas** comparadas contra las seis
     líneas base (24 de render, 56 del 60, 56 de J6-from-J60, 14 del 6 y 128+128 del 106), con
     0 ausentes, 0 duplicadas y 0 de más. Ninguna fila falla por valor: `30,A47 Funky I` en `zcr`
     ya no es un fallo conocido, porque su línea base se regeneró con el DAC de 256 pasos y el
     valor adoptado está documentado en `Tests/baseline/README.md`.
   - El aviso de procedencia **no** es una fila roja. `buildVersion declarada 'X' != build actual 'Y'`
     dice que la línea base no la generó esta build, no que una huella no cuadre; el gate lo consume
     `checkGenerationForBaseline` (`RenderFingerprintTests.cpp:1261`) con `expect`, sin fail-fast, así
     que la comparación sigue y su resultado se lee en las líneas `N/N filas comparadas` de cada banco.
   - Lo pendiente es si las filas, los valores y las métricas cuadran, no si el ejecutable sale 0 hoy:
     un 0 con el aviso suprimido no prueba las filas, y un 1 causado solo por el aviso no las invalida.

#### Por qué no como presets

Cargar el banco como presets dejaría **57 de los 84 parámetros** en el valor que tuviera la sesión
(modelo, arpegio, eco, MIDI, performance). Eso es exactamente la importación silenciosa que el
roadmap prohíbe sin migración, y además obligaría a decidir semántica en tres sitios: el sub es dos
campos y un parámetro, el coro es un campo y dos parámetros, y `VCA Value` es bipolar. El fixture
solo necesita `SynthParams`, no toca el árbol guardado y no puede romper un proyecto.

#### Mapeo: 27 columnas → 26 parámetros

| CSV | APVTS | `SynthParams` | Conversión |
|---|---|---|---|
| `Name` | — | — | etiqueta de la fila; no hay parámetro de nombre |
| `Range` N/D/U | `dcoRange` | `dcoRange` | N→1 (8′), D→0 (16′), U→2 (4′) |
| `LFO Rate` | `lfoRate` | `lfoRate` | ÷10 |
| `LFO Delay` | `lfoDelay` | `lfoDelay` | ÷10 |
| `LFO Trigger` A/M | `lfoTrig` | — (argumento del motor) | M→manual; el banco no lo aplica (nota 1) |
| `DCO Lfo` | `lfoToDCO` | `lfoToDCO` | ÷10 |
| `DCO PWM` | `pwm` | `pwmAmount` | ÷10 |
| `DCO Lfo Mod` L/M/E | `pwmMode` | `pwmMode` | 0/1/2 |
| `DCO Pulse` | `pulseOn` | `pulseOn` | ≠0 |
| `DCO Saw` | `sawOn` | `sawOn` | ≠0 |
| `DCO Sub Enabled` + `DCO Sub` | `subOsc` | `subOscLevel` | `habilitado ? Sub÷10 : 0` (dos campos → uno) |
| `DCO Noise` | `noise` | `noiseLevel` | ÷10 |
| `HPF` 0–3 | `hpfFreq` | `hpfFreq` | entero 0–3; una fila fuera de rango se rechaza |
| `VCF Freq` | `vcfFreq` | `vcfFreq` | ÷10 |
| `VCF Res` | `resonance` | `resonance` | ÷10 |
| `VCF Dir` N/I | `vcfPolarity` | `vcfPolarity` | N→0, I→1 |
| `VCF Env` | `envAmount` | `envAmount` | ÷10 |
| `VCF LFO` | `lfoToVCF` | `lfoToVCF` | ÷10 |
| `VCF Key` | `kybdTracking` | `kybdTracking` | ÷10 |
| `VCA Dir` E/G | `vcaMode` | `vcaMode` | E→0 (envolvente), G→1 (gate); la rama gate/envolvente está en `Source/Synth/JunoVoice.cpp:520` |
| `VCA Value` −3…+5 | `vcaLevel` | `vcaLevel` | `0,5 + v÷10`: el CSV es bipolar (−3…+5) y `vcaLevel` va de 0 a 1. La columna se valida en rango pero **no se acota**, así que el recorrido queda 0,2–1,0 y nunca llega a cero |
| `ENV Attack`…`Release` | `attack`…`release` | idem | ÷10 y **mapeo 1:1**: el motor recibe el deslizador normalizado, no segundos (`JunoVoice.cpp:117-118,256-257`, `setAttackRaw`/`setDecayRaw`) |
| `Chorus` 0/1/2 | `chorus1`, `chorus2` | `chorusMode` | 0→(0,0), 1→(1,0), 2→(0,1) (un campo → dos) |

Nota 1: `lfoTrig` no es campo de `SynthParams`; llega al motor como argumento aparte del pulsador
(`JunoEngine::process`, §2.4). El banco del 60 **no** lo aplica: con una sola nota desde reposo las
dos posiciones dan la misma huella, así que la columna se valida y se ignora. El eje se cubre con un
caso de dos teclas en `Tests/baseline/README.md`, «LFO Trigger: eje del banco y caso AUTO/MAN».

El loader del banco valida la cabecera completa y, en cada fila, `Number`/`Name`, tipos, rangos y
enums antes de mapear. Un dato fuera de rango o desconocido hace fallar la carga; no se acota ni se
sustituye por un default. También rechaza `Number` repetidos.

Cuenta: **26 campos útiles** (27 menos `Name`) → **26 parámetros**, porque el sub funde dos y el coro
parte uno.

#### Lo que no tiene equivalente

1. **`hpfFreqFine`, el único parámetro de patch sin campo en el banco**: es la fracción continua del
   potenciómetro del **Juno-6**; el 60 lleva conmutador de 4 posiciones, así que en este fixture se
   queda en **0** y manda `hpfFreq`. Un banco del 6 sí tendría que traerlo.
2. **Los 57 parámetros que un patch del 60 no puede expresar**, fijados en la base del `RenderRig`
   para que la huella hable del sintetizador y no de la sesión:
   - **Routing de modelo (9)**: `modelDCO`, `modelHPF`, `modelVCF`, `modelADSR`, `modelChorus`,
     `modelArp`, `modelPoly`, `modelPorta`, `modelUnison` → los pone `setModel(1)`.
   - **Arpegiador y HOLD (7)**: `arpEnabled`, `arpMode`, `arpRange`, `arpRate`, `arpSync`,
     `arpDivision`, `arpHold` → apagado.
   - **Tape echo / delay, solo Super Six (15)**: `delayEnabled`…`delayEchoIsolator` → apagado.
   - **MIDI, UI y globales (6)**: `midiOut`, `midiChannel`, `midiFunction`, `memoryProtect`,
     `lcdBrightness`, `lowCpuMode` → irrelevantes en un render offline.
   - **Performance y modernización (20)**: `bender`, `benderToDCO/VCF/LFO`, `benderRange`,
     `portamentoOn`, `portamentoTime`, `portamentoLegato`, `tune`, `velocitySens`,
     `aftertouchToVCF`, `unisonWidth`, `unisonDetune`, `polyMode`, `numVoices`,
     `sustainInverted`, `thermalDrift`, `masterVolume`, `chorusMix`, `chorusHiss` → base del rig
     (sin bender, sin velocidad, sin aftertouch, 6 voces, −12 dB).
3. **Campos sin parámetro propio**: solo `Name`; se usa como clave legible de la fila de línea base
   (el número de patch es la clave numérica).

Si algún día se importan como presets, hará falta una decisión para cada grupo del punto 2 (dejarlos
al default, heredarlos de la sesión o añadir campos), y eso es una fase aparte, no este fixture.

---

## 12. KR-106 a fondo: el coro queda resuelto (2026-11-13)

Referencia local: `_RESOURCES/juno/ultramaster_kr106-main/` (Ultramaster KR-106, GPL-3.0,
<https://github.com/kayrockscreenprinting/ultramaster_kr106>), plugin JUCE con dos modos de
calibración («1984», firmware + esquemas; «1982», circuito + medidas del propio Juno-6), 128 presets
decodificados de SYSEX y 112 del 60. Es la fuente de la que salió nuestro `ChorusBBD` (profundidades
y ganancias son idénticas), así que **es la referencia más próxima** y merecía una lectura del código,
no solo del README.

### 12.1 Su documentación y su código no dicen lo mismo

| Dónde | I | II | I+II |
|---|---|---|---|
| `docs/DSP_ARCHITECTURE.md:258-268` | 0,513 Hz | 0,863 Hz | «both taps, independent» |
| Cabecera de `Source/DSP/KR106Chorus.h:61-63` | 0,393 Hz | 0,797 Hz | 8,00 Hz |
| **Rama activa** (`KR106Chorus.h:424-431`) | **0,514 Hz** | **0,842 Hz** | **7,85 Hz** |

La cabecera explica la diferencia: «Chorus II and Chorus I+II rates come from earlier measurements
made before the current measurement hygiene and should be re-verified». Y la rama activa documenta
la procedencia de cada número: I = «lfrancis J106 rate»; II y I+II = «verified J6». El 0,393 está
comentado en la línea anterior con la nota «verified J6»: era una medida en un **Juno-6**, no en un
106, y ellos no la usan.

### 12.2 Lo que se adopta

| Dato | Antes | Ahora | Por qué |
|---|---|---|---|
| Chorus I | 0,513 Hz | **0,514 Hz** | medida lfrancis sobre 106 |
| Chorus II | 0,78 Hz | **0,842 Hz** | «verified J6»; junox da 0,863, FM-106 0,86 |
| I+II | 7,7 Hz | **7,85 Hz** | «verified J6»; el doc de junox (9,75) no lo sostiene nadie más |
| Retardo base I | 3,20 ms | **3,30 ms** | medido por el *click* de hardware (`kCenterDelayMs`) |
| Retardo base II | 3,30 ms | 3,30 ms | mismo centro que I: no hay asimetría medida (§12.3) |
| Profundidades | 2,13 / 1,71 / 0,236 ms | sin cambio | ya eran las de KR-106 |
| Ganancias IC6 | 0,863 / 1,257 | sin cambio | ídem |
| Filtro post-BBD | 9 661 Hz | sin cambio | ídem (`calFilterCutoff` de la clase) |

**No se adopta** su I+II documentado como «two independent taps»: la implementación activa usa **una
sola LFO a 7,85 Hz** (`KR106Chorus.h:796`). Se copia lo que hace el código, no lo que promete el
documento.

Efecto: el coro cambia de sonido en los tres modelos → **línea base regenerada** (18 filas), con la
razón anotada en `Tests/baseline/README.md`.

### 12.3 Lo que confirma y lo que deja abierto

- **Confirma ADR-007**: `KR106LFO.h:10-13` dice que el 6 usa **RC exponencial** y que el 106 usa la
  rama de firmware. Además el 60 comparte circuito con el 6 (en la referencia, `lfoFreqJ60`/`lfoFreqJ6` y
  `lfoDelayJ60`/`lfoDelayJ6` son la misma entrada), con la salvedad del potenciómetro 50KA (un TODO suyo que es el mismo
  [A CONFIRMAR] nuestro).
- **El delay del LFO se mantiene en 2 s como elección documentada** (§12.5): los manuales de
  Roland discrepan (usuario del 60 0–2 s; servicio del 60 0–1,5 s; servicio del 6 0–2,5 s), y no
  hay medida propia que desempate. Se mantiene 2,0 s global; no se inventa un reparto por modelo.
- **Nuestro `chorusLfoRate` ya no está «en duda»**: la duda venía de comparar nuestra copia (0,513)
  con el comentario viejo de KR-106 (0,393). Con la rama activa, coinciden.
- **El reparto antiguo 3,20 / 3,30 entre modo I y modo II no era una asimetría intencionada: era
  mezclar dos versiones del mismo número.** En la rama activa hay **un solo** `kCenterDelayMs = 3.30f`, con la
  nota `// was 3.20f` (`KR106Chorus.h:412`), y se usa igual para las dos líneas BBD en los tres
  modos (`:670-671`, `:709-710`); al pasar de modo solo cambian la velocidad, la profundidad —con
  la escala de ganancia que la acompaña— y la forma del LFO en I+II (`:783-798`), no el centro. Su
  cabecera documenta cómo se obtuvo: click de una nota, ~50 medidas a lo largo de un periodo,
  contrastado con `(τ_L + τ_R)/2` de los dos BBD en antifase, desviación < 0,04 ms
  (`KR106Chorus.h:407-411`). Su doc, más viejo, también da **3,0 ms para I, II y I+II**
  (`docs/CHORUS_SPEC.md:84-86`). El reparto 3,2 en I y 3,3 en II salió de que `chorusDelayI` se
  quedó con la estimación vieja y `chorusDelayII` con la nueva (`b369411` movió solo el I).
  Tener el mismo centro **no elimina ninguna diferencia real**: los modos siguen distinguiéndose en
  velocidad (0,514 / 0,842 / 7,85 Hz)
  y profundidad (2,13 / 1,71 / 0,236 ms). Se conservan los dos mandos de calibración por si algún
  día se mide cada modo por separado; hoy son el mismo centro por evidencia, no por descuido.
- **Un `calibration.json` existente conserva los números viejos.** `CalibrationSettings::load()`
  pisa los defaults con el fichero del usuario, así que los valores nuevos solo entran sin fichero o
  tras un reset de calibración. Se deja así a propósito (no se toca el estado guardado de nadie);
  queda anotado para que no parezca que el cambio no llegó.
- **El escenario `chorusI` de la línea base estaba muerto**: el rig usa los defaults de
  `SynthParams`, que se habían quedado atrás, así que la huella no se movía al cambiar la
  calibración. Los cinco números viven ahora en `JunoConstants.h` (una sola copia para
  `SynthParams`, `CalibrationSettings` y `ChorusBBD`) y el banco exige que `chorusI` se distinga de
  `init`; las 18 huellas se re-grabaron y `chorusI` se mueve un 2–7 % en `zcr` y `centroid`.

### 12.4 Las tasas II e I+II: propuesta, medición y decisión (13-nov-2026)

Propuesta recibida: **I 0,513, II 0,863, I+II 9,75**. Origen: junox
(`src/junox/chorus.js:127-133`: 0,513 / 0,863 / 9,75) y FM-106
(`firmware/src/fm106_chorus.h:5-9`: **0,514** / 0,863 / 9,750), dos emuladores independientes. Frente
a eso, la rama activa de KR-106 da **0,514 / 0,842 / 7,85** con las etiquetas «lfrancis J106 rate»
(I) y «verified J6» (II e I+II) (`KR106Chorus.h:425-427`), mientras su propia documentación da
0,513 / 0,863 / 8,00 (`docs/DSP_ARCHITECTURE.md:263-264`). Ni dentro de KR-106 cuadra.

Lo que §12.2 no decía y aquí queda escrito: **nuestra terna ya es híbrida**. I viene de un **106**
(lfrancis) y II e I+II de un **J6** (KR-106). No es el juego coherente de ninguna de las dos
máquinas, sino lo que quedó al adoptar la rama activa número a número.

Medido aplicando la propuesta entera y recompilando (`build_j106`, misma sesión):

- **0 de las 18 filas se mueven.** El peor cambio es `centroid` 0,98 % en `2,chorusI`, y `peak`
  0,66 %; por debajo de las tolerancias (0,5 / 1 / 2 %). Re-grabar las 18 filas registraría el
  mismo sonido con más decimales.
- **6 de los 7 patches con coro II sí se mueven** (12, 13, 16, 26, 36, 61; 58 se queda dentro):
  8 líneas de fallo en el banco de 56.
- **Aislando el cambio**: con sólo II e I+II movidos, las 18 filas siguen sin moverse y los mismos
  6 patches fallan. El cambio de I (0,514 → 0,513, un 0,19 %) no toca las 18 pero sí mueve dos
  patches de coro I (33 y 75) más del 2 % (`zcr` 1046,7 → 1077,8 en el 33). Es decir: el banco de
  patches detecta hasta un 0,2 % de cambio de tasa, y el de 18 era ciego a todo esto.
- **Cobertura (13-nov-2026)**: entonces ningún escenario usaba coro II ni I+II; el banco de patches
  llegaba a II (7 patches) pero el modo I+II no lo cubría nada. Desde el 14-nov-2026 el Gate 0
  incluye `chorusII` y `chorusBoth` en los tres modelos (más abajo), así que un salto de tasa ahí ya
  movería la huella.

**Decisión: no se mueven.** No porque 0,863 / 9,75 sean peores, sino porque:

1. la elección es de **máquina** (J106 frente a J6) y la terna actual ya mezcla las dos; sustituirla
   por otra mezcla no arregla el problema de fondo;
2. hoy los dos números los cubren `chorusII` y `chorusBoth` del Gate 0 (14-nov-2026), pero cubrir
   el cambio dice que se notaría, no cuál es la máquina correcta;
3. no hay medida propia (ni hardware disponible) que desempate entre los dos juegos.

**Por eso tampoco se re-graba la línea base**: no ha cambiado nada. Prerrequisitos para revisarlo:
(a) decidir la máquina o pasar las tasas a calibración **por modelo** — el mecanismo
`getValueForModel` ya existe y es lo que el hardware sugiere, porque el 106 y el 60 no comparten
LFO de coro; (b) añadir escenarios `chorusII` y `chorusBoth` al Gate 0 con la misma invariante que
los demás. Sin ellas, mover las tasas es un cambio de sonido que no se puede verificar.

**(b) hecho el 14-nov-2026.** El Gate 0 incluye `chorusII` y `chorusBoth` en los tres modelos, con
la misma invariante de distinción frente a `init`; la línea base pasó a 24 filas y las 21
comparaciones pasan en `build_j106`, `build_j60` y `build_j6`.

**(a) preparado el 14-nov-2026, sin cambiar los defaults.** Las tres tasas ya se registran con
entradas `_J6`, `_J60` y `_J106` y `ProcessorState` las resuelve con
`getValueForModel(..., p.modelChorus)`: el 106 y el 6/60 pueden llevar juegos distintos sin tocar
código de audio. Hoy los cuatro defaults siguen siendo **0,514 / 0,842 / 7,85 Hz**, de modo que el
sonido no cambia; el candidato del 106 (**0,863 / 9,75**) queda solo documentado. La prueba
`Juno chorus calibration` fija el contrato: las tres entradas existen, conservan el default actual
y un cambio en `_J106` no afecta a `_J6`/`_J60`.

**Lo que falta medir** (no es una decisión de código):

1. Tasa II y I+II en un **106 real** frente a un **60/6 real**; hoy el 0,842 / 7,85 está etiquetado
   «verified J6» y el 0,863 / 9,75 viene de emuladores, no de una medida propia.
2. Tasa I en 106 y 60/6; el 0,514 actual procede de lfrancis J106 y no se ha reverificado aquí.
3. Elegir la máquina de referencia y la tolerancia; si 106 y 60/6 difieren, mantener el reparto por
   modelo en vez de imponer un valor global.
4. Medir los candidatos con `chorusI`, `chorusII` y `chorusBoth` del Gate 0. Ojo: el rig inyecta
   `SynthParams` directamente y **no carga `CalibrationSettings`**, así que hoy hay que pasarle las
   tasas al rig o usar una prueba que las inyecte; cambiar solo `_J106` en Calibration no mueve el
   banco.
5. Si la medida confirma el reparto, aplicar los valores solo en `chorusLfoRateII_J106` y
   `chorusBothRate_J106`, regenerar la baseline (el sonido cambia) y avisar del `calibration.json`
   antiguo: sus valores guardados pisan los defaults nuevos.

### 12.5 `lfoDelayMax`: 2 s es una elección documentada, no un dato (reabierto 14-nov-2026)

Los documentos de Roland no coinciden en el tope del delay del LFO:

| Documento | Tope declarado |
|---|---:|
| Manual de usuario del Juno-60 | 0–2 s |
| Manual de servicio del Juno-60 | 0–1,5 s |
| Manual de servicio del Juno-6 | 0–2,5 s |

**Decisión: se mantienen 2,0 s como recorrido global.** No es una medida ni «el valor de la ficha»:
es una elección de compromiso entre los topes declarados (1,5–2,5 s), y además el valor que el perfil ya usaba
(`delayMaxSec = 2.0`). Elegir 1,5 s para el 60 y 2,5 s para el 6 convertiría dos documentos en
autoridad sin una medición que lo confirme; el 60 tiene además dos cifras (1,5 y 2,0), así que el
reparto por modelo tampoco sería unívoco. Si aparece una medida propia o una jerarquía documental
clara, se revisa y se pasa a `_J60`/`_J6`; mientras tanto no se inventa esa diferencia.

KR-106 (`lfoDelayJ6(t) = 1,5·t`, con `FIXME` de medición pendiente) y UltraMaster
(`-log(0,9·s)·0,001` por tick de fs/32, 0,15–6,9 s a 44,1 kHz, dependiente de la frecuencia de
muestreo) no resuelven la discrepancia: el primero no está medido y el segundo es un artefacto de
implementación, no un dato de hardware.

Lo que no bastaba era cambiar el número. `JunoLFO` convertía de tiempo a slider con un **3,0 fijo**,
así que bajar `lfoDelayMax` a 2 sin más habría **acortado** el 6/60 (slider efectivo 0,667·s) y el
pot del ROM del 106. Se añade `JunoLFO::setDelayMax()` y las tres conversiones (holdoff, pot del ROM
y RC del perfil) usan ese tope; el motor lo declara en `renderAudio` con `params.lfoDelayMax`.

**Efecto audible: ninguno, y por eso no se re-graba nada.** Antes el tiempo era `slider·3` y se
dividía por 3; ahora es `slider·2` dividido por 2: el slider que llega al perfil (6/60) y al pot del
ROM (106) es exactamente el mismo. Lo que cambia es que el parámetro dice la verdad y que ya no se
puede romper la ley del 6/60 tocándolo. Verificado con las 18 filas y los 56 patches: 0 fallos.

**Salvedad para un `calibration.json` ya existente.** Si el fichero guardado tiene
`lfoDelayMax = 3,0 s`, el sonido sigue siendo exactamente el mismo que antes: `ProcessorState` carga
esos 3,0 s, `JunoEngine` los pasa a `setDelayMax()` y el divisor del mando usa el mismo valor, así que
el slider normalizado no cambia. Lo que no ocurre es que el parámetro muestre el default nuevo: seguirá
leyendo 3,0 s hasta que se resetee la calibración. Es la misma salvedad que ya está anotada para el
coro en §12.3: `CalibrationSettings::load()` pisa los defaults con el fichero del usuario y no se toca
el estado guardado de nadie.

**14-nov-2026 — se mantiene global, no por modelo.** El parámetro se retira de `regTriple`:
queda un único registro y `ProcessorState` lo lee con `getValue`, que es lo correcto. No es una ley
de delay por modelo; es el recorrido de conversión que `JunoEngine` pasa a `JunoLFO::setDelayMax`.
En el 6/60 la ley RC del delay vive en `JunoLfoProfile`, que recibe el slider normalizado. El 2,0 s
es la elección documentada arriba, no el tope de un manual; por eso no se crean `_J6`/`_J60`/`_J106`
mientras los documentos no permitan elegir un valor por modelo. Si se cambia el recorrido sin
actualizar la escala de `JunoEngine`, el delay se **acorta** en vez de ajustarse. El default sigue
en 2,0 s y el sonido no cambia. La prueba `Juno LFO delay max calibration` fija que no existen
`lfoDelayMax_J6`, `_J60` ni `_J106`.

---

## 13. UltraMaster Juno-6 (juno6-master, 2000): el abuelo de KR-106 (2026-11-13)

Fuente nueva: `_RESOURCES/juno/juno 6/juno6-master/juno6-master`, el emulador de Juno-6 de
UltraMaster Group del año 2000, rescatado para GTK por un tercero. Es el mismo equipo que después
firmó KR-106, así que sirve para ver **de dónde vienen** sus números. 26 años de diferencia.

### 13.1 La licencia impide reutilizar código

No es GPL como KR-106 ni junox: "personal use only", prohibida la redistribución y la venta
(`juno6/juno_chorus.h:3-13`). Por eso aquí solo se leen **decisiones y estructuras**, no se copia
ni una línea. Lo que se anota es qué hace, no cómo lo escribe. El `LICENSE` de la raíz es una copia
de GPL-2 (la de `libmoog`) y no cambia nada: las cabeceras del Juno-6 son las que imponen el uso
personal y no autorizan redistribuir.

### 13.2 Lo que confirma de lo nuestro

| detalle | el de 2000 | nosotros |
|---|---|---|
| PWM MODE | tres estados: manual, LFO y ENV (`juno_voice.C:320-333`) | tres, ya resuelto con los manuales (§11.1) |
| fuente del PWM en LFO | el **mismo LFO global** del vibrato, escalado a 0,5–1,0 (`juno_synth.C:136-140`) | sí: el LFO abre el pulso desde el 50 % hacia arriba (`JunoDCO.cpp:257-264`) |
| fuente del PWM en ENV | la **misma ADSR del VCF**, no una segunda (`juno_voice.C:333`) | sí, `envValue` es la envolvente del filtro |
| tope del ciclo de trabajo | 94 % (`JunoPulse.C:125`, con el comentario "nunca llega a cero") | `pwmMaxDuty` 0,95 |
| cadena de salida | voces → HPF → coro único (`juno_synth.C:190-213`) | HPF y coro al final, sin cambios |
| suboscilador | el pulso a la mitad de frecuencia, a −0,67 frente a −0,5 del pulso y +0,5 de la sierra (`juno_voice.C:169-171`) | sub = pulso/2, ganancia propia |
| polifonía | 6 por defecto (`juno6.C:65`), aunque el `.ini` que envía pide 10 | 6 |

El PWM unipolar del LFO es el hallazgo útil: dos implementaciones independientes (KR-106 en 2024 y
éste en 2000) abren el pulso desde el 50 % en vez de oscilar simétrico alrededor de él. Nuestra
rama `LFO` ya lo hace así desde el arreglo de N2.

### 13.3 Lo que no sirve como dato, y por qué

- **Coro**: I 0,55 Hz, II 1,5 Hz, I+II 10 Hz (`juno_chorus.C:89-143`), sobre una línea de 30 ms
  con centro en 15 ms (I) y 13,5 ms (II) y profundidad ±0,75 ms (`Chorus.C:33`, `juno_chorus.C:54-59`).
  Sin interpolación: los taps son enteros. Frente a lo nuestro (0,514 / 0,842 / 7,85 Hz, centro
  3,3 ms): el I coincide al 7 %, el II se va un 78 % y el I+II un 27 %. Son las mismas tres
  posiciones del mando, con números que su propio equipo corrigió 24 años después: la rama activa
  de KR-106 manda sobre ésta.
- **LFO**: `0,0625 + 20·s^2,5` Hz (`juno_lfo.C:98-102`), o sea 0,06–20,06 Hz, con 3,6 Hz a mitad de
  recorrido. Nuestro perfil de circuito da 0,14–21,1 Hz y 2,04 Hz a mitad: el techo coincide, la
  curva no. La suya es una potencia inventada; la nuestra sale del potenciómetro y está contrastada
  con la tabla de 11 puntos de KR-106.
- **Delay del LFO**: `-log(0,9·s)·0,001` por tick de control, con tick = fs/32 (`Scheduler.h:26`),
  más un caso especial que lo anula en 0 (`juno_lfo.C:108-113`). A 44,1 kHz eso da de 0,15 s a 6,9 s
  y **depende de la frecuencia de muestreo**, que ya es un defecto. No se usa: el 2,0 s es una
  elección de compromiso, no el tope de un manual (§12.5).
- **Envolvente**: tramos lineales de paso fijo por muestra, con la escala confesada "buena a 44100"
  (`ADSR.C:25`, `:93-115`). No es el RC de ADR-007 ni sirve para medir tiempos.
- **Filtro**: cascada de dos biquads Butterworth con Q hasta 60 (`ResonantLowPass.C:148-171`), y el
  seguimiento por teclado es una recta `(f−33 Hz)/0,093424` metida dentro de la misma potencia cuarta
  del corte (`juno_voice.C:373-395`). No es un OTA y no mide nada: nuestro `kybdTracking` sigue
  [A CONFIRMAR].
- **HPF**: 20 Hz a ~2,5 kHz exponencial con la Q sin ajustar (`HPF.C:44-47`, dos FIXME del autor).

### 13.4 Qué se hace con esto

Nada en código. Se anota como **fuente estructural** en el roadmap (18.13) y no toca ninguno de los
[A CONFIRMAR]: no hay una sola medida en todo el proyecto, son aproximaciones de 2000. Su valor es
que confirma la forma del PWM (tres estados, mismo LFO, envolvente compartida, pulso que se abre
desde el 50 %) y que deja claro que los números buenos del coro son los de KR-106, no los suyos.

**A/B contra UltraMaster: descartado (13-nov-2026).** Se evaluó montar su motor como renderizador
de referencia y comparar los mismos patches contra el nuestro. No se hace, por tres razones.
(1) No resuelve nada de la lista: sus cinco bloques son aproximaciones declaradas —coro sobre 15 ms
sin interpolar, LFO con potencia inventada, delay dependiente de fs, ADSR lineal, VCF de biquads—,
así que una diferencia solo diría «no coincidimos con un modelo de 2000», que ya se sabe.
(2) Su licencia prohíbe redistribuir: el arnés solo podría vivir fuera del repo, ni en el Gate 0 ni
en CI, y cada quien tendría que montarlo. (3) Es una aplicación GTK-1 con salida OSS `/dev/dsp`
(`libmoog/DSPOutput.C:34`), sin destino offline: sacar el DSP exige portar `libmoog`/`libgmoog` y
sustituir su reloj. Coste alto y, sobre todo, medida falsa: comparar modelo contra modelo no es
comparar contra un Juno. Lo que cerraría los [A CONFIRMAR] sigue siendo una hora con un 60/6 real.
