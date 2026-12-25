cmake_minimum_required(VERSION 3.22)

project(ABDJUNiO601 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================
# Plugin nativo (CLAP + VST3 + VST2 + AUv2 + Standalone)
# vía ABDShared::PluginWrapper (0 % JUCE, ADR-010)
# La definición del target vive en dry/CMakeLists.txt.
# ============================================================
include("${CMAKE_CURRENT_LIST_DIR}/dry/CMakeLists.txt")

add_executable(ABDJUNiO601_DrySmoke
    "${CMAKE_CURRENT_LIST_DIR}/Tests/ABDJUNiO601_DrySmoke.cpp"
)
target_link_libraries(ABDJUNiO601_DrySmoke PRIVATE abdjunio601_engine)
enable_testing()
add_test(NAME ABDJUNiO601_DrySmoke COMMAND ABDJUNiO601_DrySmoke)
