#include "Core/JunoTapeDecoder.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <vector>

namespace
{
std::vector<std::uint8_t> buildSyntheticFskWav(int baudRate, int numPatches)
{
    constexpr double kSr    = 44100.0;
    constexpr double kTwoPi = 6.28318530717958647692;
    const double fSpace     = (baudRate == 340) ? 1360.0 : 1300.0;
    const double fMark      = (baudRate == 340) ? 2380.0 : 2100.0;
    const double spb        = kSr / static_cast<double>(baudRate);

    std::vector<int> bits(static_cast<std::size_t>(0.6 * baudRate), 1);
    for (int p = 0; p < numPatches; ++p)
    {
        std::array<std::uint8_t, 19> frame{};
        for (int j = 0; j < 16; ++j)
            frame[static_cast<std::size_t>(j)] = static_cast<std::uint8_t>((p * 7 + j * 11) & 0x7F);
        frame[16] = 0x1A;
        frame[17] = 0x05;
        int sum   = 0;
        for (int j = 0; j < 18; ++j) sum += frame[static_cast<std::size_t>(j)];
        frame[18] = static_cast<std::uint8_t>(sum & 0x7F);

        for (std::uint8_t b : frame)
        {
            bits.push_back(0);
            for (int k = 0; k < 8; ++k) bits.push_back((b >> k) & 1);
            bits.push_back(1);
            bits.push_back(1);
        }
    }

    const auto totalSamples = static_cast<std::size_t>(std::ceil(static_cast<double>(bits.size()) * spb));
    std::vector<std::uint8_t> wav(44 + totalSamples * 2, 0);
    auto write32 = [&](std::size_t off, std::uint32_t v) {
        wav[off]     = v & 0xFF;
        wav[off + 1] = (v >> 8) & 0xFF;
        wav[off + 2] = (v >> 16) & 0xFF;
        wav[off + 3] = (v >> 24) & 0xFF;
    };
    auto write16 = [&](std::size_t off, std::uint16_t v) {
        wav[off]     = v & 0xFF;
        wav[off + 1] = (v >> 8) & 0xFF;
    };
    std::memcpy(wav.data(), "RIFF", 4);
    write32(4, static_cast<std::uint32_t>(36 + totalSamples * 2));
    std::memcpy(wav.data() + 8, "WAVEfmt ", 8);
    write32(16, 16);
    write16(20, 1);
    write16(22, 1);
    write32(24, 44100);
    write32(28, 88200);
    write16(32, 2);
    write16(34, 16);
    std::memcpy(wav.data() + 36, "data", 4);
    write32(40, static_cast<std::uint32_t>(totalSamples * 2));

    double phase = 0.0;
    for (std::size_t i = 0; i < totalSamples; ++i)
    {
        const auto bitIdx = std::min(bits.size() - 1, static_cast<std::size_t>(static_cast<double>(i) / spb));
        const double freq = bits[bitIdx] ? fMark : fSpace;
        phase += kTwoPi * freq / kSr;
        const auto s16 = static_cast<std::int16_t>(std::sin(phase) * 24000.0);
        write16(44 + i * 2, static_cast<std::uint16_t>(s16));
    }
    return wav;
}
} // namespace

int main()
{
    const auto syn60Wav = buildSyntheticFskWav(340, 8);
    const auto syn60    = JunoTapeDecoder::analyzeWavBytes(syn60Wav.data(), syn60Wav.size());
    if (!syn60.success || syn60.candidates[0].baudRate != 340 || syn60.candidates[0].patches.size() != 8)
    {
        std::cerr << "[FAIL] Synthetic Juno-60 FSK roundtrip failed: success=" << syn60.success
                  << " baud=" << (syn60.candidates.empty() ? 0 : syn60.candidates[0].baudRate)
                  << " patches=" << (syn60.candidates.empty() ? 0 : syn60.candidates[0].patches.size()) << "\n";
        return 1;
    }
    const auto syn106Wav = buildSyntheticFskWav(1200, 8);
    const auto syn106    = JunoTapeDecoder::analyzeWavBytes(syn106Wav.data(), syn106Wav.size());
    if (!syn106.success || syn106.candidates[0].baudRate != 1200 || syn106.candidates[0].patches.size() != 8)
    {
        std::cerr << "[FAIL] Synthetic Juno-106 FSK roundtrip failed\n";
        return 1;
    }
    std::cout << "[SYNTH] J60=8/8 (340B), J106=8/8 (1200B)\n";

    const std::filesystem::path root = JUNO_TEST_ROOT;

    const auto r60 = JunoTapeDecoder::analyzeWavFile(root / "docs" / "Juno-60 (TAPES)" / "JUNO-60 Bank A.wav", 340);
    if (!r60.success || r60.candidates[0].baudRate != 340 || r60.candidates[0].patches.size() < 10)
    {
        std::cerr << "[FAIL] JUNO-60 Bank A.wav expected baud=340 & >= 10 patches, got baud="
                  << (r60.candidates.empty() ? 0 : r60.candidates[0].baudRate)
                  << " patches=" << (r60.candidates.empty() ? 0 : r60.candidates[0].patches.size()) << "\n";
        return 1;
    }
    const auto r60Auto = JunoTapeDecoder::analyzeWavFile(root / "docs" / "Juno-60 (TAPES)" / "JUNO-60 Bank A.wav", 0);
    if (!r60Auto.success)
    {
        std::cerr << "[FAIL] JUNO-60 Bank A.wav auto-detect failed\n";
        return 1;
    }
    std::cout << "[REAL-J60] forced340=" << r60.candidates[0].patches.size()
              << " auto=" << r60Auto.candidates[0].patches.size() << "\n";

    const auto r106 = JunoTapeDecoder::analyzeWavFile(root / "JUNO106" / "original" / "tapes" / "Juno-106_bank_A.wav");
    if (!r106.success || r106.candidates[0].baudRate != 1200 || r106.candidates[0].patches.empty())
    {
        std::cerr << "[FAIL] Juno-106_bank_A.wav decode failed\n";
        return 1;
    }
    std::cout << "[REAL-J106] baud=" << r106.candidates[0].baudRate << " patches=" << r106.candidates[0].patches.size() << "\n";

    const auto rG1 = JunoTapeDecoder::analyzeWavFile(root / "docs" / "JUNO-106 (TAPES)" / "Roland Juno-60 factory programs group 1.wav");
    if (!rG1.success || rG1.candidates[0].baudRate != 1200 || rG1.candidates[0].patches.size() < 40)
    {
        std::cerr << "[FAIL] Roland Juno-60 factory programs group 1.wav decode failed: baud="
                  << (rG1.candidates.empty() ? 0 : rG1.candidates[0].baudRate)
                  << " patches=" << (rG1.candidates.empty() ? 0 : rG1.candidates[0].patches.size()) << "\n";
        return 1;
    }
    std::cout << "[REAL-G1] baud=" << rG1.candidates[0].baudRate << " patches=" << rG1.candidates[0].patches.size() << "\n";

    std::cout << "[PASS] JunoTapeDecoderTest all 4 cases passed.\n";
    return 0;
}
