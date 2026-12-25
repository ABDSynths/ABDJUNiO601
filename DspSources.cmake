# ============================================================================
# ABDJUNiO601 - Pure C++20 DSP source lists (0% JUCE, single-source)
#
# Consumed by:
#   - dry/CMakeLists.txt (native CLAP + VST3 + VST2 + AUv2 + Standalone)
#   - wasm/CMakeLists.txt (Emscripten WebAssembly build)
#
# NOTE: CMAKE_CURRENT_LIST_DIR points to the project root.
# ============================================================================

set(JUNO_CORE_PURE_COMMON_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/CalibrationPureStub.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/LfoTables.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/JunoEngine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/JunoEngineRender.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/JunoVoiceAllocation.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/JunoVoiceManager.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/PerformanceState.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Core/SynthEngineCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/ChorusBBD.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoADSR.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoADSRProcess.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoDCO.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoDCORender.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoLFO.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoVCF.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoVCFProcess.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoVoice.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoVoiceParams.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoVoiceRender.cpp"
)

set(JUNO_CORE_PURE_FULL_SOURCES
    ${JUNO_CORE_PURE_COMMON_SOURCES}
    "${CMAKE_CURRENT_LIST_DIR}/Source/Synth/JunoTapeEcho.cpp"
)
