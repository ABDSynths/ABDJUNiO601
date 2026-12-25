#pragma once

#include "JunoConstants.h"
#include "JunoPureUtils.h"
#include <cmath>

/**
 * SynthParams - Parameter definitions for JUNiO 601
 */
struct SynthParams
{
    int dcoRange    = 1; // 0=16', 1=8', 2=4'
    bool sawOn      = true;
    bool pulseOn    = false;
    float pwmAmount = 0.0f;
    int pwmMode     = 0; // 0=LFO, 1=MAN, 2=ENV (posiciones del panel; el DSP mapea en JunoVoice)

    float subOscLevel = 0.0f;
    float noiseLevel  = 0.0f;
    float lfoToDCO    = 0.0f;

    float vcfFreq   = 1.0f;
    float resonance = 0.0f;
    float envAmount = 0.5f;

    float attack  = 0.01f;
    float decay   = 0.3f;
    float sustain = 0.7f;
    float release = 0.5f;

    float lfoRate  = 0.5f;
    float lfoDelay = 0.0f;

    bool chorus1 = false;
    bool chorus2 = false;

    int vcaMode    = 0;
    int chorusMode = 0;
    int polyMode   = 1;

    float vcaLevel = 0.8f;

    float benderValue = 0.0f;
    float benderToDCO = 1.0f;
    float benderToVCF = 0.0f;
    float benderToLFO = 0.0f;

    // [Fidelidad] Master & Performance
    float tune            = 0.0f;
    bool portamentoOn     = false;
    float portamentoTime  = 0.2f;
    bool portamentoLegato = false;

    float thermalDrift = 0.0f; // [Senior Audit] Global drift
    float vcfLFOAmount = 0.0f;
    float lfoToVCF     = 0.0f;
    float kybdTracking = 0.0f;
    int vcfPolarity    = 0;
    int hpfFreq        = 0;
    // Solo Juno-6: posicion fraccionaria (0..1) dentro del escalon de hpfFreq.
    // El 6 lleva potenciometro continuo; el 60 y el 106, conmutador de cuatro
    // posiciones, asi que en esos dos se queda en 0 y manda hpfFreq.
    float hpfFreqFine = 0.0f;

    // [Fidelidad] Global Preferences
    int midiChannel = 1;
    int benderRange = 2;

    // [Modern] Modernization Features
    float unisonDetune      = 0.5f; // 0.0 to 1.0 (mapped to cents)
    float velocitySens      = 0.5f;
    float lcdBrightness     = 0.8f;
    int numVoices           = 16;
    bool sustainInverted    = false;
    bool midiOut            = false;
    int midiFunction        = 2;     // [New] 0=I, 1=II, 2=III
    float unisonStereoWidth = 0.0f;  // [New] Modern stereo spreading
    float aftertouchToVCF   = 0.5f;  // [New] Aftertouch -> VCF intensity
    float currentAftertouch = 0.0f;  // [New] Current global aftertouch value
    bool lowCpuMode         = false; // [New] Reduce Hiss and use cheaper saturation
    int sustainMode         = 0;     // [New] 0=Normal, 1=SOS, 2=Toggle

    // [Calibration] Dynamic values from CalibrationManager
    float adsrSlewMs       = 1.5f;
    float adsrAttackFactor = 0.35f;
    float dcoMixerGain     = 0.7f;

    // [Build 25/27] LFO Calibration
    float lfoMaxRate    = 30.0f;
    float lfoMinRate    = 0.1f;
    float lfoDelayMax   = JunoConstants::kLfoDelayMaxSeconds; // recorrido global; la ley RC del 6/60 esta en JunoLfoProfile
    float lfoResolution = 7.5f;

    // [Sprint 12] Extended LFO Features (SuperSix)
    float lfoTempoSync    = 0.0f; // 0=Free, 1=Host Sync
    float lfoSyncDivision = 7.0f; // 1/4 note (see LfoAnalog::SyncDivision)
    float lfoKeySyncMode  = 2.0f; // 2=Free (vintage default)
    float lfoWaveform     = 1.0f; // 1=Triangle (vintage default)
    float lfoBipolar      = 1.0f; // 1=Bipolar [-1..+1]

    // [Build 28] HPF Calibration — values from ngspice AC simulation + schematic
    float hpfFreq1         = 122.0f; // Hardware: C=.022µF, R_eff=59.4K → 122 Hz (Juno-60)
    float hpfFreq2         = 236.0f; // Hardware: C=.015µF, R_eff=44.9K → 236 Hz
    float hpfFreq3         = 754.0f; // Hardware: C=.0047µF, R_eff=44.9K → 754 Hz
    float hpfBassBoostGain = 1.0f;   // Post-gain scale for Bass Boost (1.0 = hardware accurate)

    // [Build 29] VCF Calibration
    float vcfSelfOscThreshold = 0.95f; // [Renamed from vcfSelfOscPoint for consistency]
    float vcfResoComp         = 0.5f;
    float vcfSaturation       = 1.0f;
    float vcfResPolK          = 1.24f;

    // [Build 29] VCA & Mixer Calibration
    float vcaMasterGain   = 1.0f;
    float vcaVelSensScale = 1.0f;

    // [Build 29] Chorus Calibration (numeros en JunoConstants: una sola copia)
    float chorusDelayI       = JunoConstants::kChorusDelayMs;
    float chorusDelayII      = JunoConstants::kChorusDelayMs;
    float chorusGainDry      = 0.863f;
    float chorusGainWet      = 1.257f;
    float chorusModDepth     = 1.5f;
    float chorusSatBoost     = 1.2f;
    float chorusFilterCutoff = 8000.0f;
    float vcaSagAmt          = 0.025f;
    float vcaCrosstalk       = 0.007f;
    float masterNoise        = -80.0f;
    float stereoBleed        = 0.03f;
    float noiseGain          = 1.0f;
    float pwmOffset          = 0.0f;
    float voiceVariance      = 2.0f;
    float unisonSpread       = 1.0f;

    // [Advanced Fidelity]
    float dcoGlobalDrift   = 0.5f;
    float dcoVoiceDrift    = 0.3f;
    float vcfLfoDepth      = 0.3f;
    float vcfEnvRange      = 2.0f;
    float vcfSelfOscInt    = 0.5f;
    float adsrMcuRate      = 3.0f;
    float adsrDacSteps     = 256.0f;
    float adsrOvershoot    = 1.08f;
    float vcaRippleDepth   = 0.0005f;
    float chorusHissColor  = 0.4f;
    float dcoDriftRate     = 0.008f;
    float dcoLfoPitchDepth = 0.4f;
    float chorusHiss       = 1.0f; // [Moved here for full sync/persistence]
    float chorusMix        = 1.0f; // [Moved here for full sync/persistence]
    float chorusHissLvl    = 1.0f; // [New] Calibration level
    float chorusBothRate   = JunoConstants::kChorusBothRateHz;
    float vcfResoCompBoost = 1.5f; // [New] Additional multiplier for resonance compensation

    // [Thermal Expansion]
    float thermalInertia       = 1024.0f;
    float thermalMigration     = 0.0005f;
    float masterOutputGain     = 1.0f;
    float masterVolume         = 1.0f; // [New] SNAPSHOT-consistent volume
    float masterPitchCents     = 0.0f;
    float masterClockHz        = 8000000.0f;
    float a4Reference          = 440.0f; // [New] Master tuning ref
    int oversampling           = 1;      // [New] 1x, 2x, 4x
    float vcaKillThreshold     = 0.004f; // [New] Silence threshold
    float vcaDcOffset          = 0.0f;   // [New] Per-voice imbalance
    float chorusLfoRate        = JunoConstants::kChorusRateIHz;
    float pwmCenterDuty        = 0.5f; // [New] PWM calibration
    float pwmMaxDuty           = 0.95f;
    float pwmMinDuty           = 0.05f;
    float vcfWidth             = 1.0f;   // [New] V/oct scaling
    float vcfSlewMs            = 0.522f; // [New] Analog slew filter time constant for VCF CV
    float vcaSlewMs            = 0.687f; // [New] Analog slew filter time constant for VCA CV
    float staggeredUpdateMaxMs = 2.0f;   // [New] Maximum micro-delay across all voices (staggered CV update)
    float vcaOffset            = 0.0f;   // [New] Per-voice hardware bias
    float vcaBleed             = -85.0f; // [New] Constant leakage from DCO/Noise
    float chorusLfoRateII      = JunoConstants::kChorusRateIIHz;
    float subGainScale         = 1.25f; // [New] Master sub-oscillator multiplier
    float noiseGainScale       = 0.45f; // [New] Master noise generator multiplier
    float thermalIntensity     = 1.5f;  // [New] Global scale for thermal drift
    float pwmOffThreshold      = 0.05f; // [New] PWM cut-off
    float pwmSlewRateManual    = 0.05f;
    float pwmSlewRateLFO       = 0.1f;
    float vcaCurveType         = 0.0f;  // [New] VCA Curve Type: 0=Juno-106 HW, 1=Juno-6/60 Shockley, 2=Linear
    float adsrVariance         = 0.05f; // [New] ADSR Voice-to-voice variance

    // [New Phase 3 Calibration]
    float noiseFloorMul       = 1.0f;
    float mainsRippleMul      = 1.0f;
    float voiceVcfFrqSpread   = 10.0f;
    float voiceVcfWidthSpread = 10.0f;
    float voiceVcaGainSpread  = 0.024f;
    float driftWalkIntensity  = 3.0f;

    // DCO and LFO calibration parameters
    float sawMixAmp          = 0.6f;
    float pulseMixAmp        = 0.5f;
    float subMixAmp          = 0.75f;
    float noiseMixAmp        = 1.2f;
    float audioTaperScale    = 3.0f;
    float dcoLfoShuntK       = 5.0f;
    float dcoLfoMaxSemitones = 4.0f;
    float oscSwitchRampMs    = 1.45f;
    float dcoSawCurvature    = 0.15f;
    float lfoTickRateMs      = 4.2335f;
    float lfoAccumMax        = 8191.0f;
    float lfoHoldoffThresh   = 16384.0f;
    float portamentoRateST   = 0.0f;

    // --- Metadata ---
    SynthString patchName    = "INITIAL PATCH";
    SynthString author       = "ABD-IA";
    SynthString category     = "Unknown";
    SynthString tags         = "";
    SynthString notes        = "";
    SynthString creationDate = "";
    bool isFavorite          = false;
    bool arpHold             = false; // latched: el arp sigue al soltar
    bool memoryProtect       = false; // [New] Hardware-accurate write protection

    // Diagnostic Cycle States (Read-only for UI)
    int hpfCyclePos     = -1; // -1 = Off, 0-3 = Active position
    int chorusCycleMode = -1; // -1 = Off, 0=Off, 1=I, 2=II, 3=Both

    // ============================================================
    // Selección de Modelos / Ruteo Modular por Preset
    // 0 = J6, 1 = J60, 2 = J106
    // ============================================================
    int modelDCO    = 2;
    int modelHPF    = 2;
    int modelVCF    = 2;
    int modelADSR   = 2;
    int modelChorus = 2;
    int modelArp    = 0;
    int modelPoly   = 2;
    int modelPorta  = 2;
    int modelUnison = 2;

    // Configuración del Arpegiador
    bool arpEnabled = false;
    int arpMode     = 0;    // 0=Up, 1=Up/Down, 2=Down
    int arpRange    = 0;    // 0=1oct, 1=2oct, 2=3oct
    float arpRate   = 0.5f; // Rate slider (0..1)
    bool arpSync    = false;
    int arpDivision = 6; // 1/16 note (kDiv16)

    // --- Tape Echo / Delay (Super Six only) ---
    bool delayEnabled       = false;
    int delaySetting        = 11; // 0-11 (RE-201 preset positions, default=11 REV ONLY)
    float delayRepeatRate   = 0.5f;
    float delayIntensity    = 0.5f;
    float delayBass         = 0.5f;
    float delayTreble       = 0.5f;
    float delayReverbVol    = 0.5f;
    float delayEchoVol      = 0.5f;
    bool delayEchoCancel    = false; // true = kill echoes, keep reverb (RE-201 Echo Cancel footswitch)
    bool delaySyncEnabled   = false; // true = tempo sync to DAW BPM
    int delaySyncDivision   = 2;     // 0-8 (kDivBeats index, default 2 = 1/4 note)
    int delayReverbType     = 0;     // 0 = Spring, 1 = Dark, 2 = Hybrid
    float delayWowFlutter   = 0.5f;  // 0.0 - 1.0 depth of tape modulation
    float delayReverbDecay  = 0.5f;  // 0.0 - 1.0 feedback decay of reverb
    float delayEchoIsolator = 0.5f;  // 0.0 - 1.0 feedback LPF cutoff of delay

    bool isSamePatch(const SynthParams& other, bool includeMetadata = false) const;
};

#include "SynthParamsCompare.h"
#include "SynthParamsConstants.h"
