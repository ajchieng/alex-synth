// Soliton - preset list: the factory bank built into the plug-in plus the user's own folder.
#pragma once

#include <juce_core/juce_core.h>

namespace soliton
{

struct PresetInfo
{
    juce::String name, category, author;
    bool factory = true;
    juce::String resource;      // factory: name of the embedded file
    juce::File file;            // user: the .solpreset file

    bool operator== (const PresetInfo& o) const noexcept { return factory == o.factory && name == o.name && category == o.category; }
};

class PresetManager
{
public:
    PresetManager();

    void rescan();                                               // re-reads the user folder
    const juce::Array<PresetInfo>& presets() const noexcept     { return list; }
    juce::StringArray categories() const;

    // A user preset may carry the same name and category as a factory one; preferUser says which
    // of the two is meant. An empty category matches any.
    int indexOf (const juce::String& name, const juce::String& category, bool preferUser = false) const;
    juce::var load (const PresetInfo& info, juce::String& error) const;

    // Writes a user preset (the category becomes its sub-folder). Returns the file, or an
    // invalid File with a reason.
    juce::File save (const juce::String& name, const juce::String& category, const juce::var& data, juce::String& error);
    bool remove (const PresetInfo& info);

    static juce::String fileExtension() { return ".solpreset"; }
    static juce::String legalName (const juce::String& name);

private:
    juce::Array<PresetInfo> list;
};

} // namespace soliton
