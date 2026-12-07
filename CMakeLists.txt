cmake_minimum_required(VERSION 3.15)

# =========================
# VERSION (voir RELEASING.md)
# =========================
# MAJEUR.MINEUR : changés à la main, dans une PR, quand on le décide.
# PATCH : calculé par le CI au déploiement (nombre de merges sur main depuis le dernier
# changement de MAJEUR.MINEUR). En local il reste à 0.
set(HARMONIA_VERSION_MAJOR 2)
set(HARMONIA_VERSION_MINOR 1)
set(HARMONIA_VERSION_PATCH 0 CACHE STRING "Patch (donné par le CI au déploiement)")

# Plus vieille version encore compatible avec le backend. Une version plus ancienne
# doit être mise à jour (fenêtre obligatoire). À monter lors d'un changement cassant.
set(HARMONIA_MIN_SUPPORTED_VERSION "0.0.0")

# ON seulement pour les builds publiés par le CI : un build local ne propose pas de mise à jour
option(HARMONIA_OFFICIAL_BUILD "Build publié (vérifie les mises à jour)" OFF)

# Sans cette ligne, un build macOS n'accepte que la version de macOS de la machine qui l'a fait
# 11.0 : std::filesystem (cpr) et Apple Silicon. À définir avant project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Plus ancienne version de macOS acceptée")

project(Harmonia VERSION ${HARMONIA_VERSION_MAJOR}.${HARMONIA_VERSION_MINOR}.${HARMONIA_VERSION_PATCH})

set(CMAKE_CXX_STANDARD 17)

# =========================
# macOS: x86_64 pour FL Studio Rosetta
# =========================
if(APPLE)
    # Build publié : -DHARMONIA_OSX_ARCHITECTURES="x86_64;arm64" (Intel et Apple Silicon)
    set(HARMONIA_OSX_ARCHITECTURES "x86_64" CACHE STRING "Architectures macOS (x86_64 : FL Studio sous Rosetta)")
    set(CMAKE_OSX_ARCHITECTURES "${HARMONIA_OSX_ARCHITECTURES}" CACHE STRING "Build for x86_64 (Rosetta)" FORCE)
    # Pointer vers Homebrew x86_64
    set(CMAKE_PREFIX_PATH "/usr/local" CACHE STRING "" FORCE)
endif()

# =========================
# JUCE
# =========================
add_subdirectory(external/JUCE)

# =========================
# CPR (HTTP)
# =========================
set(CPR_USE_SYSTEM_CURL OFF)
set(CPR_ENABLE_SSL ON)
set(CPR_CURL_USE_LIBPSL OFF)

# curl c'est pour empecher les dépendances optionnelles (Homebrew de macos)
# sinon échec de link côté x86_64.
set(CURL_ZSTD OFF CACHE BOOL "" FORCE)
set(USE_LIBIDN2 OFF CACHE BOOL "" FORCE)

set(CURL_DISABLE_HTTP2 ON CACHE BOOL "" FORCE)
set(USE_NGHTTP2 OFF CACHE BOOL "" FORCE)
set(CURL_DISABLE_HTTP2 ON CACHE BOOL "" FORCE)
set(USE_NGHTTP2 OFF CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAP ON CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAPS ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CPR_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CPR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/cpr)

# =========================
# JSON
# =========================
add_subdirectory(external/json)

# =========================
# PLUGIN JUCE
# =========================
juce_add_plugin(Harmonia
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Harmonia"

    ICON_BIG   "${CMAKE_CURRENT_SOURCE_DIR}/assets/harmonia_logo.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/harmonia_logo.png"

    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE

    PLUGIN_MANUFACTURER_CODE Hrmn
    PLUGIN_CODE HApp

    FORMATS VST3 Standalone

    PRODUCT_NAME "Harmonia"
)

juce_add_binary_data(HarmoniaAssets SOURCES
    assets/harmonia_logo.png
)

target_compile_definitions(Harmonia PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
    HARMONIA_OFFICIAL_BUILD=$<BOOL:${HARMONIA_OFFICIAL_BUILD}>
)

# Lu par le CI pour l'installateur et latest.json (version + version minimale)
configure_file(installer/release-info.json.in ${CMAKE_BINARY_DIR}/release-info.json @ONLY)

juce_generate_juce_header(Harmonia)

# =========================
# SOURCES
# =========================
file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
    src/*.h
)

# Cœur FM du mode DX7 : msfa de Dexed (Apache 2.0, voir src/engine/dx7/README.md)
file(GLOB MSFA_SOURCES CONFIGURE_DEPENDS src/engine/dx7/msfa/*.cc)

target_sources(Harmonia PRIVATE
    ${PLUGIN_SOURCES}
    ${MSFA_SOURCES}
)

target_include_directories(Harmonia PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/engine/dx7
)

target_link_libraries(Harmonia PRIVATE
    HarmoniaAssets
    cpr::cpr
    nlohmann_json::nlohmann_json

    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_audio_devices
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_core
    juce::juce_cryptography   # SHA-256 de l'installateur téléchargé
    juce::juce_dsp
)

# =========================
# TESTS (désactivés par défaut)
# =========================
option(HARMONIA_BUILD_TESTS "Build unit tests" OFF)
if(HARMONIA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()