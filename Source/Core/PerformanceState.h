#pragma once
#include "JunoPureUtils.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <vector>
// Forward declarations
namespace ABD
{
class JunoVoiceManager;

struct PerformanceState
{
    PerformanceState();
    ~PerformanceState() = default;

    void handleSustain(int value);
    void handleNoteOn(int note);
    void handleNoteOff(int note, JunoVoiceManager& vm);
    void flushSustain(JunoVoiceManager& vm);
    void updateParams(const struct SynthParams& p);

    // 0 = Normal, 1 = SOS (sostenuto), 2 = Toggle
    void setMode(int m) { mode.store(std::clamp(m, 0, 2)); }
    int getMode() const { return mode.load(); }

    JunoPure::JunoSimpleFifo noteOffFifo;
    std::array<int, 256> noteOffBuffer;

    bool isLegatoActive() const { return noteOffFifo.getNumReady() > 0; }

private:
    void pushSustained(int note);
    void latchHeld();
    void releaseLatched();

    std::atomic<bool> sustainPedalActive{false};
    std::atomic<int> mode{0};
    std::array<std::atomic<bool>, 128> heldNotes{};
    std::array<std::atomic<bool>, 128> latchedNotes{};
};
} // namespace ABD
