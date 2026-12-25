cmake_minimum_required(VERSION 3.22)
project(ABDJUNiO601_Dry VERSION 1.0.0 LANGUAGES C CXX)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(DEFINED ENV{ABDSHARED_CODE_DIR} AND NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "$ENV{ABDSHARED_CODE_DIR}")
endif()
if(NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code")
endif()
set(ABDSHARED_CODE_DIR "${ABDSHARED_CODE_DIR}" CACHE PATH "Path to ABDShared Code directory")

include("${ABDSHARED_CODE_DIR}/PluginWrapper/PluginWrapper.cmake")
abd_init_dry_project()
add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
include("${ABDSHARED_CODE_DIR}/PluginWrapper/SynthFactory.cmake")

set(JUNIO_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
include("${JUNIO_ROOT}/DspSources.cmake")

add_library(abdjunio601_engine STATIC
    "${CMAKE_CURRENT_LIST_DIR}/JunioPluginAdapter.cpp"
    ${JUNO_CORE_PURE_FULL_SOURCES}
)
target_include_directories(abdjunio601_engine PUBLIC "${JUNIO_ROOT}/Source" "${ABDSHARED_CODE_DIR}")
target_link_libraries(abdjunio601_engine PUBLIC ABDShared::PluginWrapper ABDShared::SynthCore)

abd_declare_synth_plugin_from_manifest(
    TARGET ABDJUNiO601
    ROOT_DIR "${JUNIO_ROOT}"
    ENGINE_LIB abdjunio601_engine
    WEBUI_DIST_DIR "${JUNIO_ROOT}/Source/UI/WebUI/dist"
    WEBUI_SOURCE_DIR "${JUNIO_ROOT}/Source/UI/WebUI"
    VERSION "1.0.0"
)

enable_testing()
abd_add_synth_tier1_gate(
    TARGET ABDJUNiO601_Tier1Gate
    PLUGIN_TARGET ABDJUNiO601
    ENGINE_LIB abdjunio601_engine
    GOLDEN_FILE "${JUNIO_ROOT}/Tests/fixtures/golden_audio.json"
)

add_executable(ABDJUNiO601_TapeDecoderTest
    "${JUNIO_ROOT}/Tests/JunoTapeDecoderTest.cpp"
)
target_include_directories(ABDJUNiO601_TapeDecoderTest PRIVATE "${JUNIO_ROOT}/Source" "${ABDSHARED_CODE_DIR}")
target_compile_definitions(ABDJUNiO601_TapeDecoderTest PRIVATE JUNO_TEST_ROOT="${JUNIO_ROOT}")
set_target_properties(ABDJUNiO601_TapeDecoderTest PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_test(NAME ABDJUNiO601_TapeDecoderTest COMMAND ABDJUNiO601_TapeDecoderTest)
