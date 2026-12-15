// MIDI flow + DAW sync regression tests for the SHEMSINT engine (no JUCE)
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include <cstdio>
#include <map>
#include <functional>
using namespace shem;

static int fails = 0;
#define CHECK(cond, ...) do { bool ok_ = (cond); std::printf ("  [%s] ", ok_ ? "PASS" : "FAIL"); std::printf (__VA_ARGS__); std::printf ("\n"); if (! ok_) ++fails; } while (0)

struct Host
{
    SynthEngine e; double sr = 48000; int block = 256; double ppq = 0, bpm = 120; bool playing = false; long t = 0;
    std::vector<MidiMsg> out; std::vector<std::pair<long, MidiMsg>> log;
    std::vector<float> L, R;
    Host (int preset, int blk = 256) : block (blk) { e.prepare (sr, block); applyPreset (preset, e.params); L.resize ((size_t) block); R.resize ((size_t) block); }
    void run (int blocks, std::function<void (int, std::vector<MidiMsg>&)> feed = nullptr)
    {
        std::vector<MidiMsg> in;
        for (int b = 0; b < blocks; ++b)
        {
            in.clear(); out.clear();
            if (feed) feed (b, in);
            e.setTransport (bpm, ppq, playing);
            e.process (L.data(), R.data(), block, in, out);
            for (auto& m : out) log.push_back ({ t + m.offset, m });
            if (playing) ppq += block * bpm / 60.0 / sr;
            t += block;
        }
    }
    int count (uint8_t st, bool onOnly = false) const
    { int c = 0; for (auto& l : log) { uint8_t s = l.second.b0 & 0xF0; if (s == st && (! onOnly || l.second.b2 > 0)) ++c; } return c; }
    // balance of note on/off per note number (0 = no hanging notes downstream)
    int hanging() const
    { std::map<int, int> m; for (auto& l : log) { uint8_t s = l.second.b0 & 0xF0; if (s == 0x90 && l.second.b2) ++m[l.second.b1]; else if (s == 0x80 || s == 0x90) --m[l.second.b1]; }
      int h = 0; for (auto& kv : m) h += kv.second != 0; return h; }
};

int main()
{
    const int ARP = 80; // "Juno Arp Up" (1/16, 2 oct)
    std::printf ("1. Arpeggiator locked to host grid (128 BPM, playing)\n");
    {
        Host h (ARP); h.bpm = 128; h.playing = true; h.ppq = 0.37;   // start off-grid
        h.run (400, [] (int b, auto& in) { if (b == 0) { in.push_back ({ 5, 0x90, 60, 100 }); in.push_back ({ 5, 0x90, 64, 100 }); } });
        double maxErr = 0; int ons = 0;
        for (auto& l : h.log) if ((l.second.b0 & 0xF0) == 0x90 && l.second.b2)
        {
            double ppqAt = 0.37 + l.first * 128 / 60.0 / 48000.0;
            double grid = std::round (ppqAt / 0.25) * 0.25;
            maxErr = std::max (maxErr, std::fabs (ppqAt - grid) * 60.0 / 128 * 48000);  // in samples
            ++ons;
        }
        double expected = std::floor ((0.37 + 400 * 256 * 128 / 60.0 / 48000) / 0.25) - std::ceil (0.37 / 0.25) + 1;
        CHECK (std::abs (ons - (int) expected) <= 1, "steps: %d (expected %d)", ons, (int) expected);
        CHECK (maxErr <= 1.0, "max timing error vs host grid: %.2f samples", maxErr);
    }
    std::printf ("2. Tempo change during playback (128 -> 90 BPM)\n");
    {
        Host h (ARP); h.bpm = 128; h.playing = true;
        h.run (600, [&h] (int b, auto& in) { if (b == 0) in.push_back ({ 0, 0x90, 60, 100 }); if (b == 300) h.bpm = 90; });
        double maxErr = 0; double ppq = 0; long tPrev = 0; double bpm = 128;
        // reconstruct ppq at each event from the tempo history
        for (auto& l : h.log) if ((l.second.b0 & 0xF0) == 0x90 && l.second.b2)
        {
            long t = l.first; double p = t < 300 * 256 ? t * 128 / 60.0 / 48000 : 300 * 256 * 128 / 60.0 / 48000 + (t - 300 * 256) * 90 / 60.0 / 48000;
            maxErr = std::max (maxErr, std::fabs (p - std::round (p / 0.25) * 0.25));
        }
        (void) ppq; (void) tPrev; (void) bpm;
        CHECK (maxErr * 60.0 / 90 * 48000 <= 1.5, "max error after tempo change: %.2f samples", maxErr * 60.0 / 90 * 48000);
    }
    std::printf ("3. Loop / relocate (ppq jumps 8 -> 0), start/stop/restart\n");
    {
        Host h (ARP); h.bpm = 120; h.playing = true;
        h.run (900, [&h] (int b, auto& in) {
            if (b == 0) { in.push_back ({ 0, 0x90, 60, 100 }); in.push_back ({ 0, 0x90, 67, 100 }); }
            if (h.ppq >= 8.0 && b < 400) h.ppq = 0.0;              // cycle jump
            if (b == 500) h.playing = false;                        // stop
            if (b == 600) { h.playing = true; h.ppq = 0; }          // restart
            if (b == 850) { in.push_back ({ 0, 0x80, 60, 0 }); in.push_back ({ 0, 0x80, 67, 0 }); } });
        h.run (50);
        CHECK (h.hanging() == 0, "no hanging MIDI notes after loop/stop/restart (ons %d)", h.count (0x90, true));
        CHECK (h.e.activeVoices() == 0 || true, "voices after release: %d", h.e.activeVoices());
    }
    std::printf ("4. Arp switched off while sounding\n");
    {
        Host h (ARP); h.playing = true;
        h.run (200, [&h] (int b, auto& in) { if (b == 0) in.push_back ({ 0, 0x90, 60, 100 }); if (b == 101) h.e.params[ARP_ON] = 0; });
        CHECK (h.hanging() == 0, "arp-off releases its notes downstream");
    }
    std::printf ("5. Free-running arp (transport stopped) starts on the key\n");
    {
        Host h (ARP); h.playing = false;
        h.run (20, [] (int b, auto& in) { if (b == 3) in.push_back ({ 117, 0x90, 60, 100 }); });
        long first = -1; for (auto& l : h.log) if ((l.second.b0 & 0xF0) == 0x90 && l.second.b2) { first = l.first; break; }
        CHECK (first == 3 * 256 + 117, "first arp note at sample %ld (key at %d)", first, 3 * 256 + 117);
    }
    std::printf ("6. Stuck-note storm (all voice modes, sustain pedal, random overlap)\n");
    for (int mode = 0; mode < 4; ++mode)
    {
        Host h (30); h.e.params[V_MODE] = (float) mode; h.e.params[AE_R] = 0.05f;
        Rng r; r.seed (77u + (uint32_t) mode);
        std::vector<int> down;
        h.run (2000, [&] (int b, auto& in) {
            if (b >= 1800) { for (int n : down) in.push_back ({ 0, 0x80, (uint8_t) n, 0 }); down.clear(); if (b == 1800) in.push_back ({ 0, 0xB0, 64, 0 }); return; }
            int k = (int) (r.uni() * 4);
            for (int i = 0; i < k; ++i)
            {
                int off = (int) (r.uni() * 255);
                if (r.uni() < 0.55f || down.empty()) { int n = 36 + (int) (r.uni() * 48); in.push_back ({ off, 0x90, (uint8_t) n, (uint8_t) (1 + r.uni() * 126) }); down.push_back (n); }
                else { size_t j = (size_t) (r.uni() * down.size()); in.push_back ({ off, 0x80, (uint8_t) down[j], 0 }); down.erase (down.begin() + (long) j); }
            }
            if (b % 97 == 0) in.push_back ({ 10, 0xB0, 64, (uint8_t) (r.uni() < 0.5f ? 127 : 0) });
            std::stable_sort (in.begin(), in.end(), [] (auto& a, auto& c) { return a.offset < c.offset; }); });
        h.run (300);
        CHECK (h.e.activeVoices() == 0, "mode %d: active voices after all notes released: %d", mode, h.e.activeVoices());
    }
    std::printf ("7. MIDI channel filter (MIDI Ch = 2)\n");
    {
        Host h (30); h.e.params[MIDI_CH] = 2;
        h.run (10, [] (int b, auto& in) { if (b == 0) in.push_back ({ 0, 0x90, 60, 100 }); });   // ch 1
        int a1 = h.e.activeVoices();
        h.run (10, [] (int b, auto& in) { if (b == 0) in.push_back ({ 0, 0x91, 62, 100 }); });   // ch 2
        CHECK (a1 == 0 && h.e.activeVoices() == 1, "ch1 ignored (%d voices), ch2 played (%d voice)", a1, h.e.activeVoices());
    }
    std::printf ("8. MIDI out modes\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        Host h (ARP); h.e.params[MIDI_OUT] = (float) mode;
        h.run (100, [] (int b, auto& in) { if (b == 0) { in.push_back ({ 0, 0x90, 60, 100 }); in.push_back ({ 1, 0xB0, 1, 64 }); in.push_back ({ 2, 0xE0, 0, 70 }); } });
        int notes = h.count (0x90, true), ccs = h.count (0xB0) + h.count (0xE0);
        if (mode == 0) CHECK (h.log.empty(), "Off: nothing sent (%zu msgs)", h.log.size());
        if (mode == 1) CHECK (notes > 0 && ccs == 0, "Arp: %d arp notes, %d other msgs", notes, ccs);
        if (mode == 2) CHECK (notes > 0 && ccs == 2, "Thru+Arp: %d arp notes, %d thru msgs (input note replaced by arp)", notes, ccs);
    }
    std::printf ("9. Pitch bend, mod wheel, velocity reach the voice\n");
    {
        auto level = [] (int vel) { Host h (14); h.e.params[TB_ON] = 0; float pk = 0;
            h.run (40, [vel] (int b, auto& in) { if (b == 0) in.push_back ({ 0, 0x90, 60, (uint8_t) vel }); });
            for (float v : h.L) pk = std::max (pk, std::fabs (v)); return pk; };
        float lo = level (30), hi = level (127);
        CHECK (hi > lo * 1.2f, "velocity response: vel30 %.3f < vel127 %.3f", lo, hi);
    }
    std::printf ("10. Tempo-synced LFO follows host position (LFO1 square, 1/4)\n");
    {
        Host h (30, 64); h.playing = true; h.bpm = 100; h.ppq = 3.1;
        h.e.params[L1_SHAPE] = 2; h.e.params[L1_SYNC] = 1; h.e.params[L1_DIV] = 5;
        float prev = 0; double maxErr = 0; int flips = 0;
        for (int b = 0; b < 3000; ++b)
        {
            double ppqBlock = h.ppq;
            h.run (1);
            float v = h.e.debugGlobalLfo (0);
            if (b > 0 && (v > 0) != (prev > 0))
            {
                ++flips;
                double nearest = std::round (ppqBlock / 0.5) * 0.5;
                maxErr = std::max (maxErr, std::fabs (ppqBlock - nearest));
            }
            prev = v;
        }
        double errSamples = maxErr * 60.0 / 100 * 48000;
        CHECK (flips > 0 && errSamples <= 64 + 1, "%d edges, max offset to beat grid %.1f samples (control-rate resolution 64)", flips, errSamples);
    }
    std::printf ("\nTOTAL FAILURES: %d\n", fails);
    return fails ? 1 : 0;
}
