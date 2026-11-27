cmake_minimum_required(VERSION 3.22)

project(ABDSimpleJuno106 VERSION 0.0.1)

# CTest a nivel de proyecto: los add_test de las suites estan al final del
# fichero, pero la propiedad tiene que nacer aqui para que ctest encuentre el
# CTestTestfile.cmake en la raiz del build dir (y no solo en un subdirectorio).
enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Model Selection ---
# JUNO_TARGET_MODEL: 0=SuperSix(Hybrid), 1=Juno-106, 2=Juno-60, 3=Juno-6
if(NOT DEFINED JUNO_TARGET_MODEL)
    set(JUNO_TARGET_MODEL 0 CACHE STRING "Model target: 0=SuperSix, 1=J106, 2=J60, 3=J6")
endif()

if(JUNO_TARGET_MODEL EQUAL 1)
    set(PRODUCT_DISPLAY_NAME "ABD JUNiO 601")
    set(PRODUCT_PLUGIN_CODE "J106")
elseif(JUNO_TARGET_MODEL EQUAL 2)
    set(PRODUCT_DISPLAY_NAME "ABD JUNiO 06")
    set(PRODUCT_PLUGIN_CODE "J060")
elseif(JUNO_TARGET_MODEL EQUAL 3)
    set(PRODUCT_DISPLAY_NAME "ABD JUNiO SIX")
    set(PRODUCT_PLUGIN_CODE "J006")
else()
    set(PRODUCT_DISPLAY_NAME "ABD JUNiO Super SIX")
    set(PRODUCT_PLUGIN_CODE "JSSX")
endif()

message(STATUS "Building model: ${PRODUCT_DISPLAY_NAME} (JUNO_TARGET_MODEL=${JUNO_TARGET_MODEL})")

# Orden de busqueda: -DJUCE_PATH, JUCE_PATH del entorno, D:/desarrollos/juce
# (SDK de referencia, JUCE 9), la copia del repo y, por ultimo, C:/JUCE.
# Los .bat pasan -DJUCE_PATH desde scripts\build_env.bat, asi que en la practica
# siempre se compila contra el SDK de referencia.
if(NOT DEFINED JUCE_PATH)
    if(DEFINED ENV{JUCE_PATH})
        set(JUCE_PATH "$ENV{JUCE_PATH}")
    elseif(EXISTS "D:/desarrollos/juce/CMakeLists.txt")
        set(JUCE_PATH "D:/desarrollos/juce")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    else()
        set(JUCE_PATH "C:/JUCE" CACHE PATH "Path to JUCE")
    endif()
endif()

message(STATUS "Using JUCE from: ${JUCE_PATH}")
if(NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${JUCE_PATH}. Please set JUCE_PATH to the JUCE directory.")
endif()

add_subdirectory(${JUCE_PATH} _juce)

# ============================================================
# ABDShared — DspCore, LutDSP, HardwareDrivers, SynthCore
# Prioriza el repositorio canonico ABDShared/Code, con fallback a ABDSharedCode.
# ============================================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code/CMakeLists.txt")
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code")
    message(STATUS "ABDShared: Using canonical Code at ${ABDSHARED_CODE_DIR}")
    add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDSharedCode/CMakeLists.txt")
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ABDSharedCode")
    message(STATUS "ABDShared: Using legacy sibling at ${ABDSHARED_CODE_DIR}")
    add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDSharedCode")
else()
    include(FetchContent)
    FetchContent_Declare(
      ABDShared
      GIT_REPOSITORY https://github.com/ajabadia/ABDShared.git
      GIT_TAG        main
    )
    FetchContent_MakeAvailable(ABDShared)
endif()

option(BUILD_HEADLESS "Build headless version (no GUI)" OFF)

if(BUILD_HEADLESS)
    add_compile_definitions(JUCE_HEADLESS_PLUGIN=1)
    set(PLUGIN_FORMATS Standalone)
else()
    set(PLUGIN_FORMATS Standalone VST3 AU)
endif()

# JUNO_TARGET_MODEL remains directory-scope so both plugin and test targets
# can use it for JunoModelConfig.h product name resolution.
add_compile_definitions(JUNO_TARGET_MODEL=${JUNO_TARGET_MODEL})

# --- Identificador del plugin: de aqui salen los dos CID del bundle VST3 ---
# JUCE deriva los dos CID que declara el bundle (Audio Module Class y Component
# Controller Class) de PLUGIN_MANUFACTURER_CODE + PLUGIN_CODE, y los escribe en
# Contents/Resources/moduleinfo.json. Con PLUGIN_CODE fijo en J106 los dos
# bundles declaraban exactamente lo mismo (hex = ASCII):
#   ABCDEF019182FAEB 41626461 "Abda" 4A313036 "J106"
#   ABCDEF011234ABCD 41626461 "Abda" 4A313036 "J106"
# asi que build_j60 y build_j6 no podian convivir en un host: el segundo se
# quedaba sin cargar. El 6 lleva su propio codigo (J006 -> ...4A303036); el 60
# y el 106 se quedan en J106 a proposito, para no cambiar el identificador de
# los bundles que ya estan instalados.
set(VST3_PLUGIN_CODE "J106")

if(JUNO_TARGET_MODEL EQUAL 3)
    set(VST3_PLUGIN_CODE "${PRODUCT_PLUGIN_CODE}") # J006, del bloque de modelo
endif()

juce_add_plugin(ABDSimpleJuno106
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_DIRECT2D TRUE
    PLUGIN_MANUFACTURER_CODE Abda
    PLUGIN_CODE ${VST3_PLUGIN_CODE}
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "${PRODUCT_DISPLAY_NAME}"
    NEEDS_WEBVIEW2 TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon_big.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon_small.png"
)

# --- moduleinfo.json valido ---
# El POST_BUILD que registra juce_add_plugin (juce_enable_vst3_manifest_step)
# escribe Contents/Resources/moduleinfo.json con las comas finales que imprime
# su helper, y ningun parser estricto lo acepta. Este paso corre despues del
# suyo, sobre el mismo target _VST3, y lo deja en JSON estricto; el detalle esta
# en scripts/sanitize_moduleinfo.cmake.
if(TARGET ABDSimpleJuno106_VST3)
    # Misma ruta que usa el paso de JUCE: el bundle del target _VST3.
    get_target_property(ABD_VST3_BUNDLE ABDSimpleJuno106_VST3 JUCE_PLUGIN_ARTEFACT_FILE)

    add_custom_command(TARGET ABDSimpleJuno106_VST3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            "-DMODULE_INFO=${ABD_VST3_BUNDLE}/Contents/Resources/moduleinfo.json"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/sanitize_moduleinfo.cmake"
        VERBATIM)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/DspSources.cmake")

target_sources(ABDSimpleJuno106 PRIVATE
    # Lista DSP compartida con el build WASM (single-source, anti-drift):
    # DspSources.cmake define JUNO_DSP_SOURCES y JUNO_DSP_SOURCES_WASM.
    # Los .cpp viven en la lista; aqui solo headers y el bloque UI de abajo.

    Source/Core/ABDSimpleJuno106AudioProcessor.h
    Source/Core/PresetManager.h
    Source/Core/SynthParams.h
    Source/Core/ParameterLayout.h
    Source/Core/JunoVoiceManager.h
    Source/Core/JunoTapeDecoder.h
    Source/Core/MidiLearnHandler.h
    Source/Core/JunoSysEx.h
    Source/Core/JunoSysExEngine.h
    Source/Core/JunoProtocol.h
    Source/Core/JunoTests.h
    Source/Core/PerformanceState.h
    Source/Core/JunoEngine.h

    Source/Core/Importers/TalImporter.h
    Source/Core/Importers/JunoTapeImporter.h
    Source/Core/Importers/JunoSysexImporter.h
    Source/Core/Importers/JunoFormatConverter.h
    Source/Core/Importers/JunoCsvImporter.h

    Source/Core/BaseClass/PresetManagerBase.h
    Source/Core/BaseClass/VoiceBase.h
    Source/Core/BaseClass/VoiceAllocator.h
    Source/Core/BaseClass/ADSRGeneric.h
    Source/Core/BaseClass/LFOGeneric.h

    Source/UI/WebView/WebViewEditor.h
    Source/UI/WebView/BridgeActions.h
    Source/UI/WebView/BridgeImport.h
    Source/UI/WebView/BridgeService.h
    Source/UI/WebView/CalibrationBridgeDispatch.h
    Source/UI/WebView/BridgeMenu.h

    Source/Synth/JunoADSR.h
    Source/Synth/JunoDCO.h
    Source/Synth/JunoLFO.h
    Source/Synth/JunoVoice.h
    Source/Synth/JunoVCF.h
    Source/Synth/JunoTapeEcho.h
    Source/Synth/ChorusBBD.h
    ${JUNO_DSP_SOURCES}
)

if(NOT BUILD_HEADLESS)
    target_sources(ABDSimpleJuno106 PRIVATE
        Source/Core/PluginEditor.h
        Source/Core/PluginEditor.cpp
        # UI WebView: el editor real del plugin. Sin estos .cpp el VST3
        # enlaza con 4 simbolos de WebViewEditor sin resolver.
        Source/UI/WebView/WebViewEditor.cpp
        Source/UI/WebView/BridgeActions.cpp
        Source/UI/WebView/BridgeImport.cpp
        Source/UI/WebView/BridgeService.cpp
        Source/UI/WebView/CalibrationBridgeDispatch.cpp
        Source/UI/WebView/BridgeMenu.cpp
        
        Source/UI/JunoBender.h
        Source/UI/JunoBender.cpp
        Source/UI/JunoUIHelpers.h
        Source/UI/PresetBrowser.h
        Source/UI/PresetBrowser.cpp
        Source/UI/PresetBrowserHeaderBar.h
        Source/UI/PresetBrowserHeaderBar.cpp
        Source/UI/ParameterDisplay.h
        
        Source/UI/Sections/JunoSysExDisplay.h
        Source/UI/Sections/JunoSysExDisplay.cpp

        Source/UI/Sections/JunoChorusSection.h
        Source/UI/Sections/JunoChorusSection.h
        Source/UI/Sections/JunoDCOSection.h
        Source/UI/Sections/JunoENVSection.h
        Source/UI/Sections/JunoHPFSection.h
        Source/UI/Sections/JunoLFOSection.h
        Source/UI/Sections/JunoVCASection.h
        Source/UI/Sections/JunoVCFSection.h
        Source/UI/Sections/JunoPerformanceSection.h
        Source/UI/Sections/JunoBankSection.cpp
    )
endif()

# [RESTORE] WebUI Binary Data
juce_add_binary_data(ABDSimpleJuno106_WebUI SOURCES
    Source/UI/WebUI/index.html
    Source/UI/WebUI/modals.js
    Source/UI/WebUI/bridge-core.js
    Source/UI/WebUI/ui-sliders.js
    Source/UI/WebUI/ui-modals.js
    Source/UI/WebUI/smart-import.js
    Source/UI/WebUI/ui-keyboard.js
    Source/UI/WebUI/theme-manager.js
    Source/UI/WebUI/service.js
    Source/UI/WebUI/browser.js
    Source/UI/WebUI/wasm-backend.js
    Source/UI/WebUI/js/dsp-processor.js
    Source/UI/WebUI/style.css
    Source/UI/WebUI/service.css
    Source/UI/WebUI/browser.css
    Source/UI/WebUI/favicon.ico
    Source/UI/WebUI/icon.png
    Source/UI/WebUI/fondo.png
    Source/UI/WebUI/interior.jpg
    Source/UI/WebUI/interior_2.jpg
    Source/UI/WebUI/interior_3.jpg
    Source/UI/WebUI/fondo_sy.png
    Source/UI/WebUI/re201_big_knob.png
    Source/UI/WebUI/silver_re201_normal.png
    Source/UI/WebUI/switch_toggle.png
    Source/UI/WebUI/re201_peak_led.png
    Source/UI/WebUI/re201_vumeter_background.png
    Source/UI/WebUI/knob.png
    Source/UI/WebUI/wood_left.png
    Source/UI/WebUI/wood_right.png
    Source/UI/WebUI/wood_60_left.png
    Source/UI/WebUI/wood_60_right.png
    Source/UI/WebUI/wood_6_left.png
    Source/UI/WebUI/wood_6_right.png
    Source/UI/WebUI/metal_106_left.png
    Source/UI/WebUI/metal_106_right.png
    Source/UI/WebUI/slider_cap.png
    Source/UI/WebUI/slider_slot.png
    Source/UI/WebUI/led_off.png
    Source/UI/WebUI/led_on.png
    Source/UI/WebUI/switch_up.png
    Source/UI/WebUI/switch_down.png
    Source/UI/WebUI/SevenSegment.ttf
    Source/UI/WebUI/microgrammanormal.ttf
    Source/UI/WebUI/button_blue.png
    Source/UI/WebUI/button_blue_off.png
    Source/UI/WebUI/button_blue_on.png
    Source/UI/WebUI/button_grey_off.png
    Source/UI/WebUI/button_grey_on.png
    Source/UI/WebUI/button_orange.png
    Source/UI/WebUI/button_orange_off.png
    Source/UI/WebUI/button_orange_on.png
    Source/UI/WebUI/button_red_off.png
    Source/UI/WebUI/button_red_on.png
    Source/UI/WebUI/button_white.png
    Source/UI/WebUI/button_white_off.png
    Source/UI/WebUI/button_white_on.png
    
    Source/UI/WebUI/assets/led/0.png
    Source/UI/WebUI/assets/led/1.png
    Source/UI/WebUI/assets/led/2.png
    Source/UI/WebUI/assets/led/3.png
    Source/UI/WebUI/assets/led/4.png
    Source/UI/WebUI/assets/led/5.png
    Source/UI/WebUI/assets/led/6.png
    Source/UI/WebUI/assets/led/7.png
    Source/UI/WebUI/assets/led/8.png
    Source/UI/WebUI/assets/led/9.png
    Source/UI/WebUI/assets/led/A.png
    Source/UI/WebUI/assets/led/B.png
    Source/UI/WebUI/assets/led/C.png
    Source/UI/WebUI/assets/led/D.png
    Source/UI/WebUI/assets/led/DASH.png
    Source/UI/WebUI/assets/led/E.png
    Source/UI/WebUI/assets/led/F.png
    Source/UI/WebUI/assets/led/G.png
    Source/UI/WebUI/assets/led/H.png
    Source/UI/WebUI/assets/led/I.png
    Source/UI/WebUI/assets/led/J.png
    Source/UI/WebUI/assets/led/K.png
    Source/UI/WebUI/assets/led/L.png
    Source/UI/WebUI/assets/led/M.png
    Source/UI/WebUI/assets/led/N.png
    Source/UI/WebUI/assets/led/O.png
    Source/UI/WebUI/assets/led/P.png
    Source/UI/WebUI/assets/led/Q.png
    Source/UI/WebUI/assets/led/R.png
    Source/UI/WebUI/assets/led/S.png
    Source/UI/WebUI/assets/led/SPACE.png
    Source/UI/WebUI/assets/led/T.png
    Source/UI/WebUI/assets/led/U.png
    Source/UI/WebUI/assets/led/V.png
    Source/UI/WebUI/assets/led/W.png
    Source/UI/WebUI/assets/led/X.png
    Source/UI/WebUI/assets/led/Y.png
    Source/UI/WebUI/assets/led/Z.png
    
    Source/UI/WebUI/css/about.css
    Source/UI/WebUI/css/base.css
    Source/UI/WebUI/css/controls.css
    Source/UI/WebUI/css/engine.css
    Source/UI/WebUI/css/header.css
    Source/UI/WebUI/css/keyboard.css
    Source/UI/WebUI/css/performance.css
    Source/UI/WebUI/css/sidebar.css
    Source/UI/WebUI/css/settings.css
    Source/UI/WebUI/css/vars.css
)
message(STATUS "Registering WebUI assets for BinaryData from Source/UI/WebUI/")


target_include_directories(ABDSimpleJuno106 PRIVATE 
    Source
    Source/Core
    Source/Core/BaseClass
    Source/UI
    Source/UI/WebView
    Source/Core/Importers
    "${CMAKE_CURRENT_BINARY_DIR}/ABDSimpleJuno106_artefacts/JuceLibraryCode"
)

juce_generate_juce_header(ABDSimpleJuno106)

target_compile_definitions(ABDSimpleJuno106
    PUBLIC
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        JUCE_DIRECT2D=1
)

# COMPILING_JUNO* defines are target-scoped to ABDSimpleJuno106 only.
# JunoUnitTests runs in Super Six (hybrid) mode — no fixed compile-time defines,
# so GET_MODEL_* macros use runtime values from SynthParams members.
if(JUNO_TARGET_MODEL EQUAL 1)
    target_compile_definitions(ABDSimpleJuno106 PRIVATE COMPILING_JUNO106)
elseif(JUNO_TARGET_MODEL EQUAL 2)
    target_compile_definitions(ABDSimpleJuno106 PRIVATE COMPILING_JUNO60)
elseif(JUNO_TARGET_MODEL EQUAL 3)
    target_compile_definitions(ABDSimpleJuno106 PRIVATE COMPILING_JUNO6)
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Linux")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(JUCE_LINUX_DEPS REQUIRED freetype2 alsa x11 xext xinerama webkit2gtk-4.0 gtk+-3.0)
    target_link_libraries(ABDSimpleJuno106 PRIVATE ${JUCE_LINUX_DEPS_LIBRARIES})
    target_include_directories(ABDSimpleJuno106 PRIVATE ${JUCE_LINUX_DEPS_INCLUDE_DIRS})
endif()

target_link_libraries(ABDSimpleJuno106
    PRIVATE
        ABDShared::LutDSP
        ABDShared::DspCore
        ABDShared::SynthCore
        ABDShared::HardwareDrivers
        ABDSimpleJuno106_WebUI
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_audio_devices
        juce::juce_audio_basics
        juce::juce_gui_extra
        juce::juce_gui_basics
        juce::juce_graphics
        juce::juce_events
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# --- Unit Tests Target ---
juce_add_console_app(JunoUnitTests
    PRODUCT_NAME "JunoUnitTests"
)
juce_generate_juce_header(JunoUnitTests)

target_sources(JunoUnitTests PRIVATE
    Source/Core/JunoUnitTests.cpp
    Source/Core/Tests/DCOTests.cpp
    Source/Core/Tests/PresetBrowserTests.cpp
    Source/Core/Tests/ADSRTests.cpp
    Source/Core/Tests/VCFTests.cpp
    Source/Core/Tests/SustainModeTests.cpp
    Source/Core/Tests/EnvelopeTimingTests.cpp
    Source/Core/Tests/ChorusTests.cpp
    Source/Core/Tests/SysExTests.cpp
    Source/Core/Tests/TapeTests.cpp
    Source/Core/Tests/FormatConverterTests.cpp
    Source/Core/Tests/SmartTapeTests.cpp
    Source/Core/Tests/MemoryTests.cpp
    Source/Core/Tests/UnisonTests.cpp
    Source/Core/Tests/DCBCorrectorTests.cpp
    Source/Core/Tests/SmartImportHtmlTests.cpp
    Source/Core/Tests/ModelRoutingTests.cpp
    Source/Core/Tests/RenderFingerprintTests.cpp
    Source/Core/Tests/Juno6SensitivityTests.cpp
    Source/Core/Tests/FactoryPresetIntegrityTests.cpp
    Source/Core/Tests/ParameterLayoutTests.cpp
    Source/Core/Tests/WebUiResourceTests.cpp
    Source/Core/Tests/TapeEchoTests.cpp
    Source/Core/Tests/LfoTablesTests.cpp
    Source/Core/Tests/MidiLearnTests.cpp
    Source/Core/Tests/CalibrationMigrationTests.cpp
    Source/Core/Tests/CalibrationTablesTests.cpp
    Source/Core/Tests/CalibrationBridgeTests.cpp
    Source/UI/WebView/CalibrationBridgeDispatch.cpp
    Source/Core/Tests/FixturePolicyTests.cpp
    Source/Core/Tests/StrictCsvTests.cpp
    Source/Core/Tests/BaselineCoverageTests.cpp
    Source/Core/Tests/BaselineManifestTests.cpp
    Source/Core/Tests/ParameterEffectTests.cpp
    Source/Core/Tests/ArpeggiatorFidelityTests.cpp
    Source/Synth/JunoTapeEcho.cpp
    Source/Synth/JunoDCO.cpp
    Source/Synth/JunoADSR.cpp
    Source/Synth/JunoVCF.cpp
    Source/Synth/ChorusBBD.cpp
    Source/Synth/JunoLFO.cpp
    Source/Synth/JunoVoice.cpp
    Source/Core/JunoSysExEngine.cpp
    Source/Core/LfoTables.cpp
    Source/Core/CalibrationSettings.cpp
    Source/Core/PresetManager.cpp
    Source/Core/JunoVoiceManager.cpp
    Source/Core/PerformanceState.cpp
    Source/Core/JunoEngine.cpp
    Source/Core/Importers/TalImporter.cpp
    Source/Core/Importers/JunoTapeImporter.cpp
    Source/Core/Importers/JunoSysexImporter.cpp
    Source/Core/Importers/JunoFormatConverter.cpp
    Source/Core/Importers/JunoCsvImporter.cpp
)

target_link_libraries(JunoUnitTests PRIVATE
    ABDShared::LutDSP
    ABDShared::DspCore
    ABDShared::SynthCore
    ABDShared::HardwareDrivers
    juce::juce_audio_basics
    juce::juce_audio_processors
    juce::juce_audio_formats
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

target_include_directories(JunoUnitTests PRIVATE
    Source
    Source/Core
    Source/Core/BaseClass
    Source/Core/Importers
    Source/Synth
    "${CMAKE_CURRENT_BINARY_DIR}/JunoUnitTests_artefacts/JuceLibraryCode"
)

# El target de pruebas tambien necesita ejercitar la rama de modelo de
# `loadFromPath` (rechazo en builds de un solo modelo). Se expone mediante
# macros propias para no arrastrar COMPILING_JUNO* a SynthParams ni cambiar
# el comportamiento del plugin: en Super Six (modelo 0) no se define nada y
# las pruebas quedan en modo hibrido, como antes.
if(JUNO_TARGET_MODEL EQUAL 1)
    target_compile_definitions(JunoUnitTests PRIVATE JUNO_TEST_SINGLE_MODEL=1 JUNO_TEST_MODEL=1)
elseif(JUNO_TARGET_MODEL EQUAL 2)
    target_compile_definitions(JunoUnitTests PRIVATE JUNO_TEST_SINGLE_MODEL=1 JUNO_TEST_MODEL=2)
elseif(JUNO_TARGET_MODEL EQUAL 3)
    target_compile_definitions(JunoUnitTests PRIVATE JUNO_TEST_SINGLE_MODEL=1 JUNO_TEST_MODEL=3)
endif()

# --- Sello de build de JunoUnitTests ---
# Genera un header con commit, modelo, hash del contenido de los .cpp del
# target y fecha. El runner lo imprime al arrancar y compara la fecha del
# ejecutable con la del fichero compilado mas nuevo de Source/ (extensiones de
# C/C++; los .js/.css/.html de Source/UI/WebUI no entran en este target); con
# JUNO_REQUIRE_FRESH=1 un binario obsoleto aborta antes de ejecutar pruebas.
if(JUNO_TARGET_MODEL EQUAL 0)
    set(JUNO_STAMP_MODEL_NAME "Super Six")
elseif(JUNO_TARGET_MODEL EQUAL 1)
    set(JUNO_STAMP_MODEL_NAME "Juno-106")
elseif(JUNO_TARGET_MODEL EQUAL 2)
    set(JUNO_STAMP_MODEL_NAME "Juno-60")
elseif(JUNO_TARGET_MODEL EQUAL 3)
    set(JUNO_STAMP_MODEL_NAME "Juno-6")
else()
    set(JUNO_STAMP_MODEL_NAME "Desconocido")
endif()

set(JUNO_BUILD_STAMP_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(JUNO_BUILD_STAMP_HEADER "${JUNO_BUILD_STAMP_DIR}/JunoBuildStamp.h")
set(JUNO_BUILD_STAMP_SOURCES_FILE "${JUNO_BUILD_STAMP_DIR}/JunoBuildStampSources.txt")
file(MAKE_DIRECTORY "${JUNO_BUILD_STAMP_DIR}")

get_target_property(JUNO_TEST_SOURCES JunoUnitTests SOURCES)
set(JUNO_STAMP_SOURCES "")
foreach(src IN LISTS JUNO_TEST_SOURCES)
    get_filename_component(abs "${src}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    # El propio header generado y los headers de JUCE no son unidades de
    # compilacion del repo: fuera del hash para que no dependa del build dir.
    if(abs STREQUAL JUNO_BUILD_STAMP_HEADER OR NOT abs MATCHES "\\.(cpp|cc|cxx)$")
        continue()
    endif()
    list(APPEND JUNO_STAMP_SOURCES "${abs}")
endforeach()
list(REMOVE_DUPLICATES JUNO_STAMP_SOURCES)
list(SORT JUNO_STAMP_SOURCES)
string(REPLACE ";" "\n" JUNO_STAMP_SOURCES_TEXT "${JUNO_STAMP_SOURCES}")
file(WRITE "${JUNO_BUILD_STAMP_SOURCES_FILE}" "${JUNO_STAMP_SOURCES_TEXT}\n")

add_custom_command(
    OUTPUT "${JUNO_BUILD_STAMP_HEADER}"
    COMMAND ${CMAKE_COMMAND}
        "-DREPO_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DOUTPUT=${JUNO_BUILD_STAMP_HEADER}"
        "-DSOURCE_LIST_FILE=${JUNO_BUILD_STAMP_SOURCES_FILE}"
        "-DMODEL=${JUNO_TARGET_MODEL}"
        "-DMODEL_NAME=${JUNO_STAMP_MODEL_NAME}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateBuildStamp.cmake"
    DEPENDS ${JUNO_STAMP_SOURCES} "${JUNO_BUILD_STAMP_SOURCES_FILE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateBuildStamp.cmake"
    COMMENT "Generando sello de build de JunoUnitTests (commit, modelo, hash)"
    VERBATIM)

target_sources(JunoUnitTests PRIVATE "${JUNO_BUILD_STAMP_HEADER}")
set_source_files_properties("${JUNO_BUILD_STAMP_HEADER}" PROPERTIES GENERATED TRUE)
target_include_directories(JunoUnitTests PRIVATE "${JUNO_BUILD_STAMP_DIR}")

# --- CTest: un solo punto de entrada para las dos suites ---
# Registra los ejecutables para que `ctest -R <nombre>` funcione como describe
# la documentacion de ABDShared, en vez de invocar los .exe a mano:
#
#   ctest --test-dir build_supersix -C Release -R JunoUnitTests --output-on-failure
#   ctest --test-dir build_supersix -C Release -R ABDShared_SynthCore_Tests --output-on-failure
#
# WORKING_DIRECTORY es la raiz del repo: JunoUnitTests resuelve .repo-root
# (o JUNO_REPO_ROOT) subiendo desde el cwd para encontrar fixtures y lineas base;
# desde el build dir tambien lo encontraria, pero un build fuera del arbol no.
# $<TARGET_FILE:...> apunta al ejecutable real de cada configuracion, con lo que
# el mismo add_test vale para VS multi-config y para Makefiles.
# Se registra la suite COMPLETA: sin `--only` ni filtro de clase. Cada build
# dir (build_j106, build_j60, build_j6, build_supersix) ejecuta todas las
# clases sobre el modelo con el que se configuro, incluida la de migracion.
# La etiqueta identifica el modelo con el que se configuro ESTE build dir (cada
# uno tiene uno solo): deja el modelo explicito en el log de CTest y permite
# filtrar con `-L juno-model-N` dentro del dir. En un dir de otro modelo ese
# filtro no selecciona ninguna prueba: no cambia de modelo ni de build dir.
add_test(NAME JunoUnitTests COMMAND $<TARGET_FILE:JunoUnitTests>
         WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
set_tests_properties(JunoUnitTests PROPERTIES
    LABELS "juno-model-${JUNO_TARGET_MODEL}")

# Banco local opcional del Juno-6. El script sale con 0 y avisa cuando
# JUNO6_PATCHES_PATH no esta definido; con la variable presente ejecuta sus
# tres escenarios (tamano incorrecto, banco valido y dump falso).
# Se pasa el ejecutable de la configuracion actual para que funcione igual
# con Visual Studio multi-config y con Makefiles.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME Juno6LocalBank
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_local_bank.py"
                     "$<TARGET_FILE:JunoUnitTests>"
             WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(Juno6LocalBank PROPERTIES LABELS "optional;local-bank")
else()
    message(STATUS "ctest: Juno6LocalBank sin registrar (no se encontro Python3)")
endif()

# La suite del hermano solo existe si el configure pasa
# ABDSHARED_BUILD_SYNTHCORE_TESTS=ON (build_tests.bat y verify_all_models.bat
# ya lo hacen); sin ese target no hay nada que registrar y `ctest -R` no la
# encontraria. Se avisa para que la ausencia no pase por un "no hay tests".
if(TARGET ABDShared_SynthCore_Tests)
    add_test(NAME ABDShared_SynthCore_Tests COMMAND $<TARGET_FILE:ABDShared_SynthCore_Tests>
             WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
else()
    message(STATUS "ctest: ABDShared_SynthCore_Tests sin registrar (configure con -DABDSHARED_BUILD_SYNTHCORE_TESTS=ON)")
endif()


