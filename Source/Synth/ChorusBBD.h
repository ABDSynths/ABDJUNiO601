#pragma once
// Regla c (O1): Divergencia intencionada respecto a DspEffects/JunoBBD.h.
// Preserva aritmetica libm, trimpots (calFilterCutoff), clicks de reloj y zumbido 60 Hz
// validados muestra a muestra contra ChorusBBDFrozen.h y Tests/fixtures/audio_baseline.json.
#include "../Core/JunoConstants.h"
#include "../Core/JunoPureUtils.h"
#include "ChorusBBDLine.h"
#include "ChorusBBDPrimitives.h"
#include "SynthCore/EngineTypes.h"
#include <algorithm>
#include <cmath>
#include <utility>

/**
 *  JUNiO 601 — Chorus BBD
 *
 *  Emula el chip MN3009 (utilizado en el coro del Juno-106):
 *  - Dos líneas de retardo por modo (L+R).
 *  - Chorus I: centro de retardo JunoConstants::kChorusDelayMs, LFO JunoConstants::kChorusRateIHz.
 *  - Chorus II: mismo centro de retardo, LFO JunoConstants::kChorusRateIIHz.
 *  - Chorus I+II: modo vibrato rápido combinando ambos (JunoConstants::kChorusBothRateHz).
 */
class ChorusBBD
{
public:
    enum class Mode
    {
        Off,
        ChorusI,
        ChorusII,
        ChorusBoth
    };
    enum class ChorusModel
    {
        J60 = 0,
        J106
    };

    ChorusBBD();
    ~ChorusBBD() = default;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void setMode(Mode m);
    void setChorusModel(ChorusModel model) { chorusModel = model; }
    ChorusModel getChorusModel() const { return chorusModel; }
    void setRate(float hz) { lfoRate = std::clamp(hz, 0.1f, 15.0f); }
    void setDepth(float d) { m_depth = std::clamp(d, 0.0f, 1.0f); }
    void setMix(float w) { wetMix = std::clamp(w, 0.0f, 1.0f); }
    void setHissLevel(float db) { hissLvlDb = std::clamp(db, -96.0f, -40.0f); }
    void setHissColor(float color) { calHissColor = color; }

    // [Build 29] Calibration Overrides
    void setCalibrationParams(float dI, float dII, float dryGain, float wetGain, float depth, float sat, float cutoff, float bothRate)
    {
        calDelayI       = dI;
        calDelayII      = dII;
        calGainDry      = dryGain;
        calGainWet      = wetGain;
        calModDepth     = depth;
        calSatBoost     = sat;
        calFilterCutoff = cutoff;
        calBothRate     = bothRate;
    }

    /** Re-inicializa las lineas BBD con otro corte. NO es RT-safe (reasigna los
        buffers): solo desde el hilo de mensajes, al cargar la calibracion. */
    void setFilterCutoff(float hz)
    {
        if (std::abs(hz - calFilterCutoff) < 0.5f) return;
        calFilterCutoff = hz;
        lineL.Init((float)sr, calFilterCutoff);
        lineR.Init((float)sr, calFilterCutoff);
    }

    float getFilterCutoff() const { return calFilterCutoff; }

    /** Parametros de coro resueltos, en solo lectura.

        Existe para el test de contrato: comprueba que los defaults de
        `JunoConstants` llegan a esta clase sin pasar por la calibracion
        cargada (que en produccion siempre los sobrescribe).

        `rate` es la que leen los modos I y II; en I+II `process()` usa
        `bothRate` y `rate` se ignora. */
    struct Snapshot
    {
        float delayI, delayII, rate, bothRate;
    };

    Snapshot getSnapshot() const
    {
        // Asignacion por nombre: si alguien reordena el struct, esto no se
        // intercambia en silencio como haria un `return { a, b, c, d }`.
        Snapshot s;
        s.delayI   = calDelayI;
        s.delayII  = calDelayII;
        s.rate     = lfoRate;
        s.bothRate = calBothRate;
        return s;
    }

    void setHissMultiplier(float m) { hissMultiplier = std::clamp(m, 0.0f, 2.0f); }
    void setNoiseWear(float wear) { setHissMultiplier(wear); } // BBD Noise/Wear slider

    /** Procesa buffer estéreo in-place */
    void process(abd::synth::AudioBlockView buffer);

    template <typename AudioBufferLike,
              typename = decltype(std::declval<AudioBufferLike&>().getArrayOfWritePointers()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumChannels()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumSamples())>
    void process(AudioBufferLike& buffer)
    {
        abd::synth::AudioBlockView view(buffer.getArrayOfWritePointers(),
                                        buffer.getNumChannels(),
                                        buffer.getNumSamples());
        process(view);
    }

private:
    ChorusModel chorusModel{ChorusModel::J106};

    //-- Parameters ---------------------------------------------------------
    Mode mode{Mode::Off};
    float lfoRate{JunoConstants::kChorusRateIHz};
    float m_depth{0.65f};
    float wetMix{0.50f};
    float hissLvlDb{-52.0f};
    double sr{44100.0};

    // [Build 29] Calibration Values
    float calDelayI{JunoConstants::kChorusDelayMs};
    float calDelayII{JunoConstants::kChorusDelayMs};
    float calGainDry{0.863f};
    float calGainWet{1.257f};
    float calModDepth{1.5f};
    float calSatBoost{1.2f};
    float calFilterCutoff{9661.0f};
    float calBothRate{JunoConstants::kChorusBothRateHz};

    // ── Delay lines ────────────────────────────────────────────────────────
    BBDLine lineL, lineR;

    // ── Physical Modeling Glitches & Noise ────────────────────────────────
    BBDClick clickL_Pri, clickR_Pri;
    BBDClick clickL_Slo, clickR_Slo;
    ClickRing clickRingL, clickRingR;
    LeakNoise leakNoiseL, leakNoiseR;

    // ── LFO ────────────────────────────────────────────────────────────────
    abd::synth::PhaseReal lfoPhase{0};
    Mode prevMode{Mode::Off};

    // ── Wet Noise & Ripple ────────────────────────────────────────────────
    AnalogFloorNoise wetNoiseL, wetNoiseR;
    RailRipple wetRipple;
    float hissMultiplier{1.0f};
    float calHissColor{0.4f};
};
