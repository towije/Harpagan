cmake_minimum_required(VERSION 3.25)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(Harpagan VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # dla clangd w VSCodium

option(HARPAGAN_BUILD_TESTS "Buduj testy silnika" ON)
option(HARPAGAN_COPY_PLUGIN "Kopiuj wtyczkę do systemowych katalogów Plug-Ins po buildzie" ON)

# Windows: statyczny runtime MSVC, żeby wtyczka nie wymagała VC++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ── Silnik arpeggiatora: czysty C++, bez JUCE ────────────────────────────────
add_library(harpagan_engine STATIC
    Source/engine/NoteList.cpp
    Source/engine/Arpeggiator.cpp)
target_include_directories(harpagan_engine PUBLIC Source)
if(MSVC)
    target_compile_options(harpagan_engine PRIVATE /W4)
else()
    target_compile_options(harpagan_engine PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
endif()

if(HARPAGAN_BUILD_TESTS)
    add_subdirectory(libs/Catch2 EXCLUDE_FROM_ALL)
    add_executable(harpagan_tests tests/ArpeggiatorTests.cpp tests/LaneTests.cpp tests/BankTests.cpp tests/LaneEditTests.cpp)
    target_include_directories(harpagan_tests PRIVATE tests)
    target_link_libraries(harpagan_tests PRIVATE harpagan_engine Catch2::Catch2WithMain)
    enable_testing()
    add_test(NAME harpagan_tests COMMAND harpagan_tests)
endif()

# ── Wtyczka ───────────────────────────────────────────────────────────────────
add_subdirectory(libs/JUCE)
add_subdirectory(libs/clap-juce-extensions EXCLUDE_FROM_ALL)

juce_add_plugin(Harpagan
    COMPANY_NAME "TWJ"
    BUNDLE_ID "com.twj.harpagan"
    PLUGIN_MANUFACTURER_CODE Twjx
    PLUGIN_CODE Hrpg
    PRODUCT_NAME "Harpagan"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD ${HARPAGAN_COPY_PLUGIN})   # instaluje do ~/Library/Audio/Plug-Ins/{VST3,CLAP}

clap_juce_extensions_plugin(TARGET Harpagan
    CLAP_ID "com.twj.harpagan"
    CLAP_FEATURES note-effect utility)

target_sources(Harpagan PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/BankStore.cpp
    Source/ui/SequencerView.cpp
    Source/ui/PatternView.cpp)

target_compile_definitions(Harpagan PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

juce_add_binary_data(HarpaganData SOURCES BLACK-CAT-ALONE.svg)

target_link_libraries(Harpagan
    PRIVATE
        harpagan_engine
        HarpaganData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ── Narzędzie: zrzut edytora do PNG (cmake --build build --target harpagan_snapshot) ──
add_executable(harpagan_snapshot EXCLUDE_FROM_ALL tools/Snapshot.cpp)
target_link_libraries(harpagan_snapshot PRIVATE Harpagan)
target_include_directories(harpagan_snapshot PRIVATE libs/JUCE/modules)
