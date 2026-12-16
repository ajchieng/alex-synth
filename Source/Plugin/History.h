// Soliton - the list of changes behind undo and redo.
// An edit holds what one step changed: parameter values before and after, and the patch before
// and after where something other than a parameter changed. The processor makes the edits and
// puts them back; this class only keeps them in order and decides which belong together.
#pragma once

#include "Patch.h"

#include <deque>

namespace soliton
{

struct ParamChange
{
    int id = 0;
    float before = 0.0f, after = 0.0f;         // real values
};

struct Edit
{
    juce::String name;                         // shown to the user: "Filter 1 Cutoff", "Modulation", "Load preset"
    juce::String key;                          // edits with the same key that follow each other closely become one step
    std::vector<ParamChange> params;

    bool hasPatch = false;                     // patchBefore / patchAfter are filled in
    bool isLoad = false;                       // a whole new sound: put back as it was, name and all
    bool sticky = false;                       // from a MIDI controller: joins the same parameter's last move however old it is
    Patch patchBefore, patchAfter;
    bool userBefore = false, userAfter = false;
    bool modifiedBefore = false, modifiedAfter = false;
    juce::uint32 time = 0;
};

class EditHistory
{
public:
    static constexpr int kMaxSteps = 100;
    static constexpr int kMaxTableFrames = 1024;       // imported wavetables that only the history still holds

    // Joins the edit to the newest step when they belong together, otherwise starts a new step.
    // Either way nothing can be redone afterwards.
    void add (Edit&& edit);

    bool canUndo() const noexcept               { return ! undoStack.empty(); }
    bool canRedo() const noexcept               { return ! redoStack.empty(); }
    juce::String undoName() const               { return undoStack.empty() ? juce::String() : undoStack.back().name; }
    juce::String redoName() const               { return redoStack.empty() ? juce::String() : redoStack.back().name; }
    int numSteps() const noexcept               { return (int) undoStack.size(); }

    bool takeUndo (Edit& out);                  // the step moves to the redo side
    bool takeRedo (Edit& out);

    void clear();
    void endGroup() noexcept                    { boundary = true; }
    void hold (bool down) noexcept;             // the mouse button went down or up: one press is one step

    // The sound has just been saved under its name: what is there now is the unmodified sound,
    // and the other states it has been through (back to where it was loaded) are not.
    void markSaved();

private:
    void trim();

    std::deque<Edit> undoStack, redoStack;      // newest at the back
    bool boundary = true, held = false;
};

} // namespace soliton
