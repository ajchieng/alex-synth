# Development tools and tests. None of this ships.

# SolitonTool: renders the editor to PNG, renders presets to WAV, writes and checks the factory bank.
juce_add_console_app(SolitonTool PRODUCT_NAME "SolitonTool")
target_sources(SolitonTool PRIVATE
    Tools/SolitonTool.cpp
    Tools/FactoryPresets.cpp
    Tools/PresetsSynth.cpp
    Tools/PresetsSpace.cpp
    Tools/PresetsMotion.cpp
    ${SOLITON_PLUGIN_SOURCES}
    ${SOLITON_UI_SOURCES})
target_include_directories(SolitonTool PRIVATE Source Tools)
target_compile_definitions(SolitonTool PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    SOLITON_VERSION_STRING="${PROJECT_VERSION}"
    SOLITON_PRODUCT_NAME="${SOLITON_PRODUCT_NAME}"
    SOLITON_COMPANY_NAME="${SOLITON_COMPANY_NAME}")
target_link_libraries(SolitonTool
    PRIVATE
        soliton_engine
        SolitonAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Engine tests: plain C++ against the engine library, no JUCE.
add_executable(SolitonEngineTests Tests/EngineTests.cpp)
target_include_directories(SolitonEngineTests PRIVATE Source)
target_link_libraries(SolitonEngineTests PRIVATE soliton_engine)

enable_testing()
add_test(NAME engine          COMMAND SolitonEngineTests)
add_test(NAME presets-level   COMMAND SolitonTool check)
add_test(NAME presets-state   COMMAND SolitonTool state)
add_test(NAME presets-repeat  COMMAND SolitonTool repeat)
set_tests_properties(engine presets-level presets-state presets-repeat PROPERTIES TIMEOUT 900)

# The user's own presets (save, list, step, import, session). Runs in a scratch folder inside the
# build tree instead of the real ~/Music/Soliton.
set(SOLITON_TEST_USER_DIR "${CMAKE_BINARY_DIR}/test-user-folder")
add_test(NAME presets-user-clean COMMAND ${CMAKE_COMMAND} -E rm -rf "${SOLITON_TEST_USER_DIR}")
add_test(NAME presets-user       COMMAND SolitonTool user)
set_tests_properties(presets-user-clean PROPERTIES FIXTURES_SETUP user_folder)
set_tests_properties(presets-user PROPERTIES
    FIXTURES_REQUIRED user_folder
    ENVIRONMENT "SOLITON_USER_DIR=${SOLITON_TEST_USER_DIR}"
    TIMEOUT 300)

# Undo and redo, MIDI learn and the wavetable editor's model. Writes settings and a wavetable
# file, so it gets a scratch folder of its own.
set(SOLITON_TEST_EDITS_DIR "${CMAKE_BINARY_DIR}/test-edits-folder")
add_test(NAME edits-clean COMMAND ${CMAKE_COMMAND} -E rm -rf "${SOLITON_TEST_EDITS_DIR}")
add_test(NAME edits       COMMAND SolitonTool edits)
set_tests_properties(edits-clean PROPERTIES FIXTURES_SETUP edits_folder)
set_tests_properties(edits PROPERTIES
    FIXTURES_REQUIRED edits_folder
    ENVIRONMENT "SOLITON_USER_DIR=${SOLITON_TEST_EDITS_DIR}"
    TIMEOUT 300)

# The editor itself: its buttons, its drawing and its keys, worked with a scripted mouse and
# keyboard. It runs on a window that is not there, so nothing appears on screen.
set(SOLITON_TEST_UI_DIR "${CMAKE_BINARY_DIR}/test-ui-folder")
add_test(NAME ui-clean COMMAND ${CMAKE_COMMAND} -E rm -rf "${SOLITON_TEST_UI_DIR}")
add_test(NAME ui       COMMAND SolitonTool ui)
set_tests_properties(ui-clean PROPERTIES FIXTURES_SETUP ui_folder)
set_tests_properties(ui PROPERTIES
    FIXTURES_REQUIRED ui_folder
    ENVIRONMENT "SOLITON_USER_DIR=${SOLITON_TEST_UI_DIR}"
    TIMEOUT 300)

# The manual page built into the plug-in has to match docs/MANUAL.md.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME manual-page COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/scripts/make-manual.py" --check)
endif()

# CLAP: load the built plug-in in a minimal host.
if(TARGET Soliton_CLAP)
    add_executable(SolitonClapSmoke Tests/ClapSmokeTest.cpp)
    target_compile_features(SolitonClapSmoke PRIVATE cxx_std_20)
    target_include_directories(SolitonClapSmoke PRIVATE clap-juce-extensions/clap-libs/clap/include)
    target_link_libraries(SolitonClapSmoke PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(SolitonClapSmoke Soliton_CLAP)
    add_test(NAME clap-smoke COMMAND SolitonClapSmoke $<TARGET_FILE:Soliton_CLAP>)
endif()
