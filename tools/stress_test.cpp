// Gain-staging / distortion stress test.  Build with -DSHEM_PROBES=1
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include <cstdio>
#include <string>
#include <functional>
using namespace shem;

struct Result { float peak = 0; long clipped = 0; };

static Result run (std::function<void (float*)> setup, std::vector<int> chord, double secs, bool print, const char* title, int vel = 110)
{
    const int sr = 48000, block = 256;
    SynthEngine e; e.prepare (sr, block);
    setup (e.params);
    std::vector<MidiMsg> in, out; std::vector<float> L (block), R (block);
    probesReset();
    Result r;
    int total = (int) (secs * sr);
    for (int pos = 0; pos < total; pos += block)
    {
        in.clear(); out.clear();
        if (pos == 0) for (int n : chord) in.push_back ({ 0, 0x90, (uint8_t) n, (uint8_t) vel });
        if (pos <= (int) (secs * 0.7 * sr) && pos + block > (int) (secs * 0.7 * sr)) for (int n : chord) in.push_back ({ 0, 0x80, (uint8_t) n, 0 });
        e.process (L.data(), R.data(), block, in, out);
        for (int i = 0; i < block; ++i) { r.peak = std::max (r.peak, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
    }
    r.clipped = probes()[PR_FINAL].over;
    if (print) { std::printf ("\n== %s  (%zu notes)  out peak %.3f\n", title, chord.size(), r.peak); probesPrint(); }
    return r;
}

int main (int argc, char** argv)
{
    std::vector<int> one { 60 }, four { 48, 55, 60, 64 }, eight { 36, 43, 48, 55, 60, 64, 67, 72 };
    auto initDense = [] (float* p) {
        applyPreset (-1, p);
        p[O1_LEVEL] = 1; p[O2_LEVEL] = 1; p[O3_LEVEL] = 1; p[O3_OCT] = 0; p[O1_SUB] = 1; p[NOISE_LVL] = 0.3f;
        p[FLT_CUT] = 8000; p[FLT_RES] = 0.3f; p[AE_S] = 1;
    };
    bool verbose = argc > 1;
    std::printf ("=== DENSE INIT PATCH (3 osc + sub + noise at max) ===\n");
    run (initDense, one, 2, true, "1 voice");
    run (initDense, four, 2, true, "4 voices");
    run (initDense, eight, 2, true, "8 voices (max polyphony)");
    run ([&] (float* p) { initDense (p); p[FLT_RES] = 1.0f; p[FLT_CUT] = 400; p[FLT_TYPE] = 0; }, eight, 2, true, "8 voices, Steiner res=1");
    run ([&] (float* p) { initDense (p); p[FLT_RES] = 1.0f; p[FLT_CUT] = 400; p[FLT_TYPE] = 2; }, eight, 2, true, "8 voices, Ladder res=1");
    run ([&] (float* p) { initDense (p); p[FLT_RES] = 1.0f; p[FLT_CUT] = 200; p[FLT_TYPE] = 3; }, eight, 2, true, "8 voices, Comb res=1");
    run ([&] (float* p) { initDense (p); p[FM_AMT] = 1; p[XMOD_AMT] = 1; p[RING_LVL] = 1; p[SHP_AMT] = 1; p[FOLD_AMT] = 1; p[DIST_AMT] = 1;
                          p[M1_SRC] = MS_LFO1; p[M1_DST] = MD_AMP; p[M1_AMT] = 1; p[M2_SRC] = MS_FENV; p[M2_DST] = MD_CUTOFF; p[M2_AMT] = 1; }, eight, 2, true, "8 voices, max modulation depth");
    run ([&] (float* p) { initDense (p); p[V_MODE] = 3; p[V_POLY] = 8; }, one, 2, true, "Unison 8");

    std::printf ("\n=== ALL 100 PRESETS, 8-note chord, velocity 127 ===\n");
    int clipPresets = 0;
    for (int i = 0; i < numPresets(); ++i)
    {
        auto res = run ([i] (float* p) { applyPreset (i, p); p[ARP_ON] = 0; }, eight, 2.5, verbose, presetInfo (i).name, 127);
        bool bad = res.clipped > 0;
        clipPresets += bad;
        if (bad || verbose) std::printf ("%3d %-22s peak %.3f  samples above 0 dBFS: %ld\n", i, presetInfo (i).name, res.peak, res.clipped);
    }
    std::printf ("presets exceeding 0 dBFS with 8 voices @ vel 127: %d / %d\n", clipPresets, numPresets());
}
