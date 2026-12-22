cmake_minimum_required(VERSION 3.22)
project(ABDJUNiO601_Dry VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(JUNIO_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

# 1. ABDShared (100% JUCE-free PluginWrapper + DspCore)
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER ON CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code" "${CMAKE_BINARY_DIR}/ABDShared_build")

# 2. Core DSP C++20 puro (desde DspSources.cmake, 0 JUCE)
include("${JUNIO_ROOT}/DspSources.cmake")

# 3. Engine library + Plugin targets (CLAP, VST3, VST2, Standalone)
add_library(abdjunio601_engine STATIC
    "${CMAKE_CURRENT_LIST_DIR}/JunioPluginAdapter.cpp"
    ${JUNO_CORE_PURE_FULL_SOURCES}
)

target_compile_definitions(abdjunio601_engine PUBLIC
    ABDJUNIO601_PURE_CORE=1
)

target_include_directories(abdjunio601_engine PUBLIC
    "${JUNIO_ROOT}/Source"
    "${JUNIO_ROOT}/../ABDShared/Code"
)

target_link_libraries(abdjunio601_engine PUBLIC
    ABDShared::PluginWrapper
    ABDShared::SynthCore
)

abd_add_synth_plugin(
    TARGET ABDJUNiO601
    OUTPUT_NAME "ABDJUNiO601"
    ENGINE_LIB abdjunio601_engine
    WEBUI_DIST_DIR "${JUNIO_ROOT}/Source/UI/WebUI/dist"
    WEBUI_SOURCE_DIR "${JUNIO_ROOT}/Source/UI/WebUI"
    BUNDLE_IDENTIFIER "com.abdsynths.abdjunio601"
    BUNDLE_VERSION "1.0.0"
    VST3_TUID "414244534A554E4F0000000000000009"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "JUNO"
)

set(JUNIO_ROM_BANK_SIDECAR "${JUNIO_ROOT}/Roland_D50.abdbank")
if(NOT EXISTS "${JUNIO_ROM_BANK_SIDECAR}")
    set(JUNIO_ROM_BANK_SIDECAR "${JUNIO_ROOT}/Tests/fixtures/Roland_D50.abdbank")
endif()
if(EXISTS "${JUNIO_ROM_BANK_SIDECAR}")
    foreach(_tgt IN ITEMS ABDJUNiO601_Standalone ABDJUNiO601_VST3 ABDJUNiO601_CLAP)
        if(TARGET ${_tgt})
            add_custom_command(TARGET ${_tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${_tgt}>/FactoryBanks/ABDJUNiO601"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${JUNIO_ROM_BANK_SIDECAR}" "$<TARGET_FILE_DIR:${_tgt}>/FactoryBanks/ABDJUNiO601/Roland_D50.abdbank"
                COMMENT "Staging Roland_D50.abdbank sidecar seed next to ${_tgt}"
            )
        endif()
    endforeach()
endif()

if(WIN32 AND TARGET ABDJUNiO601_Standalone AND EXISTS "${JUNIO_ROOT}/Resources/icon.rc")
    target_sources(ABDJUNiO601_Standalone PRIVATE "${JUNIO_ROOT}/Resources/icon.rc")
endif()
