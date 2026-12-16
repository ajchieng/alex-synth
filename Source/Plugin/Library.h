// Soliton - wavetable and sample library. One cache per process, shared by every instance of
// the plug-in, so a session with ten Solitons holds each table and sample only once.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include "Engine/Engine.h"
#include "Engine/TextureFactory.h"
#include "Engine/WavetableFactory.h"

#include <deque>
#include <map>

namespace soliton
{

class Library
{
public:
    static Library& instance();

    sol::WavetablePtr factoryTable (const juce::String& name);          // null if there is no such table
    sol::SamplePtr    factorySample (const juce::String& name);
    sol::SamplePtr    sampleFromFile (const juce::File& file, juce::String& error);
    sol::WavetablePtr tableFromFile (const juce::File& file, juce::String& error);

    // Where user content lives: ~/Music/Soliton on macOS, Documents/Soliton elsewhere.
    static juce::File userRoot();
    static juce::File presetDir()     { return userRoot().getChildFile ("Presets"); }
    static juce::File wavetableDir()  { return userRoot().getChildFile ("Wavetables"); }
    static juce::File sampleDir()     { return userRoot().getChildFile ("Samples"); }

    juce::String audioFileWildcard()  { return formats.getWildcardForAllFormats(); }

    static constexpr double kMaxSampleSeconds = 90.0;

private:
    Library();

    juce::CriticalSection lock;
    juce::AudioFormatManager formats;
    std::map<juce::String, std::weak_ptr<const sol::Wavetable>> tables;
    std::map<juce::String, std::weak_ptr<const sol::SampleData>> samples;
    std::deque<sol::WavetablePtr> recentTables;       // keeps the last few tables alive so browsing stays instant
    std::deque<sol::SamplePtr>    recentSamples;
};

// Note name in a file name ("Pad C3.wav", "bass_F#1.aif") as a MIDI note, or -1. C3 is note 60,
// the same naming the interface uses.
int rootNoteFromFileName (const juce::String& fileName);

} // namespace soliton
