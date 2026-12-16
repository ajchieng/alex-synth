# Source lists. Kept in one place so the plug-in, the tests and the tools agree.
set(SOLITON_ENGINE_SOURCES
    Source/Engine/Params.cpp
    Source/Engine/Wavetable.cpp
    Source/Engine/WavetableFactory.cpp
    Source/Engine/TextureFactory.cpp
    Source/Engine/Oscillator.cpp
    Source/Engine/Filter.cpp
    Source/Engine/Effects.cpp
    Source/Engine/Voice.cpp
    Source/Engine/Engine.cpp)

set(SOLITON_PLUGIN_SOURCES
    Source/Plugin/Controllers.cpp
    Source/Plugin/History.cpp
    Source/Plugin/Library.cpp
    Source/Plugin/Patch.cpp
    Source/Plugin/PresetManager.cpp
    Source/Plugin/Settings.cpp
    Source/Plugin/TableDraft.cpp
    Source/Plugin/PluginProcessor.cpp)

set(SOLITON_UI_SOURCES
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/Displays.cpp
    Source/UI/SynthPanels.cpp
    Source/UI/Pages.cpp
    Source/UI/Header.cpp
    Source/UI/WavetableEditor.cpp
    Source/UI/PluginEditor.cpp)
