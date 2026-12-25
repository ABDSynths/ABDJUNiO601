cmake_minimum_required(VERSION 3.22)
project(abdjunio601_wasm LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../Source")

# --- ABDShared (100% pure C++20 SynthCore, 0 JUCE) ---
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER OFF CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code" "${CMAKE_BINARY_DIR}/ABDShared_build")

# --- Pure C++20 DSP sources (single-source in DspSources.cmake) ---
include("${CMAKE_CURRENT_LIST_DIR}/../DspSources.cmake")

add_executable(abdjunio601_wasm
    ${JUNO_CORE_PURE_FULL_SOURCES}
    "${SRC_ROOT}/Wasm/WasmBridge.cpp"
)

target_include_directories(abdjunio601_wasm PRIVATE
    "${SRC_ROOT}"
    "${SRC_ROOT}/Core"
    "${SRC_ROOT}/Synth"
    "${SRC_ROOT}/Wasm"
    "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code"
)

target_link_libraries(abdjunio601_wasm PRIVATE
    ABDShared::SynthCore
)

target_compile_definitions(abdjunio601_wasm PRIVATE
    JUNO_TARGET_MODEL=0
    JUNO_IS_WASM=1
    NDEBUG
)

target_compile_options(abdjunio601_wasm PRIVATE
    -O3
    -fwasm-exceptions
    -msimd128
)

set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -s WASM=1 -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=134217728 -s MODULARIZE=1 -s EXPORT_ES6=1 -s EXPORT_NAME=createABDJUNiO601 -s \"EXPORTED_FUNCTIONS=['_wasm_init_engine','_wasm_process_audio','_wasm_set_parameter','_wasm_set_model','_wasm_note_on','_wasm_note_off','_wasm_panic','_wasm_decode_tape_wav','_malloc','_free']\" -s \"EXPORTED_RUNTIME_METHODS=['ccall','cwrap','getValue','setValue','HEAPF32','HEAPU8','UTF8ToString']\" -s MALLOC=emmalloc -s SINGLE_FILE=1 -s MAXIMUM_MEMORY=268435456 -s STACK_SIZE=4194304 -s NO_EXIT_RUNTIME=1 -s ENVIRONMENT=web,worker,shell -s ASSERTIONS=1 -fwasm-exceptions --no-entry")

set_target_properties(abdjunio601_wasm PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../Source/UI/WebUI/wasm"
    SUFFIX ".js"
)
