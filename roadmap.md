# OMEGA Synth - New Era Roadmap

This roadmap outlines the evolution of the OMEGA synthesizer series, focusing on architectural modularity and high-fidelity sound engines. All points from the `newDev/0000.txt` index are incorporated here.

## Sprint 1: Architectural Foundation (ABD-SynthEngine)
**Goal**: Decouple core DSP from plugin-specific logic for future reuse.
**Reference**: [0010.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0010.txt)
- [x] Create `ABD-SynthEngine` core directory structure.
- [x] Implement `VoiceBase` and `VoiceAllocator` (Poly/Unison logic).
- [x] Implement `ADSRGeneric` and `LFOGeneric` (Parametric models).
- [x] Implement `PresetManagerBase` (JSON-based cross-synth bank manager).
- [x] Refactor JUNiO 601 to inherit from `ABD` core classes.
- [x] **Export**: Ensure DSP core is usable as an independent library.

## Sprint 2: High-Fidelity DSP (Fidelity 1.1)
**Goal**: Authentic analog behavior for core components.
**Reference**: [0004.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0004.txt), [0009.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0004.txt), [0011.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0011.txt)
- [x] **JunoVCF**: 4-pole OTA ladder model with auto-oscillation and octave tracking. (Ref: 0004.txt)
- [x] **JunoPortamento**: Exponential glide curve and hardware-accurate legato. (Ref: 0004.txt)
- [x] **ChorusBBD**: Dual-line BBD modeling with quadrature LFO. (Ref: 0009.txt)
- [x] **HPF Refinement**: Multi-stage filter with specific frequency steps and shelving boost. (Ref: 0011.txt)
- [x] **Sub-Oscillator**: Implement 8253-style flip-flop and verify phase alignment with DCO. (Ref: 0000.txt)
- [x] **Noise Source**: Characterize White/Pink noise and ensure correct pre-VCF mixing ratios. (Ref: 0000.txt)
- [x] **Advanced LFO**: Expanded waveforms (Stepped logic centered) and hardware-authentic Delay/Fade. (Ref: 0010.txt / 0000.txt)

## Sprint 3: Advanced Voice Management & Analog Mojo
**Goal**: Movement and texture through intentional instability.
**Reference**: [0004.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0004.txt), [0011.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0011.txt)
- [x] **Analog Drift**: Shared-DAC thermal drift simulation across voices (Finetuned frequency/magnitude). (Ref: 0004.txt / 0011.txt)
- [x] **Unison Detune**: Refined spread logic with inverse drift scaling. (Ref: 0004.txt)
- [x] **Velocity & Aftertouch**: Map MIDI expressivity to VCF/VCA per Juno-106 specs. (Ref: 0000.txt)
- [x] **Crosstalk**: Implement inter-voice interference (kVoiceCrosstalkAmount). (Ref: 0011.txt)
- [x] **ADSR Fidelity**: 10-bit DAC emulation and anti-click slew for smooth release.

## Sprint 4: Preset & State Intelligence
**Goal**: Robust session management and metadata.
**Reference**: [0005.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0005.txt), [0006.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0006.txt)
- [x] **Bank Manager**: Support for cross-synth bank management via `PresetManagerBase`. (Ref: 0005.txt)
- [x] **Metadata**: Authors, categories, and searchable tags for every patch. (Ref: 0005.txt)
- [x] **Musical Randomize**: Fixed ranges and musical consistency in randomization. (Ref: 0005.txt)
- [x] **State Versioning**: ValueTree-based migration and XML persistence. (Ref: 0006.txt)
- [x] **Full Serialization**: DAW state persistence and cross-platform JSON/XML export. (Ref: 0006.txt)
- [x] **Tape Simulation**: Reinstated robust FSK encoding/decoding for .wav tape backups.

- [x] **Service Mode & Calibration (Production Ready)**: Full diagnostic panel for voice/VCF/DCO testing. (Ref: 0002.txt)
    - [x] Matrix voice grid (8x2) and 2-column parameter layout.
    - [x] Integrated "Test Scale" sequencer for real-time auditioning.
    - [x] Implement VCF/DCO auto-tuning routines.
    - [x] **Persistent Logging Control**: ON/OFF selector in System Settings > General (Build 94).
- [ ] **Accessibility (Web & Native)**: Keyboard navigation, ARIA labels, and high-contrast themes. (Ref: 0007.1.txt)

## Sprint 6: Hardware Targets (Raspberry Pi)
**Goal**: Optimized performance for standalone embeds.
**Reference**: [0007.2.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0007.2.txt)
- [ ] **ARM Optimizations**: NEON/SIMD instructions for core DSP.
- [ ] **Standalone Infrastructure**: JACK/ALSA configuration and GPIO Display support.
- [ ] **Display Mirroring**: Physical 7-segment display control via GPIO.
- [ ] **Standalone UI**: Fixed-layout optimizations for small touchscreens.

## Sprint 7: Verification & Quality Assurance
**Goal**: Rock-solid stability across all platforms.
**Reference**: [0008.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0008.txt), [0009.txt](file:///D:/desarrollos/ABDJUNiO601/docs/newDev/0009.txt)
- [ ] **Integration Suites**: Full-chain validation (MIDI -> DSP -> UI -> State). (Ref: 0008.txt)
- [ ] **CPU Benchmarking**: Section-by-section budget analysis. (Ref: 0008.txt)
- [ ] **Host Validation**: Stress testing in Live, Reaper, and Logic Pro. (Ref: 0009.txt)

## Sprint 8: Professional Standards & Final Refactoring [COMPLETED]
**Goal**: Elevate codebase to production-grade quality and maintainability.
- [x] **Math Namespace Standardization**: Consistently use `std::` for all math functions (`std::tan`, `std::max`, `std::pow`) across `JunoVCF.cpp`, `JunoADSR.cpp`, and `JunoDCO.cpp`.
- [x] **JUCE Namespace Consistency**: Standardize on `juce::` prefixing rather than `using namespace juce` to improve code clarity.
- [x] **Header Include Hygiene**: Verify and clean up transitive includes (Audit `JunoVCF.h` and `JunoADSR.h`).
- [x] **Doxygen Documentation**: Add structured comments to all public headers for automatic documentation generation.
- [x] **Memory Audit**: Verified shared pointers and modern C++ practices.
- [x] **Logic Cleanup**: Refactored `Voice` and `JunoVCF` for professional readability.

## Sprint 9: Deep Fidelity Audit & Hardware Verification [COMPLETED]
**Goal**: Bit-accurate and component-level alignment with original Roland Juno-106 hardware.
- [x] **DCO Research**: [CORREGIDO] Implementado Intel 8253 2MHz emulation (8MHz/4). Eliminada cuantización de 31kHz. Dividores de 16-bit reales para total fidelidad en barridos de pitch.
- [x] **VCF Audit**: [CORREGIDO] Eliminada redundancia en HPF Pos 0. Auditado Passband loss del IR3109 (Verificado: resComp=0.2 por defecto).
- [x] **VCA & Envelopes**: [CORREGIDO] Rangos de tiempo alineados con hardware (3s/12s/12s). Emulación MCU Rate (3ms) y DAC steps integrada.
- [x] **HPF Verification**: [CORREGIDO] Posición 0 (Bass Boost) exclusiva vía shelving filter (+3dB @ 70Hz). Posiciones 1-3 alineadas con curvas de servicio.
- [x] **LFO & Modulation**: [CORREGIDO] Rangos 0.1Hz - 30Hz validados. Curva de onset RC auténtica implementada.
- [x] **Chorus BBD**: [CORREGIDO] Modo 'Both' a 7.7Hz mono-line (BBD clock acelerado). Añadida 'chorusBothRate' a zona de calibración.
- [x] **SysEx Protocol**: [CORREGIDO] Bit-level compatibility with original Roland 106 patch dumps (SW1/SW2 alignment).
- [x] **ADSR & VCA**: [CORREGIDO] Lógica GATE/ENV realineada con panel físico. Curva temporal cuadrática ajustable integrada en calibración.
- [x] **Tape Interface**: [CORREGIDO] FSK Frequencies (1300/2100Hz) and raw 18-byte block parsing verified for hardware tape backups.
- [ ] **Sample Comparison Audit**: Comprehensive A/B testing against original MP3 factory samples.

## Sprint 10: Fidelity Alignment & Comparison Fixes [COMPLETED]
**Goal**: Resolve "notable differences" found in sample comparison by hard-aligning engine response.
- [x] **Disable Velocity Default**: Force velocity sensitivity to 0% for all factory ROM patches to match 1984 hardware behavior.
- [x] **DCO Mixing Audit**: Re-verify relative levels of Saw, Pulse, and Sub-osc against service manual op-amp circuit gain.
- [x] **VCF Curve Scaling**: Implement precise hardware-accurate exponential frequency mapping (0-127 to Hz).
- [x] **Filter Passband Loss**: Fine-tune IR3109 resonance-induced volume drop to ensure authentic "thinning" of the sound.

## Sprint 11: SysEx Audit & Final Alignment [COMPLETED]
**Goal**: Ensure 100% bidirectional compatibility and project finalization.
- [x] **SysEx Bit-Accuracy**: [CORREGIDO] Fixed inversion logic for Chorus and VCA Mode. Aligned SW1/SW2 with verified hardware specs (Bits 0-2 for Range, Bit 5 Active-Low Chorus).
- [x] **Bidirectional Sync**: Ensure UI parameter changes match full patch dumps.
- [x] **VCA Mode Logic**: [CORREGIDO] Resolved inconsistency between envelope triggering and parameter updates (0=ENV, 1=GATE consistently).
- [x] **Final Verification**: [CERTIFIED] All 128 Factory Presets pass the Fidelity Self-Test roundtrip.

## Sprint 12: Bank Expansion & Universal Import [COMPLETED]
**Goal**: Expand storage capacity and external compatibility.
- [x] **7x3 Display Transformation**: Expand 7x2 display to 7x3 including Bank (A-Z) + Patch Number (11-88, 64 patches/bank). [Ref: Factory A/B, User C-Z]
- [x] **Universal Preset Loader**: Implement parser for `.pjunoxl` (TAL-U-NO-LX) files to import external patches into JUNiO 601. [Ref: JUNO106\tau uno lx\]
- [x] **Batch Import Validation**: Verify TAL-U-NO-LX factory presets (106-factory-a) match internal 106 engine response.

## Sprint 13: JUNO-6/60 Integration & UI Polish [COMPLETED]
**Goal**: Integrate Juno-6 and Juno-60 engine modules, dynamic themes, and UI enhancements.
- [x] **Juno-6/60 Custom Themes**: Implemented four distinct themes (Classic Blue, Juno-60 Classic, Juno-6 Analog, Juno-106 Classic) utilizing the high-fidelity side panel PNG image assets (wood/metal).
- [x] **Calibration Auto-Sync**: Slipped instant theme change triggers when Default Calibration Profile changes.
- [x] **Taped Component Labels**: Placed dynamic model-routing tapes higher to avoid key overlaps, colored by model (beige J106, ocre J6, off-white J60).
- [x] **Vintage Arpeggiator Knobs**: Option C discrete rotary knobs for Mode and Range with active illuminated labels around them.
- [x] **Portamento Centering**: Re-aligned TIME knob and ON/OFF switch with balanced layout.

## Sprint 14: Theme Constraints, Component Isolation & Side Panel Layout Fixes [COMPLETED]
**Goal**: Enforce skin locking logic by profile, solve module model theme interference, restore wood/metal sides positioning, and resolve CMake build packaging issues.
- [x] **Profile-Based Skin Constraints**: Locked skin selection options dynamically depending on the active profile:
  - **Juno-6**: Only "JUNO-6 ANALOG" skin is selectable and selector is disabled.
  - **Juno-60**: Only "JUNO-60 CLASSIC" skin is selectable and selector is disabled.
  - **Juno-106**: Restricted to "JUNO-106 CLASSIC" and "JUNO-106S DARK" skins.
  - **Super Six**: Unrestricted (all 9 skins available), defaults to "CLASSIC BLUE".
- [x] **Component Isolation**: Scoped `.module[data-model]` style overrides to apply only under the `classic` theme. This prevents custom themes (like `dark-106s` and `space-echo`) from having their dark/styled module background colors overridden by individual module models.
- [x] **Side Cheek Layout Restoration**: Restored the missing absolute positioning, sizing, and rendering rules for `#synth-app::before` and `#synth-app::after` in [base.css](file:///d:/desarrollos/ABDSynths/ABDJUNiO601/Source/UI/WebUI/css/base.css) and the root synced CSS, displaying real wood/metal panels correctly.
- [x] **Painter Tape Target Filtering**: Wrapped dynamic calibration categories inside `.service-section` containers, enabling the script to correctly filter and display only the relevant section (and focusing the model selector) when clicking on a painter tape. Handle special case of `env` matching the `ADSR` category.
- [x] **CMake Packaging Resolution**: Cleaned up non-existent asset references (`wood_106_left.png` / `wood_106_right.png`) in [CMakeLists.txt](file:///d:/desarrollos/ABDSynths/ABDJUNiO601/CMakeLists.txt) to fix the `juceaide` crash (MSB8066).

## Post-Launch / Future Iterations

- [x] **Fix FSK Decoder at 340 Baud for Synthetic Signals**: [CORREGIDO] El decoder FSK Goertzel no lograba decodificar señales sintéticas limpias a 340 baud. Se aplicaron 3 correcciones:

  1. **kMinSubWindowSamples: 10 → 65**: Aumenta el tamaño de sub-ventana Goertzel de ~32 a ~65 samples, reduciendo el ancho de banda de ~1378 Hz a ~678 Hz, por debajo de la separación de frecuencias (1020 Hz entre 1360 y 2380 Hz).

  2. **Eliminar offset +1.0 del bit window**: Cambiar `(int)(samplePos + spb + 1.0)` a `(int)(samplePos + spb)`. El `+1.0` causaba un drift acumulativo de ~180 samples sobre 180 bits (~1.4 periodos de bit a 340 baud). El encoder usa truncación `(int)`, por lo que sin el offset ambos lados coinciden exactamente.

  3. **Byte framing off-by-1**: El decoder leía datos desde `i+1` (start bit) en lugar de `i+2` (primer bit de datos). Además, después de decodificar un byte, `i=stopIdx` + `i++` posicionaba el índice en el start bit del siguiente byte, imposibilitando detectar la transición stop→start. Corregido: `i+2` para datos, `i=stopIdx-1` para continuación.

  **Resultado:** Test de round-trip sintético a 340 baud pasa con ALL CHECKS PASSED — todos los 18 bytes decodificados coinciden exactamente con los originales. Sin regresiones en tests de cinta real (1200 baud).
  **Impacto:** Ahora es viable el test de round-trip encode→decode sintético a 340 baud.



## Sprint 15: Convergencia Ecosistema ABDSynths (ABDSharedCode::LutDSP & HardwareDrivers)
**Goal**: Integraci�n con los m�dulos universales compartidos de DSP, asignaci�n y protocolos de hardware.
- [x] **JunoTapeModem Universal**: Sustituir el motor de decodificaci�n FSK Goertzel heur�stico por el demodulador determinista de cruce por cero (bd::hw::JunoTapeModem).
- [x] **BBD Chorus Compartido**: Conectar el coro BBD desde ABDSharedCode::DspEffects (JunoBBD.h). NO se hizo desde LutDSP: el borrador de LutDSP nunca se completo y el motor real se extrajo a DspEffects el 2026-09-28, con la referencia congelada de este proyecto como prueba de paridad. para unificaci�n de modelado de l�nea de retardo anal�gica y reducci�n de duplicados.
- [x] **Modelado de Dispersi�n Estoc�stica Compartido**: Vincular la calibraci�n de tolerancias multivoz con bd::lutdsp::VoiceDispersionModel para compartir perfiles anal�gicos con el resto de sintetizadores de la suite.




---

## 🔗 Sprint 16: Alineación con el Diccionario de Datos Común (`ABDShared` v2.0)

> **Especificación y Guía de Integración Canónica en `ABDShared`**:
> - [`ABDShared/Docs/specs/COMMON_DATA_DICTIONARY_AND_INTEGRATION.md`](file:///d:/desarrollos/ABDSynths/ABDShared/Docs/specs/COMMON_DATA_DICTIONARY_AND_INTEGRATION.md)
> - [`ABDShared/Contracts/parameter_dictionary.schema.json`](file:///d:/desarrollos/ABDSynths/ABDShared/Contracts/parameter_dictionary.schema.json)
> - [`ABDShared/Contracts/MidiTranslationEngine.ts`](file:///d:/desarrollos/ABDSynths/ABDShared/Contracts/MidiTranslationEngine.ts)

- [ ] **CDD.1 — Normalización de Tipos (`type`) y Unidades (`unit`) en `roland_juno106_parameter_spec.json`**:
  - Unificar `"type": "discrete"` -> `"choice"`, `"unit": "semitonos"` -> `"st"`, `"unit": "wave"` -> `"enum"` y añadir `"$schema": "./parameter_dictionary.schema.json"`, `"schemaVersion": "2.0.0"`, `"modelId": "roland_juno106"` y `"topology": "fixed"`.
- [ ] **CDD.2 — Roles Semánticos (`semanticRole`) y Empaquetado Binario Roland APR (`binaryPacking`)**:
  - Añadir `semanticRole` (`filter.cutoff`, `filter.resonance`, `filter.hpfCutoff`, `env.amp.attack`, `lfo.1.rateHz`, `fx.chorus.mode`) y documentar el empaquetado de los 16 bytes APR + bitmask de switches (`bytes 16..17` del volcado Roland `F0 41 30 00 ... F7`) bajo `binaryPacking`.

---

## Sprint 17: Verificación contra el firmware real (fuente: `ABDJuno6ROMRE`)

> El proyecto hermano `ABDJuno6ROMRE` ha desensamblado por completo las ROMs del Juno-6 (uPD8049C) y del
> Juno-106 (uPD7811: `v5 a_5.ic2` y `v2 b_2.ic37`) con un módulo SLEIGH propio, y su decodificación está
> verificada instrucción a instrucción contra el core de MAME (4 247 instrucciones, 0 discrepancias).
> Sirve como **oráculo** para cualquier constante, tabla o rama que este proyecto tome "del firmware".
> Las ROMs son de Roland: uso local autorizado, nunca distribuidas ni enlazadas desde aquí.

- [x] **FW.1 — Auditar las tablas derivadas del firmware.** Cerrado contra la **imagen binaria**
  (`ABDJuno6ROMRE/juno106/v2 b_2.ic37`, 8 KiB), sin pasar por el desensamblado:
  - `kDefaultLfoSpeedTbl[128]` (`0x0C60`) → **128/128 idénticas**; `kDefaultLfoRampTbl[8]` (`0x0B30`)
    → **8/8 idénticas**. Las dos siguen en `Source/Core/LfoTables.{h,cpp}` con su test
    (`Source/Core/Tests/LfoTablesTests.cpp`).
  - **Hallazgo nuevo:** la tabla de decay/release que `JunoADSR.cpp` *genera*
    (`GenerateDecRelTable`, 128 entradas) es **la tabla de la ROM en `0x0D60`, entrada a entrada**
    (128/128). No tenía procedencia anotada; ahora la lleva en el fichero, porque un cambio de
    segmento la rompería en silencio.
  - **No hay más tablas del firmware portadas.** Este punto nombraba
    `kVcfPhaseTable`/`kVcaPhaseTable`: **esos nombres no existen en el código de este proyecto** (el VCF y el VCA
    se calculan, no se tabulan) y no hay tablas de ADSR aparte de la de arriba. El ataque del 106 es
    una forma cerrada (`AttackIncFromSlider`), coherente con la serie de `0x0B60` (16 384 dividido
    por 1, 2, 4, 6, 8, 10, 12 y 14) pero no una copia byte a byte.
  - **Tablas de la ROM sin portar**, anotadas con su dirección por si algún día se busca fidelidad
    exacta: `0x0A00` (16 u16 descendentes), `0x0A80` (rampa de bytes `00 00 00 01 02…`),
    `0x0B50` y `0x0B56` (máscaras) y `0x0E60` (128 u16, sin uso en el motor actual).
- [x] **FW.2 — Estado intermedio del LFO en `$FF4B`**: la ROM carga el coeficiente de velocidad con
  `LXIHL,0x0C60` + `LXIDE,0xFF4B` + `LDEAX(HL+A)` + `STEAX(DE)` (rutina en `0x019B`, con el índice ya
  duplicado por `SLLA`). Decidir si el modelo debe exponer ese estado o basta el coeficiente final.
  **Decidido:** basta el coeficiente final (`JunoLFO::mIntCoeff`); la copia a `$FF4B` queda
  registrada como origen en `LfoTables.{h,cpp}`.
- [x] **FW.3 — Umbral de holdoff**: el acumulador de 14 bits de la ROM envuelve **módulo `0x4000`**
  (`LXIEA,0x2000` en `0x0766` y `0x07A2`; `0x3FFF` en `0x073E` y `0x077E`; `0x1FFF` en `0x0792`),
  así que `lfoHoldoffThresh = 16384` es el módulo de vuelta, no un valor alcanzable por el
  acumulador en marcha. Decidir si el modelo debe comparar contra el módulo o contra `0x3FFF`.
  **Aplicado:** `lfoHoldoffThresh` se compara como módulo (la espera termina en el wrap) y la
  saturación guarda `módulo - 1`.
- [x] **FW.4 — Resolver el tick del firmware**: la documentación mezcla "234,2 Hz" y "4,2335 ms"
  (que son 236,2 Hz). Fijar una única magnitud como referencia y derivar la otra.
  **Fijado:** 4,2335 ms = 236,2 Hz; «234,2 Hz» eliminado del código y de la descripción del
  parámetro `lfoTickRateMs`.
- [x] **FW.5 — Alcance del modelo de envolvente**: el truncamiento de `CalcDecay` se apoya en la
  aritmética `MUL` del maestro (24 `MUL` en ic37 frente a 1 en ic2). Dejar explícito en el código que
  el modelo reproduce la CPU maestra, no la esclava.
  **Anotado** en la cabecera de `Source/Synth/JunoADSR.cpp`.
- [x] **FW.6 — Mapa de estado en RAM**: usar como contrato las direcciones que el firmware toca de
  verdad (ic37: `$FF23`, `$FF4B`, `$FF4D`, `$FF3D`, `$FF43`, `$FF3B`, `$FF39`, `$FF71`; ic2: `$FF90`,
  `$FF40`, `$FF88`, `$FF50`) antes de añadir estados nuevos al motor.
  **Documentado** como contrato en `Source/Core/LfoTables.h`.
- [x] **FW.7 — Reutilizar la verificación**: para cualquier constante nueva tomada del firmware,
  extraerla de `ABDJuno6ROMRE/disasm/juno106_B_ic37_v2_ghidra.asm` (o `..._ic2_...`) y registrar la
  dirección de origen en el comentario del código.
  Las tablas del LFO ya lo llevan (`0x0C60`, `0x0B30`) junto con la rutina que las consume
  (`0x019B`).

- [x] **FW.8 — Copia única de la tabla del LFO**: `Source/Synth/JunoLFO.cpp` guarda una copia de
  reserva de `kDefaultLfoSpeedTbl[128]` además de la de `CalibrationSettings.cpp`. Hoy son idénticas
  (comprobado índice a índice, 128/128), pero es un duplicado que puede divergir: exponerla desde
  `CalibrationSettings` y dejar una sola fuente.
  **Hecho:** la única copia está en `Source/Core/LfoTables.cpp`; `JunoLFO.cpp` y
  `CalibrationSettings.cpp` la consumen desde ahí.

**Referencias (solo lectura):** `ABDJuno6ROMRE/REPORT.md`,
`ABDJuno6ROMRE/disasm/juno106_{A_ic2_v5,B_ic37_v2}_ghidra.asm`, `ABDJuno6ROMRE/tools/compare_disasm.py`.
---

## Sprint 18: Mitigación de la auditoría del 2026-11-12 [EN CURSO]

**Objetivo:** cerrar los hallazgos de `INFORME_AUDITORIA_J106.md` (F1–F15, N1–N5) y de
`INFORME_AUDITORIA_J60_J6.md` (J1–J9) sin degradar ninguno de los tres builds.

**Por qué este orden.** Las fases A→H están ordenadas por dependencia real, no por gravedad.
Tres reglas hacen que el orden se pueda seguir:

1. **Una fase = un commit** (o rama corta) y su gate cerrado antes de abrir la siguiente.
2. **Ningún cambio de *significado* de parámetro sin migración.** `setStateInformation`
   (`Source/Core/PluginProcessor.cpp:723`) restaura el árbol sin mirar `Session.version`
   (que se escribe en `:703`), así que invertir un enum rompe proyectos guardados en silencio.
3. **Nada se da por bueno probado solo en el 106.** Los tres builds son el criterio de aceptación.

La matriz de riesgo completa (qué le pasa al 60 y al 6 con cada corrección) está en
`INFORME_AUDITORIA_J60_J6.md` §9. Aquí solo se planifica.

---

### 18.15 `30,A47 Funky I` — Decisión sobre la línea base de zcr (documentada, no resuelta)

**Decisión:** la fila `30,A47 Funky I` del banco de línea base para cruces por cero (`zcr`)
queda bajo un criterio de **obsoleto por cambio de referente, no regresión**.

- **Motivo:** la línea base original se tomó con un DAC de 1024 pasos; el motor actual usa
  DAC de 256 pasos. La cuantización más gruesa cambia la posición medida de los cruces por cero
  sin que el significado del DSP haya cambiado, por lo que la diferencia no se trata como regresión
  de audio.
- **Valor actual (DAC 256):** `zcr 177.778`, `centroid 2873.329` (`rms 0.04243231`, `peak 0.07573362`).
- **Referencia:** decisiones/procedencia de 18.15.4 y 18.15.5.
- **Estado:** criterio escrito en `Tests/baseline/README.md` y en esta sección; la resolución
  definitiva (procedencia en cada línea base y tolerancia por métrica) corresponde a 18.15.4/18.15.5.

---

### 18.0 A0 — Piezas compartidas que faltaban [HECHO]

- [x] **Perfil del LFO del Juno-6/60**: `ABDShared/Code/SynthCore/JunoLfoProfile.h`
  (header-only, `namespace abd::synth`, C++20 puro, sin JUCE, sin estado, RT-safe).
  Lleva los números del circuito —integrador TA75558S + Schmitt, R24 4,7K, R25 330R,
  R32 150K, VR2 50K(A), C6 0,1 µF, umbral R78/R19—, la ley del mando, el tope de delay de 2 s
  (elección; ver informe §12.5) y el enum `LfoTriggerMode { kAuto, kManual }`.
  - **Verificado**: reproduce la tabla de 11 puntos de KR-106 con error ≤ 0,13 %
    (0,142 / 0,269 / 0,468 / 0,783 / 1,275 / 2,043 / 3,233 / 5,070 / 7,926 / 12,546 / 21,105 Hz).
    Compilado en Release con MSVC y ejecutado contra la tabla; clamp de entrada y monotonía
    comprobados.
  - **Registrado en CMake, dentro de `ABDShared_SynthCore`**: va en
    `target_sources(ABDShared_SynthCore PUBLIC ...)` como cabecera (no compila nada). El `#include`
    ya bastaba por `target_include_directories`; `target_sources` la asocia al módulo y al IDE.
    `PUBLIC` es deliberado: son cabeceras de API del módulo, y así también aparecen en los
    consumidores; `PRIVATE` las dejaría solo en el target. Lo mismo `JunoDcoLfoDepth.h`.
  - **En 18.0 quedó sin conectar** (cambio cero); la Fase C la conecta al 6/60 y deja el 106 en ROM.
- [x] **Comprobado que el motor ya existe**: `ABDShared/Code/SynthCore/LfoAnalog.h` y
  `EnvelopeAnalog.h` cubren el motor genérico. Lo que faltaba era el banco de números del
  aparato, no el generador. No se duplica código.
- [x] **D-A0 — Decisión (ADR-007, 13-nov-2026): el 6/60 se resuelve con perfil, no con motor nuevo.**
  `JunoLfoProfile` lleva los números del circuito y calcula el delay como **RC** del integrador
  (`delayTauSeconds`); `LfoAnalog` se queda intacto porque su fade 40/60 y su forma de onda son de
  la especificación del DeepMind, no de este circuito. El 106 sigue con su ROM de firmware.
  **Descartado** añadir `setDelayShape` al motor compartido: el perfil resuelve el caso sin cambiar
  una API que usan los siete proyectos, y así nadie que no sea Juno cambia de comportamiento.
- [x] **Documentación de la pieza — Decisión (Fase 6.3 descartada, 13-nov-2026): tabla + §7, sin guía
  aparte.** `ABDShared/README.md` lista las dos piezas en la tabla de módulos header-only y
  `Docs/integration/INTEGRATION_GUIDE.md` **§7** tiene el consumo mínimo de cada una; el dato de
  `JunoDcoLfoDepth` (11 puntos y su procedencia) vive en el propio header. Una guía aparte
  duplicaría la tabla que hay que mantener, que es justo lo que el workflow quiere evitar.

---

### 18.1 Gate 0 — Banco de medida [HECHO]

Sin esto, cada fase se valida "de oído" y el sprint se convierte en una regresión silenciosa.

> **Desviación respecto al plan original, a propósito.** El plan pedía un renderizador
> aparte (`tools/render_ref`) que escribiera WAV. Se resolvió como **test de JUCE** dentro de
> `JunoUnitTests` (`Source/Core/Tests/RenderFingerprintTests.cpp`): no necesita dispositivo de
> audio, corre en CI con el resto de la suite, no añade un target nuevo y no escribe ficheros
> (solo lee la línea base). El WAV se puede añadir después si hace falta escuchar.

- [x] **18.1.1** `RenderFingerprintTests` instancia `JunoEngine` y renderiza 1,5 s por escenario
  a 48 kHz/canal, nota C4, sin arp ni eco. Modelo por escenario con la numeración de
  `getValueForModel` (0=J6, 1=J60, 2=J106), así que **un solo ejecutable mide los tres**.
- [x] **18.1.2** Cuatro escenarios al cerrar Gate 0: `init`, `pwm_man` (PWM 0,75 en MAN),
  `hpf2` (HPF pos 2), `chorusI`. El `A11 Brass` del CSV estaba pendiente entonces: el test no
  cargaba presets todavía; hoy lo cubre el banco de patches del 106.
- [x] **18.1.3** Métricas embebidas: RMS total y por tercios, pico en régimen, subida relativa
  del ataque (`impulse`, 70-80 ms sobre 10-20 ms), cruces por cero y centroide con 8 sondas
  Goertzel. Comparación con tolerancias
  0,5 % / 1 % / 2 %, o `BASELINE,...` por stdout si no hay fichero.
- [x] **18.1.4** Línea base congelada en `Tests/baseline/render_baseline.csv` (+ `README.md`
  con el procedimiento de regeneración).
- **Gate 0 cerrado entonces**: 12 filas (3 modelos × 4 escenarios) comparadas, 0 fallos,
  `RUN_EXIT=0`, y la misma huella en dos ejecuciones consecutivas con el mismo binario.

**Lo que el banco ya demuestra, sin tocar código:**

- **J1 confirmado numéricamente.** En el modelo 0 (Juno-6), `init` y `pwm_man` dan la huella
  idéntica hasta el último decimal: el PWM del build estaba anulado (no el del hardware: el
  Juno-6 sí tiene PWM y PWM MODE de tres posiciones ENV/MAN/LFO).
- **F7 confirmado.** El arranque suma un escalón DC de ~3,996 después del volumen maestro, ajeno
  al volumen y al escenario. Desde el 20-nov-2026 `impulse` ya no lo registra: la columna mide la
  subida relativa del ataque y el escalón lo vigila el caso Clicks/Zipper de
  `Juno6SensitivityTests`, que lo lee de las muestras.
- **N2 confirmado.** El `init` del 106 y el del 60 no se parecen: `zcr` 3280,667 contra
  523,333 con la misma nota y el mismo filtro, por el pulso estrecho del mapeo de PWM.

**Limitaciones, para que nadie se fíe de más:** el rig no carga el fichero de calibración, así
que aplica −12 dB a mano (`masterVolume = 0,25`) para poder afirmar algo sobre recorte; y el
centroide con 8 sondas es un indicador de brillo, no un analizador de espectro.

---

### 18.2 Fase A — PWM y sub-osc (N2 + J1) · [HECHO]

- [x] **A1.** Rama manual del PWM corregida en `Source/Synth/JunoDCO.cpp:206-213`:
  `targetPWM = pwmCenterDuty + pwmOffset + effectivePWM * 0,45f`.
  **Cambio respecto al plan, a propósito:** el plan decía "solo para el 106" y dejar a los 6/60
  con la fórmula simétrica. Al medirlo se vio que la simétrica da 5 % de pulso con el deslizador
  a cero, así que dejarla en el 6 y en el 60 habría dejado dos modelos con el mando roto *y*
  habría movido el init del 6 (hoy cuadrado) a un pulso fino. La fórmula de un solo lado da 0,50
  en el mínimo en los tres modelos — exactamente lo que el 6 ya hacía por accidente — así que no
  hay regresión en el init y el deslizador funciona en todos. Los extremos por modelo siguen sin
  medir: si algún día se miden, se cambian aquí y nada más.
- [x] **A2.** Medido con el test de DC de `ModelRoutingTests`: con `pwm = 0` la media es 0,0033
  (anchura 50 %, cuadrada) y con `pwm = 1` sube a 0,3106 (pulso estrecho). El barrido de LFO
  no se tocó: sigue con `jlimit(pwmMinDuty, pwmMaxDuty, ...)`.
- [x] **A3.** **J1 corregido**: fuera `dcoModel == 0` de las dos ramas. Ahora
  `effectiveSubLevel = subLevel` y `effectivePWM = pwmValue`, igual que en el 60. `dcoModel`
  queda sin usar en `JunoDCO.cpp` (el miembro y `setModel()` siguen ahí por si la Fase C
  necesita distinguir modelos en el pulso).
- [x] **A4.** Tests: los dos que había **afirmaban el bug** y se han invertido, no relajado
  (`Source/Core/Tests/ModelRoutingTests.cpp`):
  - "J6 mode forces sub-oscillator output to zero" pasa a exigir salida y a compararla con la
    del 60 (mismo nivel ±0,01).
  - "J6 mode PWM slider has no effect" pasa a "PWM: 50 % en el mínimo y estrecho en el máximo,
    también en el J6": `|media| < 0,05` en el mínimo (50 % de anchura) y `|media| > 0,20` en el
    máximo, para el 6 y para el 106. El umbral de la diferencia del 106 baja de 0,5 a 0,25 porque
    el recorrido real del hardware es 0,50…0,95 y no 0,05…0,95.
- **Gate A cerrado**, y las filas que se movieron son **exactamente** las previstas
  (comparado con la línea base anterior):

  | fila | antes | después |
  |---|---|---|
  | `0,init` | 0,02092340 / zcr 523 | **idéntica** (pwm=0 ya daba 0,50) |
  | `0,pwm_man` | 0,02092340 / zcr 523 | 0,01889107 / zcr 524 (el PWM ya actúa en el 6) |
  | `0,hpf2`, `0,chorusI` | — | **idénticas** |
  | `1,init` | 0,01712955 / zcr 523 | 0,02101767 / zcr 523 (init cuadrado, +23 % de RMS) |
  | `2,init` | 0,01709308 / zcr 10.764 | 0,02148792 / zcr 3.278 |
  | `1,pwm_man`, `2,pwm_man` | zcr 545 / 12.006 | zcr 524 / 14.533 |

  `JunoUnitTests` completo: **0 fallos**, 12 filas comparadas contra la línea base nueva
  (`Tests/baseline/render_baseline.csv`, actualizada solo en las filas movidas).

- **Lo que la fase deja al descubierto y NO arregla** (va a las fases siguientes):
  - El init del 106 sigue siendo mucho más brillante que el del 60 (`zcr` 3.278 contra 523 con la
    misma nota): es el escalado del filtro/envolvente, o sea **N5**, no el PWM.
  - `2,hpf2` da `zcr` 22.320 frente a 3.278 en `init`: mover el HPF del 106 cambia el timbre
    mucho más de lo que debería un paso de HPF. Es **F4/F5** y toca la Fase D.
  - El inversor de anchura (`effPW = 1 - currentPWM`) se aplica a los tres modelos aunque el
    comentario diga "J106". No se cambia aquí: el comparador del 60 ya está documentado (sierra en
    (−), 50→95 %; informe §10.2), pero el del 6 sigue sin medida y tocarlo es adivinar
    (referencia anotada: `KR106Oscillators.h:80-108`).

### 18.3 Fase B — PWM MODE: 3 posiciones y sin inversión (F1 + J4) · [HECHO]

- [x] **B1.** La raíz era peor que "invertido": `JunoVoice.cpp` hacía
  `static_cast<JunoDCO::PWMMode>(p.pwmMode)` y el enum del DSP tiene otro orden (`Manual = 0`),
  así que el panel puesto en LFO activaba MAN y **la rama LFO nunca se ejecutó** desde que existe.
  Ahora se mapea a mano (`JunoVoice.cpp:234-241`) y el vocabulario está escrito en los dos lados:
  `SynthParams.h:15` (0 = LFO, 1 = MAN, 2 = ENV) y `JunoDCO.h:26-33` (aviso de no volver a castear).
- [x] **B2 (parámetro).** `makeIntParam("pwmMode", "PWM Mode", 0, 2, 0)`.
  **Corregido (13-nov-2026).** El rango seguía en **0..1**: la UI mandaba 0 / 0,5 / 1
  normalizados, pero el entero solo podía valer 0 o 1, así que **ENV era inalcanzable** —también
  en el puente WASM, donde `(int)getMap` truncaba 0,5—. Ahora el rango llega a 2, el snapshot A/B
  y el puente WASM desnormalizan, y el ciclo `LFO → MAN → ENV` llega al motor.
  - Tercer tick **ENV** bajo MAN (`index.html`), visible en el 6 y el 60. El JS decide por
    `data-param="pwmMode"`, sin clases de estilo intermedias.
  - Los manuales de Roland: el 60 lista «LFO / MANUAL / ENV» y el 6 «ENV/MANUAL/LFO». El 106
    tiene **dos** posiciones (su ficha: «LFO / MANUAL»); por eso su switch oculta ENV y cicla
    solo LFO ↔ MAN (informe del 106, §7.2).
  - Ciclo con paradas en 0 / 0,5 / 1 normalizados ("pivote a 50 %"): el pivote sube en pasos de
    19 px dentro del mismo recorrido de 54 px en el 6/60, y usa las dos paradas (38/0 px) en el
    106, sin arte nueva.
  - **Corregido (14-nov-2026).** El `set_params` inicial del puente WASM mandaba `pwmMode`
    normalizado (0 / 0,5 / 1) y el motor lo truncaba a 0/1; ahora comparte la conversión a
    0/1/2 con `setParameter`/`applyPresetParameters`, y el 106 recorta ENV a MAN antes de
    enviarlo. El selector de modelo también usa ya los índices de `JUNO_TARGET_MODEL`
    (0=SuperSix, 1=J106, 2=J60, 3=J6): antes J6 y SuperSix llegaban intercambiados al motor.
- [x] **B3.** `paramSemantics = 2` al guardar y remapeo 0↔1 al restaurar, en un helper puro
  (`Source/Core/ParameterMigration.h`) con su propio test ("Juno Parameter Migration"): es un
  contrato de formato, no un detalle de implementación.
- [x] **B4.** ENV en el DSP: `JunoDCO::PWMMode::Env` con `0,5 + 0,45·pwm·env`, y la envolvente de
  la voz se pasa por `getNextSample(lfo, env)` (`JunoVoice.cpp:494`). Fórmula copiada de
  `KR106Voice.h:1206-1216`.
- [x] **Extra, encontrado al hacer B4.** La rama LFO **tampoco** seguía la referencia: el código
  hacía `0,5 ± 0,45·pwm` (oscilando alrededor del 50 %), y KR-106 hace `pw = pwm·(1+lfo)·0,5`, es
  decir que el LFO **abre** el pulso del 50 % al 95 %. El error era invisible porque la rama nunca
  se ejecutaba; ahora que es alcanzable se corrige aquí, no en otra fase.
- [x] **B5.** Tests: `ModelRoutingTests` gana "PWM MODE: MAN fijo, LFO modula y ENV sigue a la
  envolvente", y la línea base gana el escenario `pwm_env` (15 filas = 3 modelos × 5 escenarios).
- **Gate B**, medido:
  - Las **12 filas** anteriores de la línea base siguen **idénticas al último decimal**: la fase
    no cambia el sonido de esos patches (todos tienen PWM = 0 o MAN). Justo lo que se pedía.
  - `init` del 106: cuadrado antes y después (pwm = 0 ⇒ 50 %).
  - Proyecto antiguo: el remapeo tiene test propio y pasa.
  - **No verificable todavía**: los 128 patches del banco. El CSV guarda el modo en semántica de
    panel (60 con `[0]`, 68 con `[1]`), así que esos 60 sonaban a MAN fijo y ahora sonarán a LFO,
    que es lo que dice el hardware. Comprobarlo exige un banco de render con carga de presets que
    aún no existe: queda como deuda del Gate 0, no de esta fase.
  - `JunoUnitTests` completo: **0 fallos**, `RUN_EXIT=0`, 15 filas comparadas.

### 18.4 Fase C — LFO: global y analógico del 6/60 (F2 + J2) · [HECHO]

- [x] **C1.** Perfil compartido en `ABDShared/Code/SynthCore/JunoLfoProfile.h` (hecho en 18.0).
- [x] **C2.** Shim `Source/Synth/JunoLfoProfile.h` → `#include "SynthCore/JunoLfoProfile.h"`,
  como la Fase 3 del workflow de promoción. Cero algoritmo duplicado.
- [x] **C3.** `JunoLFO::setModel()` con dos ramas: **106 = tabla ROM intacta**; **6/60 =
  `abd::synth::LfoAnalog`** (triángulo) gobernado por el perfil (`rateHz`, `delayTauSeconds`).
  El delay se hace con **RC del perfil** (`1 - exp(-t/tau)`), no con el fade 40/60 % de
  `LfoAnalog`: ese reparto es una especificación del DeepMind 12, no del Juno, y usarlo habría
  sido inventar comportamiento.
- [x] **C4.** LFO de voz eliminado: fuera `voiceLFO`, su `tick106()` y sobre todo el
  `static double voiceLfoTimeAccumulator` de `JunoVoice.cpp`, que era **uno para las seis
  voces**. Las voces leen `lfoBuffer`, que `JunoEngine` ya calculaba y nadie usaba. Un solo LFO
  en todo el motor.
- [x] **C5.** `lfoTrig` cambia de semántica por modelo: en el 106 es el pulsador de siempre; en
  el 6/60 es el switch **AUTO/MAN** (`LfoTriggerMode`): en AUTO el LFO sigue libre, en MAN rearma
  la fase en cada tecla. El delay se rearma por tecla en ambos, que es el condensador del circuito.
  **[Resuelto, 16-nov-2026]** el 6/60 recibe el switch como modo sostenido y el 106 el pulsador, el
  motor los recibe por argumentos separados y una tecla nueva rearma la fase en MAN; lo cubre
  `LfoTriggerRetriggerTests` (detalle en `INFORME_AUDITORIA_J60_J6.md` §2.4).
- [x] **C6.** Tests nuevos (`Juno LFO per model`): frecuencia del 6/60 medida **por avance de
  fase** (no por cruces, que daba lecturas falsas) contra el perfil en 0 / 0,25 / 0,5 / 1 y en
  los dos modelos, 8 casos, tolerancia 2 %; delay RC (los primeros 100 ms con delay 3 s son
  ≤ 25 % del RMS sin delay); y que el 106 sigue siendo ROM y recorre su rango con `tick106()`.
- [x] **Arreglo de build que hacía falta para todo esto.** Ni el plugin ni `JunoUnitTests`
  enlazaban `ABDShared::SynthCore`: solo veían sus cabeceras, así que `LfoAnalog` daba 8 símbolos
  sin resolver. Añadido a los dos `target_link_libraries`.
- **Gate C**, medido:
  - Las **15 filas** anteriores de la línea base siguen idénticas: esos patches no usan LFO, así
    que el cambio de motor no los toca.
  - Se añade el escenario `lfo` (vibrato, `lfoToDCO = 1`, rate 0,75) para que el gate **vea** el
    LFO: la huella pasa de `centroid` 2782 (sin LFO) a 1892 en el 6, y de 2770 a 854 en el 106.
    18 filas en total, 0 fallos, `RUN_EXIT=0`.
  - **No verificable con la huella**: que las seis voces compartan fase. Eso se arregla por
    construcción (ya no existe el acumulador por voz) y el test lo cubre solo de forma indirecta.
- **Pendiente de esta fase, a propósito**: el 6/60 estrena el LFO analógico pero el `rateHz` del
  perfil es la tabla medida del A54 del Juno-6 (KR-106); el 60 comparte la ley y falta medir su
  recorrido real. Anotado en el perfil como FIXME.

### 18.5 Fase D — Profundidad LFO→DCO (F3 + N1) · [HECHO]

- [x] **D1.** Doble aplicación fuera. El deslizador entraba dos veces: `ProcessorState` lo
  metía en el taper (`t = t/(1+kt−kt²)`) y el DCO lo volvía a multiplicar (`lfoValue * lfoDepth *
  dcoLfoPitchDepth`). Ahora el DCO recibe **semitonos y nada más**; `setLFODepth()` y el miembro
  `lfoDepth` se han eliminado, no quedan como API muerta.
- [x] **D2.** Curva por modelo con datos, en `ABDShared/Code/SynthCore/JunoDcoLfoDepth.h`
  (shim en `Source/Synth/JunoDcoLfoDepth.h`), según el workflow de promoción:
  - **J106**: taper del pot (k = Rpot/Rshunt = 5) × **±4,0 st** de la ficha de servicio.
  - **J6**: **tabla de 11 puntos medida sobre hardware** (KR-106, `dcoLfoDepth6`), máximo
    **2,526 st**, punto medio 0,405 st. No es un número inventado ni una extrapolación del 106.
    **J60**: KR-106 le asigna la misma tabla (`dcoLfoDepth_j60` = `dcoLfoDepth6`); falta medida propia.
  `dcoLfoMaxSemitones` y `dcoLfoShuntK` siguen siendo calibración y solo afectan al 106.
- [x] **D3.** Test nuevo (`Juno DCO LFO depth`): valores de referencia de la curva, monotonía en
  los tres modelos, y que el DCO convierte semitonos en pitch **una sola vez** (con 4 st el LFO a
  +1/−1 da +4/−4 st medidos sobre una sierra de 440 Hz, tolerancia 0,1 st).
- [x] **Un tropiezo que merece quedar escrito.** La primera versión calculaba la profundidad en
  `ProcessorState`, como antes. El banco de render **no pasa por ahí** (llama a `JunoEngine`
  directamente), así que el DCO se quedaba con el `0.4` de `SynthParams` y metía vibrato constante
  en **las 18 filas**. Lo cazó la línea base. La derivación se movió a `JunoEngine::renderAudio`,
  que es el punto común del plugin y de los renders offline, y `ProcessorState` dejó de duplicarla.
- **Gate D**, medido:
  - Las **15 filas sin vibrato** quedan idénticas (no tocan el LFO).
  - Las **3 filas `lfo`** cambian a propósito: el banco medía el vibrato con el 0,4 st por defecto
    y ahora con la curva real (`centroid` 1892 → 2066 en el 6, 854 → 2704 en el 106).
  - 18 filas comparadas, **0 fallos**, `RUN_EXIT=0`.
  - **El gate original estaba mal planteado**: decía "el vibrato baja a la mitad". Con el
    deslizador al tope no cambia (4 st antes y después, porque taper(1) = 1); lo que cambia es el
    recorrido: en el 106 al 50 % pasa de 0,44 a 0,89 st, y el 6/60 baja de 4 a 2,526 st de máximo.
- **Pendiente**: el 6 y el 60 comparten la tabla del 6 porque KR-106 le asigna la misma
  (`dcoLfoDepth_j60` = `dcoLfoDepth6`); falta medida propia del 60 para confirmarlo.

### 18.6 Fase E — Carga de presets (F4) · [HECHO]

- [x] **E1.** La heurística `range.end > 3,1 && val > 1,001` se ha sustituido por un helper puro,
  `Source/Core/PresetValueMapping.h`, que decide **por tipo de rango** y no por magnitud:
  - escalonado (`interval >= 1` y `end > 1`) → el preset guarda el valor del dominio y se pasa
    por `convertTo0to1`;
  - continuo que se sale de 0..1 (cents, ms) → también `convertTo0to1`;
  - continuo 0..1 → intacto.
  Con la heurística vieja, `hpfFreq = 1` entraba como 1,0 normalizado y aterrizaba en la posición
  **3**, y `dcoRange = 1` (8') acababa en **4'**.
- [x] **Un efecto colateral que conviene tener escrito.** El mismo agujero afectaba a todos los
  enteros de rango pequeño: `polyMode` (1..3) y `pwmMode` (0..2). Con el rango 0..2 que estrenó la
  Fase B, un patch con PWM MODE **MAN** (=1) se cargaba como **ENV** (=2). Se arregla con el mismo
  cambio, sin tocar nada más.
- [x] **E2.** Test `Juno preset values`: carga el `J106_Factory_Bank.csv` real con
  `JunoCsvImporter` y recorre los **128** patches comprobando que `hpfFreq` y `dcoRange` vuelven
  al valor del CSV después de pasar por el mapeo. Además, casos explícitos: HPF 0/1/3, rango de
  octava 1, `tune = 0` → 0 cents (no −50) y un continuo 0..1 que debe pasar intacto.
- [x] **E3.** No hay banco de presets del 60/6 en el producto, y el mapeo es independiente del
  modelo, así que el riesgo real eran los presets de usuario: se guardan con la misma convención
  que el CSV (continuos 0..1 y enteros en su dominio), o sea que **antes se cargaban mal y ahora bien**.
  No hay nada que migrar; lo que había era un fallo de lectura.
- **Gate E**: 128 patches verificados por aserción (no a ojo), 0 fallos. Las 18 filas de la línea
  base no cambian, como corresponde: el banco mide el motor, no la carga de presets.

### 18.7 Fase F — HPF continuo del Juno-6 (J3) · [HECHO]

- [x] **F1.** `hpfFreq` sigue siendo `AudioParameterInt(0,3)` con su dominio intacto (el 106 y el
  60 son conmutados y sus presets guardados dependen de ese 0..3). Se añade `hpfFreqFine` (0..1,
  por defecto 0), que solo lee la voz cuando el modelo es J6. Se guarda en los presets de usuario
  (`PresetManager`), así que la posición fina sobrevive a guardar y cargar.
- [x] **F2.** `Voice::updateHPF()`: para J6, `hpf.setContinuousPosition((hpfFreq + hpfFreqFine)/3)`;
  para 60 y 106, `setPosition()` como hasta ahora. El reparto escalón + fracción hace que los
  cuatro anclajes medidos sigan cayendo exactamente donde caían.
- [x] **F3.** UI (`WebUI/ui-sliders.js`): con `getCompiledTargetModel() === 0` el mando de HPF ya no
  cuantiza a 1/3; parte el recorrido en escalón y fracción y manda los dos parámetros. En 106/60
  conserva los cuatro ticks de siempre.
- [x] **F4.** Test `Juno HPF continuo J6`:
  - anclajes 38,6 / **405,62** / **537,26** / 1394,2 Hz (tolerancia 1,5 Hz);
  - barrido de 0 a 1 en pasos de 0,01: monótono, salto máximo **45,55 Hz** frente al límite de
    123,24 Hz (1/11 del recorrido) — con el mando conmutado el salto en cada frontera sería de
    cientos de Hz, así que el test distingue de verdad escalón de continuo;
  - el 60 y el 106 dan **exactamente** la misma frecuencia con `hpfFreqFine` a 0 y a 0,7, y el 6
    pasa de 537,26 a 1183,2 Hz con la misma fracción.
- **Gate F**: las 18 filas de la línea base quedan idénticas (el 106 y el 60 no cambian, y las
  filas del 6 usan `hpfFreqFine = 0`). La resolución nueva la cubre el test, no el banco: el rig
  no tiene escenario con fracción distinta de cero.
- **Pendiente**: el CSV del banco y el importador de presets no exportan `hpfFreqFine` (el banco
  es todo de 106, donde no aplica); si algún día hay banco del 6, hay que añadir la columna.
- **No verificado**: no he abierto la UI WebView para mirar el mando en un build J6.

### 18.8 Fase G — Coro, arpegiador, UI y cola

- [x] **G1 (F9)** El coro leía `chorusFilterCutoff` dentro de `prepare()` (el borde de las líneas BBD),
  y la calibración llega **después** de `prepareToPlay`, así que las líneas se quedaban con 9661 Hz.
  Nuevo `ChorusBBD::setFilterCutoff()`, que re-inicializa las dos líneas solo si el valor cambia, y
  `JunoEngine::setCalibrationSettings()` lo aplica al cargar la calibración (hilo de mensajes; la
  re-inicialización reasigna buffers y no es RT-safe). Sin tocar `chorusLfoRate`/`chorusBothRate`,
  como pedía el plan. Test `Juno chorus calibration`.
- [x] **G2 (F10)** `modelChorus` y `modelPoly` dejan de leerse del APVTS en los builds de modelo fijo:
  se derivan de `JUNO_TARGET_MODEL` con `abd::model::kBuildModelIndex` (`ArpModelGate.h`), que traduce
  la numeración del build (0 SuperSix / 1 J106 / 2 J60 / 3 J6) a la de los parámetros `modelX`
  (0 J6 / 1 J60 / 2 J106). En el Super Six sigue mandando el parámetro, porque allí el modelo se
  cambia en caliente. Motivo real: un preset guardado desde el híbrido con `modelPoly = 0` cargado
  en un build 106 estaba usando las tablas de calibración del **J6** (`getValueForModel`).
  **UI cerrada**: `ui-modals.js` deshabilita los `<select>` de `model*` al abrir los ajustes cuando
  el build no es el Super Six (`lockFixedModelSelects()`), con el tooltip "Fijado por el build".
- [x] **G3 (F11)** El build 106 no tiene arpegiador, pero solo lo apagaba si el preset traía
  `modelArp = 2`: el macro `GET_MODEL_ARP()` devolvía **-1**, y el motor compara con **2**, así que un
  preset con 0 o 1 lo encendía. Ahora `abd::model::arpAllowed(targetModel, modelArp)` mira el modelo
  de destino y el parámetro, y el macro del build 106 devuelve 2. Test `Juno arp model gate`.
- [x] **G5 (F13)** `memoryProtect`: el editor nativo ya lo respetaba al escribir en un slot, pero la
  WebUI guardaba en librería sin mirarlo. Ahora `PresetManager::saveCurrentPresetFromState()` devuelve
  `MEMORY PROTECTED` si está activo (y el flujo de la WebUI ya muestra el error). El botón PROTECT
  no aparece en el build J6, que no tiene memory protect. `sustainPedalInvert` era una calibración
  duplicada y muerta (el parámetro vivo es `sustainInverted`): se ha quitado del registro; los
  archivos de calibración viejos siguen cargando igual porque `load()` solo lee las claves que
  conoce.
- [x] **G6 (F5/F6)** `applyNoiseFloor()` estaba **al final** de la cadena, después del volumen maestro
  y del saturador de salida: el siseo no escalaba con el volumen ni pasaba por la saturación, que es
  justo lo que hace el amplificador de salida del hardware. Ahora va después del coro y antes de
  `processMasterEffects()`.
  - **Consecuencia medida**: las **18 filas** de la línea base se han movido un poco (rms ≤ 0,02 %,
    `centroid` hasta 2 %, y el `zcr` de `1,pwm_env` un 7 %, que es la métrica más sensible al ruido de
    suelo). No es una regresión: es el orden correcto, y el banco lo detectó como debía. Línea base
    re-grabada a propósito.
- [x] **G7 (F12)** `midiChannel` filtra de verdad: `abd::midi::acceptsChannel()` (`MidiChannelFilter.h`)
  se aplica a **todos** los mensajes al principio del bucle de `processBlock`, antes de notas, CC,
  pitch bend y aftertouch. `0` = OMNI y los mensajes sin canal (SysEx) pasan siempre. Test
  `Juno midi channel filter`.
- [x] **G4 (J8)** Las etiquetas del mando MODE estaban cruzadas: `index.html` ponía
  `UP / DN / U/D` y el motor define 0=Up, 1=Up/Down, 2=Down, o sea que el centro (1) decía "DN"
  siendo Up/Down y la derecha (2) decía "U/D" siendo Down. Corregido a `UP / U/D / DN`.
- [x] **HOLD**, en el `ArpeggiatorJuno` **compartido** (no una copia local): campo `mHold`,
  `SetHold()`, y separación entre teclas latcheadas (`mHeldCount`) y teclas pulsadas de verdad
  (`mPhysDown`). Con HOLD activo el `NoteOff` no quita la nota; la primera tecla de un acorde
  nuevo (cuando no hay ninguna pulsada) sustituye al latch, y soltar HOLD sin teclas lo limpia.
  Parámetro nuevo `arpHold` (se guarda en presets), aplicado en `updateArpFromParams()`, y botón
  **HOLD** con su LED en el panel del arp.
  - **Nota**: esto toca `ABDShared/Code/SynthCore/ArpeggiatorJuno.h`, que 18.10 marcaba como
    "solo ficheros nuevos"; G4 pedía explícitamente el campo en el motor compartido y aquí tiene
    consumidor, así que se hizo así y queda anotado.
- **Gate G**: completo. G1/G2/G3/G5/G6/G7 con test y banco en verde, y G4 con test `Juno arp hold`
  (latch, acorde nuevo, modos 0/1/2).
  - **Los tres builds compilan y pasan la suite**: `build_j106` (J106), `build_j60` (J60) y
    `build_j6` (J6), cada uno con plugin + `JunoUnitTests`, **18 filas comparadas, 0 fallos,
    `RUN_EXIT=0`** en los tres. El banco es válido en los tres porque `COMPILING_JUNO*` está
    acotado al target del plugin (`CMakeLists.txt:337-345`) y el binario de tests compila siempre
    las macros híbridas, así que puede renderizar los tres modelos en cualquier build.
- **Fuera de plan, pero bloqueaba compilar**: el árbol de trabajo traía un cambio a medias en
  `PluginProcessor.cpp` (un `setCurrentProgram` asíncrono que escribía en
  `pendingProgramIndex` / `programChangePending`, ya inexistentes en la cabecera, y un
  `getCurrentProgram()` **duplicado**, error C2084). El plugin no compilaba en ningún build. Se
  restauró el comportamiento de HEAD (`loadPreset(index)` + un solo getter); el estado final es el
  que compila y pasa los tests.
- **No verificado**: el filtrado de canal no se ha probado con MIDI real; la re-inicialización del
  coro no se ha escuchado; el botón PROTECT y los `<select>` de modelo no se han mirado en un build
  J6/60; los cambios de G2 solo se ejercitan en builds fijos, y aquí se han compilado en el 106.

### 18.9 Fase H — Cierre documental · [HECHO]

- [x] **H1.** `CALIBRATION_PARAMETERS.md` al día: fuera la fila de `sustainPedalInvert` (duplicaba
  `sustainInverted` y no lo leía nadie), anotados `dcoLfoShuntK`/`dcoLfoMaxSemitones` como
  **solo-106** (ahora sí se leen), y aclarado que `portamentoRateST` no es una calibración sino un
  campo derivado (`ProcessorState.cpp:288`). Anexo con los cambios del sprint.
- [x] **H2.** Añadido a los dos informes un **§9 "Estado de los [A CONFIRMAR]"**: cada punto con lo
  que pasó en el sprint y su estado real. Cerrados con medida o test: N1, N2, F3, F4, F9, F10, F11,
  F13, J3. Siguen **abiertos** y sin maquillar: `kybdTracking` (~92 %), velocidad y delay del coro,
  resolución del DAC del ADSR, y en el 60/6 el ADSR y la resonancia del 60. El `vcaLevel` del 6
  queda **decidido como extra visible** (informe del 60/6 §3); no se oculta.
  `pwmMinDuty` ya no: es un clamp no operativo (N2 del informe del 106).
- [x] **H3.** Revisado `ABDShared/Contracts/roland_juno106_parameter_spec.json` y **no se ha tocado**:
  declara 37 parámetros y contiene 14, y son de otro sintetizador (`osc1Waveform`, `osc2Waveform`,
  `osc1Pitch`… el 106 tiene **un** DCO). Añadir PWM y HPF a ese esquema habría consolidado un
  contrato falso que comparten siete proyectos. Queda escrito en el §9 del informe del 106: hay que
  decidir entre reescribirlo con el APVTS como origen o retirarlo.
- [x] **H4.** `ABDShared/Docs/decisions/ADR-007-2026-perfil-lfo-j6-j60.md`: por qué el LFO del 6/60 es
  un perfil de datos y un solo LFO global, con las alternativas descartadas (motor nuevo, `LfoAnalog`,
  dejar el LFO por voz) y la evidencia.

---

### 18.10 Lo que este sprint NO toca

- **`vcfEnvRange`** (N5): funciona; el ×0,5 es documental.
- **La velocidad del coro** — *ya no*: se cerró después del sprint contra la rama activa de KR-106
  (0,514 / 0,842 / 7,85 Hz y centro 3,30 ms; §12 del informe del 60/6).
- **`adsrDacSteps`**: ya en 256 (8 bits) por la spec del 106; siguen pendientes la captura del escalonado y decidir el `0` en 6/60.
- **El tipo de `hpfFreq`**: prohibido por B3/F1.
- **Nada de `ABDShared` que no sea añadir fichero nuevo** hasta que haya consumidor: el HPF, el
  arpegiador y el perfil de coro los comparten siete proyectos.

---

### 18.11 Orden de commits

```
A0  feat(SynthCore): add JunoLfoProfile (J6/J60 circuit data)      [HECHO EN EL ÁRBOL]
G0  test: offline render harness + baseline (J106/J60/J6)      [HECHO EN EL ÁRBOL]
A   fix(dco): per-model PWM duty range and enable J6 sub/PWM         [HECHO EN EL ÁRBOL]
B   fix(pwm): 3-position mode, no inversion, state migration v2      [HECHO EN EL ÁRBOL]
C   fix(lfo): single global LFO + analog J6/J60 profile         [HECHO EN EL ÁRBOL]
D   fix(dco): single LFO depth application + per-model max semitones  [HECHO EN EL ÁRBOL]
E   fix(presets): denormalized-to-normalized on load              [HECHO EN EL ÁRBOL]
F   feat(hpf): continuous HPF for J6 without changing hpfFreq type     [HECHO EN EL ÁRBOL]
G1..G7  fixes coro / arp / UI / drift / noise / midi channel             [HECHO EN EL ÁRBOL]
H   docs: calibration reference, contracts, informative reports        [HECHO EN EL ÁRBOL]
```

El bloque es el **plan** de mensajes, no un historial: `git log --all` no tiene ninguno de esos
diez asuntos (el trabajo está repartido en otros commits y parte sigue sin commitear), así que
`[HECHO EN EL ÁRBOL]` solo afirma que la fase está hecha, no que exista ese commit. Cada commit
lleva su gate en el mensaje (qué se midió y qué se movió). Si un gate no se puede cerrar, no se
abre la fase siguiente: se deja la rama parada y se anota aquí.

---

### 18.12 Cierre posterior del coro (2026-11-13)

Fuera del sprint, con las referencias que llegaron después:

- **Coro**: `chorusLfoRate` 0,513 → **0,514**, `chorusLfoRateII` 0,78 → **0,842**,
  `chorusBothRate` 7,7 → **7,85**, `chorusDelayI` 3,20 → **3,30 ms**. Salen de la rama **activa** de
  KR-106 (`KR106Chorus.h:424-431`), no de su comentario de cabecera ni de su README, que se
  contradicen entre sí (§12 del informe del 60/6).
- **Línea base regenerada** (18 filas): el coro cambia de sonido en los tres modelos y las huellas
  viejas ya no valen. La razón queda anotada en `Tests/baseline/README.md`.
- **`lfoDelayMax` se mantiene global en 2,0 s** (14-nov-2026): se retiró del triple y queda un único
  registro. Es el recorrido de conversión que `JunoEngine` pasa a `JunoLFO::setDelayMax`, no la ley
  del 6/60: esa ley RC vive en `JunoLfoProfile`. El 2,0 es una elección documentada, no un dato: los
  manuales de Roland discrepan (usuario del 60 0–2 s, servicio del 60 0–1,5 s, servicio del 6
  0–2,5 s). Sin una medición propia no se crea un reparto por modelo. Sin efecto audible, sin
  re-grabar la línea base. Informe §12.5.
- **Sigue sin tocar `kybdTracking`** → necesita medida.

### 18.13 Fuentes externas evaluadas

- **KR-106 (Ultramaster)**: misma ascendencia que nuestro `ChorusBBD`; adoptados sus números de coro.
- **junox / junologue**: coro con los mismos números salvo I+II; LFO con rampa lineal (no RC);
  envolvente del 60 al doble de larga que el manual.
- **Manuales de Roland**: desmintieron que el PWM MODE de tres posiciones fuera solo del 106
  (18.3) y dieron los rangos del ENV y del LFO del 60.
- **UltraMaster Juno-6 (`juno 6/juno6-master`, 2000)**: el mismo equipo que KR-106, 24 años antes.
  Licencia de uso personal (no es GPL): no se reutiliza código, sólo se leen decisiones. Confirma la
  forma del PWM (tres estados, mismo LFO global con pulso que abre desde el 50 %, PWM-ENV = ADSR del
  VCF, tope de ciclo 94 %). Sus números no valen como dato: coro 0,55/1,5/10 Hz sobre 15 ms, LFO
  `0,0625+20·s^2,5`, delay dependiente de la frecuencia de muestreo, ADSR lineal, VCF de biquads.
  Informe §13. No resuelve ningún [A CONFIRMAR]. **Descartado como motor A/B** (informe §13.4): una
  diferencia solo diría que no coincidimos con un modelo de 2000, su licencia no permite distribuirlo
  y es una app GTK-1 con salida OSS, sin destino offline.
- **El binario original `juno6.patches` no entra como fixture.** No se copia a `Tests/fixtures/`
  ni se distribuye. El Gate 0 usa el fixture sintético propio `Tests/fixtures/Juno6.csv`
  (14 patches; ver `Tests/baseline/README.md`), que no deriva de él y no se distribuye; desde el
  15-nov-2026 se añaden los 56 patches reales del 60 como corpus de panel para el modelo 6 (ver el
  bullet siguiente). Las tres razones, con la fuente externa en
  `_RESOURCES/juno/juno 6/juno6-master/juno6-master/`:
  - **Aviso de no redistribución:** `juno6/juno_chorus.h:7-12` limita el uso a personal, prohíbe
    redistribuir «in any form» y vender. El binario queda fuera; el CSV no deriva de él ni hereda
    esa licencia.
  - **HPF de cuatro pasos:** `juno6/juno_patch.h:49` declara `hpf_frq`; `juno6.patches` solo
    contiene 0 / 0,125 / 0,25 / 0,375. Esos cuatro valores **no cubren** el HPF continuo del
    Juno-6 (J3, `INFORME_AUDITORIA_J60_J6.md` §4): el motor lo reparte en `hpfFreq` +
    `hpfFreqFine` (`Source/Core/Tests/RenderFingerprintTests.cpp:920-922`). Las posiciones
    intermedias las cubren los diez HPF del banco.
  - **Falta de nombres:** `juno6/juno_patch.h:25-63` no tiene campo `name`; `:65` fija 100 patches
    y `juno6/juno_patch.c:68`/`:99` los escriben y leen completos. El fixture actual usa `J6P ...`.
  El banco sintético actual es un conjunto curado de 14 patches: diez filas con HPF continuo, sub
  on/off y chorus off/I/II con sierra fija, y cuatro filas que ejercen PWM (LFO/MAN/ENV) y la onda
  de pulso. El mapeo completo y la decisión de render están en
  `Tests/baseline/README.md`. Para pruebas locales existe además `Juno6LocalPatchBenchTests`:
  solo lee el binario si `JUNO6_PATCHES_PATH` apunta a él, y deja el fichero y su baseline fuera del
  repo (`JUNO6_PATCHES_BASELINE` opcional); si la ruta falta, el test se omite. Arnés de las puertas
  de entorno (sin fichero, tamaño incorrecto, banco válido y volcado falso): `scripts/test_local_bank.py` (16-nov-2026);
  en CTest es `Juno6LocalBank`, que sin `JUNO6_PATCHES_PATH` sale `SKIP` + 0 y con volcado `ALL PASS`
  de sus tres escenarios (20-nov-2026).
  > **Nota (16-nov-2026):** el banco nació con «sierra fija y sin PWM» y hoy incluye cuatro filas
  > que ejercen PWM (LFO/MAN/ENV) y la onda de pulso; las diez filas de HPF/sub/chorus mantienen
  > esos ejes apagados por decisión de medida (`Tests/baseline/README.md`). El panel del Juno-6 sí
  > tiene Sub Oscillator Level y PWM de tres posiciones (ENV/MANUAL/LFO).

- **Tasas del coro II / I+II**: junox y FM-106 dan 0,863 / 9,75; KR-106 mide 0,842 / 7,85 en un J6.
  **No se cambian** (informe §12.4): la terna actual ya mezcla un 106 (I) con un J6 (II, I+II). El
  Gate 0 ya cubre II e I+II desde el 14-nov-2026 (24 filas, 21 comparaciones). Las tres tasas ya
  tienen entradas `_J6`/`_J60`/`_J106` y `ProcessorState` usa `getValueForModel`; el contrato está
  cubierto por la prueba `Juno chorus calibration`, con los defaults actuales intactos. Falta medir
  II e I+II en 106 y 60/6 reales y decidir si el 106 usa 0,863 / 9,75 desde sus entradas `_J106`.
- **Banco de fábrica del 60 (56 patches)**: montado como fixture de render (`Tests/fixtures/Juno60.csv`,
  GPL-3 de junox-master) y añadido al Gate 0 con línea base propia (`Tests/baseline/j60_patches_baseline.csv`).
  El mapeo de los 27 campos está decidido campo a campo en `INFORME_AUDITORIA_J60_J6.md` §11.4; no se
  importa en el producto. El banco principal se renderiza sólo en el modelo 60; el modelo 6 lo
  reutiliza como material real cross-model, no como un banco de fábrica del 6 (ver el bullet siguiente).
  **Decisión cerrada** (informe §11.4): fixture de render y no banco de presets, porque el CSV cubre
  26 de los 84 parámetros del layout. La guarda es doble: cada patch contra su huella y que los 56
  suenen distintos (hoy 56/56 por `zcr` y centroide).
- **Material real del 60 para el 6 (15-nov-2026)**: el Juno-6 no tiene memoria de patches, así que
  no existe un banco de fábrica nativo; el volcado `juno6.patches` sigue fuera por licencia. El
  corpus real del 60 se renderiza en el modelo 6 como valores de panel compartidos, no como patches
  del 6. El HPF del 60 (cuatro pasos) se adapta a la posición del mando continuo del 6
  (`hpfFreq = 0..3`, `hpfFreqFine = 0`); el banco sintético (14 patches, diez con HPF propio) conserva la
  cobertura del HPF continuo. Test `Juno6FromJ60PatchBenchTests`; baseline independiente
  `Tests/baseline/j6_from_j60_patches_baseline.csv`, 56 filas, tolerancias de los demás bancos.

### 18.14 Contrato de layout, banco local y guardas del banco (16-nov-2026) [HECHO]

- [x] **Contrato de 84 IDs cerrado**: `createLayout()` se extrajo de `PluginProcessor.cpp` a
  `Source/Core/ParameterLayout.h` (`JunoParameters::createLayout()`), y el plugin sigue
  construyendo su APVTS con esa misma función (`PluginProcessor.cpp:38,577-579`), así que no hay
  copia que pueda desviarse. `ParameterLayoutTests` fija los **84 IDs en orden**, contrasta los **27
  de patch** del 60 contra una lista literal que copia §11.4 (los 26 de la tabla más `hpfFreqFine`,
  sin parser de Markdown ni expansión por el orden esperado) y comprueba el cableado sobre la fuente
  de `PluginProcessor.cpp` **sin
  comentarios**: `createParameterLayout()` tiene que devolver `JunoParameters::createLayout()`,
  usarse de verdad y no puede haber ningún `addParameter(` fuera del layout.
- [x] **Guardas del banco de escenarios**: cada escenario se renderiza **dos veces** y las dos huellas
  tienen que coincidir bit a bit (determinismo ejecutado), y cada fila de escenario guarda en la
  línea base su banda de deriva (`drift_min`/`drift_max`, ±10 % sobre la deriva medida al
  generarla): 21 pares con banda y el más justo a 0,45 % de su borde. Un umbral global solo cazaba
  el escenario muerto; la banda caza la regresión parcial, que deja el escenario vivo pero movido.
  Las tolerancias de comparación quedan en un solo sitio (`kHalfPercentTolerance` /
  `kOnePercentTolerance` / `kTwoPercentTolerance`, suelos 0,001 y 1,0, techo de pico 1,2) y las usan
  por igual el banco de escenarios y los de patches. Los tres invariantes de huella
  (RMS audible, pico bajo el techo y centroide válido) viven en
  `expectSaneFingerprint`, compartido por ambos: solo el texto del pico
  cambia entre baterías. La comparación contra la línea base está en
  `expectFingerprintMatches` (misma escalera y mismos mensajes; solo los escenarios
  miden el impulso).
- [x] **Banco local del 6 con arnés**: `scripts/test_local_bank.py` recorre las puertas de entorno del
  banco opcional (`JUNO6_PATCHES_PATH`, 100 registros de 280 bytes) sin volcado real: sin fichero,
  tamaño incorrecto, banco válido con 100 huellas distintas y volcado de ceros. La forma rota está
  cubierta por `J6LocalDumpShapeTests`. Hoy la suite
  compara **406 filas** contra las seis líneas base.

### 18.15 Pendientes de la revisión del 16-nov-2026 [PENDIENTE]

Recogidos para que no se pierdan. Ordenados por valor. Estado de cada casilla: `[x]` hecho en el
árbol de trabajo; salvo que se diga lo contrario, «hecho» significa **en el índice** (`git
ls-files`), no en `HEAD`. Hoy las cinco piezas de 18.15.1 están en `HEAD`: los cuatro CSV entraron
en `ad023c7` y el manifiesto en `d8564a1` (los dos del 17-nov). `HEAD` ya trae el `buildVersion "9"`
del manifiesto y la fila 30 de `j106` en `177.778`; lo único que sigue staged es esa fila en
`j106_kr` (`182.222` → `177.778`), así que un clon limpio solo mide mal esa. El resto de pendientes
son mejoras con su motivo al lado.

- [x] **18.15.1 Trackear las cinco piezas de línea base**: `j106_patches_baseline.csv`,
  `j106_kr_patches_baseline.csv`, `j6_patches_baseline.csv`, `j6_from_j60_patches_baseline.csv` y
  `baseline_manifest.json` están versionadas en el índice del repo (`git ls-files --error-unmatch`)
  y también en `HEAD`: los cuatro CSV en `ad023c7` y el manifiesto en `d8564a1`, los dos del
  17-nov-2026, así que un clon limpio las tiene. Solo una difiere entre índice y `HEAD`:
  `j106_kr_patches_baseline.csv` (fila 30, `182.222` → `177.778`); el manifiesto de `HEAD` ya
  declara `buildVersion "9"` en las seis entradas y el `j106` de `HEAD` ya mide `177.778`. El
  worktree del manifiesto difiere del índice solo en EOL (CRLF), no en contenido. **HECHO
  18-nov-2026.**
- [ ] **18.15.2 Compilar y versionar la migración v4 de calibración**: `CalibrationMigration.h` y
  `CalibrationMigrationTests.cpp` están en el índice como material aún no versionado: `git
  ls-files --error-unmatch` los ve y `git status` los marca `A`, pero no existen en `HEAD`, así que
  un clon limpio todavía no los tiene. Es código que corre al arrancar con datos del usuario: un
  fallo ahí pierde calibración en silencio.
- [x] **18.15.3 Resolver `30,A47 Funky I`**: los dos fallos de audio (`j106` y `j106_kr`) medían
  `zcr` 177,778 contra 182,222 con RMS, pico y centroide al 0,05 %. La fila era obsoleta: la línea
  base conservaba la foto anterior al cambio de DAC 1024→256. Se actualizó en ambas líneas base
  con la medición determinista actual (`0.04243231, 0.07573362, 177.778, 2873.329`); el DSP no se
  tocó y la tolerancia general sigue en 2 %. Las dos filas están en el índice; `j106` ya coincide
  con `HEAD` (`177.778`) y falta el commit solo de `j106_kr`, que en `HEAD` sigue midiendo
  `182.222`. **HECHO 18-nov-2026.**
- [ ] **18.15.4 Procedencia en cada línea base**: anotar en el CSV o el manifiesto el build del motor
  y la fecha que registraron cada número. A47 se clasificó como fila obsoleta por el cambio de DAC,
  pero hoy solo hay `buildVersion` por línea base (el `"9"` que las seis entradas declaran y que
  `Tests/baseline/README.md` da por bueno): ninguna de las 406 filas dice de qué binario salió, ni
  con qué referente (DAC de 256 pasos) se midió. Sigue siendo la forma más barata de que el próximo
  rojo sea diagnosticable.
- [ ] **18.15.5 Tolerancia por métrica y `zcr` en cruces**: la tolerancia no es uniforme (0,5 % en
  RMS, 1 % en pico e impulso, 2 % en cruces y centroide; `kHalfPercentTolerance` /
  `kOnePercentTolerance` / `kTwoPercentTolerance`). El 2 % de `zcr` mezcla un recuento discreto y
  sensible a la fase con las métricas continuas: `zcr` en cuentas (±N cruces) y el resto por
  porcentaje quita la clase de falso positivo de A47 sin aflojar nivel ni espectro.
- [ ] **18.15.6 Guardado atómico y agrupado de `calibration.json`**: `setValue(notify=true)` guarda
  en cada cambio (`CalibrationSettings.cpp:339`) y `save()` escribe con `replaceWithText`
  (`:554`), que trunca en el sitio; un cierre a mitad deja el fichero corrupto y con él toda la
  calibración, que no se puede reconstruir. Temporal + rename y agrupar escrituras.
- [ ] **18.15.7 Contrato de rangos y defaults de los 84 IDs**: `ParameterLayoutTests` fija IDs y
  orden, pero no los rangos ni los defaults; un preset guarda valores y un cambio de rango los
  recorta en silencio. Fijarlos convierte «no tocar el layout» en «no romper presets».
- [ ] **18.15.8 Cobertura del banco sobre los 84 parámetros**: ninguna guarda dice qué parámetros no
  toca ninguna de las 406 filas; los que nunca salen del default son puntos ciegos donde una
  regresión no la ve nadie. Informe por ID y filas nuevas para los huecos.
- [ ] **18.15.9 Cableado del layout comprobado por el compilador**: los ~90 líneas de escáner de
  fuente existen solo porque `PluginProcessor.cpp` no enlaza en `JunoUnitTests` (arrastra UI);
  extraer la construcción del APVTS a una cabecera compartida elimina el escáner y el falso
  positivo de un literal que mencione `createParameterLayout()`.
- [ ] **18.15.10 Round-trip e independencia de todos los triples de calibración**: añadir un
  parámetro al registro no tiene test que demuestre que sus tres copias se guardan, se cargan y no
  se pisan. Añadir además informe de claves desconocidas y mapa de renombres para ids retirados.
- [ ] **18.15.11 `_modified`: separar fábrica de usuario en `calibration.json`**: sin esa lista, la
  herencia v4 ancla un valor de fábrica antiguo (p. ej. `sawMixAmp` 0,50 del J106) e impide que
  llegue el default nuevo; con ella las migraciones solo protegen ediciones reales.
- [ ] **18.15.12 No perder datos del usuario en calibración**: las tablas DAC/VCA/LFO importadas no
  se guardan (solo floats y `libraryPath`) y cambiar de perfil hace reset duro. Persistir tablas y
  guardar una foto por perfil (o confirmar el reset) protege trabajo que cuesta horas.
- [ ] **18.15.13 Bancos en procesos separados en CI**: los seis combos corren 406 filas con doble
  render en un solo proceso; separar cada banco permite paralelizar dentro del job y aísla un crash
  del resto del informe.
- [ ] **18.15.14 Fallo con desglose por tercios**: el motor ya calcula los tercios; imprimirlos en
  el mensaje de fallo dice si el desvío es global o de cola (release, coro) y reduce el triaje.
- [ ] **18.15.15 Contrato de parámetros generado desde el header**: las listas de 84 y 27 son copias
  a mano del header y de §11.4; un `scripts/param_contract.py --check` evita la desincronización, y
  una guarda de que ningún id del layout termina en `_J6`/`_J60`/`_J106` cierra la colisión con las
  copias de calibración.
- [ ] **18.15.16 Manifiesto de líneas base generable y verificable**: hoy se mantiene a mano; un
  `scripts/baseline_manifest.py --write/--check` (SHAs, filas y orden) impide que añadir una fila
  deje el manifiesto desincronizado hasta que reviente un banco.
- [ ] **18.15.17 Gate de CI contra bancos omitidos y deriva entre compiladores**: exigir los seis
  bancos con filas y `No reproducible ... ninguno` (un banco omitido aún podría pasar si los demás
  cuadran) y medir una pasada real en Linux: las tolerancias se calibraron con MSVC y si `zcr` o
  `centroid` difieren por compilador, el job Linux será inestable por diseño.
- [ ] **18.15.18 Comparar huellas nativo vs WASM (exploración)**: si el backend WASM compila el
  mismo motor, una fila dorada por modelo detectaría divergencias entre las dos rutas de audio;
  antes hay que confirmar qué comparten y con qué tolerancia.

### 18.16 Propuestas de la revisión del 17-nov-2026 [PENDIENTE]

Ordenadas por valor. Lo que ya está en §18.15 o en `brainstorm.md` se cita, no se repite: los
puntos del banco del 6 siguen en `brainstorm.md` (8, 10, 11, 12, 13); los puntos 2, 7 y 9 ya están
cerrados y no se duplican aquí.

- [ ] **18.16.1 Ficheros de test que faltan en HEAD**: `RenderFingerprintTests.cpp:17` incluye
  `BaselineCoverage.h`, que ya está en `HEAD`; en cambio `BaselineManifest.h` y los `.cpp` de
  `BaselineManifestTests`, `CalibrationMigrationTests`, `FactoryPresetIntegrityTests`,
  `ParameterLayoutTests`, `ParameterEffectTests` y `WebUiResourceTests` están en el índice pero
  todavía no en `HEAD`, y `Juno6SensitivityTests.cpp`/`RenderRig.h` siguen sin trackear. Un clon
  limpio del commit publicado aún no compila ni mide; falta commitear el bloque de tests. *Por qué
  primero:* todo lo demás (CI, gate, A47) mide sobre un árbol que HEAD no reproduce.
- [x] **18.16.2a Modo estricto de fixtures**: `JUNO_REQUIRE_FIXTURES=1` convierte cualquier skip
  en fallo, incluso con `JUNO_ALLOW_MISSING_FIXTURES=1`; lo cubren `FixturePolicyTests`,
  `scripts/check_strict_fixtures.py`, `verify_all_models.bat` y el workflow de CI. **HECHO
  18-nov-2026.**
- [ ] **18.16.2b Gate de clon limpio en CI**: un job que clone el propio commit en un directorio
  temporal, configure, compile y corra la suite con `JUNO_REQUIRE_FIXTURES=1`, exigiendo
  `No reproducible ... ninguno` y filas comparadas > 0. *Por qué:* es la única forma de que el fallo
  de 18.16.1 no vuelva; el job actual compila el árbol de trabajo, así que no distingue «trackeado»
  de «está en mi disco». Complementa 18.15.17, no lo sustituye.
- [ ] **18.16.3 Guardas de producto VST3**: (a) parsear cada `moduleinfo.json` con un parser
  estricto, (b) exigir CIDs distintos entre los cuatro productos, (c) rellenar los metadatos del
  bundle: hoy dice `"Vendor": "yourcompany"` con URL y E-Mail vacíos porque `juce_add_plugin` no
  recibe `COMPANY_NAME`/`COMPANY_EMAIL`/`COMPANY_WEBSITE`, y (d) opcional, pasar el `validator`
  oficial de Steinberg. *Por qué:* esta semana se arreglaron a mano dos bugs de esta familia (CID
  repetido `Abda`+`J106` y comas finales que ningún parser acepta) y ninguna guarda los habría
  cazado; es además lo primero que ve un usuario en su host.
- [ ] **18.16.4 Una sola versión**: `Source/Core/BuildVersion.h` dice `"9"`, `project(... VERSION
  0.0.1)` dice otra cosa y el `Version` del bundle sale de la segunda. *Por qué:* host, bundle y
  reportes dicen números distintos; derivar la versión de CMake desde ese header (o generarlo) y
  afirmarlo en un test lo cierra en una línea.
- [ ] **18.16.5 Higiene que rompe herramientas**: `Source/UI/WebUI/NUL` (0 bytes, de un `> nul` de
  cmd) hace fallar `rg` en cualquier búsqueda del árbol (`os error 1`); `b.log`, `s.log` y
  `Tests/capture/` no están ignorados. *Por qué:* cuesta minutos cada vez y rompe scripts de
  búsqueda y análisis.
- [ ] **18.16.6 El hook de formato nunca corre**: `.githooks/pre-commit` exige clang-format ≥18, no
  está instalado en la máquina, así que se commitea con `--no-verify`; y el comentario de
  `.github/workflows/ci.yml` («este repo no tiene .clang-format ni hooks de formato») es falso desde
  que ambos existen. *Por qué:* o se aplica el formato o se quita el gate; hoy es una regla que
  nadie cumple y un comentario que miente.
- [ ] **18.16.7 Tabla de artefactos en los dos sentidos**: pasar a `repo` los seis CSV ya
  versionados y añadir la comprobación inversa (todo fichero de `Tests/` trackeado está declarado).
  *Por qué:* la tabla es la «única fuente de verdad» (18.15.1 ya trackeó las líneas base) y hoy
  declara `local` material que viaja en el repo.
- [ ] **18.16.8 Presupuesto de CPU**: un banco con un patch por modelo a 1/4/6 voces que registre
  el factor de tiempo real y falle sólo con un margen amplio (o informe sin fallar). *Por qué:*
  ninguna guarda mide coste; una regresión de rendimiento no la ve nadie hasta que cruje en un
  host, y el proyecto presume de fidelidad en tiempo real.
- [ ] **18.16.9 `.gitattributes` para los CSV del gate**: `Tests/fixtures/*.csv` y
  `Tests/baseline/*.csv` en LF. Hoy el 106 va en CRLF y el 6 en LF, y cada `git add` de CSV avisa de
  la conversión. El `.gitattributes` actual documenta a propósito que se dejó mínimo: esto lo
  cambiaría, así que la normalización iría en un commit aislado por el ruido de EOL.
- [ ] **18.16.10 Documento único de productos**: nombre, `PLUGIN_CODE`, CIDs esperados, formatos y
  versión por producto en un solo sitio. *Por qué:* hoy está repartido entre `CMakeLists.txt`, los
  bundles y el historial, y es la referencia con la que se revisaría 18.16.3.

**Orden recomendado**: 18.16.1 → 18.16.2b → 18.15.4/5 (procedencia y tolerancia por
métrica) → 18.15.6 y 18.15.12 (no perder calibración del usuario) → 18.15.2 (migración v4
compilada) → 18.16.3 → 18.15.7/8 (rangos y cobertura de los 84 IDs) → 18.16.8/9/10.

### 18.17 Propuestas de verificación y CI del 17-nov-2026 (segunda pasada) [PENDIENTE]

Lo que ya está en §18.15, §18.16 o en `brainstorm.md` se cita, no se repite. Aquí entra solo lo
que no estaba en ninguno de los dos: gates que no miden valores (memoria, tiempo, entorno,
cobertura de la propia suite) y operativa de CI (qué se ve cuando algo falla).

**Ya cerrado desde que se escribieron esas listas** (no reabrir): `ctest` con las dos suites (T1),
filtro `--only=` en ambas (T3), test «el parámetro hace algo» (T7) y las cinco piezas de línea base
trackeadas (18.15.1). La migración v4 **compila** (`CalibrationMigrationTests.obj` en el build) y su
test **corre** («Calibration profile migration», `CMakeLists.txt:435`), pero **18.15.2 no está
cerrada**: el `.h` y su test siguen solo en el índice, sin commitear, y un clon de `HEAD` no los
tiene. Ese `git add` es el mismo que mantiene vivo 18.16.1 (`ParameterLayoutTests.cpp`,
`CalibrationMigrationTests.cpp`, `ParameterEffectTests.cpp`, `WebUiResourceTests.cpp`,
`FactoryPresetIntegrityTests.cpp` y `ParameterLayout.h`); `BaselineManifest.h` y
`BaselineManifestTests.cpp` ya están en `HEAD`.

| # | Propuesta | Por qué merece la pena | Valor | Coste |
|---|---|---|---|---|
| 18.17.1 | Sanitizers en CI: ASan+UBSan en Linux sobre `JunoUnitTests` y `ABDShared_SynthCore_Tests`; TSan aparte para la frontera audio/mensajes | Hoy la CI solo compara números: un buffer fuera de rango, un `memcpy` con tamaño calculado o una carrera entre `prepareToPlay` y `setCalibrationSettings` sale verde hasta que crashea en un host. Es la única puerta que mide memoria y no valores | alto | medio |
| 18.17.2 | Fuzzing de los importadores (CSV, TAL, SysEx, `.pjunoxl`, estado del plugin) con corpus de los fixtures del repo | Son la superficie que toca datos de usuario y ya se endurecieron a mano (`StrictCsv`, `PresetValueMapping`); el fuzz encuentra los casos que nadie cura y convierte «peta al importar» en un bug de diez líneas | alto | medio |
| 18.17.3 | Gate «la suite registrada es la que corrió»: manifiesto de `UnitTest` esperados y mínimo de checks por test | Con `--only`, con `#if JUNO_TARGET_MODEL` y con tests que se omiten sin fixtures, un test puede desaparecer sin que el verde lo note. Protege todo lo demás y cuesta un fichero | alto | bajo |
| 18.17.4 | Entorno de test hermético: `HOME`/`APPDATA`/`TEMP` a un directorio propio, y fallo si algo se lee o escribe fuera | `CalibrationSettings.cpp:426` escribe en el perfil del usuario: un test que dependa de eso mide la máquina, no el código, y en CI puede pasar por casualidad del runner | alto | bajo |
| 18.17.5 | Resumen del run en `$GITHUB_STEP_SUMMARY`: cobertura, filas comparadas, fallos y tiempos | La suite deja miles de líneas por modelo y hoy cada rojo se triaga bajando un log; el bloque de cobertura ya se imprime, solo hay que copiarlo al summary | medio-alto | mínimo |
| 18.17.6 | Toolchain registrado y pin de imágenes; línea base atada a compilador e imagen | `windows-latest` cambia de MSVC sin avisar y `zcr`/`centroid` derivan; sin registrar compilador e imagen, un rojo de <1 % es indistinguible de una regresión. Complemento de 18.15.4 y 18.15.17 | medio-alto | bajo |
| 18.17.7 | Presupuesto de tiempo por test y por suite, publicado y con umbral amplio | La suite completa son 167 s en un modelo y crece; un banco que se vuelve O(n²) o un render largo añadido sin querer solo se nota cuando el job toca el timeout de 60 min | medio | bajo |
| 18.17.8 | Validación de esquema de fixtures, líneas base y manifiesto *antes* de correr la suite | Un CSV con una columna desordenada produce hoy cientos de checks rojos; un validador (`StrictCsv` + JSON Schema del manifiesto) da un error único y señalable sin gastar la suite | medio | medio |
| 18.17.9 | Paridad Linux↔Windows como informe de deltas por fila, no como gate | Ya se compila en los dos y nunca se comparan las huellas: un CSV de deltas dice si las tolerancias son portables antes de que el job Linux se vuelva inestable por diseño (18.15.17) | medio | medio |
| 18.17.10 | Artefacto de audio del caso que falla: 1,5 s de WAV más los parámetros de la fila | Un fallo de huella sin poder oírlo cuesta horas; el rig ya renderiza, solo falta escribir el WAV cuando la fila no cuadra | medio | bajo |
| 18.17.11 | Crash dumps en Windows (WER local dumps más upload) | Un crash hoy es «exit 1» sin pila; T16 cubre el log mudo de `CL.exe`, no el crash del proceso de test | medio | bajo |
| 18.17.12 | Sharding de la suite con el filtro ya existente (`--only`/`--shard`) en el matrix | 167 s × 6 combinaciones: partir por familia paraleliza sin tocar el código de los tests, y el filtro está desde el 17-nov | medio-bajo | bajo |

**Menores, si se toca esa zona**: imprimir `BUILD_MODEL=` al arrancar y exigirlo en cada leg del
matrix (una línea que demuestra que esa fila compiló su `JUNO_TARGET_MODEL` y no la vecina), y un
script corto que fije el contrato del runner (0/1/2, `--only` con y sin valor, y que `ctest` sin
argumentos siga corriendo todo).

**Orden recomendado**: 18.17.3 y 18.17.4 primero (baratos y hacen creíble todo lo demás) →
18.17.5/18.17.6 (triaje) → 18.17.1 y 18.17.2 (los que encuentran defectos nuevos) → 18.17.7 a
18.17.12.

### 18.18 Propuestas de verificación y CI del 17-nov-2026 (tercera pasada) [PENDIENTE]

Solo entra lo que no está en §18.15, §18.16, §18.17 ni en `brainstorm.md`. Cada punto lleva la
medida que lo motiva, hecha hoy sobre el árbol.

| # | Propuesta | Por qué merece la pena | Valor | Coste |
|---|---|---|---|---|
| 18.18.1 | **CI compila un SynthCore que el proyecto no enlaza**: clonar también el canónico `ajabadia/ABDShared` a `ABDShared/`, con pin propio, y fallar si el configure imprime «`ABDShared: Using legacy sibling`» | `ci.yml` solo clona `ABDSharedCode` al SHA `e6d8be8`, y `CMakeLists.txt:62` prefiere `../ABDShared/Code` (hoy `ajabadia/ABDShared` en `eea8b2d`). Los dos árboles no son el mismo motor: difieren `EnvelopeAnalog.cpp`, `ADSREnvelope`, `LFO` y `ArpeggiatorJuno`, y el canónico trae tests que la CI nunca ejecuta (`GrooveArpeggiatorTests.inc` y el `EnvelopeAnalogTests.inc` con los checks de sustain). Todo verde de `shared-tests` mide otro SynthCore. Extiende T15, que solo hacía eco de la resolución en local | alto | medio |
| 18.18.2 | **`JUNO_TARGET_MODEL=0` (Super Six) en el matrix de `unit-tests`** | El default de `CMakeLists.txt:16` es 0, y la matriz solo cubre 1/2/3: el build que sale de un `cmake -S . -B build` sin flags no se compila ni se prueba nunca en CI. Además es el único donde el modelo cambia en caliente (G2), así que hoy no hay ninguna puerta sobre esa ruta | alto | mínimo |
| 18.18.3 | **Invariancia por tamaño de bloque y equivalencia de las dos rutas de audio**: el mismo escenario a 32/64/512/2048 samples por bloque, y el mismo patch por `AudioProcessor::processBlock` contra el rig offline | El rig está clavado en `kBlock = 512` (`RenderFingerprintTests.cpp:95,108,157-164`) y ningún test toca `processBlock` (solo el doble de `MidiLearnTests`). La Fase D (18.5) fue exactamente eso: el rig llamaba a `JunoEngine` sin pasar por `ProcessorState` y el vibrato salió mal en 18 filas. Caza LFO/smoothing escalados por bloque y código que vive en una sola de las dos rutas | alto | bajo-medio |
| 18.18.4 | **Un job `Debug`** (Linux, un modelo; MSVC `_ITERATOR_DEBUG_LEVEL=2` si se añade Windows) y, con él, **presupuesto de `jassert`** en las fronteras | Las tres líneas de configure son `Release`: los asserts de JUCE, los chequeos de iteradores y las rutas `JUCE_DEBUG` no se ejecutan nunca. Complemento imprescindible: hoy `Source/` tiene **4** `jassert`, así que el job solo tiene dientes si antes se ponen asserts donde están los invariantes (frontera RT, layout de 84 IDs, tamaños de bloque). No sustituye a los sanitizers (18.17.1): mide precondiciones, no memoria | alto | bajo |
| 18.18.5 | **Idempotencia de las migraciones y estados históricos como fixture**: aplicar la migración dos veces da lo mismo que una, y cargar un estado real de v1/v2/v3 commiteado debe renderizar igual que el mismo patch cargado a mano | El preámbulo del Sprint 18 ya avisa: `setStateInformation` restaura sin mirar `Session.version`. B3 invirtió un enum y E1 arregló una carga silenciosa; una migración que se aplica dos veces (el remapeo 0↔1 se deshace) es el fallo clásico y hoy solo se prueba con datos sintéticos, no con un proyecto guardado de verdad. 18.15.2 es «que compile», esto es «que sea correcta» | alto | bajo-medio |
| 18.18.6 | **Suite en orden aleatorio y repetida**: `--shuffle=<semilla>` en las dos suites y `ctest --repeat until-fail:2` | Hay estado global de verdad (singleton de `CalibrationSettings`, modelo compilado, la clase de acumulador estático que C4 quitó del LFO). Un test que solo pasa en el orden de registro es un verde falso, y el sharding de 18.17.12 lo va a partir en trozos arbitrarios. Barato y previo a paralelizar | medio-alto | bajo |
| 18.18.7 | **Un runner local que replique el gate de CI, greps incluidos**: un `scripts/verify_local.py` (un modelo por defecto, `--all`) que haga configure+build+suite y aplique los mismos contratos de log que el job (`DRIFT,`, `DRIFT_BAND,`, filas comparadas, ausencia de `Linea base ausente`, `JUNO_REQUIRE_FIXTURES=1`), y que falle si `git status --porcelain` cambia durante la pasada | La verificación local de estos días fue build + ejecutar + leer códigos de salida: el CI exige además esas líneas, y un test que escriba en el repo (la familia de `b.log`/`NUL`) no lo nota nadie. T14 centraliza el configure en los `.bat`; esto replica las *aserciones*, que es lo que hace que «verde en mi máquina» signifique lo mismo | medio-alto | bajo |
| 18.18.8 | **Cabeceras autocontenidas**: un target que compile una TU por cabecera pública de `Source/Core` y `Source/Synth` (`#include` y nada más) | La higiene de includes del Sprint 8 se hizo a mano y no tiene guarda; una cabecera que solo compila por una inclusión transitiva se rompe en el consumidor, no aquí. Coste casi cero y falla en segundos | medio | bajo |
| 18.18.9 | **Soak de estado y memoria**: 20–30 min sintéticos con notas, cambios de preset y de modelo; RSS estable (±X %) y, al final, la huella del patch inicial idéntica a la del principio | La guarda de determinismo (18.14) renderiza dos veces seguidas: no ve una fuga lenta, ni la acumulación de denormales, ni un estático que crece. T9 mide alojamientos y T10 extremos puntuales; ninguno mide deriva en el tiempo | medio | medio |
| 18.18.10 | **Cambio de modelo en caliente en el Super Six**: cambiar `modelX` a mitad de nota y exigir sin NaN/Inf, pico acotado y que los 1,5 s siguientes coincidan con el render limpio del modelo nuevo | G2 se ejercita solo en builds fijos; el híbrido es el único sitio donde el modelo cambia en caliente y ahí `getValueForModel` decide calibración por bloque. Es la ruta con más estado compartido y hoy no tiene ninguna puerta | medio | bajo |
| 18.18.11 | **Determinismo frente al entorno**: un test que formatee y vuelva a parsear una huella bajo `LC_NUMERIC` de coma decimal, y una pata de CI con espacios y `ñ` en la ruta del workspace | Hoy no hay `setlocale` en el árbol, así que el riesgo es latente, no vivo: por eso va el último. Pero las líneas base son texto y la suite parsea texto, y este fallo aparece en la máquina de otro, no aquí | medio-bajo | bajo |

**Menores, si se toca esa zona**: subir el CSV de huellas *observadas* de cada run como artefacto
(el rojo se diagnostica diffando contra el de `main`, sin regenerar nada) e imprimir el tamaño de
bloque y el árbol compartido resuelto al arrancar la suite, para que el log diga qué se midió.

**Orden recomendado**: 18.18.2 (una fila de matrix) → 18.18.1 (decide qué mide todo lo demás) →
18.18.3 y 18.18.7 (baratos, y convierten el verde local en el verde de CI) → 18.18.4 y 18.18.6
(encuentran defectos nuevos) → 18.18.5 → 18.18.8 → 18.18.9/10/11.

### 18.19 Backlog consolidado del 17-nov-2026 [PENDIENTE]

Ideas que hasta hoy vivían solo en `brainstorm.md` o en ningún documento, con esfuerzo,
dependencia y valor esperado para que no se pierdan. **Ninguna está empezada.** Las que ya tienen
ficha no se repiten: §18.15–§18.18 y `brainstorm.md` 1–13 siguen siendo su sitio.

| # | Idea | Esfuerzo | Depende de | Valor esperado |
|---|---|---|---|---|
| 18.19.1 | Versionar `brainstorm.md` | mínimo | — | alto: hoy está sin trackear (`??`); un `git clean -fd` se lleva el backlog entero. En Windows `BRAINSTORM.MD` resuelve al mismo fichero, así que un `git add` cubre las dos grafías |
| 18.19.2 | Segunda pasada de `INFORME_AUDITORIA_J106.md` | bajo | decisión del autor (solo referencias / referencias + nota / anexo) | alto: 146 citas, 10 a código que ya no existe y 8 hallazgos cerrados con la prosa obsoleta; el del J60/J6 ya está corregido |
| 18.19.3 | `scripts/check_audit_refs.py --check` | bajo-medio | 18.19.2 | alto: las dos pasadas del J60/J6 se hicieron a mano (30 tokens de línea corregidos, 8 el último día) y el patrón se repite en cada auditoría. Resuelve cada `ruta:línea` contra el árbol y, con `--from-commit <sha>`, contra el commit auditado; falla si el fichero no existe o la línea se sale |
| 18.19.4 | Guarda del fade 40/60 del LFO **[HECHO EN EL ÁRBOL 17-nov; sin trackear: no está en el índice ni en `HEAD`]** | bajo | — | alto: `JunoLfoAnalogFadeGuardTests` fija la RC del perfil y que `analog.setDelay(0.0f)` siga antes de `nextSample()`. No reabrir |
| 18.19.5 | `impulse` en la huella de los bancos de patches (`brainstorm.md` 2) | medio | 18.19.11 | alto: el ADSR es lo único que aporta el 6 frente al corpus del 60 y hoy solo mueve el RMS |
| 18.19.6 | Invariantes de señal: HPF monótono, sub audible, coro I/II (`brainstorm.md` 7) **[HECHO: `Juno6SensitivityTests.cpp` en `HEAD`; 20/20 comprobaciones y 10/10 mutantes muertos, `hpf_fraccion_ignorada` incluido]** | bajo-medio | — | alto: no necesitan regenerar nada y sobreviven a cualquier regeneración; es la única red que no depende de números copiados |
| 18.19.7 | Columnas muertas del fixture (`octaveTranspose`, `volume`, `dcoRange`, `vcaLevel`) (`brainstorm.md` 8) | bajo | contrato literal (`brainstorm.md` 5, hecho) | medio: hoy el banco sintético no prueba 16'/8'/4' y dos columnas fingen cobertura |
| 18.19.8 | Banco local en ctest (`scripts/test_local_bank.py`) (`brainstorm.md` 9) **[HECHO: script, `add_test` y test en `HEAD`]** | bajo | ctest ya existe (T1, hecho) | medio: `Juno6LocalBank` pasa en sus dos modos (`SKIP`+0 sin `JUNO6_PATCHES_PATH`, `ALL PASS` de sus tres escenarios con un volcado de 28 000 bytes); es la barrera contra apuntar `JUNO6_PATCHES_PATH` a un volcado falso. `scripts/test_local_bank.py` y el `add_test` (`CMakeLists.txt:511`) están en el índice y en `HEAD` desde `0fd86be`; la CI ejecuta `ctest -L local-bank` en las filas J-6, así que ese verde también viaja al job |
| 18.19.9 | Cross-model 60↔6 sobre el mismo patch (`brainstorm.md` 10) | medio | líneas base del 60 y del 6 (hechas) | medio: alarma barata de un `getValueForModel` filtrándose donde no debe |
| 18.19.10 | Barrido aleatorio acotado con semilla fija (`brainstorm.md` 11) | medio | 18.19.16 (arnés de finitud) | medio: cubre combinaciones extremas (resonancia alta + `envAmount` alto + coro II) que los patches curados evitan |
| 18.19.11 | Regeneración asistida de líneas base con `--check` (`brainstorm.md` 12) | bajo | — | medio-alto: es el paso donde un cambio se cuela como «nueva verdad»; convierte el copiar-pegar en un diff revisable |
| 18.19.12 | Detalles menores del fixture (`brainstorm.md` 13) | bajo | 18.19.5 si se tocan envolventes | bajo: polaridad I, `vcaMode` G, ruido audible y ventana de 0,9 s para pads lentos |
| 18.19.13 | Salida JUnit/XML y código de salida con el número de fallos (T2) | medio | ctest (T1, hecho) | alto: hoy un fallo es «exit 1» entre miles de checks; con XML cada fallo es una anotación del PR |
| 18.19.14 | Contratos de cabecera para J6 y KR-106 (T4) | bajo | — | alto: el 60 valida sus 28 etiquetas y los otros dos no; `getFloatValue()` convierte basura en 0, así que una columna desordenada carga datos falsos sin protestar |
| 18.19.15 | Auditoría de tiempo real por motor (T9) | medio | — | medio-alto: el arpegiador ya cuenta alojamientos; extenderlo a LFO, ADSR, VCF, coro y cinta caza el pecado clásico de audio sin oír nada |
| 18.19.16 | Guardas de NaN/Inf y denormales con semilla fija (T10) | bajo | — | medio: barrido por los extremos (attack 0,001, curvas ±1, `timeScale` 0) con 10⁶ muestras y aserción de finitud |
| 18.19.17 | Property tests con semilla fija (T11) | medio | `--only=` (T3, hecho) | medio: monotonía de attack/decay, `|H| ≤ 1` del VCF en todo el barrido y round-trip de presets, sin flakiness |
| 18.19.18 | Invariantes por modelo en `JunoUnitTests` (T12) | bajo | 18.18.2 (fila del modelo 0 en la matrix) | medio: convierte las tres compilaciones de CI en cobertura de nombre de producto, routing y rangos |
| 18.19.19 | Golden hashes en vez de CSV grandes (T13) | medio | 18.17.9 (paridad Linux↔Windows) | medio: SHA-256 de los primeros N samples por caso; detecta deriva por compilador o `/arch` sin mantener megabytes |
| 18.19.20 | Un solo motor de configure+build en los scripts (T14) | medio | 18.18.7 (runner local) | medio: el esqueleto está copiado en seis `.bat`; con `--dry-run` se prueban los flujos en vez de clonarlos a mano |
| 18.19.21 | Caché de build en CI y captura del log cuando `CL.exe` sale 1 sin diagnóstico (T16) | bajo | — | medio: ~20 min por runner y tres modelos; el fallo mudo con `--parallel` ya apareció dos veces |
| 18.19.22 | Cobertura acotada y mutación limitada a `EnvelopeAnalog`/`LfoAnalog` (T18) | alto | suite rápida (`--only=`) | medio-bajo: dirige el esfuerzo donde ya se vio que un cambio numérico se cuela o revienta tres checks a la vez |
| 18.19.23 | Smoke de arranque automatizado de los Standalone (T19) | medio | pipeline CDP actual | medio-bajo: cierra el hueco entre «compila» y «arranca»; hoy la prueba de humo de los dos binarios es manual |
| 18.19.24 | Presupuesto de warnings en CI (T20) | bajo | — | medio-alto: 11 warnings en el build limpio de `build_j60` (5 `C4100`, 4 `C4244`, 1 `C4456`, 1 `C4458`); sin contador que falle al subir, la limpieza se deshace en dos semanas |

*Ya tienen sitio o están hechos (no reabrir)*: T1 y T3 (ctest y `--only=`, 17-nov), T5 ≈ 18.15.4,
T6 ≈ 18.15.5, T7 (`ParameterEffectTests`), T8 = 18.16.3, T15 = 18.18.1, T17 = 18.19.11.
Tanto 18.19.8 como 18.19.6 están **en `HEAD`**: `Juno6SensitivityTests.cpp` (`CMakeLists.txt:428`,
20 comprobaciones), el `add_test Juno6LocalBank` (`CMakeLists.txt:511`) y
`scripts/test_local_bank.py` están en el índice y en `HEAD` desde `0fd86be`; la CI ejecuta `ctest -L local-bank`
en las filas J-6, así que ese verde también viaja al job.

**Orden recomendado**: 18.19.1 (un minuto) → 18.19.2 y 18.19.3 (que el informe deje de mentir y no
pueda volver a hacerlo) → 18.19.11 (hace revisable todo lo demás) → 18.19.5 → 18.19.7 → 18.19.9/10/12
→ el resto de T por valor (18.19.13, 18.19.14,
18.19.21, 18.19.16).

### 18.20 Inventario de referencias heredadas del DeepMind 12 [PENDIENTE]

El 6/60 comparte motores con otros proyectos de la suite vía `ABDShared/Code/SynthCore`, y uno de
ellos viene de la especificación del DeepMind 12 (ADR-007). Este es el inventario de lo que hoy
puede meter esa referencia en el audio del Juno-6, con su neutralización y su guarda. Lo que no sale
de aquí no es herencia DM12 y no debe tratarse como tal.

| # | Pieza | Dónde entra | Qué trae del DM12 | Neutralización hoy | Guarda | Decisión abierta |
|---|---|---|---|---|---|---|
| 18.20.1 | `abd::synth::LfoAnalog` (`SynthCore/LfoAnalog.h`) | `JunoLFO.h:8,103` (miembro `analog`) | reparto 40/60 de la rampa de delay y su forma de onda | `JunoLFO.cpp:218` `setDelay(0.0f)`; `:35` `setShape(kTriangle)`; `:217` `setRate(profile.rateHz(...))` | `JunoLfoAnalogFadeGuardTests` (`ModelRoutingTests.cpp:2313-2451`): RC del perfil en cinco puntos y `setDelay(0.0f)` antes de `nextSample()` | Si la guarda se queda en vigilar `analog.setDelay(` o pasa a «ningún setter de fade con argumento distinto de 0 en la rama analógica»; ADR-007 sigue descartando `setDelayShape` |
| 18.20.2 | `LfoAnalog` fase y trigger | `JunoLFO.cpp:99` (`analog.trigger()`, sólo en MAN) | rearme de fase por flanco | AUTO deja el LFO libre; MAN rearma por tecla | `RenderFingerprintTests.cpp:1606-1621` (AUTO y MAN dan huellas distintas) | ninguna |
| 18.20.3 | `abd::synth::EnvelopeAnalog` | no se incluye en este repo: de `SynthCore/` sólo entran `LfoAnalog`, `JunoLfoProfile`, `JunoDcoLfoDepth` y `ArpeggiatorJuno` | motor de envolvente genérico de la suite | no aplica, no está en la cadena de audio | ninguna | Si alguna vez se conecta al 6/60, decidir si su envolvente es la del 6 (RC más cuantización DAC) o heredada; hoy no hay evidencia de que sea DM12 |

**No son herencia DM12** (para que nadie los meta en el inventario): `JunoLfoProfile` (ley del
circuito del 6/60), `JunoDcoLfoDepth` (tabla medida del 6) y `ArpeggiatorJuno` (arpegiador del 60/6).
Los tres viven en `SynthCore` por la regla de promoción de ABDShared, no por venir del DM12.

### 18.21 Plan de cobertura de panel del J6 y matriz de sensibilidad [PARCIAL: 10 filas cubiertas]

Base: los controles del panel del 6 del informe §3 (`vcaLevel` es EXTRA del plugin y no cuenta como
control del panel), el fixture `Tests/fixtures/Juno6.csv` (14 filas, 28 columnas) y el contrato literal de
`Juno6PatchBenchTests`. **La matriz es de expectativas, no de números medidos**: su meta es que cada
control mueva al menos una métrica con signo conocido en un par de patches que sólo difieran en él,
que es la invariante de `brainstorm.md` 7 / 18.19.6.

Implementación: `Juno6SensitivityTests` (`Source/Core/Tests/Juno6SensitivityTests.cpp`), con el rig
compartido en `Source/Core/Tests/RenderRig.h`. El libro de cobertura y la auditoría de mutación
están en `Tests/fixtures/J6_SENSITIVITY_MATRIX.md`; las filas marcadas «cubierto» ya se ejecutan
y las pendientes siguen abiertas.

**Estado de las piezas cerradas:** modo estricto de fixtures, contrato literal, validación del
banco local, bandas de fracción y los cuatro patches PWM ya están hechos (18-nov-2026); el
`PARCIAL` del encabezado se refiere solo al libro de cobertura (10 cubiertas, 13 pendientes y 2 fuera del panel), no a esas cinco piezas.

**Cobertura hoy** (valores distintos en las 14 filas). `SENS_COVERAGE_RESUMEN` emite **10 cubiertas, 13 pendientes y 2 fuera del panel**: 8 de los 21 controles de panel, más `poly` y `clicks`, que no son barridos de un control.

| Control del panel | id / columna | En el fixture | Guarda que lo fija | Hueco |
|---|---|---|---|---|
| RANGE 16'/8'/4' | `dcoRange` / `octaveTranspose` | constante `2.0` y el mapper la ignora | `range`: f0 en cents (16'/8'/4') | el fixture no ejerce el mapeo (18.19.7) |
| SUB on/off y nivel | `subEnabled`, `sub` | 2 / 7 valores | contrato de sub on/off | — |
| PWM (anchura) | `dcoPwm` | `J6P 11`–`J6P 14`: 4 valores (0 / 0,30 / 0,45 / 0,60) | `kContract` | — |
| MODE PWM | `pwmMode` | 3 valores (0, 1, 2) | `kContract` (modo, profundidad, pulso y sierra por fila) | — |
| PULSE y SAW | `pulse`, `saw` | 2 / 2 valores | `kContract` | — |
| LFO RATE | `lfoRate` | 11 valores | huellas distintas y tasa del perfil | — |
| LFO DELAY | `lfoDelay` | 10 valores | `JunoLfoDelayCapTests` en el motor | el banco no mide el fade, sólo la huella |
| LFO AUTO/MAN | `lfoMode` / `lfoTrig` | constante `0` | `RenderFingerprintTests.cpp:1606-1621` | el fixture no ejerce MAN |
| LFO→DCO | `dcoLfo` | 8 valores | huellas | el banco no prueba profundidad por modelo (`JunoDcoLfoDepthTests` sí) |
| HPF escalón y fracción | `hpf` | 10 valores, 4 bandas | `kContract` (banda por fila) | — |
| VCF FREQ | `vcfFreq` | 12 valores | huellas | — |
| VCF RES | `vcfRes` | 7 valores | huellas | sin invariante de resonancia |
| VCF ENV ± | `vcfPolarity` | constante `0` | — | sin cobertura (18.19.12) |
| VCF ENV | `vcfEnv` | 7 valores | huellas | — |
| VCF LFO | `vcfLfo` | 8 valores | huellas | — |
| VCF KYBD | `vcfKey` | 7 valores | huellas | el rig usa siempre C4: sin escenario por nota |
| VCA ENV/GATE | `vcaMode` | constante `0` | — | sin cobertura |
| VCA LEVEL | `vcaLevel` | no está en el CSV | — | EXTRA del plugin, fuera del panel |
| ENV ATTACK | `attack` | 11 valores | `env_attack`: `attackRms` (RMS de ataque 10–40 ms) | decay, sustain y release siguen pendientes |
| CHORUS I/II | `chorus` | 3 valores | contrato de coro | sin métrica de anchura estéreo |
| NOISE | `noise` | 5 valores, todos ≤ 0,06 | — | nunca audible (18.19.12) |
| VOLUME | `volume` | constante `0.8` y el mapper la ignora | — | columna muerta (18.19.7) |
| OCTAVE TRANSPOSE | — | no existe parámetro | — | falta en el motor (informe §3) |

**Matriz de sensibilidad** (par de patches que sólo difieren en el control; la métrica debe moverse
como se dice, o el control está muerto para el banco):

Los umbrales de `vcfFreq` y `envAmount` no son estimaciones: salen de la tabla de corte de
`Tests/fixtures/VCF_CUTOFF_MAP.md`, derivada de `JunoVCF.cpp:78-146` y de la tabla DAC V4.

| Control | Métrica que debe moverse | Signo esperado | Estado |
|---|---|---|---|
| HPF | `centroid` | sube al subir el corte, monótono | cubierto: `hpf` (`J6_SENSITIVITY_MATRIX.md`) |
| SUB (nivel) | banda de 130,8 Hz (C3) y RMS | sube | cubierto: `sub`; la sonda nueva está en `RenderRig.h` |
| PWM (MAN) | `zcr` y `centroid` | sin signo fijo, pero distinto al 0 % y al 100 % | cubierto: `pwm` |
| MODE PWM | huella completa | L, M y E deben diferir entre sí | cubierto en el mapeo (`kContract`) y en audio (`pwm_mode`) |
| PULSE con PWM 0 | `zcr` y `centroid` | `zcr` sube con el pulso; signo del centroide pendiente (ver auditoría) | cubierto: `pulse` |
| LFO RATE | `zcr` y `centroid` en ventana de 1,5 s | la varianza crece con la tasa | a implementar |
| LFO DELAY | RMS de los primeros 100 ms | baja al subir el delay | cubierto en el motor, no en el banco |
| LFO→DCO | dispersión de `zcr` | crece | — |
| VCF FREQ | `centroid` | sube (tabla: 3,5 octavas de corte entre 0,25 y 0,75) | umbral en `VCF_CUTOFF_MAP.md` |
| VCF RES | `peak` | sube | a implementar |
| VCF ENV | `centroid` dentro del ataque | sube con ataque corto (tabla: +7 octavas con `envAmount` 0,5 desde 0,25) | umbral en `VCF_CUTOFF_MAP.md`; el render depende de `impulse` (18.19.5) |
| VCF KYBD | `zcr` | depende de la nota | falta escenario con nota distinta de C4 |
| VCA GATE frente a ENV | RMS de la cola | GATE no deja cola | — |
| ATTACK | `attackRms` (RMS 10–40 ms) | baja al subir el ataque | cubierto: `env_attack`; `impulse` no ordena (18.19.5) |
| DECAY, SUSTAIN, RELEASE | RMS de la cola | sube | a implementar |
| CHORUS I/II | energía y anchura | distinta en los tres modos | falta métrica estéreo |
| NOISE | RMS y `centroid` | suben | hoy el nivel máximo es 0,06 |
| RANGE 16'/8'/4' | f0 en cents | 440 Hz temperado y una octava exacta entre rangos | cubierto: `range`; el fixture no ejerce el mapeo (18.19.7) |

### 18.22 Decisiones abiertas y cerradas que tocan estas listas [PENDIENTE]

1. **Guarda del fade (18.19.4 y 18.20.1).** Implementada y en verde en el árbol; la decisión abierta
   es su alcance: hoy vigila que exista un único `analog.setDelay(` con argumento `0.0f` antes de
   `nextSample()`. Ampliarla a «ningún setter de fade de `LfoAnalog` con argumento distinto de 0»
   exige conocer la API completa de `LfoAnalog` en ABDShared, que no se versiona en este repo.
2. **`4.20` del VCF (`vcfFbScale`) — *COMPLETADA el 2026-11-22*: se elimina el mando y se queda el literal.** El mando fue eliminado (`CalibrationSettings.cpp`, `SynthParams.h`, `ParameterManager.h`, `ProcessorState.cpp`); `mFbScale` quedó como `static constexpr float mFbScale = 4.20f` en `JunoVCF.h` y se añadió test de migración en `CalibrationMigrationTests.cpp`.
   No está muerto, como dice el informe del 106: `JunoVCF.cpp:196` lo lee, `:209` lo sanea (≤ 0 → 4,20)
   y `:289-290` lo usa como pre-ganancia del saturador con división de vuelta
   (`OTASat(S·kFbScale·mDrive)/kFbScale`). El cociente anula la ganancia: el parámetro sólo mueve el codo
   de `OTASat` —lo que ya gobierna `vcfSaturation` vía `mDrive` (`:205`)— y nunca escala la
   realimentación `k` que prometen su nombre y su descripción (`CALIBRATION_PARAMETERS.md:166`).
   Se va el parámetro, no el número: aplicarlo «de verdad» exigiría inventar el comportamiento del
   BA662 (no hay medida del 4,20 en el repo, a diferencia de la tabla DAC) y con rango 1–10 sobre `k`
   el filtro se autooscila mucho antes de llegar arriba; además, a valores ≠ 4,20 el efecto que hoy da
   ya lo cubre `vcfSaturation`. Quitar el mando es **neutro en audio**: el literal se queda, no se
   regenera ninguna línea base y ningún `calibration.json` del árbol lo fija.
   Pasos (6 ficheros, sin compilar todavía):
   - `CalibrationSettings.cpp:191`: borrar el `regTriple`. Con eso desaparecen la fila de la tabla de
     calibración (la UI se genera con `getAllParams()`, `BridgeActions.cpp:58`) y la clave al siguiente
     guardado (`save()` recorre el registro).
   - `SynthParams.h:104`, `ParameterManager.h:174` y `ProcessorState.cpp:333`: quitar el campo, la copia
     y el id de la lista que los presets no deben pisar.
   - `JunoVCF.cpp:196` y `:207-209`: borrar la lectura y la guarda; `mFbScale` (`JunoVCF.h:278`) pasa a
     constante con el mismo 4,20, así que la cuenta de `:289-290` no cambia.
   - `CALIBRATION_PARAMETERS.md:166`: quitar la fila.
   - `INFORME_AUDITORIA_J106.md:112` y `brainstorm.md:188`: cambiar las dos afirmaciones opuestas
     («MUERTO» / «ya se aplica») por el hallazgo real, en la segunda pasada del informe (18.19.2).
   Test que lo cierra: `ParameterEffectTests` no sirve (barre los 84 IDs del APVTS y éste es de
   calibración). Es un test de migración: cargar un `calibration.json` con `vcfFbScale` y comprobar que
   `load()` lo ignora sin error y que no llega a `SynthParams`. `load()` recorre el registro
   (`CalibrationSettings.cpp:493-499`), así que el caso ya se cumple; el test lo fija y evita que un
   `regTriple` futuro lo reviva. Rastro que queda en ficheros viejos: una clave huérfana hasta el
   siguiente guardado, inocua.
   Si algún día se mide el BA662, el 4,20 vuelve como constante documentada con su medida, no como mando.
3. **Procedencia de las líneas base (18.15.4 y T5).** Falta decidir los campos (build del motor,
   fecha, compilador, hash del fixture, modelo), dónde viven —bloque `provenance` del
   `baseline_manifest.json` o cabecera de cada CSV— y si `Tests/fixtures/KR106_Presets.h`, hoy en el
   índice como `A`, se versiona como procedencia del banco KR o se deja fuera.

El libro de cobertura ya tiene diez filas cubiertas (HPF, sub, PWM MAN, MODE PWM, CHORUS, pulso,
RANGE, ENV ATTACK, polifonía y clics) en `Juno6SensitivityTests`; quedan 13 pendientes y 2 fuera
del panel, y el resto del inventario y las demás ideas siguen sin ejecutar (la 2 está decidida y sus
pasos listados).

### 18.23 Propuestas de documentación del 18-nov-2026 (citas, erratas y coherencia) [PENDIENTE]

Lo hecho no se reabre: `scripts/check_report_citations.py` verifica las 277 citas de los dos
informes —141 con símbolo comprobado, 10 aceptadas con aserción, 37 históricas, 46 externas y 43
avisos— y en esa pasada aparecieron y se corrigieron dos citas más (`ui-sliders.js` y
`ModelRoutingTests.cpp`). Sigue pendiente la segunda pasada de prosa y hallazgos de §18.19.2 y el
`--from-commit` de §18.19.3. **Ninguna de las propuestas de esta sección está empezada.**

| # | Propuesta | Por qué merece la pena | Valor | Coste |
|---|---|---|---|---|
| 18.23.1 | **Commit auditado en la cabecera**: añadir `**Commit auditado:** <sha>` y `**Última revisión:**` junto al `**Fecha:**` de los dos informes; el verificador lo imprime y, con `--from-commit`, comprueba contra él | Las dos cabeceras dicen 2026-11-12 y no dicen sobre qué árbol. Con el worktree en movimiento, «la cita era válida» no se puede reproducir ni fechar: es la diferencia entre un informe y una foto sin fecha. Una línea por informe | alto | mínimo |
| 18.23.2 | **El verificador en CI** (job sin compilar: Python y el árbol) con el resumen como artefacto | Hoy el guardián corre solo si alguien se acuerda; un job de segundos es lo que impide que las citas vuelvan a envejecer entre auditorías. Es el complemento natural de §18.19.3, que solo pedía el script | alto | bajo |
| 18.23.3 | **Citas históricas ancladas a commit**: `JunoVoice.cpp:235 @ d8564a1` en vez de un número suelto con *(histórico)* | Hay 37 citas históricas y su línea solo significa algo contra el blob de aquel día; hoy «histórico» es un salvoconducto que nadie puede verificar. Con el ancla, el verificador puede hacer `git show <sha>:<ruta>` y exigir el símbolo en esa versión | alto | bajo-medio |
| 18.23.4 | **Resolver los `docs/*.md` citados y ausentes**: `ADSR_SPEC.md`, `DSP_ARCHITECTURE.md` y `CHORUS_SPEC.md` (5 citas entre los dos informes) | `docs/` solo contiene imágenes y zips: las tres referencias no se pueden leer y hoy están exentas por nombre exacto en el verificador. O se recuperan (historial/ABDShared, con commit) o las 5 citas apuntan a la fuente real; mientras tanto, el informe cita un documento que no existe | alto | bajo |
| 18.23.5 | **Citas externas ancladas a versión**: `KR106Chorus.h @ <sha>`, `ABDShared @ eea8b2d`, junox `@ <commit>`; y que una exención caduque si ese nombre aparece en el repo | Son 46 citas (38 en el informe del 60/6): la mitad de lo que ese informe afirma se apoya en código que no viaja con el repo y que hoy puede ser cualquier checkout. Anclar la versión las hace reproducibles; la caducidad evita que una exención tape un fichero renombrado | alto | medio |
| 18.23.6 | **Cerrar los 43 avisos**: que cada cita nombre su símbolo entre paréntesis, o enseñar al verificador el alcance (la función que contiene el rango) | Son las citas que la guarda no protege (16 en el 106, 27 en el 60/6): el diagrama de §1.2 y las filas donde el id del APVTS no es el campo (`unisonWidth`/`unisonStereoWidth`). Un 15 % de citas sin comprobar es el hueco por donde se escapará el próximo desfase | alto | medio |
| 18.23.7 | **Pasar el verificador al resto de documentos**: `roadmap.md` (43 citas), `brainstorm.md` (20), `Tests/baseline/README.md` (2) y `CALIBRATION_PARAMETERS.md` (1) | Nunca se han comprobado y son los documentos con los que se decide; el roadmap cita 43 líneas que nadie ha revisado desde que se escribieron. Triar el resultado y arreglar lo que falle es la mitad del trabajo de §18.19.2 | alto | bajo |
| 18.23.8 | **Glosario id APVTS ↔ campo ↔ etiqueta** y **convención de cita** (ruta completa desde la raíz, símbolo en el mismo paréntesis, rangos solo para bloques, `@sha` para histórico) | Esta sesión necesitó 10 citas aceptadas porque el nombre del informe no es el identificador del código (`vcfEnvRange`→`envRange`, `unisonWidth`→`unisonStereoWidth`), y un nombre suelto (`TalImporter.cpp`) resultó ambiguo entre dos ficheros. El glosario y la regla eliminan las dos clases de ruido, y el verificador puede exigirlas | alto | bajo-medio |
| 18.23.9 | **Coherencia numérica y de citas entre informes**: una tabla única por magnitud (tasas del coro, retardos, 84 parámetros, curva de velocidad) y una cita canónica por bloque, con el otro informe remitiendo a ella | Los dos informes describen el mismo coro con 7,7 Hz (106) frente a 7,85/8,00 Hz (60/6 y `ANALISIS_KR106.md`), 0,513 frente a 0,514 Hz y 3,30 frente a 3,0 ms; y citan el mismo código con rangos distintos (`JunoVoice.cpp:505-514` frente a `:504-519`). Nada de eso se detecta hoy: el verificador valida cada cita por separado | alto | medio |
| 18.23.10 | **Registro de erratas por informe**: apéndice «Correcciones de esta revisión» con fecha, cita o afirmación anterior, la nueva y el motivo | Esta semana se reescribieron unas 80 citas sin dejar rastro: un lector no puede distinguir lo corregido de lo que siempre se dijo, y la próxima revisión repetirá el debate. Es un apéndice corto y hace revisable cada diff del informe | medio-alto | bajo |
| 18.23.11 | **Modo `--fix` en el verificador**: al fallar una cita, buscar el símbolo en el fichero y proponer la línea o rango candidato como diff | Las ~80 correcciones de esta semana se hicieron a mano, una por una; proponer la línea convierte la próxima auditoría en aceptar o rechazar, y deja el criterio (símbolo y rango) en el script | medio | medio |
| 18.23.12 | **Enlaces y anclas**: sustituir los `file:///D:/desarrollos/...` del roadmap por rutas relativas y comprobar que cada `§N.N` citado existe como encabezado | Los enlaces absolutos mueren en cualquier otra máquina o en CI, y las referencias `§5.1`, `§7.1`, `§9` o `§12.5` se rompen al insertar una sección sin renumerar. Barato y evita un «no encuentro eso» en plena revisión | medio | bajo |

**Orden recomendado**: 18.23.1 (una línea, y fecha todo lo demás) → 18.23.2 (que no vuelva a
pasar) → 18.23.4 (barato y desbloquea citas) → 18.23.3 → 18.23.6 → 18.23.7 → 18.23.5 → 18.23.9 →
18.23.8 → 18.23.10 → 18.23.11 → 18.23.12.

Motivo del orden: primero lo que hace medible el resto (commit y CI), después lo que hoy no se puede
verificar en absoluto (documentos ausentes, históricas, externas), luego lo que la guarda todavía no
cubre (avisos y otros documentos) y al final la mejora del propio informe (coherencia y erratas) y
del utillaje (`--fix`, enlaces).

---

## Sprint 12: Versión Superior / Extended Edition (Capacidades LFO Modernizadas de `ABDShared`)
**Goal**: Incorporar en la edición extendida de JUNiO las prestaciones avanzadas del motor canónico recrecido `abd::synth::LfoAnalog` sin degradar ni alterar la emulación 1:1 de los modos vintage Juno-6, Juno-60 y Juno-106.
- [x] **Sincronización a Tempo BPM (Host Sync):** Activar `setTempoSync(true)` con 20 divisiones rítmicas (`SyncDivision`: compases completos, subdivisiones estándar, tresillos 'T' y con puntillo 'D') vinculadas a la rejilla métrica del DAW o arpegiador.
- [x] **Modos de Articulación `KeySyncMode`:**
  - `Voice`: Retrigger de fase individual al disparar nota polifónica.
  - `Beat`: Sincronización estricta por posición de compás del host (*Song Position*).
  - `Free`: Comportamiento original libre y continuo del oscilador analógico Juno.
- [x] **Formas de Onda Ampliadas:** Exponer forma de onda `kPulse25` y transiciones continuas además del triángulo estándar y formas analógicas.
- [x] **Polaridad y Profundidad Normalizada:** Selección de modulación bipolar `[-1..+1]` o unipolar `[0..+1]` con control desacoplado de amplitud y bypass 0% CPU.
- [x] **Integración en UI:** Conmutador discreto *Extended / Vintage* en el panel de modulación para preservar al 100% la experiencia visual clásica del Juno-106 / Juno-60. Discreto botón EXT con LED en barra de módulo LFO, cajón flotante plegable con Sync BPM, 20 divisiones métricas, KeySync (Voice/Beat/Free), selector de 8 ondas y polaridad bipolar/unipolar, con botón de restauración 1:1 a modo vintage.

---

## Sprint 19: Hardware-Exact Arpeggiator & Voice Allocation Alignment (Juno-6/60 8049 ROM Audit)
**Goal**: Alcanzar paridad de comportamiento y microarquitectura con el firmware original del microcontrolador NEC µPD8049C-238 (Juno-6 / Juno-60) y salvaguardar la diferenciación con el Juno-106 (dual µPD7811) y SuperSix.

### 19.1 Refactorización del Arpegiador Fiel a la ROM 8049 (C++20 Zero-Alloc)
- [x] **Estructura de Datos por Bitmap de 64 bits (`ArpeggiatorJuno.h`):**
  - Sustituir `std::array<int, 128> mHeldNotes` por una máscara fija (`std::bitset<128> mHeldBits`) mapeada a las 61 teclas físicas (C1-C6, notas MIDI 36 a 96).
  - Emular el comportamiento dinámico de la RAM `0x60..0x67` de la ROM: al tocar o soltar notas en mitad del patrón, no hay desplazamiento de arrays; el puntero de escaneo prosigue desde la posición tonal actual.
- [x] **Máquina de Estados de Extremos (Up/Down Rebote):**
  - Implementar la lógica exacta de la ROM (`0x0482` / `0x04b9: INC R6` a 2): ni la nota más alta ni la más baja se repiten al cambiar de sentido en modo Up/Down (se ejecutan exactamente 1 sola vez).
  - Preservar la corrección para acordes de 1 sola nota (`0x045d: XRL A,#0x2` $\rightarrow$ repetición continua sin cuelgues).
- [x] **Prioridad Fiel de Escaneo:**
  - Prioridad tonal geométrica pura: orden ascendente (grave a agudo) en UP y descendente (agudo a grave) en DOWN independientemente del orden de llegada MIDI.
- [x] **Jitter de Sondeo y Dispersión Temporal:**
  - Modelar la ventana de sondeo del bucle principal del 8049 sobre el pin T1 (~1,0 a 2,1 ms a 3,58 MHz) en el modo sin sincronización al host DAW. Modelado determinista zero-alloc y verificado en `ArpeggiatorFidelityTests`.

### 19.2 Corrección de Asignación y Robo de Voces (`JunoVoiceManager.cpp`)
- [x] **Eliminar el Bug de Caída de la 7ª Nota:**
  - Suprimir el descarte forzado (`return;`) en `JunoVoiceManager::noteOn` cuando las 6 voces están activas (`allGatesActive`).
  - Implementar el robo auténtico de la ROM: en Poly 1, la 7ª nota consecutiva roba la voz más antigua según el ciclo round-robin.
- [x] **Secuencia de Asignación Física:**
  - Restaurar la rotación continua correlativa `0 -> 1 -> 2 -> 3 -> 4 -> 5` para el perfil Juno-6/60 en lugar del array estático alternado `{0, 2, 4, 1, 3, 5}`.
- [x] **Micro-Dispersión de Voces (Voice Staggering / Micro-Shimmer):**
  - Introducir el desfase secuencial del bucle de refresco DAC/S&H del 8049 (~70 µs por voz, hasta ~350 µs total) al disparar acordes en bloque en perfiles Juno-6/60.

### 19.3 Envolventes y DAC por Modelo
- [x] **Bypass de Cuantización DAC para Juno-6 / Juno-60:**
  - Asegurar que `adsrDacSteps` sea 0 (continuo analógico IR3R01) en los perfiles J6 y J60, reservando la cuantización a 8 bits y tick a 234,2 Hz exclusivamente para Juno-106 (IC37).

### 19.4 Blindaje Multi-Modelo y Batería de Tests
- [x] **Aislamiento Estricto de Juno-106:**
  - Garantizar mediante `ArpModelGate.h` y tests unitarios que `JUNO_TARGET_MODEL == 1` nunca activa código del arpegiador ni altera los modos Poly 1, Poly 2 y Unison propios del 106.
- [x] **Suite de Verificación (`Tests/ArpeggiatorFidelityTests.cpp`):**
  - Test de rebote en extremos sin repetición.
  - Test de mutación de acordes al vuelo sin saltos de fase.
  - Test de robo de voz en 7ª tecla sostenida.
  - Test de asignación correlativa 0..5 en J6/J60 vs alternada en J106.
  - Test de calibración por modelo (DAC bypass y micro-dispersión ~0.35 ms).

---

## Sprint 20: Portabilidad Multi-Plataforma y Desacople de JUCE (`ABDShared T8.2d`, `T8.3`–`T8.5`)
**Goal**: Desacoplar al 100 % el motor de audio/voces/parámetros de `ABDJUNiO601` respecto a JUCE siguiendo [`GUIA_CREACION_SINTETIZADORES.md §4.9`](file:///d:/desarrollos/ABDSynths/ABDShared/Docs/architecture/GUIA_CREACION_SINTETIZADORES.md) y el plan maestro en [`ABDShared/ROADMAP.md § Bloque 8`](file:///d:/desarrollos/ABDSynths/ABDShared/ROADMAP.md), habilitando el `Sprint 6` (Raspberry Pi) y compilación embebida para M-VAVE FM-1.

- [x] **P20.1 — Desacople de `Source/Core/` y `Source/Synth/` (0 JUCE) (`2026-12-02`):**
  - Retiradas las dependencias de `juce::*` en `JunoEngine.{h,cpp}`, `JunoVoiceManager.{h,cpp}`, `Core/BaseClass/*` (`VoiceBase.h`, `VoiceAllocator.h`, `ADSRGeneric.h`, `LFOGeneric.h`), `SynthParams.h`, `EngineConfig.h`, `PerformanceState.*`, `JunoLogger.h`, `JunoPureUtils.h` y todo `Source/Synth/*` (`JunoVoice`, `JunoDCO`, `JunoVCF`, `JunoADSR`, `JunoLFO`, `ChorusBBD`, `BBDFilter`, `JunoTapeEcho`), además de `ABDShared/Code/LutDSP/VoiceDispersionModel.h`.
  - Reemplazados tipos JUCE por primitivas puras de `ABDShared::SynthCore` (`EngineTypes.h`, `LinearSmoother.h` con tolerancia `approximatelyEqual`, `PhaseReal = double` por defecto en Desktop/Pi / `float` con `ABD_EMBEDDED_FLOAT32=1`) y `JunoBiquad2`/`JunoFastRng`/`JunoSimpleFifo` en `Source/Core/JunoPureUtils.h`.
- [x] **P20.2 — `FlatParamStore`, wrapper fino JUCE y target CMake `abdjunio601_core_pure` (`2026-12-02`):**
  - Creados `Source/Core/FlatParamStore.h` (84 parámetros), `Source/Core/SynthEngineCore.{h,cpp}`, `Source/Core/CalibrationPureStub.cpp`, `Tests/TestSynthEngineCorePure.cpp` y wrappers SFINAE `AudioBuffer` para llamadores JUCE (`JunoUnitTests`, `ABDSimpleJuno106_Standalone`), definiendo `abdjunio601_core_pure` (0 JUCE) y smoke tests Full (`16`v/`double`) y Embedded (`ABD_EMBEDDED_FLOAT32=1`, `ABD_EMBEDDED_STATIC=1`, `6`v estático, `FX_PROFILE=0`).
  - Verificado: `CorePureSmokeTest` (`rms=0.255381`, `52448 B`), `CoreEmbeddedTest` (`rms=0.255375`, `38480 B`), `Juno6LocalBank`, `ABDShared_SynthCore_Tests` (`2422/2422`), `406/406` filas de línea base DSP en `JunoUnitTests` (0 fallos DSP; solo 2 fallos preexistentes en `WebUiResourceTests`), `ABDSimpleJuno106_Standalone` compilado y Vitest `6/6`.
- [ ] **P20.3 — Destinos multi-plataforma (`T8.3`..`T8.5`):**
  - Prueba de humo **M-VAVE FM-1** (`pi32v2-llvm` + `felucca-bsp`, ideal por su polifonía nativa de 6 voces y BBD chorus), ejecución headless Linux ARM64 en **Raspberry Pi** (Sprint 6) y migración de `wasm/` sobre `abdjunio601_core_pure`.

---

## Sprint 21: Estandarización WebUI Dual-Host, Rack de Efectos SuperSix y Teclado (`ABDShared` + `ABDMCX0X`)
**Goal**: Converger la WebUI standalone de `ABDJUNiO601` y su versión embebida en `ABDMCX0X` bajo `SYNTH_SUITE_KIT_AND_DUAL_HOST_STANDARD.md` (Zero-Fork), incorporando el rack multi-efecto compartido estilo `ABDEep` en modo SuperSix.

- [x] **P21.1 — Panel embebible `Juno601` y lanzador `FX` con `FxFaceplateModal` (`2026-12-02`):**
  - Creado `ABDShared/Components/SynthEngines/Juno601/` (`juno601Blocks.js`, `juno601SynthView.js`, `juno601Re201Bridge.js`, `Juno601EnginePanel.js`) y registrado `juno601_synth` en `enginePanelRegistry.js`.
  - Añadido `start.bat` en raíz, renombrada la pestaña `DELAY` a `FX` con lanzador compacto hacia `FxFaceplateModal` (`space_echo`), corregido `_syncVisual` en `Re201Faceplate.js` y propagado `unitId` / `skin: 'junio'` desde `FxFaceplateModal`.
- [ ] **P21.2 — Rack de Efectos Multi-Slot para SuperSix (estilo `ABDEep`):**
  - Evolucionar el lanzador `FX` en modo SuperSix al rack completo de `ABDShared` (`MultiBusFxRack` / 4 slots FX1–FX4, selector de topologías, `INS/SEND/BYP`, `FxTopologyDiagram`, `FxPicker` con catálogo de efectos de `ABDShared` y `FxFaceplateModal`), conectado a `ABDShared/Code/DspEffects`.
  - Auditar paridad entre `ChorusBBD` (`ABDJUNiO601`) y `ABDShared/Code/DspEffects/JunoBBD.h` (tablas/LUTs y respuesta estéreo) para evitar duplicidades entre motores.
- [ ] **P21.3 — Selectores de modelo por bloque (Cinta de Carrocero SuperSix) en SSOT:**
  - Añadir `modelDCO`, `modelHPF`, `modelVCF`, `modelADSR`, `modelChorus`, `modelArp`, `modelPoly`, `modelPorta` y `modelUnison` a `juno601Blocks.js` con visibilidad condicionada al modo SuperSix, proyectados como `painter-tape` en standalone.
- [ ] **P21.4 — Migración progresiva del frontal standalone (`ABDJUNiO601`):**
  - Sustituir barra superior por `SynthNavBar`, escalado por `FitStage`, LCD por `mountUniversalLcd`, teclado `ui-keyboard.js` por `@abdsynths/midi-keyb` (corrigiendo el desborde inferior derecho), módulos `LFO..CHORUS` por `Juno601SynthView` (`skin: 'junio'`) y modales heredadas por `WebFrame v2` + `ABDBankManager`.
- [ ] **P21.5 — Integración completa en `ABDMCX0X`:**
  - Envolver `abdjunio601_core_pure` (`SynthEngineCore`) en `Juno601SoundEngine` (`ISoundEngine`) dentro de `ABDShared/Code/SynthEngines/` y dar de alta `juno601_synth` en el catálogo C++ y `McxEngineCatalogDefaults.ts` de `ABDMCX0X`.
