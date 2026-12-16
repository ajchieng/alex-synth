#include "Controllers.h"
#include "Settings.h"

#include "Engine/Params.h"

namespace soliton
{

ControllerMap& ControllerMap::shared()
{
    static ControllerMap instance;
    return instance;
}

ControllerMap::ControllerMap()
{
    for (auto& m : map) m.store (-1);
    reload();
}

bool ControllerMap::canLearn (int cc) noexcept
{
    if (cc < 0 || cc > 119)  return false;      // 120 and up are channel mode messages
    if (cc == 0 || cc == 32) return false;      // bank select
    if (cc == 6 || cc == 38) return false;      // data entry
    if (cc == 64)            return false;      // the sustain pedal
    if (cc >= 96 && cc <= 101) return false;    // data increment / decrement, NRPN and RPN numbers
    return true;
}

int ControllerMap::controllerFor (int paramId) const noexcept
{
    if (paramId < 0)
        return -1;
    for (int cc = 0; cc < 128; ++cc)
        if (map[cc].load (std::memory_order_relaxed) == paramId)
            return cc;
    return -1;
}

bool ControllerMap::isEmpty() const noexcept
{
    for (const auto& m : map)
        if (m.load (std::memory_order_relaxed) >= 0)
            return false;
    return true;
}

void ControllerMap::assign (int cc, int paramId)
{
    if (! canLearn (cc) || paramId < 0 || paramId >= sol::kNumParams)
        return;
    for (auto& m : map)
        if (m.load() == paramId)
            m.store (-1);
    map[cc].store (paramId);
    ++changes;
    save();
}

void ControllerMap::forget (int paramId)
{
    bool any = false;
    for (auto& m : map)
        if (paramId >= 0 && m.load() == paramId)
        {
            m.store (-1);
            any = true;
        }
    if (any)
    {
        ++changes;
        save();
    }
}

void ControllerMap::forgetAll()
{
    if (isEmpty())
        return;
    for (auto& m : map) m.store (-1);
    ++changes;
    save();
}

void ControllerMap::reload()
{
    int fresh[128];
    for (auto& f : fresh) f = -1;
    for (const auto& entry : settings::controllers())
    {
        const int id = sol::findParam (entry.second.toStdString());
        if (canLearn (entry.first) && id >= 0)
            fresh[entry.first] = id;
    }
    for (int cc = 0; cc < 128; ++cc)
        map[cc].store (fresh[cc]);
    ++changes;
}

void ControllerMap::save() const
{
    std::map<int, juce::String> out;
    for (int cc = 0; cc < 128; ++cc)
    {
        const int id = map[cc].load();
        if (id >= 0 && id < sol::kNumParams)
            out[cc] = juce::String (sol::paramInfo (id).id);
    }
    settings::setControllers (out);
}

} // namespace soliton
