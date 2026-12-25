#pragma once

#include "TapeTools/JunoTapeDecoder.h"
#include "TapeTools/JunoTapeWavReader.h"

namespace abd::junio601
{
using abd::tape::DecodedTapePatch;
using abd::tape::JunoTapeDecoder;
using abd::tape::TapeAnalysisReport;
using abd::tape::TapeCandidateResult;
using abd::tape::WavLoadResult;
} // namespace abd::junio601

using JunoTapeDecoder = abd::tape::JunoTapeDecoder;
