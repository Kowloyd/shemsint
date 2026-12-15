// SHEMSINT – factory presets
#pragma once
#include "dsp/ParamDefs.h"

namespace shem
{
struct PresetInfo { const char* name; const char* category; };

int numPresets();
const PresetInfo& presetInfo (int index);
// Writes defaults + the preset's overrides into params[NUM_PARAMS] (real units)
void applyPreset (int index, float* params);
}
