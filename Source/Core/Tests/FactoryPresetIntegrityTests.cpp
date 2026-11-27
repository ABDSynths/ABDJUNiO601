#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "../FactoryPresets.h"

#include <array>
#include <cstdint>
#include <iterator>

namespace
{
constexpr int kNumFactoryPatches = 128;
constexpr int kPatchBytes        = 18;

// FNV-1a de 64 bits del banco completo: 128 filas de 18 bytes en el orden de
// JunoPatch (lfoRate ... subOsc, sw1, sw2). Los nombres no forman parte del
// payload y no se incluyen: la referencia FM-106 usa nombres abreviados.
//
// Referencia: FM-106 Librarian.html:1450, FACTORY_PRESETS, con los 128 patches
// raw. Los bytes de switch de este mismo banco se contrastaron ademas con el
// banco J106 de KR-106. El banco local se carga en PresetManager.cpp:955.
constexpr uint64_t kFnvOffset         = 0xcbf29ce484222325ull;
constexpr uint64_t kFnvPrime          = 0x00000100000001b3ull;
constexpr uint64_t kReferenceBankHash = 0xa78dab9d5bafb386ull;

std::array<uint8_t, kPatchBytes> patchBytes(const JunoPatch& p)
{
    return {p.lfoRate, p.lfoDelay, p.lfoToDCO, p.pwm,
            p.noise, p.vcfFreq, p.resonance, p.envAmount,
            p.lfoToVCF, p.kybdTracking, p.vcaLevel, p.attack,
            p.decay, p.sustain, p.release, p.subOsc,
            p.sw1, p.sw2};
}
} // namespace

/**
 * Regresion del banco de fabrica del Juno-106.
 *
 * Cualquier cambio en un slider, en SW1 o en SW2 de cualquiera de los 128
 * patches cambia el FNV-1a y hace fallar la prueba. El hash se calculo desde
 * la referencia externa, no desde FactoryPresets.h, para que una transformacion
 * accidental no pueda "actualizar" la expectativa sin tocar este test.
 */
class JunoFactoryPresetIntegrityTests : public juce::UnitTest
{
public:
    JunoFactoryPresetIntegrityTests()
        : juce::UnitTest("Juno Factory Preset Integrity", "JunoIO") {}

    void runTest() override
    {
        beginTest("los 128 patches de fabrica coinciden con la referencia KR-106/FM-106");

        expectEquals((int)std::size(junoFactoryPatches), kNumFactoryPatches,
                     "el banco debe contener 128 patches");

        uint64_t actualHash = kFnvOffset;
        for (const JunoPatch& patch : junoFactoryPatches)
        {
            const auto bytes = patchBytes(patch);
            for (const uint8_t byte : bytes)
            {
                actualHash ^= byte;
                actualHash *= kFnvPrime;
            }
        }

        expectEquals(actualHash, kReferenceBankHash,
                     "FNV-1a del banco (16 sliders + SW1 + SW2 por patch)");
    }
};

static JunoFactoryPresetIntegrityTests junoFactoryPresetIntegrityTests;
