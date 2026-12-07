include(FetchContent)
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1)
FetchContent_MakeAvailable(Catch2)

# Mêmes sources que le plugin (PluginProcessor, backend, synth...)
add_executable(Harmonia_Tests EXCLUDE_FROM_ALL
    main.cpp
    ProcessorTests.cpp
    ProcessorAudioTests.cpp
    ParametersTests.cpp
    PresetsTests.cpp
    UiTests.cpp
    SamplesTests.cpp
    PolyphonyTests.cpp
    HistoryTests.cpp
    ContrastTests.cpp
    BackendTests.cpp
    RandomizerTests.cpp
    FocusTests.cpp
    KeyboardTests.cpp
    OutputTests.cpp
    ThemeTests.cpp
    SnapshotTests.cpp
    StressTests.cpp
    HostingTests.cpp
    UpdateTests.cpp
    ${PLUGIN_SOURCES}
    ${MSFA_SOURCES})

target_include_directories(Harmonia_Tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/engine/dx7)

# Récupère les définitions JucePlugin_* du plugin
target_compile_definitions(Harmonia_Tests PRIVATE
    $<TARGET_PROPERTY:Harmonia,COMPILE_DEFINITIONS>
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    # HostingTests : les tests chargent le VRAI Harmonia.vst3 comme le fait un DAW
    JUCE_PLUGINHOST_VST3=1
    # chemin du bundle .vst3 tel que JUCE le construit (propriété posée par juce_add_plugin)
    HARMONIA_VST3_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:Harmonia_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")

# le bundle VST3 doit exister avant de lancer les tests qui le chargent
add_dependencies(Harmonia_Tests Harmonia_VST3)

target_link_libraries(Harmonia_Tests PRIVATE
    HarmoniaAssets
    cpr::cpr
    nlohmann_json::nlohmann_json
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_audio_devices
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_core
    juce::juce_cryptography
    juce::juce_dsp
    Catch2::Catch2)   # pas WithMain : on a notre propre main

# StressTests : mesure de la mémoire du process (GetProcessMemoryInfo)
if (WIN32)
    target_link_libraries(Harmonia_Tests PRIVATE psapi)
endif()

# Étape 1 : compiler l'exécutable de tests
add_test(NAME build_tests
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target Harmonia_Tests)
set_tests_properties(build_tests PROPERTIES FIXTURES_SETUP harmonia_build)

# Étape 2 : lancer les tests
add_test(NAME unit_tests COMMAND Harmonia_Tests)
set_tests_properties(unit_tests PROPERTIES FIXTURES_REQUIRED harmonia_build)
# Moteur v3 seul (C++17 pur, sans JUCE ni réseau)
add_executable(HarmoniaEngine_Tests EXCLUDE_FROM_ALL
    engine/EngineTests.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/HarmoniaEngineV3.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/HarmoniaDx7.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/dx7/msfa/porta.cpp
    ${MSFA_SOURCES})

target_include_directories(HarmoniaEngine_Tests PRIVATE ${CMAKE_SOURCE_DIR}/src/engine/dx7)

add_test(NAME build_engine_tests
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target HarmoniaEngine_Tests)
set_tests_properties(build_engine_tests PROPERTIES FIXTURES_SETUP harmonia_engine_build)

add_test(NAME engine_tests COMMAND HarmoniaEngine_Tests)
set_tests_properties(engine_tests PROPERTIES FIXTURES_REQUIRED harmonia_engine_build)
