/*
  ==============================================================================

    ChorusBBDFrozen.h
    REFERENCIA CONGELADA del coro BBD de JUNiO601. NO LA USA EL PRODUCTO.

    Que es. Una transcripcion literal de lo que era el coro del Juno antes de
    extraccionse al modulo compartido ABDSharedCode::DspEffects: el fichero
    Source/Synth/ChorusBBD.{h,cpp} mas Source/Synth/BBDFilter.h, con las seis
    estructuras (BBDFilter, BbdLine, BbdClick, ClickRing, LeakNoise,
    AnalogFloorNoise, RailRipple) y el bucle de proceso tal cual estaban.

    POR QUE ESTA AQUI Y NO EN EL PRODUCTO. El producto ya usa el motor
    compartido. Este fichero existe para que Tests/ChorusBBDParityTest.cpp pueda
    comparar las dos implementaciones MUESTRA A MUESTRA. Si el motor se toca,
    este test dice si cambio la salida y en que muestra. Es el unico testigo de
    que la extraccion fue una extraccion y no una reescritura.

    Y LA REGLA QUE HACE POSIBLE EL TEST: ESTE FICHERO NO INCLUYE JunoBBD.h.
    Cero dependencia del codigo bajo prueba. La referencia se apoya solo en
    DspCore.h para las transcendentales deterministas, y el motor tiene que
    coincidir con ella sin que nada los ate.

    LO UNICO QUE SE CAMBIO AL TRANSCRIBIRLO, y hay que decirlo porque es la
    diferencia entre "identico" y "identico salvo esto":

      std::sin   -> abd::dsp::sin        (DspCore/DspMath.h)
      std::tanh  -> abd::dsp::tanh
      std::pow   -> abd::dsp::pow
      std::tan   -> tanDet   = sin(x) / cos(x)
      std::exp   -> expDet   = exp2(y * log2(e))

    El original usaba la libm de la plataforma. Este modulo es libm-free, y
    sustituir la libm por una implementacion determinista es un cambio de sonido
    DELIBERADO (el motor es pre-1.0) que ademas es lo que cierra la paridad
    nativa <-> WASM. Mismo criterio y mismo texto que ABDNeural/Tests/
    DspEffectsParityTest.cpp, y por el mismo motivo: este test ya no prueba ESE
    cambio, seria circular. Lo que prueba es que la extraccion fue fiel con la
    aritmetica puesta. El error de las identidades esta medido y va en
    DspEffects/JunoBBD.h (`tanDet`, `expDet`): <= 6.6e-07 relativo.

    Arithmetica de la mezcla y del LFO: se dejan tal cual, includedo el factor
    `lfoPhase / twoPi` y los `abs`. No se "optimiza" nada, porque una referencia
    que se parece al original pero no es el original no freezes nada.

  ==============================================================================
*/

#pragma once

#include "ChorusBBDFrozenLine.h"
#include "ChorusBBDFrozenStages.h"

namespace juno_frozen
{

//==============================================================================
// --- ChorusBBD, verbatim -----------------------------------------------------
enum class Mode
{
    Off,
    ChorusI,
    ChorusII,
    ChorusBoth
};
enum class HissColour
{
    Pink,
    White,
    Dark
};

class ChorusBBDFrozen
{
public:
    void prepare(double sampleRate)
    {
        sr            = sampleRate;
        const float s = static_cast<float>(sr);

        lineL.Init(s, calFilterCutoff);
        lineR.Init(s, calFilterCutoff);

        clickL_Pri.Init(s);
        clickR_Pri.Init(s);
        clickL_Slo.Init(s);
        clickR_Slo.Init(s);

        leakNoiseL.Init(s, 800.0f);
        leakNoiseR.Init(s, 800.0f);

        clickRingL.Init(30.0f, 18.0f, s);
        clickRingR.Init(30.0f, 18.0f, s);

        wetNoiseL.Init(s);
        wetNoiseL.mPinkEnabled = true;
        wetNoiseR.Init(s);
        wetNoiseR.mPinkEnabled = true;
        wetNoiseL.mSeed        = 0x12345678u;
        wetNoiseR.mSeed        = 0x87654321u;
        wetNoiseL.SetHighShelf(3000.0f, 6.0f, s);
        wetNoiseR.SetHighShelf(3000.0f, 6.0f, s);

        wetRipple.SetMainsHz(60.0f, s);
        wetRipple.SetAmplitudes(7.9e-5f, 2.2e-5f, 9.8e-6f);

        reset();
    }

    void reset()
    {
        lineL.Clear();
        lineR.Clear();
        clickL_Pri.Reset();
        clickR_Pri.Reset();
        clickL_Slo.Reset();
        clickR_Slo.Reset();
        clickRingL.Reset();
        clickRingR.Reset();
        wetRipple.Reset();
        lfoPhase = 0.0;
    }

    void setMode(Mode m)
    {
        if (m != mode)
        {
            prevMode = mode;
            mode     = m;
            if (mode != Mode::Off)
            {
                clickL_Pri.Suppress();
                clickR_Pri.Suppress();
                clickL_Slo.Suppress();
                clickR_Slo.Suppress();
                clickRingL.Reset();
                clickRingR.Reset();
            }
        }
    }

    void setRate(float hz) { lfoRate = jlimit(0.1f, 15.0f, hz); }
    void setDepth(float d) { m_depth = jlimit(0.0f, 1.0f, d); }
    void setMix(float w) { wetMix = jlimit(0.0f, 1.0f, w); }
    void setHissLevel(float d) { hissLvlDb = jlimit(-96.0f, -40.0f, d); }
    void setHissColour(float c) { calHissColor = c; }
    void setHissMultiplier(float m) { hissMultiplier = jlimit(0.0f, 2.0f, m); }

    void setCalibrationParams(float dI, float dII, float dryGain, float wetGain,
                              float depth, float sat, float cutoff, float bothRate)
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

    /** Un marco stereo. El original procesa un AudioBuffer; por bloque y por
        marco dan igual porque no hay estado a nivel de bloque. */
    void process(float inL, float inR, float& outL, float& outR);

private:
    Mode mode{Mode::Off};
    float lfoRate   = 0.513f;
    float m_depth   = 0.65f;
    float wetMix    = 0.50f;
    float hissLvlDb = -52.0f;
    double sr       = 44100.0;

    float calDelayI = 3.3f, calDelayII = 3.3f;
    float calGainDry = 0.863f, calGainWet = 1.257f;
    float calModDepth = 1.5f, calSatBoost = 1.2f;
    float calFilterCutoff = 9661.0f, calBothRate = 7.7f;
    float calHissColor   = 0.4f;
    float hissMultiplier = 1.0f;

    BBDLine lineL, lineR;
    BBDClick clickL_Pri, clickR_Pri, clickL_Slo, clickR_Slo;
    ClickRing clickRingL, clickRingR;
    LeakNoise leakNoiseL, leakNoiseR;
    AnalogFloorNoise wetNoiseL, wetNoiseR;
    RailRipple wetRipple;

    double lfoPhase = 0.0;
    Mode prevMode{Mode::Off};
};

} // namespace juno_frozen

#include "ChorusBBDFrozenProcess.h"
