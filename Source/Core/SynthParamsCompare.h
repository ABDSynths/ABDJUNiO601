#pragma once

inline bool SynthParams::isSamePatch(const SynthParams& other, bool includeMetadata) const
{
    const float tol = 0.008f; // [Fix] Increased tolerance for 7-bit SysEx quantization (1/127 approx 0.0078)

    if (includeMetadata)
    {
        if (patchName != other.patchName || author != other.author ||
            category != other.category || tags != other.tags ||
            notes != other.notes || creationDate != other.creationDate ||
            isFavorite != other.isFavorite)
            return false;
    }

    return dcoRange == other.dcoRange &&
           sawOn == other.sawOn &&
           pulseOn == other.pulseOn &&
           std::abs(pwmAmount - other.pwmAmount) < tol &&
           pwmMode == other.pwmMode &&
           std::abs(subOscLevel - other.subOscLevel) < tol &&
           std::abs(noiseLevel - other.noiseLevel) < tol &&
           std::abs(lfoToDCO - other.lfoToDCO) < tol &&
           std::abs(vcfFreq - other.vcfFreq) < tol &&
           std::abs(resonance - other.resonance) < tol &&
           std::abs(envAmount - other.envAmount) < tol &&
           std::abs(attack - other.attack) < tol &&
           std::abs(decay - other.decay) < tol &&
           std::abs(sustain - other.sustain) < tol &&
           std::abs(release - other.release) < tol &&
           std::abs(lfoRate - other.lfoRate) < tol &&
           std::abs(lfoDelay - other.lfoDelay) < tol &&
           chorus1 == other.chorus1 &&
           chorus2 == other.chorus2 &&
           vcaMode == other.vcaMode &&
           std::abs(vcaLevel - other.vcaLevel) < tol &&
           std::abs(lfoToVCF - other.lfoToVCF) < tol &&
           std::abs(kybdTracking - other.kybdTracking) < tol &&
           vcfPolarity == other.vcfPolarity &&
           hpfFreq == other.hpfFreq &&
           std::abs(hpfFreqFine - other.hpfFreqFine) < tol;
}
