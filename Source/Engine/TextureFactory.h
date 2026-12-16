// Soliton engine - the built-in sample library for the sample and granular oscillators.
// Every sound is synthesised from scratch (spectral pad synthesis, modal and physical models,
// shaped noise), so the plug-in ships without any audio files.
#pragma once

#include "Oscillator.h"

namespace sol
{

struct FactorySampleInfo
{
    const char* name;
    const char* category;
    float rootNote;     // MIDI note
    bool  loopable;     // sustained texture (true) or one-shot (false)
};

int numFactorySamples() noexcept;
const FactorySampleInfo& factorySampleInfo (int index) noexcept;
int findFactorySample (const std::string& name) noexcept;        // -1 if unknown

// Builds (or returns the cached copy of) a factory sample. Takes tens of milliseconds the first
// time, so call it away from the audio thread. Thread-safe.
SamplePtr buildFactorySample (int index);

} // namespace sol
