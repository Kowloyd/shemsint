// SHEMSINT – arpeggiator (Juno-60 Up / Down / Up&Down + extra patterns), DAW-synced
#pragma once
#include "DspUtil.h"
#include <vector>
#include <algorithm>

namespace shem
{
struct NoteEvent { int offset; int note; int vel; bool on; };

class Arpeggiator
{
public:
    void setSampleRate (double sr)
    {
        fs = sr;
        held.reserve (128); physical.reserve (128); pendingOff.reserve (128);
        pattern.reserve (512); for (auto& p : patternPool) p.reserve (16);
        sorted.reserve (128); asc.reserve (512); played.reserve (512); desc.reserve (512);
    }
    // note-offs for everything the arp is currently sounding (arp switched off, panic, bypass)
    void releaseAll (int offset, std::vector<NoteEvent>& out) { flushAll (offset, out); }

    void keyDown (int note, int vel, bool latch)
    {
        if (latch && physical.empty()) held.clear();           // new chord replaces latched one
        physical.push_back (note);
        removeFrom (held, note);
        held.push_back ({ note, vel });
        dirty = true;
    }
    void keyUp (int note, bool latch)
    {
        removeInt (physical, note);
        if (! latch) { removeFrom (held, note); dirty = true; }
    }
    void syncLatch (bool latch)
    {
        if (! latch && wasLatched)
        {
            std::vector<Held> keep;
            for (auto& h : held) if (std::find (physical.begin(), physical.end(), h.note) != physical.end()) keep.push_back (h);
            held = keep; dirty = true;
        }
        wasLatched = latch;
    }
    void clear() { held.clear(); physical.clear(); dirty = true; }
    bool hasNotes() const { return ! held.empty(); }

    // Generate note events for this block.
    void process (int numSamples, double bpm, double hostPpq, bool playing,
                  int mode, int octaves, int rateIdx, float gate, float swing,
                  std::vector<NoteEvent>& out, int startOffset = 0)
    {
        if (bpm <= 0) bpm = 120;
        const double ppqPerSample = bpm / 60.0 / fs;
        const double stepLen = divisionToBeats (rateIdx);

        // transport start / stop: release sounding notes, re-align to the new clock
        if (playing != wasPlaying) { flushAll (0, out); if (! playing) freeRun = false; wasPlaying = playing; lastPpqEnd = -1.0; }
        // transport jump (cycle/loop, relocate, tempo-map jump): release and re-align
        if (playing && lastPpqEnd >= 0.0 && std::fabs (hostPpq - lastPpqEnd) > std::max (0.02, 0.5 * stepLen))
            flushAll (0, out);

        if (held.empty())
        {
            flushAll (0, out); freeRun = false; stepCount = 0;
            return;
        }

        double ppq0;
        if (playing) ppq0 = hostPpq;
        else
        {
            if (! freeRun) { freeRun = true; internalPpq = -1e-9 - startOffset * ppqPerSample; stepCount = 0; }   // first step on the first key
            ppq0 = internalPpq;
        }
        const double ppq1 = ppq0 + numSamples * ppqPerSample;

        if (dirty) { rebuild (mode, octaves); dirty = false; }
        if (mode != lastMode || octaves != lastOct) { rebuild (mode, octaves); }

        // pending note-offs
        for (size_t i = 0; i < pendingOff.size();)
        {
            if (pendingOff[i].ppq < ppq1)
            {
                int off = (int) std::max (0.0, (pendingOff[i].ppq - ppq0) / ppqPerSample);
                out.push_back ({ std::min (off, numSamples - 1), pendingOff[i].note, 0, false });
                pendingOff.erase (pendingOff.begin() + (long) i);
            }
            else ++i;
        }

        long k0 = (long) std::floor (ppq0 / stepLen) - 1, k1 = (long) std::floor (ppq1 / stepLen) + 1;
        for (long k = k0; k <= k1; ++k)
        {
            double t = k * stepLen + ((k & 1) ? swing * stepLen : 0.0);
            if (t < ppq0 || t >= ppq1) continue;
            int off = (int) std::lround ((t - ppq0) / ppqPerSample);
            off = std::min (std::max (off, 0), numSamples - 1);
            fireStep (off, t, stepLen * gate * ((k & 1) ? (1.0 - swing) : 1.0), out);
        }

        if (! playing) internalPpq = ppq1;
        lastPpqEnd = playing ? ppq1 : -1.0;
    }

private:
    struct Held { int note; int vel; };
    struct Off  { double ppq; int note; };
    double fs = 48000, internalPpq = 0, lastPpqEnd = -1.0;
    std::vector<Held> held; std::vector<int> physical;
    std::vector<std::vector<Held>> pattern;    // each step can hold several notes (chord mode)
    std::vector<Held> patternPool[1];          // (reserve helper)
    std::vector<Held> sorted, asc, played, desc;
    std::vector<Off> pendingOff;
    long stepCount = 0; bool dirty = true, freeRun = false, wasPlaying = false, wasLatched = false;
    int lastMode = -1, lastOct = -1;
    Rng rng;

    static void removeFrom (std::vector<Held>& v, int n)
    { v.erase (std::remove_if (v.begin(), v.end(), [n] (const Held& h) { return h.note == n; }), v.end()); }
    static void removeInt (std::vector<int>& v, int n)
    { auto it = std::find (v.begin(), v.end(), n); if (it != v.end()) v.erase (it); }

    void flushAll (int off, std::vector<NoteEvent>& out)
    {
        for (auto& p : pendingOff) out.push_back ({ off, p.note, 0, false });
        pendingOff.clear();
    }

    void rebuild (int mode, int octaves)
    {
        lastMode = mode; lastOct = octaves;
        pattern.clear();
        sorted = held;
        std::sort (sorted.begin(), sorted.end(), [] (const Held& a, const Held& b) { return a.note < b.note; });
        asc.clear(); played.clear();
        for (int o = 0; o < octaves; ++o)
        {
            for (auto h : sorted) { h.note += 12 * o; if (h.note <= 127) asc.push_back (h); }
            for (auto h : held)   { h.note += 12 * o; if (h.note <= 127) played.push_back (h); }
        }
        desc.assign (asc.rbegin(), asc.rend());
        auto single = [this] (const std::vector<Held>& v) { for (auto& h : v) pattern.push_back ({ h }); };
        const size_t n = asc.size();
        switch (mode)
        {
            case 0: single (asc); break;                                           // Up
            case 1: single (desc); break;                                          // Down
            case 2: single (asc); for (size_t i = n >= 2 ? n - 2 : n; i >= 1 && i < n; --i) pattern.push_back ({ asc[i] }); break; // Up&Down (Juno)
            case 3: single (asc); single (desc); break;                            // Up+Down (ends repeat)
            case 4: single (desc); for (size_t i = 1; i + 1 < n; ++i) pattern.push_back ({ asc[i] }); break; // Down&Up
            case 5: single (asc); break;                                           // Random (picked at fire time)
            case 6: single (played); break;                                        // as played
            case 7: { size_t lo = 0, hi = n ? n - 1 : 0;                            // Converge
                      while (n && lo <= hi) { pattern.push_back ({ asc[lo] }); if (hi != lo) pattern.push_back ({ asc[hi] }); ++lo; if (hi == 0) break; --hi; } break; }
            case 8: { long mid = (long) n / 2; pattern.push_back ({ asc[(size_t) mid] });  // Diverge
                      for (long d = 1; d <= (long) n; ++d) { if (mid + d < (long) n) pattern.push_back ({ asc[(size_t) (mid + d)] }); if (mid - d >= 0) pattern.push_back ({ asc[(size_t) (mid - d)] }); } break; }
            default: pattern.push_back (asc); break;                               // Chord
        }
        if (pattern.empty() && n) single (asc);
    }

    void fireStep (int off, double t, double len, std::vector<NoteEvent>& out)
    {
        if (pattern.empty()) return;
        // release whatever is still sounding from the previous step (legato overlap avoided)
        for (size_t i = 0; i < pendingOff.size();)
        {
            out.push_back ({ off, pendingOff[i].note, 0, false });
            pendingOff.erase (pendingOff.begin() + (long) i);
        }
        size_t idx;
        if (lastMode == 5) idx = rng.next() % pattern.size();
        else idx = (size_t) (stepCount % (long) pattern.size());
        ++stepCount;
        for (auto& h : pattern[idx])
        {
            out.push_back ({ off, h.note, h.vel, true });
            pendingOff.push_back ({ t + std::max (len, 0.01), h.note });
        }
    }
};
} // namespace shem
