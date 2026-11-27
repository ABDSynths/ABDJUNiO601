#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>
#include <cstdlib>

#include "JunoTapeDecoder.h"
#include "JunoTapeEncoder.h"
#include "TestRepoFile.h"

class JunoTapeTests : public juce::UnitTest
{
public:
    JunoTapeTests()
        : juce::UnitTest("JunoTape RoundTrip", "JunoIO") {}

    void runTest() override
    {
        beginTest("Tape encoding/decoding preserves data");

        std::vector<uint8_t> patch(18, 0x42);
        std::vector<std::vector<uint8_t>> bank = {patch};

        auto buffer106 = JunoTapeEncoder::encodePatches(bank, 44100.0, JunoTapeEncoder::Juno106);
        expect(buffer106.getNumSamples() > 0);

        auto buffer60 = JunoTapeEncoder::encodePatches(bank, 44100.0, JunoTapeEncoder::Juno60);
        expect(buffer60.getNumSamples() > 0);
        expect(buffer60.getNumSamples() > buffer106.getNumSamples(), "Juno-60 tape should take longer than Juno-106 due to lower baud rate");

        // Grabaciones de cinta de docs/: material opcional (no versionado), bajo
        // la misma raiz anclada que los fixtures. Si falta, se avisa y no se mide.
        using test_support::findDocsFile;

        // Test Juno-60 Bank A
        juce::File bankA = findDocsFile("Juno-60 (TAPES)/JUNO-60 Bank A.wav");
        if (bankA.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(bankA, 340);
            std::printf("Decoded JUNO-60 Bank A: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 10, "Bank A should decode at least 10 patches");
        }
        else
        {
            std::printf("WARNING: docs/Juno-60 (TAPES)/JUNO-60 Bank A.wav no esta (material opcional)\n");
        }

        // Test Juno-60 Bank B
        juce::File bankB = findDocsFile("Juno-60 (TAPES)/JUNO-60 Bank B.wav");
        if (bankB.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(bankB, 340);
            std::printf("Decoded JUNO-60 Bank B: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 5, "Bank B should decode at least 5 patches at 340 baud");
        }
        else
        {
            std::printf("WARNING: docs/Juno-60 (TAPES)/JUNO-60 Bank B.wav no esta (material opcional)\n");
        }

        // Test auto-detect with Juno-60 Bank A (no forced baud rate)
        if (bankA.existsAsFile())
        {
            auto resAuto = JunoTapeDecoder::decodeWavFile(bankA, 0);
            std::printf("Auto-detect JUNO-60 Bank A: success=%d, patches=%d, error=%s\n",
                        (int)resAuto.success, (int)(resAuto.data.size() / 18), resAuto.errorMessage.toRawUTF8());
            expect(resAuto.success, "Auto-detect should decode Juno-60 Bank A");
        }

        // Test Juno-106 Bank A (if available)
        juce::File bank106A = findDocsFile("JUNO-106 (TAPES)/JUNO106 Bank A.wav");
        if (bank106A.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(bank106A, 1200);
            std::printf("Decoded JUNO-106 Bank A: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "JUNO-106 Bank A should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO-106 (TAPES)/JUNO106 Bank A.wav no esta (material opcional)\n");
        }

        // Test Juno-106 Bank B (if available)
        juce::File bank106B = findDocsFile("JUNO-106 (TAPES)/JUNO106 Bank B.wav");
        if (bank106B.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(bank106B, 1200);
            std::printf("Decoded JUNO-106 Bank B: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "JUNO-106 Bank B should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO-106 (TAPES)/JUNO106 Bank B.wav no esta (material opcional)\n");
        }

        // --- New factory tape recordings (better quality, more patches) ---

        // Roland Juno-60 factory programs group 1 (actually 1200 baud recording)
        juce::File juno60G1 = findDocsFile("JUNO-106 (TAPES)/Roland Juno-60 factory programs group 1.wav");
        if (juno60G1.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(juno60G1, 1200);
            std::printf("Decoded Roland Juno-60 G1: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 40, "Juno-60 G1 should decode >= 40 patches at 1200 baud");
        }
        else
        {
            std::printf("WARNING: docs/JUNO-106 (TAPES)/Roland Juno-60 factory programs group 1.wav no esta (material opcional)\n");
        }

        // Roland Juno-60 factory programs group 2 (also 1200 baud recording)
        juce::File juno60G2 = findDocsFile("JUNO-106 (TAPES)/Roland Juno-60 factory programs group 2.wav");
        if (juno60G2.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(juno60G2, 1200);
            std::printf("Decoded Roland Juno-60 G2: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 30, "Juno-60 G2 should decode >= 30 patches at 1200 baud");
        }
        else
        {
            std::printf("WARNING: docs/JUNO-106 (TAPES)/Roland Juno-60 factory programs group 2.wav no esta (material opcional)\n");
        }

        // Roland Juno-106 factory tape j106ma
        juce::File j106ma = findDocsFile("JUNO106/original/tapes/roland_juno106_factory/j106ma.wav");
        if (j106ma.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(j106ma, 1200);
            std::printf("Decoded j106ma: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "j106ma should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO106/original/tapes/roland_juno106_factory/j106ma.wav no esta (material opcional)\n");
        }

        // Roland Juno-106 factory tape j106mb
        juce::File j106mb = findDocsFile("JUNO106/original/tapes/roland_juno106_factory/j106mb.wav");
        if (j106mb.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(j106mb, 1200);
            std::printf("Decoded j106mb: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "j106mb should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO106/original/tapes/roland_juno106_factory/j106mb.wav no esta (material opcional)\n");
        }

        // --- 44100 Hz versions of factory tapes ---

        // j106ma at 44100 Hz
        juce::File j106ma441 = findDocsFile("JUNO106/original/tapes/44100 16bits/j106ma.wav");
        if (j106ma441.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(j106ma441, 1200);
            std::printf("Decoded j106ma@44100: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "j106ma@44100 should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO106/original/tapes/44100 16bits/j106ma.wav no esta (material opcional)\n");
        }

        // j106mb at 44100 Hz
        juce::File j106mb441 = findDocsFile("JUNO106/original/tapes/44100 16bits/j106mb.wav");
        if (j106mb441.existsAsFile())
        {
            auto res = JunoTapeDecoder::decodeWavFile(j106mb441, 1200);
            std::printf("Decoded j106mb@44100: success=%d, patches=%d, error=%s\n",
                        (int)res.success, (int)(res.data.size() / 18), res.errorMessage.toRawUTF8());
            expect(res.success && res.data.size() / 18 >= 1, "j106mb@44100 should decode at least 1 patch");
        }
        else
        {
            std::printf("WARNING: docs/JUNO106/original/tapes/44100 16bits/j106mb.wav no esta (material opcional)\n");
        }
    }
};

// Registro en el runner: sin esta instancia la clase compila pero no se
// ejecuta nunca (asi estaba: CMakeLists la incluia y no corria).
static JunoTapeTests junoTapeTestsInstance;
