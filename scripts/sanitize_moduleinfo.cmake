# ============================================================================
# Reescribe un moduleinfo.json como JSON estricto (sin comas finales).
#
# El helper de JUCE para VST3 (vst3_helper, construido sobre
# juce_audio_plugin_client/VST3/juce_VST3ManifestHelper.cpp y el ModuleInfoLib
# del SDK de Steinberg) imprime el JSON con comas finales antes de cerrar
# objetos y arrays. JUCE lo redirige tal cual a
# <bundle>.vst3/Contents/Resources/moduleinfo.json desde
# juce_enable_vst3_manifest_step (extras/Build/CMake/JUCEUtils.cmake), asi que
# el fichero acaba con ",}" y ",]" y ningun parser JSON estricto lo acepta.
#
# Se ejecuta como paso POST_BUILD del target *_VST3, despues del que registra
# juce_add_plugin, sobre el fichero que este acaba de escribir.
#
# Uso: cmake -DMODULE_INFO=<ruta al moduleinfo.json> -P sanitize_moduleinfo.cmake
# ============================================================================

if(NOT DEFINED MODULE_INFO)
    message(FATAL_ERROR "sanitize_moduleinfo: falta -DMODULE_INFO=<ruta>")
endif()

if(NOT EXISTS "${MODULE_INFO}")
    message(FATAL_ERROR "sanitize_moduleinfo: no existe ${MODULE_INFO}")
endif()

file(READ "${MODULE_INFO}" original)

string(REGEX REPLACE ",[ \t\r\n]*\\}" "}" fixed "${original}")
string(REGEX REPLACE ",[ \t\r\n]*\\]" "]" fixed "${fixed}")

if(fixed STREQUAL original)
    return()
endif()

file(WRITE "${MODULE_INFO}" "${fixed}")
message(STATUS "moduleinfo.json sin comas finales: ${MODULE_INFO}")
