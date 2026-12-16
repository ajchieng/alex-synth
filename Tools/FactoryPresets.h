// The factory bank, described in code. `SolitonTool presets Assets/Presets` writes it out as
// the .solpreset files that are built into the plug-in.
#pragma once

#include "Plugin/Patch.h"

#include <vector>

namespace soliton
{

struct FactoryPreset
{
    Patch patch;
    sol::ParamValues values;
};

std::vector<FactoryPreset> buildFactoryPresets();

} // namespace soliton
