#include "JunoVoiceManager.h"

namespace ABD
{

int JunoVoiceManager::findFreeVoiceIndex()
{
    auto& voices = allocator.getVoices();
    // [Fidelidad Hardware]
    // En Juno-106 (modelPoly == 2), la alternancia entre los dos chips PIT 8253 usa {0, 2, 4, 1, 3, 5}.
    // En Juno-6 y Juno-60 (modelPoly == 0 y 1), el MCU 8049 rota de forma correlativa secuencial: 0 -> 1 -> 2 -> 3 -> 4 -> 5.
    static constexpr int voiceOrder106[6] = {0, 2, 4, 1, 3, 5};
    if (polyMode == 1)
    {
        int startIndex = nextPoly1Index;
        bool is106     = (currentModelPoly.load() == 2) && (currentActiveVoices == 6);
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            int currentPatternIdx = (startIndex + i) % currentActiveVoices;
            int voiceIdx          = is106 ? voiceOrder106[currentPatternIdx] : currentPatternIdx;
            if (!voices[voiceIdx].isGateOnActive())
            {
                nextPoly1Index = (currentPatternIdx + 1) % currentActiveVoices;
                return voiceIdx;
            }
        }
    }
    else if (polyMode == 2 || polyMode == 3)
    {
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            if (!voices[i].isGateOnActive()) return i;
        }
    }
    return -1;
}

int JunoVoiceManager::findVoiceToSteal()
{
    auto& voices = allocator.getVoices();
    if (polyMode == 2)
    {
        int highestNote = -1;
        int stealIdx    = -1;
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            if (voices[i].isActive())
            {
                int note = voices[i].getCurrentNote();
                if (note > highestNote)
                {
                    highestNote = note;
                    stealIdx    = i;
                }
            }
        }
        if (stealIdx != -1) return stealIdx;
    }
    int oldestIndex       = -1;
    uint64_t minTimestamp = UINT64_MAX;
    for (int i = 0; i < currentActiveVoices; ++i)
    {
        if (voices[i].isActive() && !voices[i].isGateOnActive())
        {
            if (voiceTimestamps[i] < minTimestamp)
            {
                minTimestamp = voiceTimestamps[i];
                oldestIndex  = i;
            }
        }
    }
    if (oldestIndex == -1)
    {
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            if (voices[i].isActive())
            {
                if (voiceTimestamps[i] < minTimestamp)
                {
                    minTimestamp = voiceTimestamps[i];
                    oldestIndex  = i;
                }
            }
        }
    }
    return oldestIndex;
}

void JunoVoiceManager::outputActiveVoiceInfo()
{
}

void JunoVoiceManager::setAllNotesOff()
{
    allocator.allNotesOff();
}

bool JunoVoiceManager::anyVoiceActive() const
{
    return allocator.getNumActiveVoices() > 0;
}

void JunoVoiceManager::setBenderAmount(float v)
{
    auto& voices = allocator.getVoices();
    for (auto& voice : voices) voice.setBender(v);
}

void JunoVoiceManager::setPortamentoEnabled(bool b)
{
    auto& voices = allocator.getVoices();
    for (auto& voice : voices) voice.setPortamentoEnabled(b);
}

void JunoVoiceManager::setPortamentoTime(float v)
{
    auto& voices = allocator.getVoices();
    for (auto& voice : voices) voice.setPortamentoTime(v);
}

void JunoVoiceManager::setPortamentoLegato(bool b)
{
    auto& voices = allocator.getVoices();
    for (auto& voice : voices) voice.setPortamentoLegato(b);
}

} // namespace ABD
