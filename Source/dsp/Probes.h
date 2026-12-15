// SHEMSINT – optional gain-staging probes (compile with -DSHEM_PROBES=1, test builds only)
#pragma once
#include <cmath>
#include <cstdio>

namespace shem
{
#if SHEM_PROBES
struct Probe { const char* name; float peak = 0; double sumSq = 0; long n = 0; long over = 0; float overThresh = 1e9f; };
enum ProbeId { PR_OSC1, PR_OSC2, PR_OSC3, PR_MIX_PRE, PR_MIX_RAIL, PR_FILTER_IN, PR_FILTER_OUT, PR_VOICE_OUT,
               PR_BUS_PRE_TUBE, PR_TUBE_OUT, PR_DECIM, PR_CHORUS, PR_MASTER, PR_FINAL, PR_NUM };
inline Probe* probes()
{
    static Probe p[PR_NUM] = { { "osc1" }, { "osc2" }, { "osc3" }, { "mixer sum (pre rail)", 0, 0, 0, 0, 2.16f },
                               { "mixer out" }, { "filter in" }, { "filter out" }, { "voice out" },
                               { "bus pre-tube" }, { "tube out" }, { "decimated" }, { "chorus out" },
                               { "master" }, { "final out", 0, 0, 0, 0, 1.0f } };
    return p;
}
inline void probe (int id, float v)
{
    Probe& p = probes()[id];
    float a = std::fabs (v);
    if (a > p.peak) p.peak = a;
    p.sumSq += (double) v * v; ++p.n;
    if (a > p.overThresh) ++p.over;
}
inline void probesReset() { for (int i = 0; i < PR_NUM; ++i) { auto& p = probes()[i]; p.peak = 0; p.sumSq = 0; p.n = 0; p.over = 0; } }
inline void probesPrint()
{
    for (int i = 0; i < PR_NUM; ++i)
    {
        auto& p = probes()[i];
        double rms = p.n ? std::sqrt (p.sumSq / p.n) : 0;
        std::printf ("   %-22s peak %7.3f (%+6.1f dBFS)  rms %+6.1f dB%s\n", p.name, p.peak, 20 * std::log10 (p.peak + 1e-9),
                     20 * std::log10 (rms + 1e-9), p.over ? "  <-- clipping region" : "");
        if (p.over) std::printf ("   %-22s   %ld samples above %.2f\n", "", p.over, p.overThresh);
    }
}
#define SHEM_PROBE(id, v) ::shem::probe (id, v)
#else
#define SHEM_PROBE(id, v) ((void) 0)
#endif
} // namespace shem
