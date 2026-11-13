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
    `kVcfPhaseTable`/`kVcaPhaseTable`: **esos nombres no existen en este proyecto** (el VCF y el VCA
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

### 18.0 A0 — Piezas compartidas que faltaban [HECHO]

- [x] **Perfil del LFO del Juno-6/60**: `ABDShared/Code/SynthCore/JunoLfoProfile.h`
  (header-only, `namespace abd::synth`, C++20 puro, sin JUCE, sin estado, RT-safe).
  Lleva los números del circuito —integrador TA75558S + Schmitt, R24 4,7K, R25 330R,
  R32 150K, VR2 50K(A), C6 0,1 µF, umbral R78/R19—, la ley del mando, el tope de delay de 2 s
  y el enum `LfoTriggerMode { kAuto, kManual }`.
  - **Verificado**: reproduce la tabla de 11 puntos de KR-106 con error ≤ 1,5 %
    (0,142 / 0,269 / 0,468 / 0,783 / 1,275 / 2,043 / 3,233 / 5,070 / 7,926 / 12,546 / 21,105 Hz).
    Compilado en Release con MSVC y ejecutado contra la tabla; clamp de entrada y monotonía
    comprobados.
  - **Registrado en CMake, sin target propio**: va en `target_sources(ABDShared_SynthCore PUBLIC ...)`
    como cabecera (no compila nada). El `#include` ya bastaba por `target_include_directories`; esto
    la mete en el módulo al que pertenece y en el IDE. Lo mismo `JunoDcoLfoDepth.h`.
  - **Sin conectar a nadie todavía**: cambio de comportamiento cero para los 7 proyectos.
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
- [x] **18.1.2** Cuatro escenarios: `init`, `pwm_man` (PWM 0,75 en MAN), `hpf2` (HPF pos 2),
  `chorusI`. El `A11 Brass` del CSV queda pendiente: el test no carga presets todavía.
- [x] **18.1.3** Métricas embebidas: RMS total y por tercios, pico en régimen, pico de arranque
  (impulso DC), cruces por cero y centroide con 8 sondas Goertzel. Comparación con tolerancias
  0,5 % / 1 % / 2 %, o `BASELINE,...` por stdout si no hay fichero.
- [x] **18.1.4** Línea base congelada en `Tests/baseline/render_baseline.csv` (+ `README.md`
  con el procedimiento de regeneración).
- **Gate 0 cerrado**: 12 filas (3 modelos × 4 escenarios) comparadas, 0 fallos, `RUN_EXIT=0`,
  y la misma huella en dos ejecuciones consecutivas con el mismo binario.

**Lo que el banco ya demuestra, sin tocar código:**

- **J1 confirmado numéricamente.** En el modelo 0 (Juno-6), `init` y `pwm_man` dan la huella
  idéntica hasta el último decimal: el PWM está anulado.
- **F7 confirmado.** `impulse = 3,99598` en las 12 filas, constante y ajena al volumen y al
  escenario: es el impulso DC de arranque, que se suma después del volumen maestro.
- **N2 confirmado.** El `init` del 106 y el del 60 no se parecen: `zcr` 10.764,667 contra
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
    comentario diga "J106". No se cambia aquí: sin medida del comparador del 6/60, tocarlo es
    adivinar (referencia anotada: `KR106Oscillators.h:80-108`).

### 18.3 Fase B — PWM MODE: 3 posiciones y sin inversión (F1 + J4) · [HECHO]

- [x] **B1.** La raíz era peor que "invertido": `JunoVoice.cpp` hacía
  `static_cast<JunoDCO::PWMMode>(p.pwmMode)` y el enum del DSP tiene otro orden (`Manual = 0`),
  así que el panel puesto en LFO activaba MAN y **la rama LFO nunca se ejecutó** desde que existe.
  Ahora se mapea a mano (`JunoVoice.cpp:234-241`) y el vocabulario está escrito en los dos lados:
  `SynthParams.h:15` (0 = LFO, 1 = MAN, 2 = ENV) y `JunoDCO.h:26-33` (aviso de no volver a castear).
- [x] **B2 (parámetro).** `makeIntParam("pwmMode", "PWM Mode", 0, 2, 0)`.
  **UI hecha (2026-11-13), y el plan original estaba equivocado.** No había "tres ticks" que
  ocultar: el interruptor era de dos posiciones (LFO/MAN) y su JS conmutaba 0↔1 sin mirar el rango,
  con lo que en el 106 el clic ponía la **ENV** (1,0 normalizado = 2 bruto) y MAN era inalcanzable.
  Ahora:
  - Tercer tick **ENV** bajo MAN (`index.html`), oculto fuera del modo de tres posiciones por
    `.sw-unit:not(.three-way) .sw-lbl.env`.
  - **El supuesto "solo el 106 tiene tres posiciones" era falso.** Los manuales de Roland lo
    desmienten para el 60 y para el 6: el del 60 lista «DCO PWM mode selector switch L - LFO
    M - MANUAL E = ENV» y sus especificaciones «PWM Mode Switch (ENV / MANUAL / LFO)»; el del 6
    dice «When it is set to LFO or ENV…» y sus especificaciones «PWM mode switch
    (ENV/MANUAL/LFO)». Los cuatro modelos tienen las tres posiciones.
  - `updateModelVisibility()` pone `.three-way` **siempre**, sin mirar el modelo, y el tercer tick
    ENV vive en el mismo interruptor para los cuatro builds.
  - Ciclo `LFO → MAN → ENV` con paradas en 0 / 0,5 / 1 normalizados ("pivote a 50 %"): el pivote
    sube en pasos de 19 px dentro del mismo recorrido de 54 px, sin arte nueva.
  - Verificado en el navegador sobre el HTML servido: con modelo 60, 6 y 106 el interruptor lleva
    `.three-way`, la etiqueta ENV está visible y el ciclo envía 0,5 / 1 / 0.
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
  el 6/60 es el switch **AUTO/MAN** (`LfoTriggerMode`): en AUTO el LFO sigue libre, en MAN se
  rearma la fase en cada tecla. El delay se rearma por tecla en ambos, que es el condensador del
  circuito.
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
  perfil es el de KR-106 (heredado del 106); falta medir el recorrido real del mando del 60 y del
  6 si difiere. Anotado en el perfil como FIXME.

### 18.5 Fase D — Profundidad LFO→DCO (F3 + N1) · [HECHO]

- [x] **D1.** Doble aplicación fuera. El deslizador entraba dos veces: `ProcessorState` lo
  metía en el taper (`t = t/(1+kt−kt²)`) y el DCO lo volvía a multiplicar (`lfoValue * lfoDepth *
  dcoLfoPitchDepth`). Ahora el DCO recibe **semitonos y nada más**; `setLFODepth()` y el miembro
  `lfoDepth` se han eliminado, no quedan como API muerta.
- [x] **D2.** Curva por modelo con datos, en `ABDShared/Code/SynthCore/JunoDcoLfoDepth.h`
  (shim en `Source/Synth/JunoDcoLfoDepth.h`), según el workflow de promoción:
  - **J106**: taper del pot (k = Rpot/Rshunt = 5) × **±4,0 st** de la ficha de servicio.
  - **J6/J60**: **tabla de 11 puntos medida sobre hardware** (KR-106, `dcoLfoDepth6`), máximo
    **2,526 st**, punto medio 0,405 st. No es un número inventado ni una extrapolación del 106.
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
- **Pendiente**: el 6 y el 60 comparten la tabla del 6 porque el 60 usa el mismo circuito IR3109
  (KR-106 lo da por igual); falta medida propia del 60 para confirmarlo.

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
- [x] **E3.** No hay banco del 60/6, y el mapeo es independiente del modelo, así que el riesgo
  real eran los presets de usuario: se guardan con la misma convención que el CSV (continuos 0..1
  y enteros en su dominio), o sea que **antes se cargaban mal y ahora bien**. No hay nada que
  migrar; lo que había era un fallo de lectura.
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
  resolución del DAC del ADSR, `pwmMinDuty`, y en el 60/6 el ADSR y la resonancia del 60 y el
  `vcaLevel` del 6.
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
- **`adsrDacSteps`**: 8 bits de DAC frente a 14 internos, sin medir el escalonado.
- **El tipo de `hpfFreq`**: prohibido por B3/F1.
- **Nada de `ABDShared` que no sea añadir fichero nuevo** hasta que haya consumidor: el HPF, el
  arpegiador y el perfil de coro los comparten siete proyectos.

---

### 18.11 Orden de commits

```
A0  feat(SynthCore): add JunoLfoProfile (J6/J60 circuit data)      [HECHO]
G0  test: offline render harness + baseline (J106/J60/J6)      [HECHO]
A   fix(dco): per-model PWM duty range and enable J6 sub/PWM         [HECHO]
B   fix(pwm): 3-position mode, no inversion, state migration v2      [HECHO]
C   fix(lfo): single global LFO + analog J6/J60 profile         [HECHO]
D   fix(dco): single LFO depth application + per-model max semitones  [HECHO]
E   fix(presets): denormalized-to-normalized on load              [HECHO]
F   feat(hpf): continuous HPF for J6 without changing hpfFreq type     [HECHO]
G1..G7  fixes coro / arp / UI / drift / noise / midi channel             [HECHO]
H   docs: calibration reference, contracts, informative reports        [HECHO]
```

Cada commit lleva su gate en el mensaje (qué se midió y qué se movió). Si un gate no se puede
cerrar, no se abre la fase siguiente: se deja la rama parada y se anota aquí.

---

### 18.12 Cierre posterior del coro (2026-11-13)

Fuera del sprint, con las referencias que llegaron después:

- **Coro**: `chorusLfoRate` 0,513 → **0,514**, `chorusLfoRateII` 0,78 → **0,842**,
  `chorusBothRate` 7,7 → **7,85**, `chorusDelayI` 3,20 → **3,30 ms**. Salen de la rama **activa** de
  KR-106 (`KR106Chorus.h:424-431`), no de su comentario de cabecera ni de su README, que se
  contradicen entre sí (§12 del informe del 60/6).
- **Línea base regenerada** (18 filas): el coro cambia de sonido en los tres modelos y las huellas
  viejas ya no valen. La razón queda anotada en `Tests/baseline/README.md`.
- **`lfoDelayMax` decidido en 2,0 s** (13-nov-2026): es el tope de la ficha del 60. El 1,5 s de
  KR-106 no tiene medida y el delay de UltraMaster depende de la frecuencia de muestreo, así que se
  descarta. `JunoLFO` convierte con ese tope (`setDelayMax`), no con un 3,0 fijo: sin ese arreglo,
  bajarlo a 2 habría acortado el 6/60. Sin efecto audible (la escala se cancelaba), sin re-grabar la
  línea base. Informe §12.5.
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
- **Tasas del coro II / I+II**: junox y FM-106 dan 0,863 / 9,75; KR-106 mide 0,842 / 7,85 en un J6.
  **No se cambian** (informe §12.4): la terna actual ya mezcla un 106 (I) con un J6 (II, I+II), ningún
  escenario cubre II ni I+II, y el cambio movería 6 patches sin que las 18 filas se enteren. Para
  revisarlo hacen falta tasas por modelo (el mecanismo ya existe) y escenarios `chorusII`/`chorusBoth`.
- **Banco de fábrica del 60 (56 patches)**: montado como fixture de render (`Tests/fixtures/Juno60.csv`,
  GPL-3 de junox-master) y añadido al Gate 0 con línea base propia (`Tests/baseline/j60_patches_baseline.csv`).
  El mapeo de los 27 campos está decidido campo a campo en `Tests/baseline/README.md`; no se importa en el
  producto. Sólo modelo 60: los patches son suyos. **Decisión cerrada** (informe §11.4): fixture de render
  y no banco de presets, porque el CSV cubre 26 de los 84 parámetros del layout. La guarda es doble: cada patch contra su huella y que
  los 56 suenen distintos (hoy 56/56 por `zcr` y centroide).
