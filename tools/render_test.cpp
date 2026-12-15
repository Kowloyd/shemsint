// Offline test harness for the SHEMSINT DSP core (no JUCE needed).
// Renders every preset (or one) to WAV and reports peak / RMS / NaN.
//   g++ -O2 -std=c++17 -I../Source tools/render_test.cpp ../Source/Presets.cpp -o render_test
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace shem;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = fopen (path.c_str(), "wb"); if (! f) return;
    int n = (int) L.size(); int dataBytes = n * 2 * 2;
    auto w32 = [&] (uint32_t v) { fwrite (&v, 4, 1, f); }; auto w16 = [&] (uint16_t v) { fwrite (&v, 2, 1, f); };
    fwrite ("RIFF", 1, 4, f); w32 (36 + dataBytes); fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16);
    fwrite ("data", 1, 4, f); w32 (dataBytes);
    for (int i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) (clampf (L[i], -1, 1) * 32767), b = (int16_t) (clampf (R[i], -1, 1) * 32767);
        fwrite (&a, 2, 1, f); fwrite (&b, 2, 1, f);
    }
    fclose (f);
}

struct Stats { float peak = 0; double rms = 0; bool nan = false; };

static Stats renderPreset (int idx, const std::string& wavPath, bool arpTest)
{
    const int sr = 48000, block = 256;
    SynthEngine eng;
    eng.prepare (sr, block);
    applyPreset (idx, eng.params);
    const PresetInfo& info = presetInfo (idx);
    const bool isBass = std::string (info.category) == "Bass";
    const bool mono = eng.params[V_MODE] >= 1.0f;
    // phrase: chord (or bass line), 4 seconds
    struct N { double t, len; int note; int vel; };
    std::vector<N> notes;
    if (isBass || mono) { int seq[] = { 36, 36, 43, 39, 41, 36, 46, 43 }; for (int i = 0; i < 8; ++i) notes.push_back ({ i * 0.25, 0.2, seq[i] + (isBass ? 0 : 24), 100 }); notes.push_back ({ 2.1, 1.2, isBass ? 31 : 55, 110 }); }
    else { notes = { { 0.0, 1.6, 60, 100 }, { 0.0, 1.6, 63, 90 }, { 0.0, 1.6, 67, 95 }, { 0.0, 1.6, 70, 85 },
                     { 1.8, 1.4, 58, 100 }, { 1.8, 1.4, 62, 90 }, { 1.8, 1.4, 65, 95 }, { 1.8, 1.4, 69, 85 } }; }
    double total = 4.5;
    if (arpTest) eng.params[ARP_ON] = 1;
    eng.setTransport (120, 0, false);
    int nTot = (int) (total * sr);
    std::vector<float> L (nTot), R (nTot);
    std::vector<MidiMsg> in, out;
    Stats st;
    for (int pos = 0; pos < nTot; pos += block)
    {
        int n = std::min (block, nTot - pos);
        in.clear(); out.clear();
        for (auto& no : notes)
        {
            int on = (int) (no.t * sr), off = (int) ((no.t + no.len) * sr);
            if (on >= pos && on < pos + n) in.push_back ({ on - pos, 0x90, (uint8_t) no.note, (uint8_t) no.vel });
            if (off >= pos && off < pos + n) in.push_back ({ off - pos, 0x80, (uint8_t) no.note, 0 });
        }
        std::stable_sort (in.begin(), in.end(), [] (auto& a, auto& b) { return a.offset < b.offset; });
        eng.process (&L[pos], &R[pos], n, in, out);
    }
    for (int i = 0; i < nTot; ++i)
    {
        if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) st.nan = true;
        st.peak = std::max (st.peak, std::max (std::fabs (L[i]), std::fabs (R[i])));
        st.rms += 0.5 * (L[i] * L[i] + R[i] * R[i]);
    }
    st.rms = std::sqrt (st.rms / nTot);
    if (! wavPath.empty()) writeWav (wavPath, L, R, sr);
    return st;
}

int main (int argc, char** argv)
{
    std::string outDir = argc > 1 ? argv[1] : "";
    int only = argc > 2 ? std::atoi (argv[2]) : -1;
    bool arp = argc > 3;
    int bad = 0;
    for (int i = 0; i < numPresets(); ++i)
    {
        if (only >= 0 && i != only) continue;
        char path[512] = { 0 };
        if (! outDir.empty()) snprintf (path, sizeof path, "%s/%03d.wav", outDir.c_str(), i);
        Stats s = renderPreset (i, path, arp);
        float rmsDb = 20.0f * std::log10 (std::max (1e-9, s.rms));
        bool problem = s.nan || s.peak < 0.02f || rmsDb < -40.0f || s.peak > 1.15f;
        bad += problem;
        printf ("%3d %-22s %-8s peak %.3f  rms %6.1f dB %s\n", i, presetInfo (i).name, presetInfo (i).category,
                s.peak, rmsDb, s.nan ? "NaN!" : (problem ? "<-- check" : ""));
    }
    printf ("problems: %d\n", bad);
    return 0;
}
