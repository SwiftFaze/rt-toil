cmake_minimum_required(VERSION 3.22)
project(RtToil VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The engine is linked into a shared library, the plugin.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Link the C++ runtime statically so the plugin loads on machines without it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The DSP core. Plain C++, no JUCE, so it can be tested on its own.
add_library(toil_dsp STATIC
    src/dsp/Blocks.cpp
    src/dsp/Chain.cpp
    src/dsp/Dynamics.cpp
    src/dsp/Engine.cpp
    src/dsp/Modules.cpp
    src/dsp/Mutations.cpp
    src/dsp/Roll.cpp)
target_include_directories(toil_dsp PUBLIC src)
if(MSVC)
    target_compile_options(toil_dsp PRIVATE /W4 /permissive- /fp:fast)
endif()

enable_testing()
add_executable(toil_tests tests/EngineTests.cpp)
target_link_libraries(toil_tests PRIVATE toil_dsp)
# In parts, so ctest --parallel can run them side by side.
set(TOIL_TEST_PARTS 8)
math(EXPR last_part "${TOIL_TEST_PARTS} - 1")
foreach(part RANGE ${last_part})
    add_test(NAME engine_${part} COMMAND toil_tests part ${part} ${TOIL_TEST_PARTS})
endforeach()

option(TOIL_PLUGIN "Build the plugin as well as the engine" ON)
if(TOIL_PLUGIN)
    add_subdirectory(src/plugin)
endif()
