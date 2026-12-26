cmake_minimum_required(VERSION 3.22)

project(BETONG VERSION 1.13.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: bygg in C++-runtime i pluginet, så att köparen inte behöver installera något extra
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE hämtas automatiskt vid bygget
add_compile_definitions(JUCE_ASIO=0)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)
# Pin the official JUCE 8 security release; never use an older VST3 SDK.
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${JUCE_SOURCE_DIR}" rev-parse HEAD
    RESULT_VARIABLE juce_git_result OUTPUT_VARIABLE juce_git_revision
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT juce_git_result EQUAL 0 OR NOT juce_git_revision STREQUAL "e929d107f59a7d14d826236bbe66fcc4ee46fdc8")
    message(FATAL_ERROR "Unexpected JUCE checkout; need official 8.0.18-security commit")
endif()
set(PHZ_VST3_SDK_DIR "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK")
file(READ "${PHZ_VST3_SDK_DIR}/LICENSE.txt" phz_vst3_license)
file(STRINGS "${PHZ_VST3_SDK_DIR}/pluginterfaces/vst/vsttypes.h" phz_vst3_version_line REGEX "VST 3\\.8\\.0")
if(NOT phz_vst3_license MATCHES "MIT License" OR NOT phz_vst3_version_line)
    message(FATAL_ERROR "Expected bundled MIT VST3 SDK")
endif()

#===============================================================================
# Maskinerna.
#
# Alla maskiner i MASKINHALLEN byggs ur samma källor och har samma funktioner.
# Det som skiljer är namnet och identiteten i DAW:en: produktnamn, plugin-kod,
# bundle-id, raderna i gränssnittet och vilket mönster maskinen öppnar med.
# Alla ligger under samma tillverkare, så de sorteras ihop i DAW:ens lista.
#
# En maskin per rad: mål | produktnamn | plugin-kod (4 tecken) | bundle-id | rad på om-sidan | tagline | öppningsmönster
#
# Produktnamnet syns i DAW:en och i loggan: håll det kort (högst 8 tecken),
# annars klipps det i loggrutan. Plugin-koden måste vara fyra tecken och unik
# per tillverkare, annars kan DAW:en blanda ihop maskinerna.
# tools/check_machines.py kontrollerar allt detta, och körs av bygget.
set(BETONG_MACHINES
    "Betong|BETONG|Btng|com.phunkshunz.betong|techno-sampler|TECHNO SAMPLER|Grund 130")
option(BETONG_BUILD_XL "Build separately licensed BETONG XL" OFF)
if(BETONG_BUILD_XL)
    list(APPEND BETONG_MACHINES "BetongXL|BETONG XL|Btxl|com.phunkshunz.betongxl|expanded techno-sampler|TECHNO SAMPLER XL|Grund 130")
endif()
option(BETONG_CLAP "Build native CLAP" ON)
if(BETONG_CLAP)
    set(CLAP_JUCE_EXTENSIONS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(clapjuce GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG 645ed2fd0949d36639e3d63333f26136df6df769 GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clapjuce)
endif()

if(APPLE)
    set(BETONG_PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(BETONG_PLUGIN_FORMATS VST3 Standalone)
endif()

# Ljudbiblioteket (215 ljud, 24-bit FLAC) byggs in en gång och delas av maskinerna
file(GLOB BETONG_LIBRARY CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/library/*.flac)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(BETONG_REAL_LIBRARY "${CMAKE_CURRENT_BINARY_DIR}/real-groove-library")
set(REAL_GROOVES_STAMP "${BETONG_REAL_LIBRARY}/generated.stamp")
if(NOT EXISTS "${REAL_GROOVES_STAMP}" OR "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_real_grooves.py" IS_NEWER_THAN "${REAL_GROOVES_STAMP}")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_real_grooves.py" "${BETONG_REAL_LIBRARY}"
        RESULT_VARIABLE REAL_GROOVES_RESULT)
    if(NOT REAL_GROOVES_RESULT EQUAL 0)
        message(FATAL_ERROR "Original sample generation failed")
    endif()
    file(TOUCH "${REAL_GROOVES_STAMP}")
endif()
file(GLOB BETONG_REAL_SAMPLES "${BETONG_REAL_LIBRARY}/*.wav")
file(GLOB BETONG_XL_SAMPLES "${BETONG_REAL_LIBRARY}/*RGX*.wav")
list(REMOVE_ITEM BETONG_REAL_SAMPLES ${BETONG_XL_SAMPLES})
list(LENGTH BETONG_REAL_SAMPLES CORE_COUNT)
list(LENGTH BETONG_XL_SAMPLES XL_COUNT)
if(NOT CORE_COUNT EQUAL 108 OR NOT XL_COUNT EQUAL 32)
    message(FATAL_ERROR "Unexpected original palette inventory")
endif()
juce_add_binary_data(BetongData SOURCES ${BETONG_LIBRARY} ${BETONG_REAL_SAMPLES})
if(BETONG_BUILD_XL)
    # Paid original PCM assets are physically absent from the FREE binary.
    juce_add_binary_data(BetongXLData NAMESPACE XLData HEADER_NAME XLData.h SOURCES ${BETONG_XL_SAMPLES})
endif()

function(betong_add_machine target product code bundle about tagline pattern)
    # Linux: bygg även LV2
    set(PHZ_EXTRA_FORMATS "")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(PHZ_EXTRA_FORMATS LV2)
    endif()
    set(machineVersion "${PROJECT_VERSION}")
    if(target STREQUAL "BetongXL")
        set(machineVersion "1.13.2")
    endif()
    juce_add_plugin(${target}
        VERSION "${machineVersion}"
        COMPANY_NAME "Phunkshunz Audio"
        PRODUCT_NAME "${product}"
        BUNDLE_ID "${bundle}"
        PLUGIN_MANUFACTURER_CODE Phnk
        PLUGIN_CODE ${code}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Instrument Sampler Drum
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        LV2URI "https://phunkshunz.github.io/lv2/${target}"
        FORMATS ${BETONG_PLUGIN_FORMATS} ${PHZ_EXTRA_FORMATS})

    target_sources(${target}
        PRIVATE
            src/PluginProcessor.cpp
            src/PluginEditor.cpp
            src/Library.cpp)

    target_compile_definitions(${target}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_VST3_COMPATIBLE_CLASSES=
            JUCE_DISPLAY_SPLASH_SCREEN=0
        PRIVATE
            BETONG_PRODUCT_NAME="${product}"
            BETONG_ABOUT_LINE="${about}"
            BETONG_TAGLINE="${tagline}"
            BETONG_DEFAULT_PATTERN="${pattern}")

    if(target STREQUAL "BetongXL")
        target_compile_definitions(${target} PUBLIC BETONG_XL=1)
        target_link_libraries(${target} PRIVATE juce::juce_cryptography BetongXLData)
    endif()
    if(BETONG_CLAP)
        clap_juce_extensions_plugin(TARGET ${target} CLAP_ID "${bundle}" CLAP_FEATURES instrument drum sampler stereo)
    endif()
    target_link_libraries(${target}
        PRIVATE
            BetongData
            juce::juce_audio_utils
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

foreach(machine IN LISTS BETONG_MACHINES)
    string(REPLACE "|" ";" parts "${machine}")
    list(GET parts 0 target)
    list(GET parts 1 product)
    list(GET parts 2 code)
    list(GET parts 3 bundle)
    list(GET parts 4 about)
    list(GET parts 5 tagline)
    list(GET parts 6 pattern)
    betong_add_machine(${target} "${product}" "${code}" "${bundle}" "${about}" "${tagline}" "${pattern}")
endforeach()

# MSVC: läs källkoden som UTF-8, så att å, ä och ö blir rätt
if(MSVC)
    if(TARGET Betong)
        target_compile_options(Betong PRIVATE /utf-8 /bigobj)
        if(TARGET BetongXL)
          target_compile_options(BetongXL PRIVATE /utf-8 /bigobj)
        endif()
    endif()
    if(TARGET Smidet)
        target_compile_options(Smidet PRIVATE /utf-8 /bigobj)
    endif()
endif()

# Panelbild: cmake -B build -DBETONG_SNAPSHOT=ON
option(BETONG_SNAPSHOT "Bygg verktyget som ritar panelen" OFF)
if(BETONG_SNAPSHOT)
    juce_add_console_app(BetongSnapshot PRODUCT_NAME "BetongSnapshot")
    target_sources(BetongSnapshot PRIVATE tests/gui_snapshot.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Library.cpp)
    target_compile_definitions(BetongSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0
        JucePlugin_Name="BETONG" BETONG_PRODUCT_NAME="BETONG" BETONG_ABOUT_LINE="techno-sampler" BETONG_TAGLINE="TECHNO SAMPLER" BETONG_DEFAULT_PATTERN="Grund 130"
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 JUCE_ALSA=0 JUCE_JACK=0)
    target_link_libraries(BetongSnapshot PRIVATE BetongData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(BetongLevandeTest PRODUCT_NAME "BetongLevandeTest")
    target_sources(BetongLevandeTest PRIVATE tests/levande_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Library.cpp)
    target_compile_definitions(BetongLevandeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0
        JucePlugin_Name="BETONG" BETONG_PRODUCT_NAME="BETONG" BETONG_ABOUT_LINE="techno-sampler" BETONG_TAGLINE="TECHNO SAMPLER" BETONG_DEFAULT_PATTERN="Grund 130"
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 JUCE_ALSA=0 JUCE_JACK=0)
    target_link_libraries(BetongLevandeTest PRIVATE BetongData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(BetongStartTest PRODUCT_NAME "BetongStartTest")
    target_sources(BetongStartTest PRIVATE tests/start_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Library.cpp)
    target_compile_definitions(BetongStartTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0
        JucePlugin_Name="BETONG" BETONG_PRODUCT_NAME="BETONG" BETONG_ABOUT_LINE="techno-sampler" BETONG_TAGLINE="TECHNO SAMPLER" BETONG_DEFAULT_PATTERN="Grund 130"
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 JUCE_ALSA=0 JUCE_JACK=0)
    target_link_libraries(BetongStartTest PRIVATE BetongData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endif()

# Render the real plugin editor in CI without installing it into a DAW.
add_executable(TelePanelCheck EXCLUDE_FROM_ALL tests/PanelCheck.cpp)
target_include_directories(TelePanelCheck PRIVATE $<TARGET_PROPERTY:Betong,INCLUDE_DIRECTORIES>)
target_compile_definitions(TelePanelCheck PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(TelePanelCheck PRIVATE Betong)

if(BETONG_BUILD_XL)
  add_executable(BetongXLPanelCheck EXCLUDE_FROM_ALL tests/PanelCheck.cpp)
  target_include_directories(BetongXLPanelCheck PRIVATE $<TARGET_PROPERTY:BetongXL,INCLUDE_DIRECTORIES>)
  target_compile_definitions(BetongXLPanelCheck PRIVATE BETONG_XL=1 JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 BETONG_PRODUCT_NAME="BETONG XL")
  target_link_libraries(BetongXLPanelCheck PRIVATE BetongXL)
endif()

if(BETONG_CLAP)
  add_executable(BetongCLAPHost EXCLUDE_FROM_ALL tests/ClapHostCheck.cpp)
  target_link_libraries(BetongCLAPHost PRIVATE clap-core ${CMAKE_DL_LIBS})
endif()
add_executable(BetongFormatHost EXCLUDE_FROM_ALL tests/BetongHostCheck.cpp)
target_compile_definitions(BetongFormatHost PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_PLUGINHOST_VST3=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
if(APPLE)
  target_compile_definitions(BetongFormatHost PRIVATE JUCE_PLUGINHOST_AU=1)
endif()
target_link_libraries(BetongFormatHost PRIVATE juce::juce_audio_utils)

# Native licensing contract check: positive synthetic fixtures only (never customer keys).
if(BETONG_BUILD_XL)
  add_executable(BetongXLBundleContractCheck EXCLUDE_FROM_ALL tests/BundleJuceContractTest.cpp)
  target_compile_definitions(BetongXLBundleContractCheck PRIVATE BETONG_XL=1 JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(BetongXLBundleContractCheck PRIVATE juce::juce_cryptography juce::juce_data_structures juce::juce_recommended_config_flags)
endif()
