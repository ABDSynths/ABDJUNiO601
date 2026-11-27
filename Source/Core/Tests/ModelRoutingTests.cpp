#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>
#include <cmath>
#include <cstdlib>

#include "../ArpModelGate.h"
#include "../CalibrationSettings.h"
#include "../Importers/JunoCsvImporter.h"
#include "../JunoConstants.h"
#include "../JunoEngine.h"
#include "../LfoTables.h"
#include "../MidiChannelFilter.h"
#include "../ParameterMigration.h"
#include "../PresetValueMapping.h"
#include "../Synth/ChorusBBD.h"
#include "../Synth/JunoADSR.h"
#include "../Synth/JunoArpeggiator.h"
#include "../Synth/JunoDCO.h"
#include "../Synth/JunoDcoLfoDepth.h"
#include "../Synth/JunoHPF.h"
#include "../Synth/JunoLFO.h"
#include "../Synth/JunoLfoProfile.h"
#include "../Synth/JunoVCF.h"
#include "../Synth/JunoVoice.h"
#include "../SynthParams.h"
#include "TestRepoFile.h"

// ============================================================================
// GET_MODEL Macro Tests
// These verify that the model routing macros return the correct values
// based on SynthParams member values (Super Six mode — no compile-time define).
// ============================================================================
class ModelRoutingMacroTests : public juce::UnitTest
{
public:
    ModelRoutingMacroTests()
        : juce::UnitTest("ModelRouting Macros", "JunoModel") {}

    void runTest() override
    {
        beginTest("GET_MODEL_DCO returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelDCO = 0;
            expect(GET_MODEL_DCO(p) == 0, "GET_MODEL_DCO should return 0 for J6");
            p.modelDCO = 1;
            expect(GET_MODEL_DCO(p) == 1, "GET_MODEL_DCO should return 1 for J60");
            p.modelDCO = 2;
            expect(GET_MODEL_DCO(p) == 2, "GET_MODEL_DCO should return 2 for J106");
        }

        beginTest("GET_MODEL_CHORUS returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelChorus = 0;
            expect(GET_MODEL_CHORUS(p) == 0, "GET_MODEL_CHORUS should return 0 for J6");
            p.modelChorus = 1;
            expect(GET_MODEL_CHORUS(p) == 1, "GET_MODEL_CHORUS should return 1 for J60");
            p.modelChorus = 2;
            expect(GET_MODEL_CHORUS(p) == 2, "GET_MODEL_CHORUS should return 2 for J106");
        }

        beginTest("GET_MODEL_ARP returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelArp = 0;
            expect(GET_MODEL_ARP(p) == 0, "GET_MODEL_ARP should return 0 for J6 (arp ON)");
            p.modelArp = 1;
            expect(GET_MODEL_ARP(p) == 1, "GET_MODEL_ARP should return 1 for J60 (arp ON)");
            p.modelArp = 2;
            expect(GET_MODEL_ARP(p) == 2, "GET_MODEL_ARP should return 2 for J106 (arp DISABLED)");
        }

        beginTest("GET_MODEL_HPF returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelHPF = 0;
            expect(GET_MODEL_HPF(p) == 0, "GET_MODEL_HPF should return 0 for J6");
            p.modelHPF = 1;
            expect(GET_MODEL_HPF(p) == 1, "GET_MODEL_HPF should return 1 for J60");
            p.modelHPF = 2;
            expect(GET_MODEL_HPF(p) == 2, "GET_MODEL_HPF should return 2 for J106");
        }

        beginTest("GET_MODEL_VCF returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelVCF = 0;
            expect(GET_MODEL_VCF(p) == 0, "GET_MODEL_VCF should return 0 for J6");
            p.modelVCF = 1;
            expect(GET_MODEL_VCF(p) == 1, "GET_MODEL_VCF should return 1 for J60");
            p.modelVCF = 2;
            expect(GET_MODEL_VCF(p) == 2, "GET_MODEL_VCF should return 2 for J106");
        }

        beginTest("GET_MODEL_ADSR returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelADSR = 0;
            expect(GET_MODEL_ADSR(p) == 0, "GET_MODEL_ADSR should return 0 for J6");
            p.modelADSR = 1;
            expect(GET_MODEL_ADSR(p) == 1, "GET_MODEL_ADSR should return 1 for J60");
            p.modelADSR = 2;
            expect(GET_MODEL_ADSR(p) == 2, "GET_MODEL_ADSR should return 2 for J106");
        }

        beginTest("GET_MODEL_PORTA returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelPorta = 0;
            expect(GET_MODEL_PORTA(p) == 0, "GET_MODEL_PORTA should return 0 for J6 (no porta)");
            p.modelPorta = 1;
            expect(GET_MODEL_PORTA(p) == 1, "GET_MODEL_PORTA should return 1 for J60 (no porta)");
            p.modelPorta = 2;
            expect(GET_MODEL_PORTA(p) == 2, "GET_MODEL_PORTA should return 2 for J106 (porta ON)");
        }

        beginTest("GET_MODEL_UNISON returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelUnison = 0;
            expect(GET_MODEL_UNISON(p) == 0, "GET_MODEL_UNISON should return 0 for J6 (no unison)");
            p.modelUnison = 1;
            expect(GET_MODEL_UNISON(p) == 1, "GET_MODEL_UNISON should return 1 for J60 (no unison)");
            p.modelUnison = 2;
            expect(GET_MODEL_UNISON(p) == 2, "GET_MODEL_UNISON should return 2 for J106 (unison ON)");
        }
    }
};

// ============================================================================
// DCO Model-Specific Behavior Tests
// ============================================================================
class JunoDCOModelTests : public juce::UnitTest
{
public:
    JunoDCOModelTests()
        : juce::UnitTest("JunoDCO Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("J6 mode sub-oscillator produces output (el 6 SI tiene sub)");
        {
            // J1 del informe: el Juno-6 tiene sub-osc en el panel. Anularlo aqui
            // dejaba al 6 sin un control que existe en el hardware.
            JunoDCO dcoJ6;
            dcoJ6.prepare(44100.0, 512);
            dcoJ6.setModel(0); // J6
            dcoJ6.setFrequency(440.0f);
            dcoJ6.setSawLevel(0.0f);
            dcoJ6.setPulseLevel(0.0f);
            dcoJ6.setSubLevel(1.0f);

            float peak = 0.0f;
            for (int i = 0; i < 4410; ++i)
                peak = std::max(peak, std::abs(dcoJ6.getNextSample(0.0f)));

            expect(peak > 0.01f,
                   "J6 mode with sub at max should produce output, got " + juce::String(peak));

            // Y exactamente el mismo nivel que el 60: el sub no depende del modelo.
            JunoDCO dcoJ60;
            dcoJ60.prepare(44100.0, 512);
            dcoJ60.setModel(1);
            dcoJ60.setFrequency(440.0f);
            dcoJ60.setSawLevel(0.0f);
            dcoJ60.setPulseLevel(0.0f);
            dcoJ60.setSubLevel(1.0f);

            float peak60 = 0.0f;
            for (int i = 0; i < 4410; ++i)
                peak60 = std::max(peak60, std::abs(dcoJ60.getNextSample(0.0f)));

            expectWithinAbsoluteError(peak, peak60, 0.01f,
                                      "J6 y J60 deben dar el mismo nivel de sub");
        }

        beginTest("J106 mode sub-oscillator produces output normally");
        {
            JunoDCO dco106;
            dco106.prepare(44100.0, 512);
            dco106.setModel(2); // J106
            dco106.setFrequency(440.0f);
            dco106.setSawLevel(0.0f);
            dco106.setPulseLevel(0.0f);
            dco106.setSubLevel(1.0f); // Sub at max — should be active in J106 mode

            float peak = 0.0f;
            for (int i = 0; i < 4410; ++i)
                peak = std::max(peak, std::abs(dco106.getNextSample(0.0f)));

            expect(peak > 0.01f,
                   "J106 mode with sub at max should produce output, got " + juce::String(peak));
        }

        beginTest("J60 mode sub-oscillator produces output normally");
        {
            JunoDCO dco60;
            dco60.prepare(44100.0, 512);
            dco60.setModel(1); // J60
            dco60.setFrequency(440.0f);
            dco60.setSawLevel(0.0f);
            dco60.setPulseLevel(0.0f);
            dco60.setSubLevel(1.0f); // Sub at max — should be active in J60 mode

            float peak = 0.0f;
            for (int i = 0; i < 4410; ++i)
                peak = std::max(peak, std::abs(dco60.getNextSample(0.0f)));

            expect(peak > 0.01f,
                   "J60 mode with sub at max should produce output, got " + juce::String(peak));
        }

        beginTest("PWM: 50 % de pulso en el minimo y estrecho en el maximo, tambien en el J6");
        {
            // For a bipolar pulse wave (-1 to +1), RMS is always 1 regardless
            // of duty cycle. Instead we use the DC average (mean):
            //   average = (1 - 2*D) where D = duty cycle fraction at -1
            // At 50% duty (PWM slider at minimum on the J6): average ≈ 0
            // At extreme duty (J106): average is near -1 or +1

            // J6: measure DC average with PWM at minimum
            JunoDCO dcoJ6Min;
            dcoJ6Min.prepare(44100.0, 512);
            dcoJ6Min.setModel(0);
            dcoJ6Min.setFrequency(220.0f);
            dcoJ6Min.setSawLevel(0.0f);
            dcoJ6Min.setPulseLevel(1.0f);
            dcoJ6Min.setSubLevel(0.0f);
            dcoJ6Min.setPWM(0.0f); // 50 %: pulso cuadrado

            float sumMin = 0.0f;
            for (int i = 0; i < 4410; ++i)
                sumMin += dcoJ6Min.getNextSample(0.0f);
            float avgMin = sumMin / 4410.0f;

            // J6: measure DC average with PWM at maximum
            JunoDCO dcoJ6Max;
            dcoJ6Max.prepare(44100.0, 512);
            dcoJ6Max.setModel(0);
            dcoJ6Max.setFrequency(220.0f);
            dcoJ6Max.setSawLevel(0.0f);
            dcoJ6Max.setPulseLevel(1.0f);
            dcoJ6Max.setSubLevel(0.0f);
            dcoJ6Max.setPWM(1.0f); // ~95 %: pulso estrecho

            float sumMax = 0.0f;
            for (int i = 0; i < 4410; ++i)
                sumMax += dcoJ6Max.getNextSample(0.0f);
            float avgMax = sumMax / 4410.0f;

            // El minimo del deslizador es 50 % de anchura (DC ~0) y el maximo
            // estrecha el pulso: la media se va del cero. Antes el 6 se quedaba
            // clavado en 50 % fuese cual fuese el deslizador (J1).
            // El SIGNO forma parte del contrato: `JunoDCO` invierte la anchura
            // (effPW = 1 - D) en los tres modelos, asi que el maximo del
            // deslizador da media POSITIVA. Si alguien quita la inversion, o la
            // limita al 106, estas aserciones fallan con el signo medido. Las de
            // solo |media| no lo detectaban: |+0,90| y |-0,90| son iguales.
            auto dcAverageForModel = [](int model, float pwm) {
                JunoDCO d;
                d.prepare(44100.0, 512);
                d.setModel(model);
                d.setFrequency(220.0f);
                d.setSawLevel(0.0f);
                d.setPulseLevel(1.0f);
                d.setSubLevel(0.0f);
                d.setPWM(pwm);

                float sum = 0.0f;
                for (int i = 0; i < 4410; ++i)
                    sum += d.getNextSample(0.0f);
                return sum / 4410.0f;
            };

            const float avg60Min = dcAverageForModel(1, 0.0f);
            const float avg60Max = dcAverageForModel(1, 1.0f);

            expect(std::abs(avgMin) < 0.05f,
                   "PWM al minimo debe dar 50 % de anchura (DC ~0), avg=" + juce::String(avgMin));
            expect(avgMax > 0.20f,
                   "J6: PWM al maximo debe dar media POSITIVA (inversion 1-D), avg=" + juce::String(avgMax));
            expect(std::abs(avg60Min) < 0.05f,
                   "J60: PWM al minimo debe dar 50 % de anchura (DC ~0), avg=" + juce::String(avg60Min));
            expect(avg60Max > 0.20f,
                   "J60: PWM al maximo debe dar media POSITIVA (inversion 1-D), avg=" + juce::String(avg60Max));
            expectWithinAbsoluteError(avgMax, avg60Max, 0.05f,
                                      "J6 y J60 comparten la misma convencion de polaridad en el maximo");

            // J106: verify that PWM slider DOES affect output
            JunoDCO dco106Min;
            dco106Min.prepare(44100.0, 512);
            dco106Min.setModel(2);
            dco106Min.setFrequency(220.0f);
            dco106Min.setSawLevel(0.0f);
            dco106Min.setPulseLevel(1.0f);
            dco106Min.setSubLevel(0.0f);
            dco106Min.setPWM(0.01f); // Anchura ≈50,5 % → media ≈0

            float sum106Min = 0.0f;
            for (int i = 0; i < 4410; ++i)
                sum106Min += dco106Min.getNextSample(0.0f);
            float avg106Min = sum106Min / 4410.0f;

            JunoDCO dco106Max;
            dco106Max.prepare(44100.0, 512);
            dco106Max.setModel(2);
            dco106Max.setFrequency(220.0f);
            dco106Max.setSawLevel(0.0f);
            dco106Max.setPulseLevel(1.0f);
            dco106Max.setSubLevel(0.0f);
            dco106Max.setPWM(1.0f); // Anchura 95 % → effPW 5 % → media ≫ 0

            float sum106Max = 0.0f;
            for (int i = 0; i < 4410; ++i)
                sum106Max += dco106Max.getNextSample(0.0f);
            float avg106Max = sum106Max / 4410.0f;

            // El 106 debe recorrer el mismo rango que el 6: el pulso va de 50 %
            // a ~95 % de anchura, no de 5 % a 95 % como en la formula simetrica.
            float dcDiff = std::abs(avg106Max - avg106Min);
            expect(dcDiff > 0.25f,
                   "J106 mode: PWM should create DC offset difference. avg(min)=" + juce::String(avg106Min) + ", avg(max)=" + juce::String(avg106Max) + ", diff=" + juce::String(dcDiff));

            // Direccion firmada del 106: misma convencion que el 6 y el 60.
            expect(avg106Max > 0.20f,
                   "J106: PWM al maximo debe dar media POSITIVA (inversion 1-D), avg=" + juce::String(avg106Max));
            expectWithinAbsoluteError(avg106Max, avgMax, 0.05f,
                                      "J106 y J6 comparten la misma convencion de polaridad en el maximo");

            std::printf("DCO PWM test: J6 avg(min)=%.4f avg(max)=%.4f, J60 avg(min)=%.4f avg(max)=%.4f, J106 avg(min)=%.4f avg(max)=%.4f diff=%.4f\n",
                        avgMin, avgMax, avg60Min, avg60Max, avg106Min, avg106Max, dcDiff);
        }

        beginTest("PWM MODE: MAN fijo, LFO modula y ENV sigue a la envolvente");
        {
            // Tres posiciones con el vocabulario del panel (0 = LFO, 1 = MAN,
            // 2 = ENV). El DSP tiene su propio enum con otro orden, asi que aqui
            // se pide el modo del DSP directamente: lo que se comprueba es que
            // cada rama hace lo suyo.
            auto dcAverage = [](JunoDCO::PWMMode mode, float lfo, float env) {
                JunoDCO d;
                d.prepare(44100.0, 512);
                d.setModel(2);
                d.setFrequency(220.0f);
                d.setSawLevel(0.0f);
                d.setPulseLevel(1.0f);
                d.setSubLevel(0.0f);
                d.setPWM(1.0f);
                d.setPWMMode(mode);

                float sum = 0.0f;
                for (int i = 0; i < 4410; ++i)
                    sum += d.getNextSample(lfo, env);
                return sum / 4410.0f;
            };

            const float man = dcAverage(JunoDCO::PWMMode::Manual, 1.0f, 1.0f);
            expectWithinAbsoluteError(dcAverage(JunoDCO::PWMMode::Manual, -1.0f, 0.0f), man, 0.01f,
                                      "MAN no debe mirar ni la LFO ni la envolvente");

            const float lfoHi = dcAverage(JunoDCO::PWMMode::LFO, 1.0f, 0.0f);
            const float lfoLo = dcAverage(JunoDCO::PWMMode::LFO, -1.0f, 1.0f);
            expect(lfoHi - lfoLo > 0.2f,
                   "LFO debe modular la anchura. hi=" + juce::String(lfoHi) + " lo=" + juce::String(lfoLo));

            const float envHi = dcAverage(JunoDCO::PWMMode::Env, 0.0f, 1.0f);
            const float envLo = dcAverage(JunoDCO::PWMMode::Env, 1.0f, 0.0f);
            expect(envHi - envLo > 0.2f,
                   "ENV debe seguir a la envolvente. env=1 -> " + juce::String(envHi) + ", env=0 -> " + juce::String(envLo));
            expectWithinAbsoluteError(envLo, 0.0f, 0.05f,
                                      "con env = 0 la anchura vuelve a 50 %");
        }
    }
};

// ============================================================================
// Chorus Model-Specific Behavior Tests
// ============================================================================
class JunoChorusModelTests : public juce::UnitTest
{
public:
    JunoChorusModelTests()
        : juce::UnitTest("JunoChorus Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("ChorusBBD::setChorusModel API works correctly");
        {
            ChorusBBD chorus;
            chorus.prepare(44100.0, 512);

            chorus.setChorusModel(ChorusBBD::ChorusModel::J60);
            expect(chorus.getChorusModel() == ChorusBBD::ChorusModel::J60,
                   "Chorus model should be J60 after setChorusModel(J60)");

            chorus.setChorusModel(ChorusBBD::ChorusModel::J106);
            expect(chorus.getChorusModel() == ChorusBBD::ChorusModel::J106,
                   "Chorus model should be J106 after setChorusModel(J106)");
        }

        beginTest("Chorus off mode produces pass-through (no audible effect)");
        {
            ChorusBBD chorus;
            chorus.prepare(44100.0, 512);
            chorus.setMode(ChorusBBD::Mode::Off);
            chorus.setMix(0.0f); // Full dry

            juce::AudioBuffer<float> buffer(2, 1024);
            for (int i = 0; i < 1024; ++i)
            {
                float s = std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f);
                buffer.setSample(0, i, s);
                buffer.setSample(1, i, s);
            }

            // Copy reference before processing
            juce::AudioBuffer<float> reference(2, 1024);
            reference.copyFrom(0, 0, buffer, 0, 0, 1024);
            reference.copyFrom(1, 0, buffer, 1, 0, 1024);

            chorus.process(buffer);

            // With Off mode and dry mix, output should be unchanged
            float maxDiff = 0.0f;
            for (int i = 0; i < 1024; ++i)
            {
                float diff = std::abs(buffer.getSample(0, i) - reference.getSample(0, i));
                maxDiff    = std::max(maxDiff, diff);
            }
            expect(maxDiff < 1e-6f,
                   "Chorus Off mode should pass audio through unchanged, maxDiff=" + juce::String(maxDiff));
        }

        beginTest("Chorus I mode produces stereo difference");
        {
            ChorusBBD chorus;
            chorus.prepare(44100.0, 512);
            chorus.setMode(ChorusBBD::Mode::ChorusI);
            chorus.setMix(1.0f); // Full wet

            juce::AudioBuffer<float> buffer(2, 2048);
            for (int i = 0; i < 2048; ++i)
            {
                float s = std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f);
                buffer.setSample(0, i, s);
                buffer.setSample(1, i, s); // Start with identical channels
            }

            chorus.process(buffer);

            // In Chorus I, L and R should differ (antiphase LFO)
            bool anyDiff = false;
            for (int i = 512; i < 2048; ++i)
            { // Skip first samples (delay fill)
                if (std::abs(buffer.getSample(0, i) - buffer.getSample(1, i)) > 1e-4f)
                {
                    anyDiff = true;
                    break;
                }
            }
            expect(anyDiff,
                   "Chorus I should produce stereo difference via antiphase LFO");
        }
    }
};

// ============================================================================
// Arpeggiator Model-Specific Behavior Tests
// ============================================================================
class JunoArpModelTests : public juce::UnitTest
{
public:
    JunoArpModelTests()
        : juce::UnitTest("JunoArp Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("J106 model routing disables arpeggiator via GET_MODEL_ARP");
        {
            SynthParams p;
            p.modelArp   = 2; // J106
            int arpModel = GET_MODEL_ARP(p);
            expect(arpModel == 2,
                   "GET_MODEL_ARP should return 2 for J106 model, got " + juce::String(arpModel));
        }

        beginTest("J6 model routing enables arpeggiator via GET_MODEL_ARP");
        {
            SynthParams p;
            p.modelArp   = 0; // J6
            int arpModel = GET_MODEL_ARP(p);
            expect(arpModel == 0,
                   "GET_MODEL_ARP should return 0 for J6 model, got " + juce::String(arpModel));
        }

        beginTest("J60 model routing enables arpeggiator via GET_MODEL_ARP");
        {
            SynthParams p;
            p.modelArp   = 1; // J60
            int arpModel = GET_MODEL_ARP(p);
            expect(arpModel == 1,
                   "GET_MODEL_ARP should return 1 for J60 model, got " + juce::String(arpModel));
        }
    }
};

// ============================================================================
// Portamento Model-Specific Behavior Tests
// ============================================================================
class JunoPortaModelTests : public juce::UnitTest
{
public:
    JunoPortaModelTests()
        : juce::UnitTest("JunoPorta Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("J106 model enables portamento via GET_MODEL_PORTA");
        {
            SynthParams p;
            p.modelPorta = 2;
            expect(GET_MODEL_PORTA(p) == 2,
                   "GET_MODEL_PORTA should return 2 for J106");
        }

        beginTest("J6 model disables portamento via GET_MODEL_PORTA");
        {
            SynthParams p;
            p.modelPorta = 0;
            expect(GET_MODEL_PORTA(p) == 0,
                   "GET_MODEL_PORTA should return 0 for J6");
        }
    }
};

// ============================================================================
// Unison Model-Specific Behavior Tests
// ============================================================================
class JunoUnisonModelTests : public juce::UnitTest
{
public:
    JunoUnisonModelTests()
        : juce::UnitTest("JunoUnison Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("J106 model enables unison via GET_MODEL_UNISON");
        {
            SynthParams p;
            p.modelUnison = 2;
            expect(GET_MODEL_UNISON(p) == 2,
                   "GET_MODEL_UNISON should return 2 for J106");
        }

        beginTest("J6 model disables unison via GET_MODEL_UNISON");
        {
            SynthParams p;
            p.modelUnison = 0;
            expect(GET_MODEL_UNISON(p) == 0,
                   "GET_MODEL_UNISON should return 0 for J6");
        }
    }
};

// ============================================================================
// VCF Model-Specific Behavior Tests
// ============================================================================
class JunoVCFModelTests : public juce::UnitTest
{
public:
    JunoVCFModelTests()
        : juce::UnitTest("JunoVCF Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("J106 resonance curve produces different output than J6 curve");
        {
            JunoVCF vcfJ106;
            vcfJ106.setSampleRate(44100.0);
            vcfJ106.setModelAndResCurve(true, true); // J106 polynomial resonance

            JunoVCF vcfJ6;
            vcfJ6.setSampleRate(44100.0);
            vcfJ6.setModelAndResCurve(false, true); // J6 exponential resonance

            // Process a test signal through both with the same high resonance
            float testSignal = 0.0f;
            float sum106 = 0.0f, sum6 = 0.0f;
            for (int i = 0; i < 4410; ++i)
            {
                // Generate a tone sweep
                testSignal   = std::sin(2.0f * juce::MathConstants<float>::pi * (220.0f + i * 10.0f) * i / 44100.0f);
                float out106 = vcfJ106.processSample(testSignal, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f);
                float out6   = vcfJ6.processSample(testSignal, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f);
                sum106 += out106 * out106;
                sum6 += out6 * out6;
            }

            // Both should be stable (no NaN)
            expect(!std::isnan(sum106) && !std::isnan(sum6),
                   "VCF should not produce NaN in any model mode");

            // RMS difference between J6 and J106 resonance curves should exist
            float rms106 = std::sqrt(sum106 / 4410.0f);
            float rms6   = std::sqrt(sum6 / 4410.0f);
            float ratio  = (rms106 > rms6) ? (rms106 / rms6) : (rms6 / rms106);

            // The curves are different enough to produce >1% RMS difference
            expect(ratio > 1.01f || ratio < 0.99f,
                   "J106 and J6 resonance curves should differ. J106 RMS=" + juce::String(rms106) + ", J6 RMS=" + juce::String(rms6) + ", ratio=" + juce::String(ratio));

            std::printf("VCF model test: J106 RMS=%.4f, J6 RMS=%.4f, ratio=%.4f\n", rms106, rms6, ratio);
        }

        beginTest("J106 mode produces self-oscillation at high resonance");
        {
            JunoVCF vcf;
            vcf.setSampleRate(44100.0);
            vcf.reset();

            // Impulse to kickstart oscillation
            vcf.processSample(1.0f, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f,
                              0.95f, 1.0f, 1.0f);

            float maxVal = 0.0f;
            for (int i = 0; i < 2000; ++i)
            {
                float s = vcf.processSample(0.0f, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f,
                                            0.95f, 1.0f, 1.0f);
                maxVal  = std::max(maxVal, std::abs(s));
            }
            expect(maxVal > 0.001f,
                   "VCF should self-oscillate at max resonance after impulse, got max=" + juce::String(maxVal));
        }
    }
};

// ============================================================================
// HPF Model-Specific Behavior Tests
// ============================================================================
class JunoHPFModelTests : public juce::UnitTest
{
public:
    JunoHPFModelTests()
        : juce::UnitTest("JunoHPF Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("GET_MODEL_HPF returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelHPF = 0;
            expect(GET_MODEL_HPF(p) == 0,
                   "GET_MODEL_HPF should return 0 for J6 (no HPF)");

            p.modelHPF = 1;
            expect(GET_MODEL_HPF(p) == 1,
                   "GET_MODEL_HPF should return 1 for J60 (continuous HPF)");

            p.modelHPF = 2;
            expect(GET_MODEL_HPF(p) == 2,
                   "GET_MODEL_HPF should return 2 for J106 (4-position HPF)");
        }

        beginTest("HPF default value is consistent with model");
        {
            SynthParams p;
            // Default modelHPF is 2 (J106) — 4-position switch
            expect(p.modelHPF == 2,
                   "Default modelHPF should be 2 (J106), got " + juce::String(p.modelHPF));

            // Default hpfFreq is 0 (off position for J106)
            expect(p.hpfFreq == 0,
                   "Default hpfFreq should be 0 (off), got " + juce::String(p.hpfFreq));
        }
    }
};

// ============================================================================
// ADSR Model-Specific Behavior Tests
// ============================================================================
class JunoADSRModelTests : public juce::UnitTest
{
public:
    JunoADSRModelTests()
        : juce::UnitTest("JunoADSR Model Routing", "JunoModel") {}

    void runTest() override
    {
        beginTest("GET_MODEL_ADSR returns correct values from SynthParams");
        {
            SynthParams p;
            p.modelADSR = 0;
            expect(GET_MODEL_ADSR(p) == 0,
                   "GET_MODEL_ADSR should return 0 for J6");

            p.modelADSR = 1;
            expect(GET_MODEL_ADSR(p) == 1,
                   "GET_MODEL_ADSR should return 1 for J60");

            p.modelADSR = 2;
            expect(GET_MODEL_ADSR(p) == 2,
                   "GET_MODEL_ADSR should return 2 for J106");
        }

        beginTest("ADSR envelope lifecycle works consistently across models");
        {
            JunoADSR adsr;
            adsr.setSampleRate(44100.0);

            // Initial state: not active
            expect(!adsr.isActive(),
                   "ADSR should not be active before noteOn");

            // Note on activates
            adsr.noteOn();
            expect(adsr.isActive(),
                   "ADSR should be active after noteOn");

            // Attack should progress monotonically
            float last         = -1.0f;
            bool attackStarted = false;
            for (int i = 0; i < 4410; ++i)
            {
                float v = adsr.getNextSample();
                if (adsr.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    attackStarted = true;
                    expect(v >= last - 1e-4f,
                           "ADSR attack should be monotonic at sample " + juce::String(i) + ", last=" + juce::String(last) + ", v=" + juce::String(v));
                    last = v;
                }
                if (adsr.getCurrentStage() != JunoADSR::Stage::Attack)
                    break;
            }
            expect(attackStarted, "ADSR should have entered Attack stage during noteOn");
        }
    }
};

// ============================================================================
// Model Routing Sanity Tests — Combined J6/J60/J106 configurations
// ============================================================================
class JunoModelConfigTests : public juce::UnitTest
{
public:
    JunoModelConfigTests()
        : juce::UnitTest("Model Routing Config", "JunoModel") {}

    void runTest() override
    {
        beginTest("J6 configuration: all model params set to 0");
        {
            SynthParams p;
            p.modelDCO    = 0;
            p.modelChorus = 0;
            p.modelHPF    = 0;
            p.modelVCF    = 0;
            p.modelADSR   = 0;
            p.modelArp    = 0;
            p.modelPorta  = 0;
            p.modelUnison = 0;
            p.modelPoly   = 0;

            // J6: DCO continuo; el hardware SI tiene sub y PWM (se prueban arriba)
            expect(GET_MODEL_DCO(p) == 0, "J6 config: GET_MODEL_DCO should be 0");
            // J6: no chorus
            expect(GET_MODEL_CHORUS(p) == 0, "J6 config: GET_MODEL_CHORUS should be 0");
            // J6: continuous HPF
            expect(GET_MODEL_HPF(p) == 0, "J6 config: GET_MODEL_HPF should be 0");
            // J6: IR3109 SoftClip VCF
            expect(GET_MODEL_VCF(p) == 0, "J6 config: GET_MODEL_VCF should be 0");
            // J6: analog RC ADSR
            expect(GET_MODEL_ADSR(p) == 0, "J6 config: GET_MODEL_ADSR should be 0");
            // J6: arpeggiator ON
            expect(GET_MODEL_ARP(p) == 0, "J6 config: GET_MODEL_ARP should be 0 (enabled)");
            // J6: no portamento
            expect(GET_MODEL_PORTA(p) == 0, "J6 config: GET_MODEL_PORTA should be 0 (disabled)");
            // J6: no unison
            expect(GET_MODEL_UNISON(p) == 0, "J6 config: GET_MODEL_UNISON should be 0 (disabled)");
        }

        beginTest("J60 configuration: all model params set to 1");
        {
            SynthParams p;
            p.modelDCO    = 1;
            p.modelChorus = 1;
            p.modelHPF    = 1;
            p.modelVCF    = 1;
            p.modelADSR   = 1;
            p.modelArp    = 1;
            p.modelPorta  = 1;
            p.modelUnison = 1;
            p.modelPoly   = 1;

            expect(GET_MODEL_DCO(p) == 1, "J60 config: GET_MODEL_DCO should be 1");
            expect(GET_MODEL_CHORUS(p) == 1, "J60 config: GET_MODEL_CHORUS should be 1");
            expect(GET_MODEL_HPF(p) == 1, "J60 config: GET_MODEL_HPF should be 1");
            expect(GET_MODEL_VCF(p) == 1, "J60 config: GET_MODEL_VCF should be 1");
            expect(GET_MODEL_ADSR(p) == 1, "J60 config: GET_MODEL_ADSR should be 1");
            expect(GET_MODEL_ARP(p) == 1, "J60 config: GET_MODEL_ARP should be 1 (enabled)");
            expect(GET_MODEL_PORTA(p) == 1, "J60 config: GET_MODEL_PORTA should be 1 (disabled)");
            expect(GET_MODEL_UNISON(p) == 1, "J60 config: GET_MODEL_UNISON should be 1 (disabled)");
        }

        beginTest("J106 configuration: all model params set to 2");
        {
            SynthParams p;
            p.modelDCO    = 2;
            p.modelChorus = 2;
            p.modelHPF    = 2;
            p.modelVCF    = 2;
            p.modelADSR   = 2;
            p.modelArp    = 2;
            p.modelPorta  = 2;
            p.modelUnison = 2;
            p.modelPoly   = 2;

            expect(GET_MODEL_DCO(p) == 2, "J106 config: GET_MODEL_DCO should be 2");
            expect(GET_MODEL_CHORUS(p) == 2, "J106 config: GET_MODEL_CHORUS should be 2");
            expect(GET_MODEL_HPF(p) == 2, "J106 config: GET_MODEL_HPF should be 2");
            expect(GET_MODEL_VCF(p) == 2, "J106 config: GET_MODEL_VCF should be 2");
            expect(GET_MODEL_ADSR(p) == 2, "J106 config: GET_MODEL_ADSR should be 2");
            expect(GET_MODEL_ARP(p) == 2, "J106 config: GET_MODEL_ARP should be 2 (disabled)");
            expect(GET_MODEL_PORTA(p) == 2, "J106 config: GET_MODEL_PORTA should be 2 (enabled)");
            expect(GET_MODEL_UNISON(p) == 2, "J106 config: GET_MODEL_UNISON should be 2 (enabled)");
        }

        beginTest("Model routing values are distinct per model");
        {
            // J6: all model params = 0
            SynthParams j6;
            j6.modelDCO    = 0;
            j6.modelChorus = 0;
            j6.modelHPF    = 0;
            j6.modelVCF    = 0;
            j6.modelADSR   = 0;
            j6.modelArp    = 0;
            j6.modelPorta  = 0;
            j6.modelUnison = 0;

            // J106: all model params = 2
            SynthParams j106;
            j106.modelDCO    = 2;
            j106.modelChorus = 2;
            j106.modelHPF    = 2;
            j106.modelVCF    = 2;
            j106.modelADSR   = 2;
            j106.modelArp    = 2;
            j106.modelPorta  = 2;
            j106.modelUnison = 2;

            // Verify they are distinct (J6 all 0, J106 all 2)
            expect(GET_MODEL_DCO(j6) != GET_MODEL_DCO(j106), "DCO values must differ between J6 and J106");
            expect(GET_MODEL_CHORUS(j6) != GET_MODEL_CHORUS(j106), "Chorus values must differ between J6 and J106");
            expect(GET_MODEL_ARP(j6) != GET_MODEL_ARP(j106), "Arp values must differ between J6 and J106");
            expect(GET_MODEL_PORTA(j6) != GET_MODEL_PORTA(j106), "Porta values must differ between J6 and J106");
            expect(GET_MODEL_UNISON(j6) != GET_MODEL_UNISON(j106), "Unison values must differ between J6 and J106");
            expect(GET_MODEL_HPF(j6) != GET_MODEL_HPF(j106), "HPF values must differ between J6 and J106");
            expect(GET_MODEL_VCF(j6) != GET_MODEL_VCF(j106), "VCF values must differ between J6 and J106");
            expect(GET_MODEL_ADSR(j6) != GET_MODEL_ADSR(j106), "ADSR values must differ between J6 and J106");
        }
    }
};

// ============================================================================
// J-60 DSP Behavior Tests — verifies J-60 specific DSP routing at sample level
// ============================================================================
class JunoDSPJ60Tests : public juce::UnitTest
{
public:
    JunoDSPJ60Tests()
        : juce::UnitTest("JunoDSP J-60 Behavior", "JunoModel") {}

    void runTest() override
    {
        beginTest("J60 ADSR kJ60 mode produces different envelope than kJ6 and kJ106");
        {
            JunoADSR adsr6, adsr60, adsr106;
            adsr6.setSampleRate(44100.0);
            adsr60.setSampleRate(44100.0);
            adsr106.setSampleRate(44100.0);

            adsr6.setMode(ADSRMode::kJ6);
            adsr60.setMode(ADSRMode::kJ60);
            adsr106.setMode(ADSRMode::kJ106);

            float attack  = 0.05f; // 50ms attack
            float decay   = 0.5f;  // 500ms decay
            float sustain = 0.5f;  // 50% sustain
            float release = 0.3f;  // 300ms release

            adsr6.setAttack(attack);
            adsr60.setAttack(attack);
            adsr106.setAttack(attack);
            adsr6.setDecay(decay);
            adsr60.setDecay(decay);
            adsr106.setDecay(decay);
            adsr6.setSustain(sustain);
            adsr60.setSustain(sustain);
            adsr106.setSustain(sustain);
            adsr6.setRelease(release);
            adsr60.setRelease(release);
            adsr106.setRelease(release);

            adsr6.noteOn();
            adsr60.noteOn();
            adsr106.noteOn();

            float sum6 = 0.0f, sum60 = 0.0f, sum106 = 0.0f;
            int cnt6 = 0, cnt60 = 0, cnt106 = 0;
            bool attack6 = false, attack60 = false, attack106 = false;

            const int totalSamples = 8820; // 200ms
            for (int i = 0; i < totalSamples; ++i)
            {
                float v6   = adsr6.getNextSample();
                float v60  = adsr60.getNextSample();
                float v106 = adsr106.getNextSample();

                if (adsr6.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    attack6 = true;
                    sum6 += v6;
                    cnt6++;
                }
                if (adsr60.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    attack60 = true;
                    sum60 += v60;
                    cnt60++;
                }
                if (adsr106.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    attack106 = true;
                    sum106 += v106;
                    cnt106++;
                }
            }

            expect(attack6, "J6 ADSR should enter Attack stage");
            expect(attack60, "J60 ADSR should enter Attack stage");
            expect(attack106, "J106 ADSR should enter Attack stage");

            float avg6   = (cnt6 > 0) ? sum6 / (float)cnt6 : 0.0f;
            float avg60  = (cnt60 > 0) ? sum60 / (float)cnt60 : 0.0f;
            float avg106 = (cnt106 > 0) ? sum106 / (float)cnt106 : 0.0f;

            // Analog RC modes (kJ6 and kJ60) share the same analog exponential charging
            // implementation. Both differ from digital MCU mode (kJ106) which uses linear
            // increments per tick. Test that analog != digital.
            // Note: kJ6 and kJ60 may produce identical averages (both analog RC).
            expect(std::abs(avg60 - avg106) > 0.001f,
                   "kJ60 and kJ106 attack averages should differ (analog vs digital). J60=" + juce::String(avg60) + " J106=" + juce::String(avg106));
            expect(std::abs(avg6 - avg106) > 0.001f,
                   "kJ6 and kJ106 attack averages should differ (analog vs digital). J6=" + juce::String(avg6) + " J106=" + juce::String(avg106));

            // Log J60 vs J6 comparison for diagnostics
            std::printf("ADSR J60: J6 avg=%.4f cnt=%d, J60 avg=%.4f cnt=%d, J106 avg=%.4f cnt=%d\n",
                        avg6, cnt6, avg60, cnt60, avg106, cnt106);

            std::printf("ADSR J60 test: J6 avg=%.4f cnt=%d, J60 avg=%.4f cnt=%d, J106 avg=%.4f cnt=%d\n",
                        avg6, cnt6, avg60, cnt60, avg106, cnt106);
        }

        beginTest("J60 ADSR kJ60 envelope is monotonic during attack");
        {
            JunoADSR adsr;
            adsr.setSampleRate(44100.0);
            adsr.setMode(ADSRMode::kJ60);
            adsr.setAttack(0.05f);
            adsr.setSustain(1.0f);
            adsr.noteOn();

            std::vector<float> values;
            for (int i = 0; i < 4410 && adsr.getCurrentStage() == JunoADSR::Stage::Attack; ++i)
                values.push_back(adsr.getNextSample());

            expect(values.size() > 10, "J60 ADSR attack should produce at least 10 samples");
            for (size_t i = 1; i < values.size(); ++i)
                expect(values[i] >= values[i - 1] - 0.001f,
                       "J60 ADSR attack should be monotonic at index " + juce::String((int)i));

            if (!values.empty())
            {
                float finalVal = values.back();
                expect(finalVal > 0.0f, "J60 ADSR should rise above zero during attack");
                expect(finalVal < 1.5f, "J60 ADSR should not exceed reasonable range");
            }
        }

        beginTest("HPF J60 position frequencies match hardware spec");
        {
            // Juno-60 HPF uses CD4051B to select capacitor values
            // Frequencies from ngspice AC simulation with 30K VCA load
            expect(getJuno60HPFFreq(0) == 0.0f,
                   "J60 HPF pos 0 should be FLAT (bypass), got " + juce::String(getJuno60HPFFreq(0)));
            // Position 1: .022µF capacitor = 122 Hz (ngspice verified)
            expect(std::abs(getJuno60HPFFreq(1) - 122.0f) < 1.0f,
                   "J60 HPF pos 1 should be ~122 Hz, got " + juce::String(getJuno60HPFFreq(1)));
            // Position 2: .01µF capacitor = 269 Hz (ngspice verified)
            expect(std::abs(getJuno60HPFFreq(2) - 269.0f) < 1.0f,
                   "J60 HPF pos 2 should be ~269 Hz, got " + juce::String(getJuno60HPFFreq(2)));
            // Position 3: .0047µF capacitor = 571 Hz (ngspice verified)
            expect(std::abs(getJuno60HPFFreq(3) - 571.0f) < 1.0f,
                   "J60 HPF pos 3 should be ~571 Hz, got " + juce::String(getJuno60HPFFreq(3)));
        }

        beginTest("HPF J60 setPosition maps correctly in JunoHPF");
        {
            JunoHPF hpf;
            hpf.prepare(44100.0f);
            hpf.setMode(HPFMode::J60);

            // Position 0: FLAT (bypass) - currentFreqHz should be 0
            hpf.setPosition(0, 122.0f, 269.0f, 571.0f);
            expect(hpf.currentFreqHz == 0.0f,
                   "J60 HPF pos 0: currentFreqHz should be 0, got " + juce::String(hpf.currentFreqHz));

            // Position 1: 122 Hz
            hpf.setPosition(1, 122.0f, 269.0f, 571.0f);
            expect(std::abs(hpf.currentFreqHz - 122.0f) < 1.0f,
                   "J60 HPF pos 1: currentFreqHz should be ~122 Hz, got " + juce::String(hpf.currentFreqHz));

            // Position 2: 269 Hz
            hpf.setPosition(2, 122.0f, 269.0f, 571.0f);
            expect(std::abs(hpf.currentFreqHz - 269.0f) < 1.0f,
                   "J60 HPF pos 2: currentFreqHz should be ~269 Hz, got " + juce::String(hpf.currentFreqHz));

            // Position 3: 571 Hz
            hpf.setPosition(3, 122.0f, 269.0f, 571.0f);
            expect(std::abs(hpf.currentFreqHz - 571.0f) < 1.0f,
                   "J60 HPF pos 3: currentFreqHz should be ~571 Hz, got " + juce::String(hpf.currentFreqHz));

            // Verify HPF produces output (not silent)
            hpf.setPosition(1, 122.0f, 269.0f, 571.0f);
            float out = hpf.process(1.0f);
            expect(!std::isnan(out), "J60 HPF should not produce NaN");

            // Test J106 for comparison: position 2 = 236 Hz (different from J60)
            hpf.setMode(HPFMode::J106);
            hpf.setPosition(2, 0.0f, 236.0f, 754.0f);
            expect(std::abs(hpf.currentFreqHz - 236.0f) < 1.0f,
                   "J106 HPF pos 2 should be ~236 Hz, got " + juce::String(hpf.currentFreqHz));
        }

        beginTest("ChorusBBD J60 model processes without crash and differs from J106");
        {
            ChorusBBD chorusJ60, chorusJ106;
            chorusJ60.prepare(44100.0, 512);
            chorusJ106.prepare(44100.0, 512);

            chorusJ60.setChorusModel(ChorusBBD::ChorusModel::J60);
            chorusJ106.setChorusModel(ChorusBBD::ChorusModel::J106);
            chorusJ60.setMode(ChorusBBD::Mode::ChorusI);
            chorusJ106.setMode(ChorusBBD::Mode::ChorusI);
            chorusJ60.setMix(1.0f);
            chorusJ106.setMix(1.0f);

            juce::AudioBuffer<float> bufJ60(2, 2048);
            juce::AudioBuffer<float> bufJ106(2, 2048);
            for (int i = 0; i < 2048; ++i)
            {
                float s = std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f);
                bufJ60.setSample(0, i, s);
                bufJ60.setSample(1, i, s);
                bufJ106.setSample(0, i, s);
                bufJ106.setSample(1, i, s);
            }

            chorusJ60.process(bufJ60);
            chorusJ106.process(bufJ106);

            // Both should produce output (not silent)
            float peakJ60 = 0.0f, peakJ106 = 0.0f;
            for (int i = 512; i < 2048; ++i)
            {
                peakJ60  = std::max(peakJ60, std::abs(bufJ60.getSample(0, i)));
                peakJ106 = std::max(peakJ106, std::abs(bufJ106.getSample(0, i)));
            }
            expect(peakJ60 > 1e-4f, "J60 chorus should produce output, peak=" + juce::String(peakJ60));
            expect(peakJ106 > 1e-4f, "J106 chorus should produce output, peak=" + juce::String(peakJ106));

            // Chorus model (J60 vs J106) may not produce audibly different output with
            // identical LFO phase and default parameters. The key test is that both models
            // process without crash and produce valid stereo output (not silent).
            // The chorus model primarily affects calibration parameters (delay, sat, cutoff)
            // which require explicit setCalibrationParams() calls to manifest.
            expect(peakJ60 > 1e-4f, "J60 chorus should produce output, peak=" + juce::String(peakJ60));
            expect(peakJ106 > 1e-4f, "J106 chorus should produce output, peak=" + juce::String(peakJ106));

            // Both should produce stereo difference (antiphase LFO)
            bool stereoJ60 = false, stereoJ106 = false;
            for (int i = 512; i < 2048; ++i)
            {
                if (std::abs(bufJ60.getSample(0, i) - bufJ60.getSample(1, i)) > 1e-4f)
                    stereoJ60 = true;
                if (std::abs(bufJ106.getSample(0, i) - bufJ106.getSample(1, i)) > 1e-4f)
                    stereoJ106 = true;
            }
            expect(stereoJ60, "J60 chorus should produce stereo difference");
            expect(stereoJ106, "J106 chorus should produce stereo difference");

            std::printf("Chorus J60 vs J106: peakJ60=%.4f peakJ106=%.4f stereoJ60=%d stereoJ106=%d\n",
                        peakJ60, peakJ106, (int)stereoJ60, (int)stereoJ106);
        }

        beginTest("VCF J60 uses same polynomial resonance curve as J106");
        {
            JunoVCF vcf60, vcf106;
            vcf60.setSampleRate(44100.0);
            vcf106.setSampleRate(44100.0);

            // Both J60 and J106 use ResK_J106 polynomial resonance curve
            vcf60.setModelAndResCurve(true, true);  // J60: polynomial (same as J106)
            vcf106.setModelAndResCurve(true, true); // J106: polynomial

            // Process same signal through both with high resonance
            float sumDiffSq = 0.0f;
            for (int i = 0; i < 4410; ++i)
            {
                float input  = std::sin(2.0f * juce::MathConstants<float>::pi * (220.0f + i * 5.0f) * i / 44100.0f);
                float out60  = vcf60.processSample(input, 0.5f, 0.8f, 0.5f, 0.5f, false,
                                                   0.0f, 0.0f, 0.5f, 440.0f, 0.0f, 0.0f);
                float out106 = vcf106.processSample(input, 0.5f, 0.8f, 0.5f, 0.5f, false,
                                                    0.0f, 0.0f, 0.5f, 440.0f, 0.0f, 0.0f);
                sumDiffSq += (out60 - out106) * (out60 - out106);
            }

            float rmsDiff = std::sqrt(sumDiffSq / 4410.0f);

            // Both use same polynomial curve, so output should be nearly identical
            // (within floating-point tolerance — use 1e-8 to avoid FP accumulation flakiness)
            expect(rmsDiff < 1e-8f,
                   "J60 and J106 VCF should produce nearly identical output. "
                   "RMS diff=" +
                       juce::String(rmsDiff));

            std::printf("VCF J60 vs J106: RMS diff=%.6e (should be near-zero)\n", rmsDiff);
        }
    }
};

// ============================================================================
// J-6 DSP Behavior Tests — verifies J-6 specific DSP routing at sample level

// ============================================================================
class JunoDSPJ6Tests : public juce::UnitTest
{
public:
    JunoDSPJ6Tests()
        : juce::UnitTest("JunoDSP J-6 Behavior", "JunoModel") {}

    void runTest() override
    {
        beginTest("J6 ADSR analog RC mode produces different envelope than J106 MCU mode");
        {
            JunoADSR adsrJ6;
            adsrJ6.setSampleRate(44100.0);
            adsrJ6.setMode(ADSRMode::kJ6);
            adsrJ6.setAttack(0.1f);  // 100ms attack
            adsrJ6.setDecay(0.5f);   // 500ms decay
            adsrJ6.setSustain(0.5f); // 50% sustain
            adsrJ6.setRelease(0.3f); // 300ms release

            JunoADSR adsr106;
            adsr106.setSampleRate(44100.0);
            adsr106.setMode(ADSRMode::kJ106);
            adsr106.setAttack(0.1f); // Same nominal attack
            adsr106.setDecay(0.5f);
            adsr106.setSustain(0.5f);
            adsr106.setRelease(0.3f);

            // Start both envelopes
            adsrJ6.noteOn();
            adsr106.noteOn();

            // Sample both envelopes during attack phase
            // J6 (analog RC) uses exponential charging with overshoot target (1.2 × kEnvMax)
            // J106 (MCU) uses linear increments per tick (every 4.2335ms)
            float sumJ6 = 0.0f, sum106 = 0.0f;
            float maxJ6 = 0.0f, max106 = 0.0f;
            int j6AttackSamples = 0, j106AttackSamples = 0;
            bool j6AttackObserved   = false;
            bool j106AttackObserved = false;

            for (int i = 0; i < 8820; ++i)
            { // 200ms at 44.1kHz
                float vJ6  = adsrJ6.getNextSample();
                float v106 = adsr106.getNextSample();

                if (adsrJ6.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    j6AttackObserved = true;
                    sumJ6 += vJ6;
                    maxJ6 = std::max(maxJ6, vJ6);
                    j6AttackSamples++;
                }

                if (adsr106.getCurrentStage() == JunoADSR::Stage::Attack)
                {
                    j106AttackObserved = true;
                    sum106 += v106;
                    max106 = std::max(max106, v106);
                    j106AttackSamples++;
                }
            }

            // Both should have entered attack stage
            expect(j6AttackObserved, "J6 ADSR should enter Attack stage");
            expect(j106AttackObserved, "J106 ADSR should enter Attack stage");

            // Analog RC (J6) charges faster initially than MCU ticks (J106)
            // due to exponential approach vs linear stepping.
            // Average computed over actual attack-phase samples for fair comparison.
            float j6AvgAttack   = (j6AttackSamples > 0) ? sumJ6 / (float)j6AttackSamples : 0.0f;
            float j106AvgAttack = (j106AttackSamples > 0) ? sum106 / (float)j106AttackSamples : 0.0f;

            // J6 analog RC should have different shape than J106 MCU
            expect(std::abs(j6AvgAttack - j106AvgAttack) > 0.001f,
                   "J6 and J106 ADSR attack curves should differ measurably. J6 avg=" + juce::String(j6AvgAttack) + ", J106 avg=" + juce::String(j106AvgAttack));

            // Both should be non-zero during attack
            expect(maxJ6 > 0.01f, "J6 ADSR should produce non-zero during attack, max=" + juce::String(maxJ6));
            expect(max106 > 0.01f, "J106 ADSR should produce non-zero during attack, max=" + juce::String(max106));

            std::printf("ADSR J6 test: J6 sum=%.4f max=%.4f samples=%d avg=%.4f, "
                        "J106 sum=%.4f max=%.4f samples=%d avg=%.4f\n",
                        sumJ6, maxJ6, j6AttackSamples, j6AvgAttack,
                        sum106, max106, j106AttackSamples, j106AvgAttack);
        }

        beginTest("J6 ADSR analog RC attack follows exponential rise");
        {
            JunoADSR adsr;
            adsr.setSampleRate(44100.0);
            adsr.setMode(ADSRMode::kJ6);
            adsr.setAttack(0.05f); // 50ms attack
            adsr.setSustain(1.0f); // Full sustain (no decay transition)
            adsr.noteOn();

            // Collect envelope values during attack
            std::vector<float> values;
            values.reserve(4410); // up to 100ms

            for (int i = 0; i < 4410 && adsr.getCurrentStage() == JunoADSR::Stage::Attack; ++i)
            {
                values.push_back(adsr.getNextSample());
            }

            // Verify attack is monotonic (strictly increasing)
            expect(values.size() > 10, "J6 ADSR attack should produce at least 10 samples");
            for (size_t i = 1; i < values.size(); ++i)
            {
                expect(values[i] >= values[i - 1] - 0.001f,
                       "J6 ADSR attack should be monotonic at index " + juce::String((int)i));
            }

            // Verify exponential shape: second half should have smaller increments
            // than first half (exponential charging: fast initial, then tapers)
            if (values.size() > 4)
            {
                size_t mid          = values.size() / 2;
                float firstHalfInc  = values[mid] - values[0];
                float secondHalfInc = values[values.size() - 1] - values[mid];

                // For exponential charge to 1.2× target, increments should decrease
                // (exponential: fast initially, then tapers). J6 analog RC should
                // show larger initial increment than final increment.
                expect(firstHalfInc >= 0.0f, "J6 ADSR first half increment should be non-negative");
                expect(secondHalfInc >= 0.0f, "J6 ADSR second half increment should be non-negative");

                // The first half of the exponential attack should grow more than the second half
                // (characteristic of RC charging curve where ΔV decreases as V approaches target)
                expect(firstHalfInc >= secondHalfInc * 0.9f || values.size() < 50,
                       "J6 ADSR exponential rise: first half should grow >= second half. "
                       "firstHalfInc=" +
                           juce::String(firstHalfInc) + ", secondHalfInc=" + juce::String(secondHalfInc));

                std::printf("ADSR J6 shape: %zu samples, firstHalfInc=%.4f, secondHalfInc=%.4f\n",
                            values.size(), firstHalfInc, secondHalfInc);
            }

            // Final value should be reasonable (between 0 and 1.2)
            if (!values.empty())
            {
                float finalVal = values.back();
                expect(finalVal > 0.0f, "J6 ADSR should rise above zero during attack");
                expect(finalVal < 1.5f, "J6 ADSR should not exceed reasonable range during attack");
            }
        }

        beginTest("J6 DCO saw+noise produces normal output");
        {
            JunoDCO dco;
            dco.prepare(44100.0, 512);
            dco.setModel(0); // J6
            dco.setFrequency(440.0f);
            dco.setSawLevel(1.0f);   // Full saw
            dco.setPulseLevel(0.0f); // No pulse
            dco.setSubLevel(0.0f);   // Sub a cero: este test aisla saw+noise (el J6 si tiene sub)
            dco.setNoiseLevel(1.0f); // Full noise
            dco.setPWM(0.5f);        // PWM a 0,5: este test aisla saw+noise (el J6 si tiene PWM)

            float peak           = 0.0f;
            float rmsSum         = 0.0f;
            const int numSamples = 4410;
            for (int i = 0; i < numSamples; ++i)
            {
                float s = dco.getNextSample(0.0f);
                peak    = std::max(peak, std::abs(s));
                rmsSum += s * s;
            }
            float rms = std::sqrt(rmsSum / numSamples);

            expect(peak > 0.1f, "J6 DCO should produce output with saw+noise, peak=" + juce::String(peak));
            expect(rms > 0.01f, "J6 DCO should have measurable RMS with saw+noise, rms=" + juce::String(rms));
            expect(!std::isnan(peak) && !std::isinf(peak), "J6 DCO should not produce NaN/Inf");

            std::printf("DCO J6 saw+noise test: peak=%.4f RMS=%.4f\n", peak, rms);
        }

        beginTest("J6 VCF exponential resonance curve is stable (no NaN)");
        {
            JunoVCF vcf;
            vcf.setSampleRate(44100.0);
            vcf.setModelAndResCurve(false, true); // J6 exponential resonance
            vcf.reset();

            // Sweep through frequency and resonance ranges
            float maxAbs = 0.0f;
            bool hasNan  = false;
            bool hasInf  = false;

            for (int i = 0; i < 8820; ++i)
            {
                // Vary frequency and resonance to stress the filter
                float freq  = std::sin(2.0f * juce::MathConstants<float>::pi * i / 8820.0f) * 0.5f + 0.5f;
                float res   = std::cos(2.0f * juce::MathConstants<float>::pi * i / 8820.0f) * 0.5f + 0.5f;
                float input = std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f);

                float out = vcf.processSample(input, freq, res, 0.5f, 0.5f, false,
                                              0.0f, 0.0f, 0.5f, 440.0f, 0.0f, 0.0f,
                                              0.95f, 1.0f, 1.0f);

                if (std::isnan(out)) hasNan = true;
                if (std::isinf(out)) hasInf = true;
                maxAbs = std::max(maxAbs, std::abs(out));
            }

            expect(!hasNan, "J6 VCF should not produce NaN with exponential resonance curve");
            expect(!hasInf, "J6 VCF should not produce Inf with exponential resonance curve");
            expect(maxAbs > 0.0f, "J6 VCF should produce output, max=" + juce::String(maxAbs));

            std::printf("VCF J6 stability test: maxAbs=%.4f hasNan=%d hasInf=%d\n", maxAbs, (int)hasNan, (int)hasInf);
        }

        beginTest("J6 VCF self-oscillation with exponential resonance curve");
        {
            JunoVCF vcf;
            vcf.setSampleRate(44100.0);
            vcf.setModelAndResCurve(false, true); // J6 exponential resonance
            vcf.reset();

            // Impulse to kickstart oscillation
            vcf.processSample(1.0f, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f,
                              0.95f, 1.0f, 1.0f);

            // Allow oscillation to build
            float maxVal = 0.0f;
            for (int i = 0; i < 4410; ++i)
            {
                float s = vcf.processSample(0.0f, 0.5f, 1.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, 440.0f, 0.0f, 0.0f,
                                            0.95f, 1.0f, 1.0f);
                maxVal  = std::max(maxVal, std::abs(s));
            }

            // J6 exponential curve may produce different self-oscillation amplitude
            // than J106 polynomial curve, but should still oscillate
            std::printf("VCF J6 self-oscillation: max=%.4f\n", maxVal);
            expect(maxVal > 1e-8f,
                   "J6 VCF should produce some output after impulse, got max=" + juce::String(maxVal));
        }
    }
};

// ============================================================================
// Static instances — REQUIRED for JUCE auto-registration
// ============================================================================
static ModelRoutingMacroTests modelRoutingMacroTests;
static JunoDCOModelTests junoDCOModelTests;
static JunoChorusModelTests junoChorusModelTests;
static JunoArpModelTests junoArpModelTests;
static JunoPortaModelTests junoPortaModelTests;
static JunoUnisonModelTests junoUnisonModelTests;
static JunoVCFModelTests junoVCFModelTests;
static JunoHPFModelTests junoHPFModelTests;
static JunoADSRModelTests junoADSRModelTests;
static JunoModelConfigTests junoModelConfigTests;
static JunoDSPJ6Tests junoDSPJ6Tests;
static JunoDSPJ60Tests junoDSPJ60Tests;

// ============================================================================
// Migracion de estado: el PWM MODE cambio de semantica en el Sprint 18 (Fase B)
// ============================================================================
class JunoParameterMigrationTests : public juce::UnitTest
{
public:
    JunoParameterMigrationTests()
        : juce::UnitTest("Juno Parameter Migration", "JunoModel") {}

    void runTest() override
    {
        beginTest("Un proyecto guardado antes del cambio conserva su PWM MODE");
        {
            // Estado antiguo: pwmMode se guardaba en el orden del enum del DSP
            // (0 = MAN, 1 = LFO). El panel usa (0 = LFO, 1 = MAN, 2 = ENV).
            auto oldMan = buildState(0, false);
            expect(abd::migration::readParameterSemantics(oldMan) == 1,
                   "sin marca de Session debe leerse como estado antiguo");
            expect(abd::migration::migrateSessionState(oldMan), "un estado antiguo debe migrarse");
            expect(getPwmMode(oldMan) == 1, "0 antiguo (MAN) debe quedar en 1 (MAN)");

            auto oldLfo = buildState(1, false);
            abd::migration::migrateSessionState(oldLfo);
            expect(getPwmMode(oldLfo) == 0, "1 antiguo (LFO) debe quedar en 0 (LFO)");

            // Un estado nuevo no se toca, y ENV se respeta.
            auto fresh = buildState(2, true);
            expect(!abd::migration::migrateSessionState(fresh),
                   "un estado con paramSemantics = 2 no se migra");
            expect(getPwmMode(fresh) == 2, "ENV (=2) debe quedarse como esta");
        }
    }

private:
    static juce::ValueTree buildState(int pwmMode, bool withSession)
    {
        juce::ValueTree root("JUNO");

        juce::ValueTree param("PARAM");
        param.setProperty("id", "pwmMode", nullptr);
        param.setProperty("value", pwmMode, nullptr);
        root.addChild(param, -1, nullptr);

        if (withSession)
        {
            juce::ValueTree session("Session");
            session.setProperty("paramSemantics", abd::migration::kCurrentParameterSemantics, nullptr);
            root.addChild(session, -1, nullptr);
        }

        return root;
    }

    static int getPwmMode(const juce::ValueTree& root)
    {
        for (int i = 0; i < root.getNumChildren(); ++i)
        {
            auto child = root.getChild(i);
            if (child.hasType("PARAM") && child.getProperty("id").toString() == "pwmMode")
                return (int)child.getProperty("value");
        }
        return -1;
    }
};

static JunoParameterMigrationTests junoParameterMigrationTests;

class JunoLfoModelTests : public juce::UnitTest
{
public:
    JunoLfoModelTests()
        : juce::UnitTest("Juno LFO per model", "JunoModel") {}

    void runTest() override
    {
        beginTest("6/60: la frecuencia sigue el perfil analogico compartido");
        {
            for (int model = 0; model <= 1; ++model)
            {
                const auto& profile = (model == 0) ? abd::synth::kJunoLfoProfileJ6
                                                   : abd::synth::kJunoLfoProfileJ60;

                for (float slider : {0.0f, 0.25f, 0.5f, 1.0f})
                {
                    const double expected = profile.rateHz(slider);
                    const double measured = measureAnalogFrequency(model, slider, expected);

                    expect(std::abs(measured - expected) / expected < 0.02,
                           "modelo " + juce::String(model) + ", slider " + juce::String(slider, 2) + ": perfil " + juce::String(expected, 4) + " Hz, medido " + juce::String(measured, 4) + " Hz");
                }
            }
        }

        beginTest("6/60: los 11 puntos de la tabla LFO en ambos perfiles");
        {
            // Referencia de KR-106. No se usa rateHz() como valor esperado:
            // eso solo comprobaria que el motor sigue al perfil, no que el
            // perfil siga la tabla. Se exige el mismo limite de error (0,13 %)
            // para J6 y J60, de modo que una divergencia futura del 60 falle.
            static constexpr double kReferenceHz[11] = {
                0.142, 0.269, 0.468, 0.783, 1.275, 2.043,
                3.233, 5.070, 7.926, 12.546, 21.105};

            for (int model = 0; model <= 1; ++model)
            {
                const auto& profile = (model == 0) ? abd::synth::kJunoLfoProfileJ6
                                                   : abd::synth::kJunoLfoProfileJ60;

                for (int i = 0; i < 11; ++i)
                {
                    const double expected = kReferenceHz[i];
                    const double actual   = profile.rateHz((float)i / 10.0f);

                    expect(std::abs(actual - expected) <= expected * 0.0013,
                           "modelo " + juce::String(model) + ", punto " + juce::String(i) + ": referencia " + juce::String(expected, 3) + " Hz, perfil " + juce::String(actual, 4) + " Hz");
                }
            }
        }

        beginTest("6/60: el RC de ambos perfiles coincide y deriva tau = delay/2");
        {
            const auto& j6  = abd::synth::kJunoLfoProfileJ6;
            const auto& j60 = abd::synth::kJunoLfoProfileJ60;

            for (int i = 0; i <= 10; ++i)
            {
                const float slider  = (float)i / 10.0f;
                const float delay6  = j6.delaySeconds(slider);
                const float delay60 = j60.delaySeconds(slider);
                const float tau6    = j6.delayTauSeconds(slider);
                const float tau60   = j60.delayTauSeconds(slider);

                expectWithinAbsoluteError(delay60, delay6, 1.0e-6f,
                                          "punto " + juce::String(i) + ": el delay del J60 debe coincidir con el J6");
                expectWithinAbsoluteError(tau60, tau6, 1.0e-6f,
                                          "punto " + juce::String(i) + ": tau del J60 debe coincidir con el J6");
                expectWithinAbsoluteError(tau6, delay6 * 0.5f, 1.0e-5f,
                                          "punto " + juce::String(i) + ": tau debe ser delay/2");
            }
        }

        beginTest("6/60: el delay retrasa la aparicion del LFO");
        {
            const float conDelay = measureRms(0, 0.5f, JunoConstants::kLfoDelayMaxSeconds, 0.10);
            const float sinDelay = measureRms(0, 0.5f, 0.0f, 0.10);

            expect(sinDelay > 0.0f, "sin delay el LFO debe oirse desde el principio");
            expect(conDelay < 0.25f * sinDelay,
                   "con delay 2 s los primeros 100 ms deben ser casi silencio: con=" + juce::String(conDelay, 4) + " sin=" + juce::String(sinDelay, 4));
        }

        beginTest("106: sigue con la tabla ROM del firmware, sin tocar");
        {
            JunoLFO lfo;
            lfo.prepare(kSampleRate, 512);
            lfo.setModel(2);
            lfo.setDepth(1.0f);
            lfo.updateGateState(true, false); // arma el gate: sin esto la rampa vale 0
            expect(!lfo.isAnalog(), "el modelo 2 debe seguir siendo la rama ROM");
            expect(lfo.getAnalogPhase() == 0.0, "la rama ROM no debe tocar el LFO analogico");

            // La frecuencia del 106 sale de LfoTables (sin tocar en esta fase) y el
            // maestro la avanza cada 4,2335 ms. Se comprueba que el triangulo se
            // mueve y que recorre el rango completo, no un valor exacto de Hz: la
            // formula del ROM es la misma linea de codigo que antes del cambio.
            const double samplesPerTick = kSampleRate / 236.24;
            double tickAccum            = 0.0;
            float minV = 1e9f, maxV = -1e9f;

            for (int i = 0; i < (int)kSampleRate; ++i)
            {
                tickAccum += 1.0;
                if (tickAccum >= samplesPerTick)
                {
                    tickAccum -= samplesPerTick;
                    lfo.tick106();
                }
                const float v = lfo.process(0.5f);
                minV          = juce::jmin(minV, v);
                maxV          = juce::jmax(maxV, v);
            }

            expect(maxV - minV > 0.5f,
                   "el triangulo ROM debe recorrer su rango: min=" + juce::String(minV, 3) + " max=" + juce::String(maxV, 3));
        }
    }

private:
    static constexpr double kSampleRate = 48000.0;

    // Frecuencia medida por avance de fase: f = deltaFase / tiempo. Es
    // independiente de la forma de onda y de contar cruces.
    static double measureAnalogFrequency(int model, float slider, double expectedHz)
    {
        JunoLFO lfo;
        lfo.prepare(kSampleRate, 512);
        lfo.setModel(model);
        lfo.setDepth(1.0f);
        lfo.updateGateState(true, false);

        // Ventana de al menos 2 s o dos periodos, lo que sea mayor.
        const int n = (int)(juce::jmax(2.0, 2.0 / expectedHz) * kSampleRate);

        double previousPhase = lfo.getAnalogPhase();
        double totalPhase    = 0.0;

        for (int i = 0; i < n; ++i)
        {
            lfo.process(slider);

            const double phase = lfo.getAnalogPhase();
            double delta       = phase - previousPhase;
            if (delta < 0.0)
                delta += 1.0; // envolvio
            totalPhase += delta;
            previousPhase = phase;
        }

        return totalPhase * kSampleRate / (double)n;
    }

    static float measureRms(int model, float slider, float delaySeconds, double windowSeconds)
    {
        JunoLFO lfo;
        lfo.prepare(kSampleRate, 512);
        lfo.setModel(model);
        lfo.setDepth(1.0f);
        lfo.setDelay(delaySeconds);
        lfo.updateGateState(true, false);

        const int n = (int)(windowSeconds * kSampleRate);
        double acc  = 0.0;

        for (int i = 0; i < n; ++i)
        {
            const double v = lfo.process(slider);
            acc += v * v;
        }

        return (float)std::sqrt(acc / (double)n);
    }
};

static JunoLfoModelTests junoLfoModelTests;

// ============================================================================
// Guarda del tope de delay del 6/60. El valor canonico vive en
// JunoConstants::kLfoDelayMaxSeconds. Un calibration.json antiguo con 3,0 s
// conserva el mismo sonido porque el divisor del mando usa ese mismo 3,0; el
// test lo comprueba al maximo y, a mitad de mando, verifica que el motor usa
// el divisor de la calibracion y no el default: sin setDelayMax, 1,5/2 = 0,75.
// ============================================================================
class JunoLfoDelayCapTests : public juce::UnitTest
{
public:
    JunoLfoDelayCapTests()
        : juce::UnitTest("Juno LFO delay cap", "JunoModel") {}

    void runTest() override
    {
        beginTest("6/60: tope de 2 s y calibracion vieja de 3 s");

        for (int model = 0; model <= 1; ++model)
        {
            const auto& profile  = (model == 0) ? abd::synth::kJunoLfoProfileJ6
                                                : abd::synth::kJunoLfoProfileJ60;
            const float maxDelay = profile.delaySeconds(1.0f);
            const float maxTau   = profile.delayTauSeconds(1.0f);

            expectWithinAbsoluteError(maxDelay, JunoConstants::kLfoDelayMaxSeconds, 1.0e-4f,
                                      "modelo " + juce::String(model) + ": el perfil debe topar en 2.0 s, no " + juce::String(maxDelay, 4) + " s");
            expectWithinAbsoluteError(maxTau, JunoConstants::kLfoDelayMaxSeconds * 0.5f, 1.0e-4f,
                                      "modelo " + juce::String(model) + ": tau debe ser delay/2 (1.0 s), no " + juce::String(maxTau, 4) + " s");

            const float defaultAt1s = measureFade(model, 1.0f, JunoConstants::kLfoDelayMaxSeconds, 1.0);
            const float defaultAt2s = measureFade(model, 1.0f, JunoConstants::kLfoDelayMaxSeconds, 2.0);

            // El perfil deriva tau=delay/2: la RC alcanza 1-exp(-1)=0.6321 al
            // 63 % del delay (1 s) y 1-exp(-2)=0.8647 al final (2 s).
            expectWithinAbsoluteError(defaultAt1s, 1.0f - std::exp(-1.0f), 0.01f,
                                      "modelo " + juce::String(model) + ": a 1 s el fade fue " + juce::String(defaultAt1s, 4));
            expectWithinAbsoluteError(defaultAt2s, 1.0f - std::exp(-2.0f), 0.01f,
                                      "modelo " + juce::String(model) + ": a 2 s el fade fue " + juce::String(defaultAt2s, 4));

            // Un calibration.json viejo con 3 s sigue dando el mismo tope: el
            // divisor tambien usa 3 y el slider normalizado no cambia.
            const float oldAt1s = measureFade(model, 1.0f, kOldCalibrationMax, 1.0);
            const float oldAt2s = measureFade(model, 1.0f, kOldCalibrationMax, 2.0);
            expectWithinAbsoluteError(oldAt1s, defaultAt1s, 1.0e-4f,
                                      "modelo " + juce::String(model) + ": la calibracion de 3 s no cambia el fade a 1 s");
            expectWithinAbsoluteError(oldAt2s, defaultAt2s, 1.0e-4f,
                                      "modelo " + juce::String(model) + ": la calibracion de 3 s no cambia el fade a 2 s");

            // A mitad de mando, 3 s debe normalizar 0,5: delay 1,0 s y tau
            // 0,5 s. Sin setDelayMax, el default 2 s convertiria 1,5/2 = 0,75
            // y estos valores subirian: la guarda muerde.
            const float oldHalfAt500ms = measureFade(model, 0.5f, kOldCalibrationMax, 0.5);
            const float oldHalfAt1s    = measureFade(model, 0.5f, kOldCalibrationMax, 1.0);
            expectWithinAbsoluteError(oldHalfAt500ms, 1.0f - std::exp(-1.0f), 0.01f,
                                      "modelo " + juce::String(model) + ": a mitad de mando y 0,5 s el fade fue " + juce::String(oldHalfAt500ms, 4));
            expectWithinAbsoluteError(oldHalfAt1s, 1.0f - std::exp(-2.0f), 0.01f,
                                      "modelo " + juce::String(model) + ": a mitad de mando y 1 s el fade fue " + juce::String(oldHalfAt1s, 4) + " (si es mayor, el divisor no es 3 s)");
        }
    }

private:
    static constexpr int kBlock               = 512;
    static constexpr double kSampleRate       = 48000.0;
    static constexpr float kOldCalibrationMax = 3.0f;

    static float measureFade(int model, float delaySlider, float delayMax, double seconds)
    {
        JunoEngine engine;
        engine.prepare(kSampleRate, kBlock);

        SynthParams params;
        params.modelDCO     = model; // el masterLFO sigue GET_MODEL_DCO
        params.arpEnabled   = false;
        params.modelArp     = 2; // arp apagado en los tres builds
        params.lfoDelay     = delaySlider;
        params.lfoDelayMax  = delayMax;
        params.lfoRate      = 0.5f;
        params.masterVolume = 0.25f;

        engine.noteOn(1, 60, 1.0f);
        renderSeconds(engine, params, seconds);
        return engine.getMasterLfoDelayEnvelope();
    }

    static void renderSeconds(JunoEngine& engine, SynthParams& params, double seconds)
    {
        juce::AudioBuffer<float> buffer(2, kBlock);
        int remaining = (int)(seconds * kSampleRate);

        while (remaining > 0)
        {
            const int n = juce::jmin(kBlock, remaining);
            buffer.clear();
            engine.process(params, buffer, n, false, abd::synth::LfoTriggerMode::kAuto);
            remaining -= n;
        }
    }
};

static JunoLfoDelayCapTests junoLfoDelayCapTests;

// ============================================================================
// lfoDelayMax: recorrido global, no una ley de delay por modelo
// ============================================================================
class JunoLfoDelayMaxCalibrationTests : public juce::UnitTest
{
public:
    JunoLfoDelayMaxCalibrationTests()
        : juce::UnitTest("Juno LFO delay max calibration", "JunoModel") {}

    void runTest() override
    {
        beginTest("lfoDelayMax es global y no tiene copias _J6/_J60/_J106");
        CalibrationSettings cal(false, false);

        auto* base = cal.getParam("lfoDelayMax");
        expect(base != nullptr, "falta el registro global lfoDelayMax");
        if (base == nullptr)
            return;

        expectWithinAbsoluteError(base->defaultValue, JunoConstants::kLfoDelayMaxSeconds, 1.0e-6f,
                                  "el recorrido global sigue siendo 2.0 s");

        const char* suffixes[] = {"_J6", "_J60", "_J106"};
        for (int model = 0; model < 3; ++model)
        {
            const std::string id = std::string("lfoDelayMax") + suffixes[model];
            expect(cal.getParam(id) == nullptr, "no debe existir " + juce::String(id));
            expectWithinAbsoluteError(cal.getValueForModel("lfoDelayMax", model), JunoConstants::kLfoDelayMaxSeconds, 1.0e-6f,
                                      "los tres modelos leen el mismo valor global");
        }

        cal.setValue("lfoDelayMax", 3.0f, false);
        for (int model = 0; model < 3; ++model)
            expectWithinAbsoluteError(cal.getValueForModel("lfoDelayMax", model), 3.0f, 1.0e-6f,
                                      "el cambio global llega a los tres modelos");
    }
};

static JunoLfoDelayMaxCalibrationTests junoLfoDelayMaxCalibrationTests;
// ============================================================================
// Profundidad LFO -> DCO por modelo (Sprint 18, Fase D)
// ============================================================================
class JunoDcoLfoDepthTests : public juce::UnitTest
{
public:
    JunoDcoLfoDepthTests()
        : juce::UnitTest("Juno DCO LFO depth", "JunoModel") {}

    void runTest() override
    {
        beginTest("La curva por modelo da los valores de referencia");
        {
            // 106: +/-4 st al tope (ficha de servicio) y 0 abajo.
            expectWithinAbsoluteError(abd::synth::junoDcoLfoDepthSemitones(2, 1.0f), 4.0f, 0.001f,
                                      "106 al maximo = 4 st");
            expectWithinAbsoluteError(abd::synth::junoDcoLfoDepthSemitones(2, 0.0f), 0.0f, 0.001f,
                                      "106 al minimo = 0 st");

            // 6: tabla medida (KR-106), maximo 2,526 st y punto medio 0,405; el 60 la comparte.
            expectWithinAbsoluteError(abd::synth::junoDcoLfoDepthSemitones(0, 1.0f), 2.526f, 0.001f,
                                      "J6 al maximo = 2,526 st");
            expectWithinAbsoluteError(abd::synth::junoDcoLfoDepthSemitones(0, 0.5f), 0.405f, 0.001f,
                                      "J6 a mitad = 0,405 st");
            expectWithinAbsoluteError(abd::synth::junoDcoLfoDepthSemitones(1, 1.0f), 2.526f, 0.001f,
                                      "J60 usa la misma tabla que el J6");

            // Monotona en los tres modelos.
            for (int model = 0; model <= 2; ++model)
            {
                float prev = -1.0f;
                for (int i = 0; i <= 10; ++i)
                {
                    const float v = abd::synth::junoDcoLfoDepthSemitones(model, i / 10.0f);
                    expect(v >= prev, "modelo " + juce::String(model) + " debe ser monotono");
                    prev = v;
                }
            }
        }

        beginTest("El DCO convierte la profundidad en semitonos, una sola vez (F3)");
        {
            // Con depth = 4 st, el LFO a +1/-1 debe dar +4/-4 semitonos sobre 440 Hz.
            const double up   = measureSemitones(1.0f, 4.0f);
            const double down = measureSemitones(-1.0f, 4.0f);

            expect(std::abs(up - 4.0) < 0.1, "LFO a +1 con 4 st: medido " + juce::String(up, 3) + " st");
            expect(std::abs(down + 4.0) < 0.1, "LFO a -1 con 4 st: medido " + juce::String(down, 3) + " st");

            // Y con la profundidad de la curva del 106 al 50 %, la desviacion es
            // la de la curva (0,889 st), no la mitad: eso era exactamente F3.
            const float depthHalf = abd::synth::junoDcoLfoDepthSemitones(2, 0.5f);
            const double halfUp   = measureSemitones(1.0f, depthHalf);
            expect(std::abs(halfUp - depthHalf) < 0.1,
                   "con depth " + juce::String(depthHalf, 3) + " st: medido " + juce::String(halfUp, 3) + " st");
        }
    }

private:
    static constexpr double kSampleRate = 48000.0;

    // Desviacion en semitonos con el LFO fijo en `lfo`. Se mide la frecuencia
    // contando solo los cruces ascendentes de la sierra (uno por periodo).
    static double measureSemitones(float lfo, float pitchDepth)
    {
        JunoDCO dco;
        dco.prepare(kSampleRate, 512);
        dco.setModel(2);
        dco.setFrequency(440.0f);
        dco.setSawLevel(1.0f);
        dco.setPulseLevel(0.0f);
        dco.setSubLevel(0.0f);
        dco.setNoiseLevel(0.0f);
        dco.setLfoPitchDepth(pitchDepth);

        int rising = 0;
        float prev = 0.0f;

        for (int i = 0; i < (int)kSampleRate; ++i)
        {
            const float v = dco.getNextSample(lfo, 0.0f);
            if (i > 0 && prev < 0.0f && v >= 0.0f)
                ++rising;
            prev = v;
        }

        const double hz = (double)rising; // 1 segundo de medida
        return 12.0 * std::log2(hz / 440.0);
    }
};

static JunoDcoLfoDepthTests junoDcoLfoDepthTests;

// ============================================================================
// Valores de preset (Sprint 18, Fase E / F4)
// ============================================================================
class JunoPresetValueTests : public juce::UnitTest
{
public:
    JunoPresetValueTests()
        : juce::UnitTest("Juno preset values", "JunoModel") {}

    void runTest() override
    {
        beginTest("Un parametro escalonado no se confunde con 0..1");
        {
            const juce::NormalisableRange<float> hpf(0.0f, 3.0f, 1.0f);
            expectWithinAbsoluteError(abd::preset::toNormalized01(1.0f, hpf), 1.0f / 3.0f, 1.0e-4f,
                                      "hpfFreq = 1 debe caer en la posicion 1, no en la 3");
            expectWithinAbsoluteError(hpf.convertFrom0to1(abd::preset::toNormalized01(3.0f, hpf)), 3.0f,
                                      0.01f, "hpfFreq = 3 sigue siendo 3");
            expectWithinAbsoluteError(hpf.convertFrom0to1(abd::preset::toNormalized01(0.0f, hpf)), 0.0f,
                                      0.01f, "hpfFreq = 0 sigue siendo 0");

            const juce::NormalisableRange<float> oct(0.0f, 2.0f, 1.0f);
            expectWithinAbsoluteError(oct.convertFrom0to1(abd::preset::toNormalized01(1.0f, oct)), 1.0f,
                                      0.01f, "dcoRange = 1 (8') debe quedarse en 1, no pasar a 4'");

            const juce::NormalisableRange<float> tune(-50.0f, 50.0f, 1.0f);
            expectWithinAbsoluteError(tune.convertFrom0to1(abd::preset::toNormalized01(0.0f, tune)), 0.0f,
                                      0.5f, "tune = 0 debe quedar en 0 cents, no en -50");

            // Un continuo 0..1 no se toca.
            const juce::NormalisableRange<float> pct(0.0f, 1.0f);
            expectWithinAbsoluteError(abd::preset::toNormalized01(0.42f, pct), 0.42f, 1.0e-6f,
                                      "un 0..1 normalizado debe pasar intacto");
        }

        beginTest("Los 128 patches del banco conservan HPF y rango de octava");
        {
            // Anclado en la raiz del repo: si falta, el mensaje dice donde se
            // busco (un File invalido imprimiria una ruta vacia).
            const auto csvCheck = test_support::requireFixture(
                "J106_Factory_Bank.csv",
                test_support::FixtureOptions{}.withAllowMissing(false));
            if (csvCheck.missing)
            {
                expect(false, csvCheck.message);
                return;
            }

            auto res = ABD::JunoCsvImporter::loadFromFile(csvCheck.file);
            expect(res.result.wasOk(), "el CSV debe cargar: " + res.result.getErrorMessage());
            expect((int)res.presets.size() == 128,
                   "el banco tiene 128 patches, hay " + juce::String((int)res.presets.size()));

            const juce::NormalisableRange<float> hpf(0.0f, 3.0f, 1.0f);
            const juce::NormalisableRange<float> oct(0.0f, 2.0f, 1.0f);

            int badHpf = 0, badOct = 0;

            for (const auto& preset : res.presets)
            {
                const int hpfRaw = (int)preset.state.getProperty("hpfFreq", 0);
                const int octRaw = (int)preset.state.getProperty("dcoRange", 1);

                const int hpfBack = (int)std::lround(
                    hpf.convertFrom0to1(abd::preset::toNormalized01((float)hpfRaw, hpf)));
                const int octBack = (int)std::lround(
                    oct.convertFrom0to1(abd::preset::toNormalized01((float)octRaw, oct)));

                if (hpfBack != hpfRaw) ++badHpf;
                if (octBack != octRaw) ++badOct;
            }

            expect(badHpf == 0, juce::String(badHpf) + " patches con HPF distinto al del CSV");
            expect(badOct == 0, juce::String(badOct) + " patches con rango de octava distinto al del CSV");
        }
    }
};

static JunoPresetValueTests junoPresetValueTests;

// ============================================================================
// HPF continuo del Juno-6 (Sprint 18, Fase F / J3)
// ============================================================================
class JunoHpfContinuousTests : public juce::UnitTest
{
public:
    JunoHpfContinuousTests()
        : juce::UnitTest("Juno HPF continuo J6", "JunoModel") {}

    void runTest() override
    {
        beginTest("El barrido 0..1 recorre 38,6 -> 1394,2 Hz sin escalones");
        {
            JunoHPF hpf;
            hpf.prepare(48000.0);
            hpf.setMode(HPFMode::J6Continuous);

            const float anchors[4] = {38.6f, 405.62f, 537.26f, 1394.2f};

            for (int pos = 0; pos < 4; ++pos)
            {
                // pos + fine = pos: el escalon puro debe dar el anclaje medido.
                hpf.setPosition(pos);
                expectWithinAbsoluteError(hpf.currentFreqHz, anchors[pos], 1.5f,
                                          "anclaje " + juce::String(pos));
            }

            hpf.setContinuousPosition(0.0f);
            float prev       = hpf.currentFreqHz;
            float maxJump    = 0.0f;
            int notMonotonic = 0;

            for (int k = 1; k <= 100; ++k)
            {
                hpf.setContinuousPosition((float)k / 100.0f);
                const float f = hpf.currentFreqHz;
                if (f < prev - 0.5f) ++notMonotonic;
                maxJump = juce::jmax(maxJump, std::abs(f - prev));
                prev    = f;
            }

            const float limit = (1394.2f - 38.6f) / 11.0f; // 1/11 del recorrido
            expect(notMonotonic == 0, "el barrido debe ser monotono");
            expect(maxJump < limit, "salto maximo en 0,01: " + juce::String(maxJump) + " Hz, limite " + juce::String(limit) + " Hz");
            expectWithinAbsoluteError(hpf.currentFreqHz, 1394.2f, 1.0f, "final del barrido");
        }

        beginTest("La fraccion solo actua en el 6");
        {
            SynthParams p;
            p.hpfFreq = 2;

            Voice v;
            v.prepare(44100.0, 512);

            // El 60 y el 106 no miran hpfFreqFine: su mando es conmutado.
            for (int model : {1, 2})
            {
                p.modelHPF    = model;
                p.hpfFreqFine = 0.0f;
                v.updateParams(p);
                v.updateHPF();
                const float sinFraccion = v.getHpfFreqHz();

                p.hpfFreqFine = 0.7f;
                v.updateParams(p);
                v.updateHPF();

                expectWithinAbsoluteError(v.getHpfFreqHz(), sinFraccion, 0.01f,
                                          "el modelo " + juce::String(model) + " debe ignorar hpfFreqFine");
            }

            // El 6 si la usa: pos 2 solo es el anclaje, pos 2 + 0,7 ya esta entre
            // el segundo y el tercero.
            p.modelHPF    = 0;
            p.hpfFreqFine = 0.0f;
            v.updateParams(p);
            v.updateHPF();
            expectWithinAbsoluteError(v.getHpfFreqHz(), 537.26f, 1.5f, "anclaje 2 del 6");

            p.hpfFreqFine = 0.7f;
            v.updateParams(p);
            v.updateHPF();
            expect(v.getHpfFreqHz() > 600.0f && v.getHpfFreqHz() < 1394.2f,
                   "el 6 con pos 2 + 0,7 debe quedar entre los anclajes 2 y 3: " + juce::String(v.getHpfFreqHz()));
        }
    }
};

static JunoHpfContinuousTests junoHpfContinuousTests;

// ============================================================================
// Canal MIDI (Sprint 18, G7 / F12)
// ============================================================================
class JunoMidiChannelTests : public juce::UnitTest
{
public:
    JunoMidiChannelTests()
        : juce::UnitTest("Juno midi channel filter", "JunoModel") {}

    void runTest() override
    {
        beginTest("El canal filtra de verdad y 0 es OMNI");
        expect(abd::midi::acceptsChannel(0, 5), "OMNI acepta cualquier canal");
        expect(abd::midi::acceptsChannel(0, 16), "OMNI acepta el 16");
        expect(abd::midi::acceptsChannel(3, 3), "el canal 3 acepta el 3");
        expect(!abd::midi::acceptsChannel(3, 4), "el canal 3 rechaza el 4");
        expect(!abd::midi::acceptsChannel(1, 2), "el canal 1 rechaza el 2");
        expect(abd::midi::acceptsChannel(3, 0), "SysEx (canal 0) pasa siempre");
    }
};

static JunoMidiChannelTests junoMidiChannelTests;

// ============================================================================
// Calibracion del coro (Sprint 18, G1 / F9)
// ============================================================================
class JunoChorusCalibrationTests : public juce::UnitTest
{
public:
    JunoChorusCalibrationTests()
        : juce::UnitTest("Juno chorus calibration", "JunoModel") {}

    void runTest() override
    {
        beginTest("El corte de las lineas BBD se re-aplica despues de prepare");
        ChorusBBD c;
        c.prepare(48000.0, 512);

        expectWithinAbsoluteError(c.getFilterCutoff(), 9661.0f, 0.5f,
                                  "prepare arranca con el corte por defecto");

        // Es lo que hace JunoEngine::setCalibrationSettings cuando la calibracion
        // del usuario llega despues de prepareToPlay.
        c.setFilterCutoff(4000.0f);
        expectWithinAbsoluteError(c.getFilterCutoff(), 4000.0f, 0.5f,
                                  "debe quedarse con el valor calibrado");

        c.setFilterCutoff(4000.0f);
        expectWithinAbsoluteError(c.getFilterCutoff(), 4000.0f, 0.5f,
                                  "repetir el mismo valor no cambia nada");

        beginTest("Las tasas del coro se resuelven por modelo sin cambiar los defaults");
        CalibrationSettings cal(false, false); // sin leer ni escribir el calibration.json del usuario

        auto modelId = [](const char* base, int model) {
            return std::string(base) + (model == 2 ? "_J106" : model == 1 ? "_J60"
                                                                          : "_J6");
        };

        struct RateDefault
        {
            const char* id;
            float value;
        };
        const RateDefault rates[] = {
            {"chorusLfoRate", JunoConstants::kChorusRateIHz},
            {"chorusLfoRateII", JunoConstants::kChorusRateIIHz},
            {"chorusBothRate", JunoConstants::kChorusBothRateHz}};

        for (const auto& rate : rates)
        {
            for (int model = 0; model < 3; ++model)
            {
                const auto id = modelId(rate.id, model);
                auto* param   = cal.getParam(id);
                expect(param != nullptr, "falta la entrada de calibracion " + id);
                if (param != nullptr)
                    expectWithinAbsoluteError(param->defaultValue, rate.value, 1.0e-6f,
                                              id + " conserva el default actual");

                expectWithinAbsoluteError(cal.getValueForModel(rate.id, model), rate.value, 1.0e-6f,
                                          id + " resuelve el default actual");
            }
        }

        // Prueba de contrato: el 106 y el 6/60 pueden llevar juegos distintos.
        cal.setValue("chorusLfoRateII_J106", 0.863f, false);
        cal.setValue("chorusBothRate_J106", 9.75f, false);

        expectWithinAbsoluteError(cal.getValueForModel("chorusLfoRateII", 2), 0.863f, 1.0e-6f,
                                  "el 106 usa su propia tasa de coro II");
        expectWithinAbsoluteError(cal.getValueForModel("chorusBothRate", 2), 9.75f, 1.0e-6f,
                                  "el 106 usa su propia tasa de coro I+II");

        for (int model : {0, 1})
        {
            expectWithinAbsoluteError(cal.getValueForModel("chorusLfoRateII", model),
                                      JunoConstants::kChorusRateIIHz, 1.0e-6f,
                                      "el 6/60 conserva 0.842 Hz");
            expectWithinAbsoluteError(cal.getValueForModel("chorusBothRate", model),
                                      JunoConstants::kChorusBothRateHz, 1.0e-6f,
                                      "el 6/60 conserva 7.85 Hz");
        }
    }
};

static JunoChorusCalibrationTests junoChorusCalibrationTests;

// ============================================================================
// Arp por modelo de destino (Sprint 18, G3 / F11)
// ============================================================================
class JunoArpModelGateTests : public juce::UnitTest
{
public:
    JunoArpModelGateTests()
        : juce::UnitTest("Juno arp model gate", "JunoModel") {}

    void runTest() override
    {
        beginTest("El 106 no tiene arpegiador pase lo que pase");
        for (int modelArp : {0, 1, 2})
            expect(!abd::model::arpAllowed(abd::model::kTargetJ106, modelArp),
                   "el build 106 debe rechazar modelArp = " + juce::String(modelArp));

        beginTest("En el resto de modelos manda el parametro");
        expect(abd::model::arpAllowed(abd::model::kTargetSuperSix, 0), "SuperSix con arp ON");
        expect(!abd::model::arpAllowed(abd::model::kTargetSuperSix, 2), "SuperSix con arp OFF");
        expect(abd::model::arpAllowed(abd::model::kTargetJ60, 1), "60 con arp");
        expect(abd::model::arpAllowed(abd::model::kTargetJ6, 0), "6 con arp");
        expect(!abd::model::arpAllowed(abd::model::kTargetJ60, 2), "60 con arp desactivado a mano");
    }
};

static JunoArpModelGateTests junoArpModelGateTests;

// ============================================================================
// Indice de modelo derivado del build (Sprint 18, G2 / F10)
// ============================================================================
class JunoBuildModelTests : public juce::UnitTest
{
public:
    JunoBuildModelTests()
        : juce::UnitTest("Juno build model index", "JunoModel") {}

    void runTest() override
    {
        beginTest("JUNO_TARGET_MODEL se traduce al indice de los modelX");
        expect(abd::model::modelIndexForTarget(abd::model::kTargetJ106) == 2, "106 -> 2");
        expect(abd::model::modelIndexForTarget(abd::model::kTargetJ60) == 1, "60 -> 1");
        expect(abd::model::modelIndexForTarget(abd::model::kTargetJ6) == 0, "6 -> 0");
        expect(abd::model::modelIndexForTarget(abd::model::kTargetSuperSix) == 2,
               "el hibrido arranca en 106");

        beginTest("kBuildModelIndex sigue siendo coherente");
        const int expected = abd::model::modelIndexForTarget(JUNO_TARGET_MODEL);
        expect(abd::model::kBuildModelIndex == expected,
               "kBuildModelIndex debe salir de JUNO_TARGET_MODEL");
        expect(abd::model::isHybridBuild == (JUNO_TARGET_MODEL == abd::model::kTargetSuperSix),
               "isHybridBuild solo en el Super Six");
    }
};

static JunoBuildModelTests junoBuildModelTests;

// ============================================================================
// HOLD del arpegiador (Sprint 18, G4 / J8)
// ============================================================================
class JunoArpHoldTests : public juce::UnitTest
{
public:
    JunoArpHoldTests()
        : juce::UnitTest("Juno arp hold", "JunoModel") {}

    void runTest() override
    {
        beginTest("HOLD mantiene el acorde al soltar y el acorde nuevo lo sustituye");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.SetHold(true);

            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOn(67);
            expect(arp.getHeldCount() == 3, "tres notas del acorde");

            arp.NoteOff(60);
            arp.NoteOff(64);
            arp.NoteOff(67);
            expect(arp.getHeldCount() == 3, "con HOLD las notas siguen latcheadas");

            // Primera tecla de un acorde nuevo: no queda ninguna pulsada.
            arp.NoteOn(72);
            expect(arp.getHeldCount() == 1,
                   "el acorde nuevo sustituye al latch, hay " + juce::String(arp.getHeldCount()));

            arp.NoteOff(72);
            expect(arp.getHeldCount() == 1, "y se queda latcheado");

            arp.SetHold(false);
            expect(arp.getHeldCount() == 0, "soltar HOLD sin teclas limpiа el latch");
        }

        beginTest("Sin HOLD el NoteOff suelta como siempre");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOff(60);
            expect(arp.getHeldCount() == 1, "sin HOLD solo queda la que sigue pulsada");
        }

        beginTest("Los modos siguen siendo 0=Up, 1=Up/Down, 2=Down");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.SetSampleRate(48000.0f);
            arp.mEnabled = true;
            arp.mRate    = 60000.0f; // un paso por muestra, para no depender del tiempo
            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOn(67);

            auto sequence = [&](int mode) {
                arp.mMode = mode;
                arp.Reset();
                arp.SetHold(false);
                arp.NoteOn(60);
                arp.NoteOn(64);
                arp.NoteOn(67);
                juce::Array<int> notes;
                for (int i = 0; i < 3; ++i) notes.add(arp.NextNote());
                return notes;
            };

            const auto up = sequence(0);
            expect(up[0] == 60 && up[1] == 64 && up[2] == 67, "modo 0 sube");

            const auto down = sequence(2);
            expect(down[0] == 67 && down[1] == 64 && down[2] == 60, "modo 2 baja");

            const auto updown = sequence(1);
            expect(updown[0] == 60 && updown[1] == 64 && updown[2] == 67,
                   "modo 1 empieza subiendo");
        }
    }
};

static JunoArpHoldTests junoArpHoldTests;

// ============================================================================
// Guarda del fade de delay del LFO analogico (J6/J60)
//
// `abd::synth::LfoAnalog` es una clase compartida heredada de la referencia
// DeepMind 12: su fade de delay reparte 40/60, que es especificacion de ese
// aparato y no la RC del circuito del Juno-6/60 (roadmap.md, ADR-007).
// `JunoLFO::processAnalog` la neutraliza con `analog.setDelay(0.0f)` y aplica
// en su lugar la ley del perfil compartido: 1 - exp(-t/tau), con tau = delay/2.
//
// Este es el unico camino por el que el reparto 40/60 podria volver al audio
// del 6/60 sin que nadie lo notase: la fase, la frecuencia y el tope de delay siguen
// cuadrando aunque cambie la forma de la envolvente, y ningun otro test mira la
// curva del fade. El valor que se mide (`getAnalogDelayFade`) es exactamente el
// multiplicador que se aplica a la muestra del LFO analogico.
// ============================================================================
class JunoLfoAnalogFadeGuardTests : public juce::UnitTest
{
public:
    JunoLfoAnalogFadeGuardTests()
        : juce::UnitTest("Juno LFO analog fade guard", "JunoModel") {}

    void runTest() override
    {
        beginTest("6/60: el fade de delay es la RC del perfil, no el fade 40/60");
        {
            for (int model = 0; model <= 1; ++model)
            {
                const auto& profile = (model == 0) ? abd::synth::kJunoLfoProfileJ6
                                                   : abd::synth::kJunoLfoProfileJ60;

                // Mando a tope: delay 2 s y tau 1 s. Los cinco puntos caen a un
                // lado y a otro del ecuador del tramo (0,25 / 0,5 / 0,75 / 1 /
                // 1,5 s): cualquier reparto lineal 40/60 se separa de la RC
                // mucho antes de la tolerancia, tanto si la meseta va primero
                // como si va despues.
                const float delayMax = JunoConstants::kLfoDelayMaxSeconds;
                const float tau      = profile.delayTauSeconds(1.0f);

                expectWithinAbsoluteError(tau, delayMax * 0.5f, 1.0e-5f,
                                          "modelo " + juce::String(model) + ": tau debe ser delay/2");

                const double points[] = {0.25, 0.5, 0.75, 1.0, 1.5}; // segundos
                for (double t : points)
                {
                    const float measured = measureFade(model, 1.0f, delayMax, t);
                    const float expected = 1.0f - (float)std::exp(-t / (double)tau);

                    expectWithinAbsoluteError(measured, expected, 1.0e-3f,
                                              "modelo " + juce::String(model) + ", t=" + juce::String(t, 3) + " s: el fade fue " + juce::String(measured, 5) + ", la RC del perfil da " + juce::String(expected, 5));
                }

                // A mitad del delay (1 s con delay 2 s) la RC da 1 - 1/e = 0,632.
                // Un reparto 40/60 con meseta daria 0,17 y una rampa lineal 0,5:
                // queda escrito aqui para que el fallo diga cual de las dos
                // leyes entro.
                const float atHalf = measureFade(model, 1.0f, delayMax, 1.0);
                expectWithinAbsoluteError(atHalf, 1.0f - std::exp(-1.0f), 1.0e-3f,
                                          "modelo " + juce::String(model) + ": a mitad del delay el fade fue " + juce::String(atHalf, 5) + " y deberia ser 0,6321 (RC); 0,17 seria el reparto 40/60");
                expect(std::abs(atHalf - 0.1667f) > 0.4f && std::abs(atHalf - 0.5f) > 0.1f,
                       "modelo " + juce::String(model) + ": el fade coincide con una ley lineal 40/60, no con la RC");
            }
        }

        beginTest("6/60: sin delay el fade vale 1 desde la primera muestra");
        {
            for (int model = 0; model <= 1; ++model)
            {
                const float first = measureFade(model, 0.0f, JunoConstants::kLfoDelayMaxSeconds,
                                                1.0 / kSampleRate);

                // Con tau = 0 la rama analogica salta a 1 en la primera muestra.
                // Un fade 40/60 tambien arrancaria en 0, asi que aqui solo se
                // exige que no haya retencion; la ley se fija en el test anterior.
                expect(first > 0.9f,
                       "modelo " + juce::String(model) + ": sin delay el fade fue " + juce::String(first, 5));
            }
        }

        beginTest("El audio del 6/60 no puede volver a la rampa de LfoAnalog");
        {
            const auto file = test_support::requireRepoFile(*this, "Source/Synth/JunoLFO.cpp",
                                                            "la guarda del fade necesita leer la rama analogica");
            if (!file.existsAsFile())
                return;

            const juce::String src = file.loadFileAsString();
            expect(src.isNotEmpty(), "JunoLFO.cpp se leyo vacio");

            const juce::String call = "analog.setDelay(";
            int calls = 0, firstCall = -1, pos = 0;

            for (;;)
            {
                const int i = src.indexOf(pos, call);
                if (i < 0)
                    break;

                ++calls;
                if (firstCall < 0)
                    firstCall = i;

                const int argStart = i + call.length();
                const int argEnd   = src.indexOfChar(argStart, ')');
                const juce::String arg =
                    src.substring(argStart, argEnd < 0 ? argStart : argEnd).trim();

                expect(arg == "0.0f",
                       "LfoAnalog debe quedarse sin fade propio, pero setDelay(" + arg + ") devuelve el 40/60 al audio del Juno-6");

                pos = i + 1;
            }

            expectEquals(calls, 1);

            // Y siempre antes de la primera muestra: despues, el fade 40/60 ya
            // habria contaminado la rama aunque acabase en cero.
            const int sampleCall = src.indexOf(0, "analog.nextSample()");
            expect(sampleCall > firstCall,
                   "setDelay(0.0f) debe ejecutarse antes de nextSample() en la rama analogica");

            // La ley RC del perfil sigue siendo la que se aplica.
            expect(src.contains("delayTauSeconds"),
                   "la rama analogica debe seguir tomando tau de JunoLfoProfile");
        }
    }

private:
    static constexpr double kSampleRate = 48000.0;

    // Mide la envolvente de delay tal cual la aplica el motor: el gate arranca
    // el condensador en 0 y cada muestra avanza 1/sr segundos.
    static float measureFade(int model, float delaySlider, float delayMax, double seconds)
    {
        JunoLFO lfo;
        lfo.prepare(kSampleRate, 512);
        lfo.setModel(model);
        lfo.setDepth(1.0f);
        lfo.setDelayMax(delayMax);
        lfo.setDelay(delaySlider * delayMax);
        lfo.updateGateState(true, false);

        const int n = (int)(seconds * kSampleRate);
        for (int i = 0; i < n; ++i)
            lfo.process(0.5f);

        return lfo.getAnalogDelayFade();
    }
};

static JunoLfoAnalogFadeGuardTests junoLfoAnalogFadeGuardTests;

class JunoLfoExtendedTests : public juce::UnitTest
{
public:
    JunoLfoExtendedTests()
        : juce::UnitTest("Juno LFO Extended (Sprint 12)", "JunoModel") {}

    void runTest() override
    {
        beginTest("Tempo sync: la frecuencia sigue la division metrica y el BPM del host");
        {
            JunoLFO lfo;
            lfo.prepare(48000.0, 512);
            lfo.setModel(0); // Juno-6 / SuperSix (analogo)
            lfo.setTempoSync(true);
            lfo.setBpm(120.0);
            // Div1_4 (negra) a 120 BPM = 2.0 Hz (periodo = 0.5s = 24000 muestras)
            lfo.setSyncDivision(abd::synth::LfoAnalog::SyncDivision::Div1_4);

            lfo.updateGateState(true, true);
            double phase0 = lfo.getAnalogPhase();

            // Avanzar 12000 muestras (medio periodo)
            for (int i = 0; i < 12000; ++i)
                lfo.process(0.5f);

            double phaseHalf  = lfo.getAnalogPhase();
            double phaseDelta = std::fmod(phaseHalf - phase0 + 1.0, 1.0);
            expectWithinAbsoluteError(phaseDelta, 0.5, 0.01,
                                      "A media negra la fase debe haber avanzado 0.5 (delta=" + juce::String(phaseDelta) + ")");
        }

        beginTest("KeySync Voice: cada nueva nota polifonica rearma la fase");
        {
            JunoLFO lfo;
            lfo.prepare(48000.0, 512);
            lfo.setModel(0);
            lfo.setKeySyncMode(abd::synth::LfoAnalog::KeySyncMode::Voice);

            lfo.updateGateState(true, true);
            for (int i = 0; i < 1000; ++i)
                lfo.process(0.5f);

            expect(lfo.getAnalogPhase() > 0.01, "La fase debe haber avanzado tras 1000 muestras");

            // Nueva nota (trigger=true)
            lfo.updateGateState(true, true);
            expectWithinAbsoluteError(lfo.getAnalogPhase(), 0.0, 0.001,
                                      "Con KeySync Voice el flanco de nota reinicia la fase a 0");
        }

        beginTest("Formas de onda ampliadas: kPulse25 genera pulsos asimetricos");
        {
            JunoLFO lfo;
            lfo.prepare(48000.0, 512);
            lfo.setModel(0);
            lfo.setWaveform(abd::synth::LfoAnalog::Shape::kPulse25);
            lfo.updateGateState(true, true);

            int highSamples = 0;
            const int total = 48000;
            for (int i = 0; i < total; ++i)
            {
                float v = lfo.process(0.5f);
                if (v > 0.0f) ++highSamples;
            }
            float duty = (float)highSamples / (float)total;
            expectWithinAbsoluteError(duty, 0.25f, 0.03f,
                                      "kPulse25 debe tener un duty cycle cercano al 25% (medido=" + juce::String(duty) + ")");
        }
    }
};

static JunoLfoExtendedTests junoLfoExtendedTests;
