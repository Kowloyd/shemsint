// SHEMSINT – envelope generators and LFOs
//
// ADSR follows the ASM-1 Gene Stopp design: the timing capacitor C401 is charged through
// the ATTACK pot toward a level above the peak (comparator P407 trips at the peak) and is
// then discharged exponentially through DECAY toward the SUSTAIN level, and through
// RELEASE toward zero.  So: exponential curves, attack 1 ms-5 s+, decay/release 1 ms-10 s.
#pragma once
#include "DspUtil.h"

namespace shem
{
class ADSR
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void setSampleRate (float sr) { fs = sr; }
    void setTolerance (float t) { tol = t; }       // analog component spread per voice

    void set (float a, float d, float s, float r)
    {
        // attack: charge toward 1.3 → reaching 1.0 takes ln(1.3/0.3) ≈ 1.466 time constants
        aCoef = 1.0f - std::exp (-1.466f / (std::max (a * tol, 0.0005f) * fs));
        dCoef = 1.0f - std::exp (-4.6f  / (std::max (d * tol, 0.0005f) * fs));
        rCoef = 1.0f - std::exp (-4.6f  / (std::max (r * tol, 0.0005f) * fs));
        sus = s;
    }

    void gateOn (bool retrigger = true)
    {
        if (retrigger || stage == Idle || stage == Release) stage = Attack;
    }
    void gateOff() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; level = 0; }

    inline float tick()
    {
        switch (stage)
        {
            case Attack:
                level += aCoef * (1.3f - level);
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            case Decay:
                level += dCoef * (sus - level);
                if (std::fabs (level - sus) < 1.0e-4f) { level = sus; stage = Sustain; }
                break;
            case Sustain: level += dCoef * (sus - level); break;
            case Release:
                level += rCoef * (0.0f - level);
                if (level < 1.0e-5f) { level = 0; stage = Idle; }
                break;
            default: break;
        }
        return level;
    }

    bool active() const { return stage != Idle; }
    float value() const { return level; }
    Stage getStage() const { return stage; }

private:
    float fs = 48000, aCoef = 0.01f, dCoef = 0.01f, rCoef = 0.01f, sus = 1, level = 0, tol = 1;
    Stage stage = Idle;
};

// Multi-stage modulation envelope: Delay → Attack → Hold → Decay → Sustain → Release,
// with optional looping (Attack/Hold/Decay repeat while the key is held).
class MultiEnv
{
public:
    enum Stage { Idle, Delay, Attack, Hold, Decay, Sustain, Release };

    void setSampleRate (float sr) { fs = sr; }
    void set (float dly, float a, float h, float d, float s, float r, bool lp)
    {
        delayT = dly; holdT = h; loop = lp; sus = s;
        aCoef = 1.0f - std::exp (-1.466f / (std::max (a, 0.0005f) * fs));
        dCoef = 1.0f - std::exp (-4.6f  / (std::max (d, 0.0005f) * fs));
        rCoef = 1.0f - std::exp (-4.6f  / (std::max (r, 0.0005f) * fs));
    }
    void gateOn() { stage = delayT > 0 ? Delay : Attack; timer = 0; }
    void gateOff() { if (stage != Idle) stage = Release; }

    inline float tick()
    {
        const float inv = 1.0f / fs;
        switch (stage)
        {
            case Delay:  timer += inv; if (timer >= delayT) { stage = Attack; timer = 0; } break;
            case Attack: level += aCoef * (1.3f - level);
                         if (level >= 1.0f) { level = 1.0f; stage = holdT > 0 ? Hold : Decay; timer = 0; } break;
            case Hold:   timer += inv; if (timer >= holdT) stage = Decay; break;
            case Decay:  level += dCoef * (sus - level);
                         if (std::fabs (level - sus) < 2.0e-3f)
                         {
                             if (loop) { stage = Attack; }
                             else { stage = Sustain; }
                         }
                         break;
            case Sustain: level += dCoef * (sus - level); break;
            case Release: level += rCoef * (0.0f - level); if (level < 1.0e-5f) { level = 0; stage = Idle; } break;
            default: break;
        }
        return level;
    }
    float value() const { return level; }

private:
    float fs = 48000, delayT = 0, holdT = 0, timer = 0, sus = 0, level = 0;
    float aCoef = 0.01f, dCoef = 0.01f, rCoef = 0.01f;
    bool loop = false;
    Stage stage = Idle;
};

// LFO evaluated at control rate.  Shapes: Sine Triangle Square Saw Random(smooth) S&H.
class Lfo
{
public:
    void seed (uint32_t s) { rng.seed (s); a = rng.bi(); b = rng.bi(); sh = rng.bi(); }
    void reset (float ph = 0) { phase = ph; done = false; fade = 0; }

    // inc = cycles per tick, oneShot stops after a cycle, delayTicks = fade-in length in ticks
    inline float tick (float inc, int shape, bool oneShot, float fadeInc)
    {
        if (! done)
        {
            phase += inc;
            if (phase >= 1.0f)
            {
                if (oneShot) { phase = 1.0f; done = true; }
                else { phase -= std::floor (phase); a = b; b = rng.bi(); sh = rng.bi(); }
            }
        }
        fade = std::min (1.0f, fade + fadeInc);
        return shapeAt (phase, shape) * fade;
    }

    // tempo-locked: phase supplied by host position
    inline float tickAt (float ph, int shape, float fadeInc)
    {
        ph -= std::floor (ph);
        if (ph < phase - 0.5f) { a = b; b = rng.bi(); sh = rng.bi(); }   // new cycle
        phase = ph;
        fade = std::min (1.0f, fade + fadeInc);
        return shapeAt (phase, shape) * fade;
    }

    float shapeAt (float p, int shape) const
    {
        switch (shape)
        {
            case 0: return std::sin (kTwoPi * p);
            case 1: return p < 0.25f ? 4 * p : (p < 0.75f ? 2 - 4 * p : 4 * p - 4);
            case 2: return p < 0.5f ? 1.0f : -1.0f;
            case 3: return 1.0f - 2.0f * p;
            case 4: { float t = 0.5f - 0.5f * std::cos (kPi * p); return a + t * (b - a); }
            default: return sh;
        }
    }

private:
    Rng rng; float phase = 0, a = 0, b = 0, sh = 0, fade = 1; bool done = false;
};
} // namespace shem
