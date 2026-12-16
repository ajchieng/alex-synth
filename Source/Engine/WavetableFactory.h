// Soliton engine - the built-in wavetable library.
// Every factory table is generated from maths at load time (additive spectra, filtered
// classics, FM, formants ...), so the plug-in ships without any audio files and every table
// is perfectly band-limited.
#pragma once

#include "Wavetable.h"

namespace sol
{

struct FactoryTableInfo
{
    const char* name;
    const char* category;
    int frames;
};

int numFactoryTables() noexcept;
const FactoryTableInfo& factoryTableInfo (int index) noexcept;
int findFactoryTable (const std::string& name) noexcept;            // -1 when unknown
std::shared_ptr<Wavetable> buildFactoryTable (int index);

} // namespace sol
