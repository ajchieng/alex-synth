// Soliton - which MIDI controller moves which parameter ("MIDI learn").
// The assignments describe the controller on the desk, not a sound, so there is one map for the
// whole process: every instance follows it, and it is kept in the settings file. Reading it is
// safe on the audio thread; changing it belongs to the message thread.
#pragma once

#include <juce_core/juce_core.h>

#include <atomic>

namespace soliton
{

class ControllerMap
{
public:
    static ControllerMap& shared();

    // Controllers that already mean something and stay out of it: bank select, the sustain
    // pedal, data entry and (N)RPN numbers, and the channel mode messages from 120 up.
    static bool canLearn (int controller) noexcept;

    int paramFor (int controller) const noexcept
    {
        return controller >= 0 && controller < 128 ? map[controller].load (std::memory_order_relaxed) : -1;
    }

    int controllerFor (int paramId) const noexcept;         // -1 if nothing moves it
    bool isEmpty() const noexcept;
    int  version() const noexcept                           { return changes.load (std::memory_order_relaxed); }

    // One controller moves one parameter and one parameter follows one controller: assigning
    // takes the controller away from what it moved before, and the parameter from its old controller.
    void assign (int controller, int paramId);
    void forget (int paramId);
    void forgetAll();
    void reload();                                          // read the settings file again

private:
    ControllerMap();
    void save() const;

    std::atomic<int> map[128];
    std::atomic<int> changes { 0 };
};

} // namespace soliton
