#include "Library.h"

namespace soliton
{

Library& Library::instance()
{
    static Library library;
    return library;
}

Library::Library()
{
    formats.registerBasicFormats();
}

juce::File Library::userRoot()
{
    // SOLITON_USER_DIR moves the folder: the tests use it, and so can anyone who keeps their sounds on another disk.
    const juce::String moved = juce::SystemStats::getEnvironmentVariable ("SOLITON_USER_DIR", {});
    if (moved.isNotEmpty() && juce::File::isAbsolutePath (moved))
        return juce::File (moved);

   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Soliton");
   #else
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Soliton");
   #endif
}

// ---------------------------------------------------------------------------------------------
sol::WavetablePtr Library::factoryTable (const juce::String& name)
{
    const juce::ScopedLock sl (lock);
    const juce::String key = "factory:" + name;

    if (auto existing = tables[key].lock())
        return existing;

    const int index = sol::findFactoryTable (name.toStdString());
    if (index < 0)
        return {};

    sol::WavetablePtr table = sol::buildFactoryTable (index);
    tables[key] = table;
    recentTables.push_back (table);
    while (recentTables.size() > 6) recentTables.pop_front();
    return table;
}

sol::SamplePtr Library::factorySample (const juce::String& name)
{
    const int index = sol::findFactorySample (name.toStdString());
    if (index < 0)
        return {};

    sol::SamplePtr sample = sol::buildFactorySample (index);         // has its own cache and lock
    const juce::ScopedLock sl (lock);
    recentSamples.push_back (sample);
    while (recentSamples.size() > 4) recentSamples.pop_front();
    return sample;
}

// ---------------------------------------------------------------------------------------------
int rootNoteFromFileName (const juce::String& fileName)
{
    const juce::String s = fileName.upToLastOccurrenceOf (".", false, false);
    static const int semis[7] = { 9, 11, 0, 2, 4, 5, 7 };          // A B C D E F G
    int found = -1;

    for (int i = 0; i < s.length(); ++i)
    {
        const juce::juce_wchar c = juce::CharacterFunctions::toUpperCase (s[i]);
        if (c < 'A' || c > 'G') continue;
        if (i > 0 && juce::CharacterFunctions::isLetterOrDigit (s[i - 1])) continue;       // must start a word

        int j = i + 1;
        int note = semis[c - 'A'];
        if (j < s.length() && s[j] == '#') { ++note; ++j; }
        else if (j < s.length() && (s[j] == 'b') && j + 1 < s.length() && (juce::CharacterFunctions::isDigit (s[j + 1]) || s[j + 1] == '-')) { --note; ++j; }

        bool negative = false;
        if (j < s.length() && s[j] == '-') { negative = true; ++j; }
        if (j >= s.length() || ! juce::CharacterFunctions::isDigit (s[j])) continue;
        const int octave = (int) (s[j] - '0') * (negative ? -1 : 1);
        if (j + 1 < s.length() && juce::CharacterFunctions::isLetterOrDigit (s[j + 1])) continue;   // must end the word

        const int midi = 12 * (octave + 2) + note;                  // C3 is note 60, as on the keyboard and in the ROOT box
        if (midi >= 0 && midi <= 127) found = midi;                 // the last match wins
    }
    return found;
}

sol::SamplePtr Library::sampleFromFile (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFileName();
        return {};
    }

    const juce::String key = "file:" + file.getFullPathName() + "@" + juce::String (file.getLastModificationTime().toMilliseconds());
    {
        const juce::ScopedLock sl (lock);
        if (auto existing = samples[key].lock())
            return existing;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        error = "Could not read " + file.getFileName();
        return {};
    }

    const int numFrames = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (kMaxSampleSeconds * reader->sampleRate));
    const int numChannels = juce::jmin (2, (int) reader->numChannels);
    juce::AudioBuffer<float> buffer (numChannels, numFrames);
    if (! reader->read (&buffer, 0, numFrames, 0, true, numChannels > 1))
    {
        error = "Could not read " + file.getFileName();
        return {};
    }

    auto sample = sol::SampleData::create (file.getFileNameWithoutExtension().toStdString(),
                                           ("file:" + file.getFullPathName()).toStdString(), reader->sampleRate,
                                           buffer.getReadPointer (0), numChannels > 1 ? buffer.getReadPointer (1) : nullptr, numFrames);

    // root note: the sampler chunk if the file has one, otherwise a note name in the file name
    int root = -1;
    const juce::String unity = reader->metadataValues.getValue ("MidiUnityNote", {});
    if (unity.isNotEmpty() && reader->metadataValues.getValue ("NumSampleLoops", "0").getIntValue() >= 0)
        root = unity.getIntValue();
    const int named = rootNoteFromFileName (file.getFileName());
    if (named >= 0) root = named;
    sample->rootNote = (float) (root >= 0 && root <= 127 ? root : 60);
    sample->loopable = numFrames > (int) (reader->sampleRate * 1.5) || reader->metadataValues.getValue ("NumSampleLoops", "0").getIntValue() > 0;

    const juce::ScopedLock sl (lock);
    samples[key] = sample;
    recentSamples.push_back (sample);
    while (recentSamples.size() > 4) recentSamples.pop_front();
    return sample;
}

// Serum-style wavetable files carry a "clm " chunk whose text starts "<!>2048": the frame length.
static int wavetableFrameLength (const juce::File& file)
{
    juce::FileInputStream in (file);
    if (! in.openedOk() || in.getTotalLength() < 12)
        return 0;

    char id[4];
    if (in.read (id, 4) != 4 || std::memcmp (id, "RIFF", 4) != 0) return 0;
    in.readInt();
    if (in.read (id, 4) != 4 || std::memcmp (id, "WAVE", 4) != 0) return 0;

    while (in.getPosition() + 8 <= in.getTotalLength())
    {
        if (in.read (id, 4) != 4) break;
        const juce::uint32 size = (juce::uint32) in.readInt();
        const juce::int64 next = in.getPosition() + (juce::int64) size + (size & 1u);
        if (std::memcmp (id, "clm ", 4) == 0)
        {
            char text[16] {};
            in.read (text, (int) juce::jmin<juce::uint32> (size, 15));
            const juce::String s (text);
            if (s.startsWith ("<!>"))
            {
                const int length = s.substring (3).getIntValue();
                return (length >= 16 && length <= 65536) ? length : 0;
            }
            return 0;
        }
        if (! in.setPosition (next)) break;
    }
    return 0;
}

sol::WavetablePtr Library::tableFromFile (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFileName();
        return {};
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 16)
    {
        error = "Could not read " + file.getFileName();
        return {};
    }

    const int maxSamples = sol::Wavetable::kMaxFrames * 4096;
    const int numSamples = (int) juce::jmin<juce::int64> (reader->lengthInSamples, maxSamples);
    juce::AudioBuffer<float> buffer (1, numSamples);
    if (! reader->read (&buffer, 0, numSamples, 0, true, false))
    {
        error = "Could not read " + file.getFileName();
        return {};
    }

    auto table = sol::Wavetable::fromAudio (file.getFileNameWithoutExtension().toStdString(), buffer.getReadPointer (0),
                                            numSamples, wavetableFrameLength (file));
    if (table == nullptr || table->numFrames() < 1)
    {
        error = "No usable wavetable frames in " + file.getFileName();
        return {};
    }
    return table;
}

} // namespace soliton
