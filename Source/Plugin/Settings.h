// Soliton - the few settings that belong to the person rather than to a sound or a session:
// the size a new window opens at, the name that goes into the AUTHOR box and the MIDI
// controllers that have been assigned to parameters. Shared by every instance and every host.
#pragma once

#include <juce_core/juce_core.h>

#include <map>

namespace soliton::settings
{

juce::File file();                          // ~/Library/Application Support/Soliton/Settings.json on macOS

float windowScale();                        // 1.0 until one has been chosen
void setWindowScale (float scale);

juce::String author();                      // empty until one has been typed
void setAuthor (const juce::String& name);

// Which MIDI controller moves which parameter: controller number -> parameter id, as taught
// with "Learn MIDI controller". Use Plugin/Controllers.h rather than these directly.
std::map<int, juce::String> controllers();
void setControllers (const std::map<int, juce::String>& map);

// The user manual and the third-party licence texts are built into the plug-in. These write
// them out next to the settings file, so they can be opened, and return the file; an invalid
// File if that did not work.
juce::File manualPage();
juce::File licencesPage();

} // namespace soliton::settings
