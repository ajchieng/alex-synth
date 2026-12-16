#include "PresetBuilder.h"

#include <set>

namespace soliton
{

// Checks that apply to every sound in the bank, so a slip in one preset cannot ship.
static void validate (const bank::Sound& sound)
{
    using namespace sol;
    const auto& patch = sound.p.patch;
    const auto& name = patch.name;

    if (patch.notes.isEmpty())
        bank::fail (name, "has no description");

    // every named macro does something, and every macro that does something has a name
    for (int m = 0; m < kNumMacros; ++m)
    {
        bool used = false;
        for (int i = 0; i < patch.matrix.count; ++i)
            used = used || patch.matrix.c[i].source == ModSrc::Macro1 + m || patch.matrix.c[i].via == ModSrc::Macro1 + m;
        const bool named = patch.macroName[m] != "MACRO " + juce::String (m + 1);
        if (used != named)
            bank::fail (name, "macro " + juce::String (m + 1) + (used ? " is used but has no name" : " has a name but does nothing"));
        if (named && ! patch.notes.contains ("M" + juce::String (m + 1)))
            bank::fail (name, "the description does not say what M" + juce::String (m + 1) + " does");
    }

    // modulation that cannot have any effect
    for (int i = 0; i < patch.matrix.count; ++i)
    {
        const auto& c = patch.matrix.c[i];
        const auto& dest = paramInfo (c.dest);
        if (c.amount == 0.0f)
            bank::fail (name, "a route to " + juce::String (dest.id) + " has no depth");
        for (int o = 0; o < kNumOscs; ++o)
            if (c.dest >= oscParam (o, 0) && c.dest < oscParam (o, OscP::Count) && sound.p.values[oscParam (o, OscP::On)] < 0.5f)
                bank::fail (name, juce::String (dest.id) + " is modulated but that oscillator is off");
        for (int f = 0; f < kNumFilters; ++f)
            if (c.dest >= filterParam (f, 0) && c.dest < filterParam (f, FltP::Count) && sound.p.values[filterParam (f, FltP::On)] < 0.5f)
                bank::fail (name, juce::String (dest.id) + " is modulated but that filter is off");

        struct Switch { int first, last, on; };
        static const Switch effects[] = {
            { pid::DistOn, pid::DistLevel, pid::DistOn },         { pid::CompOn, pid::CompMix, pid::CompOn },
            { pid::MbOn, pid::MbOut, pid::MbOn },                 { pid::ChorusOn, pid::ChorusMix, pid::ChorusOn },
            { pid::FlangerOn, pid::FlangerMix, pid::FlangerOn },  { pid::PhaserOn, pid::PhaserMix, pid::PhaserOn },
            { pid::DelayOn, pid::DelayMix, pid::DelayOn },        { pid::ReverbOn, pid::ReverbMix, pid::ReverbOn },
            { pid::EqOn, pid::EqHighGain, pid::EqOn },            { pid::FxfOn, pid::FxfMix, pid::FxfOn },
            { pid::HyperOn, pid::HyperMix, pid::HyperOn },        { pid::SubOn, pid::SubDirect, pid::SubOn },
            { pid::NoiseOn, pid::NoiseDirect, pid::NoiseOn } };
        for (const auto& e : effects)
            if (c.dest >= e.first && c.dest <= e.last && sound.p.values[e.on] < 0.5f)
                bank::fail (name, juce::String (dest.id) + " is modulated but that module is off");
    }
}

std::vector<FactoryPreset> buildFactoryPresets()
{
    bank::Bank all;
    all.sounds.reserve (256);
    bank::addSynthSounds (all);
    bank::addSpaceSounds (all);
    bank::addMotionSounds (all);

    std::set<juce::String> names;
    std::vector<FactoryPreset> result;
    result.reserve (all.sounds.size());
    for (const auto& sound : all.sounds)
    {
        if (! names.insert (sound.p.patch.name).second)
            bank::fail (sound.p.patch.name, "two sounds share this name");
        validate (sound);
        result.push_back (sound.p);
    }
    return result;
}

} // namespace soliton
