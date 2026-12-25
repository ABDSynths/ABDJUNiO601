#pragma once

#if defined(COMPILING_JUNO106)
#define GET_MODEL_DCO(p) 2
#define GET_MODEL_HPF(p) 2
#define GET_MODEL_VCF(p) 2
#define GET_MODEL_ADSR(p) 2
#define GET_MODEL_CHORUS(p) 2
// -1 no significa "off" para el motor (compara con 2). Ver ArpModelGate.h.
#define GET_MODEL_ARP(p) 2
#define GET_MODEL_POLY(p) 2
#define GET_MODEL_PORTA(p) 2
#define GET_MODEL_UNISON(p) 2
#elif defined(COMPILING_JUNO60)
#define GET_MODEL_DCO(p) 1
#define GET_MODEL_HPF(p) 1
#define GET_MODEL_VCF(p) 1
#define GET_MODEL_ADSR(p) 1
#define GET_MODEL_CHORUS(p) 1
#define GET_MODEL_ARP(p) 1
#define GET_MODEL_POLY(p) 1
#define GET_MODEL_PORTA(p) 1
#define GET_MODEL_UNISON(p) 1
#elif defined(COMPILING_JUNO6)
#define GET_MODEL_DCO(p) 0
#define GET_MODEL_HPF(p) 0
#define GET_MODEL_VCF(p) 0
#define GET_MODEL_ADSR(p) 0
#define GET_MODEL_CHORUS(p) 0
#define GET_MODEL_ARP(p) 0
#define GET_MODEL_POLY(p) 0
#define GET_MODEL_PORTA(p) 0
#define GET_MODEL_UNISON(p) 0
#else
// Híbrido / Conmutable en caliente (Super Juno SIX)
#define GET_MODEL_DCO(p) (p).modelDCO
#define GET_MODEL_HPF(p) (p).modelHPF
#define GET_MODEL_VCF(p) (p).modelVCF
#define GET_MODEL_ADSR(p) (p).modelADSR
#define GET_MODEL_CHORUS(p) (p).modelChorus
#define GET_MODEL_ARP(p) (p).modelArp
#define GET_MODEL_POLY(p) (p).modelPoly
#define GET_MODEL_PORTA(p) (p).modelPorta
#define GET_MODEL_UNISON(p) (p).modelUnison
#endif

/**
 * [VCA/Chorus Audit] Authentic Juno-106 Chorus Constants (Service Manual Aligned)
 */
struct JunoChorusConstants
{
    // [Fidelidad] Medidas de servicio (BDD capacitor 2.2 uF): 0.47Hz y 0.78Hz
    static constexpr float kRateI  = 0.47f;
    static constexpr float kDepthI = 0.15f;
    static constexpr float kDelayI = 14.5f;

    static constexpr float kRateII  = 0.78f;
    static constexpr float kDepthII = 0.35f;
    static constexpr float kDelayII = 14.5f;

    static constexpr float kRateIII  = 0.9f;
    static constexpr float kDepthIII = 0.25f;
    static constexpr float kDelayIII = 12.0f;

    // [Fidelidad] El nivel de ruido de los BBD es constante e independiente del modo
    static constexpr float kNoiseLevel = 0.0006f;
};

struct JunoTimeCurves
{
    static constexpr float kAttackMin  = 0.0015f; // [Fidelity] 1.5ms
    static constexpr float kAttackMax  = 3.0f;
    static constexpr float kDecayMin   = 0.0015f;
    static constexpr float kDecayMax   = 12.0f;
    static constexpr float kReleaseMin = 0.0015f;
    static constexpr float kReleaseMax = 12.0f;

    static constexpr float kLfoMinHz = 0.1f;
    static constexpr float kLfoMaxHz = 30.0f;
};
