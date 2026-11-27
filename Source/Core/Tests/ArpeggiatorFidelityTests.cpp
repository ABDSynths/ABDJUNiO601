/**
 * ArpeggiatorFidelityTests.cpp
 * Tests de fidelidad microarquitectónica del arpegiador Juno-6 / Juno-60
 * frente a la ROM del microcontrolador NEC µPD8049C-238 (Sprint 19).
 */

#include "../ArpModelGate.h"
#include "../CalibrationSettings.h"
#include "../JunoVoiceManager.h"
#include "../Synth/JunoArpeggiator.h"

#include <JuceHeader.h>

class ArpeggiatorFidelityTests : public juce::UnitTest
{
public:
    ArpeggiatorFidelityTests()
        : juce::UnitTest("Arpeggiator Fidelity (8049 ROM Exact)", "SynthCore")
    {
    }

    void runTest() override
    {
        beginTest("Up/Down modo 1 no repite extremos en 1 octava (C-E-G)");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 0; // 1 octava
            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOn(67);

            // Secuencia esperada de la ROM: 60 -> 64 -> 67 -> 64 -> 60 -> 64 -> 67 -> 64
            const std::vector<int> expected = {60, 64, 67, 64, 60, 64, 67, 64};
            std::vector<int> observed;
            for (size_t i = 0; i < expected.size(); ++i)
                observed.push_back(arp.NextNote());

            expect(observed == expected,
                   "La secuencia Up/Down no debe duplicar la nota superior (67) ni la inferior (60)");
        }

        beginTest("Up/Down modo 1 en acorde de 2 notas alterna limpiamente (C-E)");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 0; // 1 octava
            arp.NoteOn(60);
            arp.NoteOn(64);

            const std::vector<int> expected = {60, 64, 60, 64, 60, 64};
            std::vector<int> observed;
            for (size_t i = 0; i < expected.size(); ++i)
                observed.push_back(arp.NextNote());

            expect(observed == expected,
                   "Con 2 notas en Up/Down debe alternar 60 y 64 sin repeticiones consecutivas");
        }

        beginTest("Up/Down modo 1 con 1 sola nota no se cuelga y repite la nota");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 0; // 1 octava
            arp.NoteOn(60);

            const std::vector<int> expected = {60, 60, 60, 60};
            std::vector<int> observed;
            for (size_t i = 0; i < expected.size(); ++i)
                observed.push_back(arp.NextNote());

            expect(observed == expected,
                   "Con 1 sola nota en 1 octava debe repetir la nota continuamente");
        }

        beginTest("Up/Down modo 1 con 1 nota en 2 octavas alterna entre octavas");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 1; // 2 octavas (0 y 1)
            arp.NoteOn(60);

            const std::vector<int> expected = {60, 72, 60, 72, 60, 72};
            std::vector<int> observed;
            for (size_t i = 0; i < expected.size(); ++i)
                observed.push_back(arp.NextNote());

            expect(observed == expected,
                   "Con 1 nota y 2 octavas debe alternar octavas sin repetir extremos consecutivamente");
        }

        beginTest("Up/Down en 2 octavas (C-E-G, 10 pasos por ciclo completo)");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 1; // 2 octavas
            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOn(67);

            // Subida: 60, 64, 67, 72, 76, 79 (extremo superior)
            // Bajada (salta 79): 76, 72, 67, 64, 60 (extremo inferior)
            // Subida (salta 60): 64, 67, 72...
            const std::vector<int> expected = {
                60, 64, 67, 72, 76, 79, // subida
                76, 72, 67, 64,         // bajada
                60, 64, 67, 72, 76, 79  // siguiente ciclo
            };
            std::vector<int> observed;
            for (size_t i = 0; i < expected.size(); ++i)
                observed.push_back(arp.NextNote());

            expect(observed == expected,
                   "El ciclo completo de 2 octavas en Up/Down debe tener 10 pasos sin repetir 79 ni 60");
        }

        beginTest("Mutación de notas al vuelo durante el patrón");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.mMode  = 1; // Up/Down
            arp.mRange = 0;
            arp.NoteOn(60);
            arp.NoteOn(64);
            arp.NoteOn(67);

            expect(arp.NextNote() == 60, "Paso 1: 60");
            expect(arp.NextNote() == 64, "Paso 2: 64");

            // Añadir nota 71 (B) mientras el patrón avanza hacia arriba
            arp.NoteOn(71);
            expect(arp.NextNote() == 67, "Paso 3: prosigue a 67");
            expect(arp.NextNote() == 71, "Paso 4: alcanza nueva nota superior 71");
            expect(arp.NextNote() == 67, "Paso 5: rebota hacia abajo a 67 (salta 71)");

            // Soltar la nota 64 mientras va bajando
            arp.NoteOff(64);
            expect(arp.NextNote() == 60, "Paso 6: al no estar 64, la siguiente hacia abajo es 60");
            expect(arp.NextNote() == 67, "Paso 7: rebota hacia arriba a 67 (salta 60 y 64 ya no está)");
        }

        beginTest("Aislamiento estricto de modelo para Juno-106");
        {
            // Juno-106 no tiene arpegiador bajo ninguna circunstancia
            expect(!abd::model::arpAllowed(abd::model::kTargetJ106, 0),
                   "J106 debe rechazar arp incluso con modelArp = 0");
            expect(!abd::model::arpAllowed(abd::model::kTargetJ106, 1),
                   "J106 debe rechazar arp incluso con modelArp = 1");
            expect(!abd::model::arpAllowed(abd::model::kTargetJ106, 2),
                   "J106 debe rechazar arp con modelArp = 2");

            // Juno-6 y Juno-60 sí lo permiten salvo si modelArp == 2
            expect(abd::model::arpAllowed(abd::model::kTargetJ6, 0), "J6 permite arp con modelArp = 0");
            expect(abd::model::arpAllowed(abd::model::kTargetJ60, 1), "J60 permite arp con modelArp = 1");
            expect(!abd::model::arpAllowed(abd::model::kTargetJ60, 2), "J60 respeta modelArp = 2 (off)");
        }

        beginTest("JunoVoiceManager: con 6 teclas sostenidas la 7a roba la voz mas antigua (ROM 8049)");
        {
            ABD::JunoVoiceManager vm;
            vm.prepare(44100.0, 512);
            SynthParams params;
            params.numVoices = 6;
            params.polyMode  = 1;
            vm.updateParams(params);

            // Tocar 6 notas
            const int notes[6] = {58, 60, 62, 64, 66, 68};
            for (int n : notes)
                vm.noteOn(1, n, 0.8f);

            expectEquals(vm.getActiveVoiceCount(), 6, "las 6 notas llenan las 6 voces fisicas");

            // Tocar la 7ª nota
            vm.noteOn(1, 51, 0.8f);

            // La 7ª nota no se descarta: se roba la voz más antigua y el conteo sigue siendo 6
            expectEquals(vm.getActiveVoiceCount(), 6, "la 7a nota entra robando una voz y se mantienen 6 activas");
        }

        beginTest("Secuencia de asignación física: correlativa 0->1->2->3->4->5 en J6/J60 vs alternada en J106");
        {
            // Juno-6 / Juno-60 (modelPoly = 0 o 1)
            {
                ABD::JunoVoiceManager vm;
                vm.prepare(44100.0, 512);
                SynthParams params;
                params.numVoices = 6;
                params.polyMode  = 1;
                params.modelPoly = 0; // J6
                vm.updateParams(params);

                for (int i = 0; i < 6; ++i)
                {
                    vm.noteOn(1, 60 + i * 2, 0.8f);
                    expectEquals(vm.getLastTriggeredVoiceIndex(), i,
                                 "J6 asigna voz correlativa " + juce::String(i));
                }
            }

            // Juno-106 (modelPoly = 2)
            {
                ABD::JunoVoiceManager vm;
                vm.prepare(44100.0, 512);
                SynthParams params;
                params.numVoices = 6;
                params.polyMode  = 1;
                params.modelPoly = 2; // J106
                vm.updateParams(params);

                const int expected106[6] = {0, 2, 4, 1, 3, 5};
                for (int i = 0; i < 6; ++i)
                {
                    vm.noteOn(1, 60 + i * 2, 0.8f);
                    expectEquals(vm.getLastTriggeredVoiceIndex(), expected106[i],
                                 "J106 alterna entre PITs 8253: voz " + juce::String(expected106[i]));
                }
            }
        }

        beginTest("Bypass DAC y micro-dispersión por modelo: continuo en J6/J60 vs cuantizado en J106");
        {
            CalibrationSettings cal(false, false);

            // J6: analógico continuo IR3R01, ~0.35 ms micro-dispersión del 8049
            expectEquals(cal.getValueForModel("adsrDacSteps", 0), 0.0f,
                         "adsrDacSteps_J6 debe ser 0 (continuo analógico)");
            expectWithinAbsoluteError(cal.getValueForModel("staggeredUpdateMaxMs", 0), 0.35f, 0.01f,
                                      "staggeredUpdateMaxMs_J6 debe ser ~0.35 ms");

            // J60: analógico continuo IR3R01, ~0.35 ms micro-dispersión del 8049
            expectEquals(cal.getValueForModel("adsrDacSteps", 1), 0.0f,
                         "adsrDacSteps_J60 debe ser 0 (continuo analógico)");
            expectWithinAbsoluteError(cal.getValueForModel("staggeredUpdateMaxMs", 1), 0.35f, 0.01f,
                                      "staggeredUpdateMaxMs_J60 debe ser ~0.35 ms");

            // J106: 8-bit DAC (IC37 µPD7811) y 2.0 ms refresco
            expectEquals(cal.getValueForModel("adsrDacSteps", 2), 256.0f,
                         "adsrDacSteps_J106 debe ser 256 (DAC de 8 bits)");
            expectWithinAbsoluteError(cal.getValueForModel("staggeredUpdateMaxMs", 2), 2.0f, 0.01f,
                                      "staggeredUpdateMaxMs_J106 debe ser 2.0 ms");
        }

        beginTest("Jitter de sondeo T1 (ROM 8049): dispersión temporal entre 1.0 y 2.1 ms sin sincronización");
        {
            abd::synth::ArpeggiatorJuno arp;
            arp.Reset();
            arp.SetSampleRate(44100.0f);
            arp.mEnabled          = true;
            arp.mSyncToHost       = false;
            arp.mRate             = 120.0f; // 120 steps/min = 2 steps/sec = 22050 samples por paso nominal (500 ms)
            arp.mEnablePollJitter = true;
            arp.NoteOn(60);

            std::vector<int> stepSampleOffsets;
            int totalProcessed = 0;
            const int block    = 64;

            for (int b = 0; b < 1000; ++b) // procesar ~1.45 segundos (3 pasos)
            {
                arp.Process(block, [&](int /*note*/, int offset) { stepSampleOffsets.push_back(totalProcessed + offset); }, [](int, int) {});
                totalProcessed += block;
            }

            expect(stepSampleOffsets.size() >= 3, "Deben haberse disparado al menos 3 pasos");
            if (stepSampleOffsets.size() >= 3)
            {
                // Dispersión absoluta de cada paso respecto a la rejilla nominal (k * 22050):
                // Ventana de sondeo T1 de la ROM 8049: 1.0 a 2.1 ms a 44.1 kHz = 44 a 93 samples
                int jitterPaso1 = stepSampleOffsets[1] - 22050;
                int jitterPaso2 = stepSampleOffsets[2] - 44100;
                expect(jitterPaso1 >= 40 && jitterPaso1 <= 96,
                       "Paso 1 dispersion absoluta dentro de ventana 8049 (1.0-2.1ms): " + juce::String(jitterPaso1) + " samples");
                expect(jitterPaso2 >= 40 && jitterPaso2 <= 96,
                       "Paso 2 dispersion absoluta dentro de ventana 8049 (1.0-2.1ms): " + juce::String(jitterPaso2) + " samples");

                // Y la diferencia entre pasos sucesivos refleja la variacion inter-ciclo
                int delta2 = stepSampleOffsets[2] - stepSampleOffsets[1];
                expect(delta2 >= 22050 - 55 && delta2 <= 22050 + 55,
                       "Delta inter-paso dentro del margen de variacion 8049: " + juce::String(delta2));
            }
        }
    }
};

static ArpeggiatorFidelityTests arpeggiatorFidelityTests;
