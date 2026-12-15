// Long-duration stability: random notes, CCs, pitch bend, preset changes and parameter jumps.
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include <cstdio>
#include <chrono>
using namespace shem;
int main (int argc, char** argv)
{
    const double minutes = argc > 1 ? std::atof (argv[1]) : 10.0;
    const int sr = 48000, block = 128; SynthEngine e; e.prepare (sr, block);
    Rng r; r.seed (2026);
    std::vector<MidiMsg> in, out; std::vector<float> L (block), R (block);
    long blocks = (long) (minutes * 60 * sr / block), nan = 0, overs = 0; float pk = 0; double ppq = 0;
    auto t0 = std::chrono::steady_clock::now();
    const ParamDef* d = paramDefs();
    for (long b = 0; b < blocks; ++b)
    {
        in.clear(); out.clear();
        if (b % 3000 == 0) { applyPreset ((int) (r.uni() * numPresets()), e.params); e.params[MST_VOL] = 1; }
        if (r.uni() < 0.05f) in.push_back ({ (int) (r.uni() * block), 0x90, (uint8_t) (24 + r.uni() * 80), (uint8_t) (1 + r.uni() * 126) });
        if (r.uni() < 0.05f) in.push_back ({ (int) (r.uni() * block), 0x80, (uint8_t) (24 + r.uni() * 80), 0 });
        if (r.uni() < 0.01f) in.push_back ({ 0, 0xE0, (uint8_t) (r.uni() * 127), (uint8_t) (r.uni() * 127) });
        if (r.uni() < 0.01f) in.push_back ({ 0, 0xB0, (uint8_t) (r.uni() < 0.5f ? 1 : 74), (uint8_t) (r.uni() * 127) });
        if (r.uni() < 0.002f) in.push_back ({ 0, 0xB0, 123, 0 });
        if (r.uni() < 0.02f)   // random parameter jump (automation)
        { int p = (int) (r.uni() * NUM_PARAMS); if (p != MST_VOL && p != PATCH_LVL) { float v = d[p].min + r.uni() * (d[p].max - d[p].min); e.params[p] = d[p].type ? std::round (v) : v; } }
        std::stable_sort (in.begin(), in.end(), [] (auto& a, auto& c) { return a.offset < c.offset; });
        e.setTransport (100 + 60 * std::sin (b * 1e-4), ppq, (b / 20000) % 2 == 0);
        e.process (L.data(), R.data(), block, in, out);
        ppq += block * 2.0 / sr;
        for (int i = 0; i < block; ++i) { if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) ++nan; pk = std::max (pk, std::fabs (L[(size_t) i])); }
        overs += e.overCount; e.overCount = 0;
    }
    double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("soak: %.1f min audio in %.1f s (%.1fx realtime, 1 core), NaN/Inf samples: %ld, peak %.2f, samples > 0 dBFS: %ld (random extreme parameter values allowed)\n",
                 minutes, secs, minutes * 60 / secs, nan, pk, overs);
    return nan ? 1 : 0;
}
