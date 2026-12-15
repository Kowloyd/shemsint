// Computes per-preset Patch Level so that (a) a typical phrase peaks near the target and
// (b) an 8-note velocity-127 chord stays below -1 dBFS.  Writes tools/trims.json
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include <cstdio>
#include <string>
using namespace shem;

// precondition: 0 = fresh engine, 1 = after another preset was played (glide/drift/phase state),
// 2 = second performance of the same chord (different oscillator phase alignment)
static float render (int idx, const std::vector<int>& notes, int vel, bool line, int precondition = 0)
{
    const int sr = 48000, block = 256; SynthEngine e; e.prepare (sr, block);
    std::vector<MidiMsg> in, out; std::vector<float> L (block), R (block); float pk = 0;
    if (precondition > 0)
    {
        applyPreset (precondition == 1 ? (idx + 37) % numPresets() : idx, e.params); e.params[ARP_ON] = 0;
        for (int pos = 0; pos < 3 * sr; pos += block)
        {
            in.clear(); out.clear();
            if (pos == 0) for (int n : { 41, 53, 65, 77 }) in.push_back ({ 0, 0x90, (uint8_t) n, 100 });
            if (pos / block == sr / block) in.push_back ({ 0, 0xB0, 123, 0 });
            e.process (L.data(), R.data(), block, in, out);
        }
    }
    applyPreset (idx, e.params); e.params[PATCH_LVL] = 1.0f; e.params[MST_VOL] = 1.0f; e.params[ARP_ON] = 0;
    int total = (int) (3.0 * sr);
    for (int pos = 0; pos < total; pos += block)
    {
        in.clear(); out.clear();
        if (line) { int step = (int) (0.25 * sr); int k = pos / step; if (pos % step < block && k < 8) { in.push_back ({ 0, 0x90, (uint8_t) notes[(size_t) k % notes.size()], (uint8_t) vel }); }
                    if ((pos + (int) (0.05 * sr)) % step < block && pos > step && k <= 8) in.push_back ({ 0, 0x80, (uint8_t) notes[(size_t) (k - 1 + notes.size()) % notes.size()], 0 }); }
        else { if (pos == 0) for (int n : notes) in.push_back ({ 0, 0x90, (uint8_t) n, (uint8_t) vel });
               if (pos / block == (int) (2.0 * sr) / block) for (int n : notes) in.push_back ({ 0, 0x80, (uint8_t) n, 0 }); }
        e.process (L.data(), R.data(), block, in, out);
        for (int i = 0; i < block; ++i) pk = std::max (pk, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
    }
    return pk;
}

int main()
{
    std::vector<int> chord4 { 60, 63, 67, 70 }, chord8 { 36, 43, 48, 55, 60, 64, 67, 72 }, bassLine { 36, 36, 43, 39, 41, 36, 46, 43 };
    FILE* f = fopen ("tools/trims.json", "w"); fprintf (f, "{\n");
    for (int i = 0; i < numPresets(); ++i)
    {
        float p[NUM_PARAMS]; applyPreset (i, p);
        bool mono = p[V_MODE] >= 1.0f; std::string cat = presetInfo (i).category;
        bool isBass = cat == "Bass";
        float typical = (mono || isBass) ? render (i, isBass ? bassLine : std::vector<int> { 60, 62, 63, 67, 65, 63, 62, 60 }, 100, true)
                                         : render (i, chord4, 100, false);
        // worst case: 8-note velocity-127 chords in three registers (filter key-tracking makes high chords hotter)
        float worst = 0;
        for (int pc = 0; pc < 3; ++pc)
            worst = std::max ({ worst, render (i, chord8, 127, false, pc),
                                render (i, { 48, 55, 60, 64, 67, 72, 76, 79 }, 127, false, pc),
                                render (i, { 60, 64, 67, 72, 76, 79, 84, 88 }, 127, false, pc) });
        float target = (cat == "Pluck" || cat == "Arp" || cat == "Keys") ? 0.60f : 0.50f;
        float t = std::min (target / std::max (typical, 1e-3f), 0.89f / std::max (worst, 1e-3f));
        t = std::max (0.25f, std::min (4.0f, t));
        fprintf (f, "\"%d\": %.3f%s\n", i, t, i + 1 < numPresets() ? "," : "");
        printf ("%3d %-22s typical %.3f  worst %.3f  -> patch level %.3f (%+.1f dB)\n", i, presetInfo (i).name, typical, worst, t, 20 * std::log10 (t));
    }
    fprintf (f, "}\n"); fclose (f);
}
