#include "Patch.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace soliton
{

namespace
{
    juce::var object()
    {
        return juce::var (new juce::DynamicObject());
    }

    void set (juce::var& obj, const char* key, const juce::var& value)
    {
        obj.getDynamicObject()->setProperty (key, value);
    }

    // A float as the shortest decimal that reads back as exactly the same float, so preset files
    // show 0.3 rather than 0.30000001192092896.
    double tidy (float v)
    {
        if (! std::isfinite (v)) return 0.0;
        char buf[40];
        for (int precision = 1; precision <= 9; ++precision)
        {
            std::snprintf (buf, sizeof (buf), "%.*g", precision, (double) v);
            if (juce::exactlyEqual ((float) std::strtod (buf, nullptr), v)) break;
        }
        return std::strtod (buf, nullptr);
    }

    // Wavetable frames as base64 of 16-bit little-endian samples.
    juce::String encodeTable (const sol::Wavetable& table)
    {
        const auto& src = table.sourceData();
        juce::MemoryBlock block (src.size() * 2);
        auto* out = static_cast<juce::uint8*> (block.getData());
        for (size_t i = 0; i < src.size(); ++i)
        {
            const int v = juce::jlimit (-32767, 32767, juce::roundToInt (src[i] * 32767.0f));
            out[2 * i] = (juce::uint8) (v & 0xff);
            out[2 * i + 1] = (juce::uint8) ((v >> 8) & 0xff);
        }
        return juce::Base64::toBase64 (block.getData(), block.getSize());
    }

    sol::WavetablePtr decodeTable (const juce::String& name, int numFrames, const juce::String& base64)
    {
        juce::MemoryOutputStream stream;
        if (! juce::Base64::convertFromBase64 (stream, base64))
            return {};
        numFrames = juce::jlimit (1, sol::Wavetable::kMaxFrames, numFrames);
        const size_t needed = (size_t) numFrames * sol::Wavetable::kFrameSize;
        if (stream.getDataSize() < needed * 2)
            return {};

        std::vector<float> frames (needed);
        const auto* in = static_cast<const juce::uint8*> (stream.getData());
        for (size_t i = 0; i < needed; ++i)
        {
            const int v = (int) (juce::int16) (juce::uint16) (in[2 * i] | (in[2 * i + 1] << 8));
            frames[i] = (float) v / 32767.0f;
        }
        return sol::Wavetable::fromFrames (name.toStdString(), frames.data(), numFrames, sol::Wavetable::Normalize::None);
    }
}

// ---------------------------------------------------------------------------------------------
juce::var Patch::toVar (const float* values) const
{
    juce::var root = object();
    set (root, "soliton", kFormatVersion);
    set (root, "name", name);
    set (root, "author", author);
    set (root, "category", category);
    if (notes.isNotEmpty()) set (root, "notes", notes);

    // parameters: numbers, except choices (stored by name, so the lists can grow) and switches
    juce::var params = object();
    const auto& table = sol::paramTable();
    for (int i = 0; i < sol::kNumParams; ++i)
    {
        const auto& info = table[(size_t) i];
        const float v = values[i];
        juce::var value;
        switch (info.type)
        {
            case sol::PType::Choice: value = juce::String (info.choices[(size_t) juce::jlimit (0, (int) info.choices.size() - 1, juce::roundToInt (v))]); break;
            case sol::PType::Bool:   value = v > 0.5f; break;
            case sol::PType::Int:    value = juce::roundToInt (v); break;
            case sol::PType::Float:  value = tidy (v); break;
        }
        params.getDynamicObject()->setProperty (juce::Identifier (info.id), value);
    }
    set (root, "params", params);

    juce::Array<juce::var> mods;
    for (int i = 0; i < matrix.count; ++i)
    {
        const auto& c = matrix.c[i];
        if (c.dest < 0 || c.dest >= sol::kNumParams || c.source <= sol::ModSrc::None) continue;
        juce::var m = object();
        set (m, "src", sol::modSourceId (c.source));
        set (m, "dst", juce::String (table[(size_t) c.dest].id));
        set (m, "amt", tidy (c.amount));
        if (c.bipolar) set (m, "bi", true);
        if (c.via != sol::ModSrc::None) set (m, "via", sol::modSourceId (c.via));
        mods.add (m);
    }
    set (root, "mod", mods);

    juce::Array<juce::var> lfoList;
    for (const auto& shape : lfos.shape)
    {
        juce::Array<juce::var> points;
        for (int p = 0; p < shape.numPoints; ++p)
        {
            juce::Array<juce::var> point;
            point.add (tidy (shape.x[p])); point.add (tidy (shape.y[p])); point.add (tidy (shape.curve[p]));
            points.add (point);
        }
        lfoList.add (points);
    }
    set (root, "lfo", lfoList);

    juce::Array<juce::var> order;
    for (int i = 0; i < sol::Fx::Count; ++i) order.add (sol::fxId (fxOrder.slot[i]));
    set (root, "fx", order);

    juce::Array<juce::var> oscList;
    for (const auto& o : osc)
    {
        juce::var v = object();
        set (v, "table", o.table);
        set (v, "sample", o.sample);
        oscList.add (v);
    }
    set (root, "osc", oscList);

    juce::Array<juce::var> macros;
    for (const auto& m : macroName) macros.add (m);
    set (root, "macros", macros);

    // only the imported tables this patch actually uses travel with it
    juce::var tables = object();
    bool anyTables = false;
    for (const auto& o : osc)
    {
        if (! o.table.startsWith ("user:")) continue;
        const juce::String key = o.table.substring (5);
        const auto it = userTables.find (key);
        if (it == userTables.end() || it->second == nullptr || tables.hasProperty (juce::Identifier (key))) continue;
        juce::var t = object();
        set (t, "frames", it->second->numFrames());
        set (t, "data", encodeTable (*it->second));
        tables.getDynamicObject()->setProperty (juce::Identifier (key), t);
        anyTables = true;
    }
    if (anyTables) set (root, "tables", tables);

    return root;
}

// ---------------------------------------------------------------------------------------------
bool Patch::fromVar (const juce::var& data, Patch& patch, float* values, juce::String& error)
{
    if (! data.isObject() || ! data.hasProperty ("soliton"))
    {
        error = "This is not a Soliton preset.";
        return false;
    }
    if ((int) data["soliton"] > kFormatVersion)
    {
        error = "This preset was made with a newer version of Soliton.";
        return false;
    }

    patch = Patch();
    const auto& table = sol::paramTable();
    for (int i = 0; i < sol::kNumParams; ++i)
        values[i] = table[(size_t) i].def;

    patch.name = data.getProperty ("name", "Untitled").toString();
    patch.author = data.getProperty ("author", "").toString();
    patch.category = data.getProperty ("category", "User").toString();
    patch.notes = data.getProperty ("notes", "").toString();

    if (auto* params = data["params"].getDynamicObject())
    {
        for (const auto& prop : params->getProperties())
        {
            const int id = sol::findParam (prop.name.toString().toStdString());
            if (id < 0) continue;
            const auto& info = table[(size_t) id];
            const juce::var& v = prop.value;
            float value = info.def;

            if (v.isString())
            {
                const std::string text = v.toString().toStdString();
                bool matched = false;
                for (size_t c = 0; c < info.choices.size(); ++c)
                    if (info.choices[c] == text) { value = (float) c; matched = true; break; }
                if (! matched) info.parse (text, value);
            }
            else if (v.isBool())  value = (bool) v ? 1.0f : 0.0f;
            else if (v.isInt() || v.isInt64() || v.isDouble()) value = (float) (double) v;

            if (std::isfinite (value))
                values[id] = info.toValue (info.toNorm (value));          // clamps and snaps
        }
    }

    if (auto* mods = data["mod"].getArray())
    {
        for (const auto& m : *mods)
        {
            const int source = sol::modSourceFromId (m.getProperty ("src", "").toString().toStdString());
            const int dest = sol::findParam (m.getProperty ("dst", "").toString().toStdString());
            if (source <= sol::ModSrc::None || dest < 0 || ! table[(size_t) dest].isModulatable()) continue;
            const float amount = juce::jlimit (-1.0f, 1.0f, (float) (double) m.getProperty ("amt", 0.0));
            const int via = sol::modSourceFromId (m.getProperty ("via", "none").toString().toStdString());
            patch.matrix.add (source, dest, amount, (bool) m.getProperty ("bi", false), via);
        }
    }

    if (auto* lfoList = data["lfo"].getArray())
    {
        for (int l = 0; l < juce::jmin (sol::kNumLfos, lfoList->size()); ++l)
        {
            auto* points = lfoList->getReference (l).getArray();
            if (points == nullptr || points->size() < 2) continue;
            sol::LfoShape shape;
            float lastX = 0.0f;
            for (const auto& p : *points)
            {
                auto* xyz = p.getArray();
                if (xyz == nullptr || xyz->size() < 2) continue;
                const float x = juce::jlimit (lastX, 1.0f, (float) (double) xyz->getReference (0));
                const float y = juce::jlimit (0.0f, 1.0f, (float) (double) xyz->getReference (1));
                const float c = xyz->size() > 2 ? juce::jlimit (-1.0f, 1.0f, (float) (double) xyz->getReference (2)) : 0.0f;
                shape.add (x, y, c);
                lastX = x;
            }
            if (shape.numPoints >= 2) patch.lfos.shape[l] = shape;
        }
    }

    if (auto* order = data["fx"].getArray())
    {
        sol::FxOrder o;
        bool used[sol::Fx::Count] {};
        int n = 0;
        for (const auto& item : *order)
        {
            const juce::String id = item.toString();
            for (int fx = 0; fx < sol::Fx::Count; ++fx)
                if (id == sol::fxId (fx) && ! used[fx] && n < sol::Fx::Count) { o.slot[n++] = (uint8_t) fx; used[fx] = true; }
        }
        for (int fx = 0; fx < sol::Fx::Count; ++fx)             // effects the data did not list keep their usual place
            if (! used[fx] && n < sol::Fx::Count) o.slot[n++] = (uint8_t) fx;
        if (o.isValid()) patch.fxOrder = o;
    }

    if (auto* oscList = data["osc"].getArray())
    {
        for (int o = 0; o < juce::jmin (sol::kNumOscs, oscList->size()); ++o)
        {
            const auto& v = oscList->getReference (o);
            const juce::String t = v.getProperty ("table", "").toString(), s = v.getProperty ("sample", "").toString();
            if (t.isNotEmpty()) patch.osc[o].table = t;
            if (s.isNotEmpty()) patch.osc[o].sample = s;
        }
    }

    if (auto* macros = data["macros"].getArray())
        for (int m = 0; m < juce::jmin (sol::kNumMacros, macros->size()); ++m)
            if (macros->getReference (m).toString().isNotEmpty())
                patch.macroName[m] = macros->getReference (m).toString().substring (0, 24);

    if (auto* tables = data["tables"].getDynamicObject())
    {
        for (const auto& prop : tables->getProperties())
        {
            const juce::String tableName = prop.name.toString();
            auto t = decodeTable (tableName, (int) prop.value.getProperty ("frames", 1), prop.value.getProperty ("data", "").toString());
            if (t != nullptr) patch.userTables[tableName] = t;
        }
    }

    return true;
}

// ---------------------------------------------------------------------------------------------
namespace
{
    bool same (const sol::ModMatrix& a, const sol::ModMatrix& b) noexcept
    {
        if (a.count != b.count) return false;
        for (int i = 0; i < a.count; ++i)
        {
            const auto& x = a.c[i];
            const auto& y = b.c[i];
            if (x.source != y.source || x.via != y.via || x.dest != y.dest || x.bipolar != y.bipolar || ! juce::exactlyEqual (x.amount, y.amount))
                return false;
        }
        return true;
    }

    bool same (const sol::LfoShape& a, const sol::LfoShape& b) noexcept
    {
        if (a.numPoints != b.numPoints) return false;
        for (int i = 0; i < a.numPoints; ++i)
            if (! juce::exactlyEqual (a.x[i], b.x[i]) || ! juce::exactlyEqual (a.y[i], b.y[i]) || ! juce::exactlyEqual (a.curve[i], b.curve[i]))
                return false;
        return true;
    }

    bool same (const sol::FxOrder& a, const sol::FxOrder& b) noexcept
    {
        return std::memcmp (a.slot, b.slot, sizeof (a.slot)) == 0;
    }
}

bool Patch::sameAs (const Patch& o) const noexcept
{
    if (name != o.name || author != o.author || category != o.category || notes != o.notes)
        return false;
    if (! same (matrix, o.matrix) || ! same (fxOrder, o.fxOrder) || userTables != o.userTables)
        return false;
    for (int l = 0; l < sol::kNumLfos; ++l)
        if (! same (lfos.shape[l], o.lfos.shape[l])) return false;
    for (int i = 0; i < sol::kNumOscs; ++i)
        if (osc[i].table != o.osc[i].table || osc[i].sample != o.osc[i].sample) return false;
    for (int m = 0; m < sol::kNumMacros; ++m)
        if (macroName[m] != o.macroName[m]) return false;
    return true;
}

void Patch::applyDifference (const Patch& from, const Patch& to, Patch& target)
{
    if (from.name != to.name)           target.name = to.name;
    if (from.author != to.author)       target.author = to.author;
    if (from.category != to.category)   target.category = to.category;
    if (from.notes != to.notes)         target.notes = to.notes;
    if (! same (from.matrix, to.matrix))    target.matrix = to.matrix;
    if (! same (from.fxOrder, to.fxOrder))  target.fxOrder = to.fxOrder;

    for (int l = 0; l < sol::kNumLfos; ++l)
        if (! same (from.lfos.shape[l], to.lfos.shape[l]))
            target.lfos.shape[l] = to.lfos.shape[l];

    for (int i = 0; i < sol::kNumOscs; ++i)
    {
        if (from.osc[i].table != to.osc[i].table)    target.osc[i].table = to.osc[i].table;
        if (from.osc[i].sample != to.osc[i].sample)  target.osc[i].sample = to.osc[i].sample;
    }

    for (int m = 0; m < sol::kNumMacros; ++m)
        if (from.macroName[m] != to.macroName[m])
            target.macroName[m] = to.macroName[m];

    // imported wavetables, name by name
    for (const auto& entry : from.userTables)
        if (to.userTables.count (entry.first) == 0)
            target.userTables.erase (entry.first);
    for (const auto& entry : to.userTables)
    {
        const auto was = from.userTables.find (entry.first);
        if (was == from.userTables.end() || was->second != entry.second)
            target.userTables[entry.first] = entry.second;
    }
}

} // namespace soliton
