#include "PresetManager.h"
#include "Library.h"

#include "SolitonAssets.h"

namespace soliton
{

namespace
{
    // Display order of the factory categories; anything else follows alphabetically.
    const char* const kCategoryOrder[] = { "Templates", "Bass", "Lead", "Pad", "Pluck", "Keys", "Strings", "Brass",
                                           "Bells", "Arp", "Sequence", "Texture", "FX", "Vocal", "Drums", "User" };

    int categoryRank (const juce::String& c)
    {
        for (int i = 0; i < (int) (sizeof (kCategoryOrder) / sizeof (kCategoryOrder[0])); ++i)
            if (c == kCategoryOrder[i]) return i;
        return 1000;
    }

    struct Sorter
    {
        static int compareElements (const PresetInfo& a, const PresetInfo& b)
        {
            const int ra = categoryRank (a.category), rb = categoryRank (b.category);
            if (ra != rb) return ra < rb ? -1 : 1;
            const int c = a.category.compareIgnoreCase (b.category);
            if (c != 0) return c;
            const int n = a.name.compareNatural (b.name);
            if (n != 0) return n;
            return a.factory == b.factory ? 0 : (a.factory ? -1 : 1);       // a user copy follows the factory original
        }
    };
}

// The factory bank is the same for every instance, so it is read once per process.
static const juce::Array<PresetInfo>& factoryPresets()
{
    static const juce::Array<PresetInfo> bank = []
    {
        juce::Array<PresetInfo> found;
        for (int i = 0; i < SolitonAssets::namedResourceListSize; ++i)
        {
            const juce::String original = juce::String::fromUTF8 (SolitonAssets::originalFilenames[i]);
            if (! original.endsWithIgnoreCase (PresetManager::fileExtension()))
                continue;

            int size = 0;
            const char* data = SolitonAssets::getNamedResource (SolitonAssets::namedResourceList[i], size);
            if (data == nullptr || size <= 0)
                continue;

            const juce::var parsed = juce::JSON::parse (juce::String::fromUTF8 (data, size));
            if (! parsed.isObject())
                continue;

            PresetInfo info;
            info.factory = true;
            info.resource = SolitonAssets::namedResourceList[i];
            info.name = parsed.getProperty ("name", original.upToLastOccurrenceOf (".", false, false)).toString();
            info.category = parsed.getProperty ("category", "Factory").toString();
            info.author = parsed.getProperty ("author", "").toString();
            found.add (info);
        }
        return found;
    }();
    return bank;
}

PresetManager::PresetManager()
{
    rescan();
}

void PresetManager::rescan()
{
    list = factoryPresets();

    const juce::File dir = Library::presetDir();
    if (dir.isDirectory())
    {
        for (const auto& entry : juce::RangedDirectoryIterator (dir, true, "*" + fileExtension(), juce::File::findFiles))
        {
            const juce::File f = entry.getFile();
            PresetInfo info;
            info.factory = false;
            info.file = f;
            info.name = f.getFileNameWithoutExtension();
            info.category = f.getParentDirectory() == dir ? juce::String ("User") : f.getParentDirectory().getFileName();
            if (! list.contains (info))                 // "X" loose in the folder and "User/X" would otherwise be two of the same
                list.add (info);
        }
    }

    Sorter sorter;
    list.sort (sorter, true);
}

juce::StringArray PresetManager::categories() const
{
    juce::StringArray c;
    for (const auto& p : list) c.addIfNotAlreadyThere (p.category);
    return c;
}

int PresetManager::indexOf (const juce::String& name, const juce::String& category, bool preferUser) const
{
    int other = -1;
    for (int i = 0; i < list.size(); ++i)
    {
        const auto& p = list.getReference (i);
        if (p.name != name || (category.isNotEmpty() && p.category != category))
            continue;
        if (p.factory != preferUser)
            return i;
        if (other < 0)
            other = i;
    }
    return other;
}

juce::var PresetManager::load (const PresetInfo& info, juce::String& error) const
{
    juce::String text;
    if (info.factory)
    {
        int size = 0;
        const char* data = SolitonAssets::getNamedResource (info.resource.toRawUTF8(), size);
        if (data != nullptr && size > 0) text = juce::String::fromUTF8 (data, size);
    }
    else if (info.file.existsAsFile())
        text = info.file.loadFileAsString();

    if (text.isEmpty())
    {
        error = "Could not open the preset \"" + info.name + "\".";
        return {};
    }

    juce::var parsed;
    const juce::Result r = juce::JSON::parse (text, parsed);
    if (r.failed() || ! parsed.isObject())
    {
        error = "The preset \"" + info.name + "\" is damaged.";
        return {};
    }
    return parsed;
}

juce::String PresetManager::legalName (const juce::String& name)
{
    // "Night / Drive" loses its slash; do not leave the two spaces that were around it
    juce::StringArray words;
    words.addTokens (juce::File::createLegalFileName (name), " \t", {});
    words.removeEmptyStrings();
    return words.joinIntoString (" ").substring (0, 64).trim();
}

juce::File PresetManager::save (const juce::String& name, const juce::String& category, const juce::var& data, juce::String& error)
{
    const juce::String cleanName = legalName (name);
    const juce::String cleanCategory = legalName (category.isEmpty() ? juce::String ("User") : category);
    if (cleanName.isEmpty())
    {
        error = "Please give the preset a name.";
        return {};
    }

    const juce::File dir = Library::presetDir().getChildFile (cleanCategory);
    if (! dir.isDirectory() && dir.createDirectory().failed())
    {
        error = "Could not create the folder " + dir.getFullPathName();
        return {};
    }

    const juce::File file = dir.getChildFile (cleanName + fileExtension());
    if (! file.replaceWithText (juce::JSON::toString (data, false)))
    {
        error = "Could not write " + file.getFullPathName();
        return {};
    }
    rescan();
    return file;
}

bool PresetManager::remove (const PresetInfo& info)
{
    if (info.factory || ! info.file.existsAsFile())
        return false;
    const bool ok = info.file.moveToTrash();
    rescan();
    return ok;
}

} // namespace soliton
