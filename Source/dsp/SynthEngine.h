// SHEMSINT – the complete 8-voice engine (framework independent)
#pragma once
#include "Voice.h"
#include "Effects.h"
#include "Arpeggiator.h"
#include <vector>
#include <array>
#include <cstring>

namespace shem
{
struct MidiMsg { int offset; uint8_t b0, b1, b2; };

class SynthEngine
{
public:
    static constexpr int kVoices = 8, kOS = 2;
    static constexpr float kOutputRef = 1.0f;   // unity output reference; per-preset loudness lives in Patch Level

    float params[NUM_PARAMS];

    SynthEngine() { setDefaults(); }

    void setDefaults()
    {
        const ParamDef* d = paramDefs();
        for (int i = 0; i < NUM_PARAMS; ++i) params[i] = d[i].def;
    }

    void prepare (double hostRate, int maxBlock)
    {
        fsHost = (float) hostRate; fsInt = fsHost * kOS;
        for (int i = 0; i < kVoices; ++i) voices[i].init (i, fsInt);
        amp.setSampleRate (fsInt);
        chorus.setSampleRate (fsHost);
        decL.reset(); decR.reset();
        arp.setSampleRate (hostRate);
        bufL.assign ((size_t) maxBlock * kOS + 64, 0.0f);
        bufR.assign ((size_t) maxBlock * kOS + 64, 0.0f);
        for (int i = 0; i < 3; ++i) gLfo[i].seed (1000u + (uint32_t) i);
        dcL.setCutoff (6.0f, fsHost); dcR.setCutoff (6.0f, fsHost);
        vol = params[MST_VOL] * params[PATCH_LVL] * kOutputRef;
        tubeFade = params[TB_ON] > 0.5f ? 1.0f : 0.0f;
        events.reserve (2048); arpEvents.reserve (512); monoStack.reserve (128); sustained.reserve (128);
        allNotesOff (true);
    }

    void setTransport (double bpm_, double ppq_, bool playing_)
    {
        bpm = bpm_ > 0 ? bpm_ : 120.0; hostPpq = ppq_; playing = playing_;
        if (playing) ppqNow = ppq_;
    }

    // Main entry: process one block. midiIn must be sorted by offset.
    // MIDI out (param MIDI_OUT): Off | Arp (arp notes only) | Thru+Arp (every incoming message,
    // with note messages replaced by arpeggiator notes while the arp is on).
    void process (float* outL, float* outR, int n, const std::vector<MidiMsg>& midiIn, std::vector<MidiMsg>& midiOut)
    {
        const bool arpOn = params[ARP_ON] > 0.5f;
        const bool latch = params[ARP_LATCH] > 0.5f;
        const int  chSel = (int) params[MIDI_CH];               // 0 = omni, 1..16
        const int  outMode = (int) params[MIDI_OUT];
        arp.syncLatch (latch);
        events.clear(); arpEvents.clear();

        if (arpOn != arpWasOn)
        {
            arp.releaseAll (0, arpEvents);                      // no hanging notes downstream
            arp.clear();
            allNotesOff (false);
            arpWasOn = arpOn;
        }

        // 1) split MIDI: notes either go to the arp or straight to the voices
        int arpStart = -1;
        for (auto& m : midiIn)
        {
            const uint8_t st = m.b0 & 0xF0;
            const bool channelMsg = st >= 0x80 && st <= 0xE0;
            const bool forUs = ! channelMsg || chSel == 0 || (m.b0 & 0x0F) == chSel - 1;
            const bool isOn = st == 0x90 && m.b2 > 0, isOff = st == 0x80 || (st == 0x90 && m.b2 == 0);
            const bool isNote = isOn || isOff;

            if (outMode == 2 && ! (isNote && arpOn)) midiOut.push_back (m);   // thru
            if (! forUs) continue;

            if (isNote && arpOn)
            {
                if (isOn) { if (! arp.hasNotes() && arpStart < 0) arpStart = m.offset; arp.keyDown (m.b1, m.b2, latch); }
                else arp.keyUp (m.b1, latch);
                continue;
            }
            if (st == 0xB0 && (m.b1 == 120 || m.b1 == 123) && arpOn) { arp.releaseAll (m.offset, arpEvents); arp.clear(); }
            events.push_back (m);
        }
        if (arpOn)
            arp.process (n, bpm, hostPpq, playing, (int) params[ARP_MODE], (int) params[ARP_OCT],
                         (int) params[ARP_RATE], params[ARP_GATE], params[ARP_SWING], arpEvents, std::max (0, arpStart));
        for (auto& e : arpEvents)
        {
            MidiMsg m { std::min (std::max (e.offset, 0), n - 1), (uint8_t) (e.on ? 0x90 : 0x80), (uint8_t) e.note,
                        (uint8_t) (e.on ? std::max (1, e.vel) : 0) };
            events.push_back (m);
            if (outMode >= 1) midiOut.push_back (m);
        }
        std::stable_sort (events.begin(), events.end(), [] (const MidiMsg& a, const MidiMsg& b) { return a.offset < b.offset; });
        std::stable_sort (midiOut.begin(), midiOut.end(), [] (const MidiMsg& a, const MidiMsg& b) { return a.offset < b.offset; });

        // 2) render with sample-accurate event handling
        int pos = 0; size_t ei = 0;
        while (pos < n)
        {
            while (ei < events.size() && events[ei].offset <= pos) handleMidi (events[ei++]);
            int end = n;
            if (ei < events.size()) end = std::min (n, std::max (pos + 1, events[ei].offset));
            renderChunk (outL + pos, outR + pos, end - pos);
            pos = end;
        }
        while (ei < events.size()) handleMidi (events[ei++]);
    }

    // Host reset / bypass: release everything, keep the engine ready
    void panic (std::vector<MidiMsg>* midiOut = nullptr)
    {
        arpEvents.clear();
        arp.releaseAll (0, arpEvents);
        arp.clear();
        if (midiOut && (int) params[MIDI_OUT] >= 1)
            for (auto& e : arpEvents) if (! e.on) midiOut->push_back ({ 0, 0x80, (uint8_t) e.note, 0 });
        allNotesOff (false);
        bend = 0; at = 0;
    }

    void allNotesOff (bool hard)
    {
        for (auto& v : voices) { if (hard) v.kill(); else v.noteOff(); }
        monoStack.clear(); sustained.clear(); sustain = false;
    }

    int activeVoices() const { int c = 0; for (auto& v : voices) c += v.isActive(); return c; }
    float voiceLevel (int i) const { return voices[i].meterLevel(); }
    float debugGlobalLfo (int i) const { return ctx.lfoGlobal[i]; }

    // output metering (read & reset by the host wrapper once per block)
    float meterPeakL = 0, meterPeakR = 0; long overCount = 0;

private:
    Voice voices[kVoices];
    VoiceContext ctx;
    TubeAmp amp; JunoChorus chorus; Decimator2x decL, decR; OnePoleHP dcL, dcR;
    Arpeggiator arp;
    Lfo gLfo[3];
    std::vector<float> bufL, bufR;
    std::vector<MidiMsg> events; std::vector<NoteEvent> arpEvents;
    std::vector<int> monoStack, sustained;
    float fsHost = 48000, fsInt = 96000, vol = 1.0f, tubeFade = 1.0f, lastChunkPeak = 0.0f;
    double bpm = 120, hostPpq = 0, ppqNow = 0; bool playing = false, arpWasOn = false, sustain = false;
    uint64_t stamp = 1; float lastPitch = 60; int ctrlPhase = 0;
    float modWheel = 0, at = 0, bend = 0, breath = 0, expr = 1, cc74 = 0, cc71 = 0;

    // ------------------------------------------------------------------ MIDI
    void handleMidi (const MidiMsg& m)
    {
        uint8_t st = m.b0 & 0xF0;
        switch (st)
        {
            case 0x90: if (m.b2 > 0) { noteOn (m.b1, m.b2 / 127.0f); break; } [[fallthrough]];
            case 0x80: noteOff (m.b1); break;
            case 0xA0: for (auto& v : voices) if (v.isActive() && v.getNote() == m.b1) v.setPolyAftertouch (m.b2 / 127.0f); break;
            case 0xD0: at = m.b1 / 127.0f; break;
            case 0xE0: { int v = (m.b2 << 7) | m.b1; bend = (v - 8192) / 8192.0f; break; }
            case 0xB0:
                switch (m.b1)
                {
                    case 1:  modWheel = m.b2 / 127.0f; break;
                    case 2:  breath = m.b2 / 127.0f; break;
                    case 11: expr = m.b2 / 127.0f; break;
                    case 64: sustain = m.b2 >= 64; if (! sustain) releaseSustained(); break;
                    case 71: cc71 = (m.b2 - 64) / 128.0f; break;
                    case 74: cc74 = (m.b2 - 64) / 64.0f; break;
                    case 120: allNotesOff (true); arp.clear(); break;
                    case 123: allNotesOff (false); arp.clear(); break;
                    case 121: modWheel = 0; at = 0; bend = 0; expr = 1; cc71 = cc74 = 0; breath = 0; break;
                    default: break;
                }
                break;
            default: break;
        }
    }

    void releaseSustained()
    {
        for (int n : sustained) releaseNote (n);
        sustained.clear();
    }

    Voice* findVoiceFor (int note, int poly)
    {
        for (int i = 0; i < poly; ++i) if (voices[i].isActive() && voices[i].getNote() == note) return &voices[i];
        for (int i = 0; i < poly; ++i) if (! voices[i].isActive()) return &voices[i];
        Voice* best = nullptr;
        for (int i = 0; i < poly; ++i) if (voices[i].isReleasing() && (! best || voices[i].getAge() < best->getAge())) best = &voices[i];
        if (best) return best;
        for (int i = 0; i < poly; ++i) if (! best || voices[i].getAge() < best->getAge()) best = &voices[i];
        return best;
    }

    static float panFor (int i)
    {
        static const float pans[8] = { -0.8f, 0.8f, -0.3f, 0.3f, -0.55f, 0.55f, -0.1f, 0.1f };
        return pans[i & 7];
    }

    void fillCtx()
    {
        ctx.p = params; ctx.fs = fsInt;
        ctx.modWheel = modWheel; ctx.aftertouch = at; ctx.bend = bend; ctx.breath = breath;
        ctx.expression = expr; ctx.cc74 = cc74; ctx.cc71 = cc71;
        // Polyphony gain compensation: uncorrelated voices sum ~ sqrt(N).  Mono/Legato play one
        // voice and keep the full level; Poly/Unison scale with the number of voices in use.
        const int vmode = (int) params[V_MODE];
        const int nv = (vmode == 1 || vmode == 2) ? 1 : std::max (1, std::min (kVoices, (int) params[V_POLY]));
        const float targetGain = 0.5f * std::sqrt (2.0f / (float) std::max (2, nv));
        ctx.voiceGain = targetGain;
    }

    void noteOn (int note, float vel)
    {
        fillCtx();
        sustained.erase (std::remove (sustained.begin(), sustained.end(), note), sustained.end());
        const int mode = (int) params[V_MODE];
        const int poly = std::max (1, std::min (kVoices, (int) params[V_POLY]));
        const float startPitch = params[V_GLIDE] > 0.0005f ? lastPitch : (float) note;

        if (mode == 0)
        {
            Voice* v = findVoiceFor (note, poly);
            int vi = (int) (v - voices);
            v->noteOn (note, vel, startPitch, false, 0.0f, panFor (vi), stamp++, ctx);
        }
        else
        {
            bool legatoHeld = ! monoStack.empty();
            monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
            monoStack.push_back (note);
            if (mode == 3) // unison: stack every voice on one note
            {
                for (int i = 0; i < poly; ++i)
                {
                    float spread = poly > 1 ? (2.0f * i / (poly - 1) - 1.0f) : 0.0f;
                    float det = spread * params[V_UNIDET] * 0.35f;
                    voices[i].noteOn (note, vel, startPitch + det, legatoHeld && voices[i].isActive(), det, spread, stamp++, ctx);
                }
            }
            else
            {
                bool legato = (mode == 2) && legatoHeld && voices[0].isActive();
                voices[0].noteOn (note, vel, startPitch, legato, 0.0f, 0.0f, stamp++, ctx);
            }
        }
        lastPitch = (float) note;
    }

    void noteOff (int note)
    {
        if (sustain) { sustained.push_back (note);
                       const int mode = (int) params[V_MODE];
                       if (mode != 0) monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
                       return; }
        releaseNote (note);
    }

    void releaseNote (int note)
    {
        const int mode = (int) params[V_MODE];
        const int poly = std::max (1, std::min (kVoices, (int) params[V_POLY]));
        if (mode == 0)
        {
            for (auto& v : voices) if (v.isGateOn() && v.getNote() == note) v.noteOff();
            return;
        }
        monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
        if (! monoStack.empty())
        {
            int back = monoStack.back();
            if (voices[0].getNote() != back) // return to previously held note (legato)
            {
                fillCtx();
                if (mode == 3)
                    for (int i = 0; i < poly; ++i)
                    {
                        float spread = poly > 1 ? (2.0f * i / (poly - 1) - 1.0f) : 0.0f;
                        float det = spread * params[V_UNIDET] * 0.35f;
                        voices[i].noteOn (back, 0.8f, lastPitch + det, true, det, spread, stamp++, ctx);
                    }
                else voices[0].noteOn (back, 0.8f, lastPitch, true, 0.0f, 0.0f, stamp++, ctx);
                lastPitch = (float) back;
            }
            return;
        }
        if (mode == 3) { for (int i = 0; i < poly; ++i) voices[i].noteOff(); }
        else voices[0].noteOff();
    }

    // ------------------------------------------------------------------ audio
    void updateGlobalLfos()
    {
        const float ctrlRate = fsInt / Voice::kCtrl;
        for (int i = 0; i < 3; ++i)
        {
            const float* lp = &params[L1_SHAPE + i * 6];
            int shape = (int) lp[0]; bool tempo = lp[2] > 0.5f; int div = (int) lp[3];
            double beats = divisionToBeats (div);
            float inc = tempo ? (float) (bpm / 60.0 / beats / ctrlRate) : lp[1] / ctrlRate;
            ctx.lfoInc[i] = inc;
            ctx.lfoTempoLocked[i] = tempo;
            if (tempo) ctx.lfoGlobal[i] = gLfo[i].tickAt ((float) std::fmod (ppqNow / beats, 1.0), shape, 1.0f);
            else       ctx.lfoGlobal[i] = gLfo[i].tick (inc, shape, false, 1.0f);
            ctx.lfoGlobalPhase[i] = 0;
        }
    }

    void renderChunk (float* outL, float* outR, int n)
    {
        fillCtx();
        const int ni = n * kOS;
        std::fill (bufL.begin(), bufL.begin() + ni, 0.0f);
        std::fill (bufR.begin(), bufR.begin() + ni, 0.0f);

        int pos = 0;
        while (pos < ni)
        {
            if (ctrlPhase == 0) updateGlobalLfos();
            int len = std::min (Voice::kCtrl - ctrlPhase, ni - pos);
            for (auto& v : voices) v.render (bufL.data() + pos, bufR.data() + pos, len, ctx);
            ppqNow += len / fsInt * bpm / 60.0;
            ctrlPhase = (ctrlPhase + len) % Voice::kCtrl;
            pos += len;
        }

#if SHEM_PROBES
        for (int i = 0; i < ni; ++i) { SHEM_PROBE (PR_BUS_PRE_TUBE, bufL[(size_t) i]); SHEM_PROBE (PR_BUS_PRE_TUBE, bufR[(size_t) i]); }
#endif
        // AX84 stage; switching it on/off cross-fades (no click)
        const float tubeTarget = params[TB_ON] > 0.5f ? 1.0f : 0.0f;
        if (tubeTarget > 0.0f || tubeFade > 1.0e-4f)
        {
            amp.setParams (params[TB_GAIN], params[TB_BASS], params[TB_MID], params[TB_TREBLE],
                           params[TB_SAG], params[TB_MASTER], params[TB_MIX]);
            const float k = 1.0f - std::exp (-1.0f / (0.015f * fsInt));
            for (int i = 0; i < ni; ++i)
            {
                tubeFade += k * (tubeTarget - tubeFade);
                float l = bufL[(size_t) i], r = bufR[(size_t) i];
                amp.process (l, r);
                bufL[(size_t) i] += tubeFade * (l - bufL[(size_t) i]);
                bufR[(size_t) i] += tubeFade * (r - bufR[(size_t) i]);
                SHEM_PROBE (PR_TUBE_OUT, bufL[(size_t) i]); SHEM_PROBE (PR_TUBE_OUT, bufR[(size_t) i]);
            }
        }

        chorus.setMode ((int) params[CH_MODE], params[CH_MIX]);
        // Output stage: Patch Level (stored in presets) × Master (global), both smoothed (20 ms).
        // No clipper / limiter: the engine is gain-staged so presets do not reach 0 dBFS, and any
        // overs are reported on the output meter instead of being hidden.
        const float volTarget = params[MST_VOL] * params[PATCH_LVL] * kOutputRef;
        const float ks = 1.0f - std::exp (-1.0f / (0.02f * fsHost));
        // nothing sounding → jump straight to the new level (a preset change must not make the
        // first note of the next sound ramp down from the previous patch's level)
        if (lastChunkPeak < 1.0e-4f) vol = volTarget;
        float chunkPeak = 0;
        for (int i = 0; i < n; ++i)
        {
            vol += ks * (volTarget - vol);
            float l = decL.process (bufL[2 * i], bufL[2 * i + 1]);
            float r = decR.process (bufR[2 * i], bufR[2 * i + 1]);
            SHEM_PROBE (PR_DECIM, l); SHEM_PROBE (PR_DECIM, r);
            chorus.process (l, r);
            SHEM_PROBE (PR_CHORUS, l); SHEM_PROBE (PR_CHORUS, r);
            l = dcL.process (l) * vol; r = dcR.process (r) * vol;
            SHEM_PROBE (PR_MASTER, l); SHEM_PROBE (PR_MASTER, r);
            outL[i] = l; outR[i] = r;
            SHEM_PROBE (PR_FINAL, l); SHEM_PROBE (PR_FINAL, r);
            const float al = std::fabs (l), ar = std::fabs (r);
            chunkPeak = std::max (chunkPeak, std::max (al, ar));
            if (al > meterPeakL) meterPeakL = al;
            if (ar > meterPeakR) meterPeakR = ar;
            if (al > 1.0f || ar > 1.0f) ++overCount;
        }
        lastChunkPeak = chunkPeak;
    }
};
} // namespace shem
