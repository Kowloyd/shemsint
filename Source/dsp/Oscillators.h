// SHEMSINT – oscillators
//
//  OSC1  "ASM-1"   : Electronotes exponential saw core (U103 integrator + J108 FET reset,
//                    LM311 comparator), rectangular wave derived from the saw by comparator,
//                    linear FM input, sync input.  Slight integrator curvature.
//  OSC2  "CEM3340" : Digisound-80 / AS3340 circuit (Eddy Bergman redraw). Saw core,
//                    triangle by full-wave rectifying the saw (pin 10), pulse comparator
//                    (pin 4, PWM on pin 5), hard sync (pin 6) and soft sync (pin 9).
//  OSC3  "MOOG"    : Minimoog-style triangle-core VCO with its six waveforms
//                    (triangle, shark-tooth, saw, square, wide and narrow rectangle),
//                    slightly warm output stage, can drop into LFO range (Osc-3 control).
//
// All discontinuities are band-limited with polyBLEP (steps) / polyBLAMP (corners);
// the output is delayed by one sample so corrections can be applied on both sides.
#pragma once
#include "DspUtil.h"
#include <vector>
#include <array>

namespace shem
{
// ------------------------------------------------------------------------------------
// Additive wavetables (8 spectra, mip-mapped per octave).  This is the "Wavetable" and
// "Additive synthesis" part of the brief – every table is built by summing partials.
// ------------------------------------------------------------------------------------
class Wavetables
{
public:
    static constexpr int kTables = 8, kSize = 2048, kLevels = 10;

    static const Wavetables& get() { static Wavetables w; return w; }

    // pos 0..1 morphs through the 8 spectra, dt = phase increment (cycles/sample)
    inline float read (float pos, float phase, float dt) const
    {
        float maxH = 0.5f / std::max (1.0e-6f, std::fabs (dt));
        int level = 0;
        while (level < kLevels - 1 && (512 >> level) > maxH) ++level;
        float tp = clampf (pos, 0.0f, 1.0f) * (kTables - 1);
        int t0 = (int) tp; int t1 = std::min (t0 + 1, kTables - 1);
        float tf = tp - t0;
        float fi = phase * kSize; int i0 = (int) fi; float fr = fi - i0;
        i0 &= (kSize - 1); int i1 = (i0 + 1) & (kSize - 1);
        const float* a = &data[(t0 * kLevels + level) * kSize];
        const float* b = &data[(t1 * kLevels + level) * kSize];
        float va = a[i0] + fr * (a[i1] - a[i0]);
        float vb = b[i0] + fr * (b[i1] - b[i0]);
        return va + tf * (vb - va);
    }

private:
    std::vector<float> data;

    static float partial (int t, int n)
    {
        switch (t)
        {
            case 0: return n == 1 ? 1.0f : 0.0f;                                    // sine
            case 1: { static const float d[9] = {0, 1, .8f, .6f, .5f, 0, .35f, 0, .3f}; // drawbar organ
                      return n < 9 ? d[n] : 0.0f; }
            case 2: return (n & 1) ? 1.0f / n : 0.0f;                               // hollow / clarinet
            case 3: return 1.0f / n;                                                // additive saw
            case 4: { // vocal "ah": formant bumps on a 1/n slope (f0 ~ 110 Hz)
                      float f = n * 110.0f, g = 0;
                      const float F[3] = {700, 1220, 2600}, B[3] = {130, 180, 260}, A[3] = {1, .6f, .35f};
                      for (int k = 0; k < 3; ++k) g += A[k] * std::exp (-0.5f * (f - F[k]) * (f - F[k]) / (B[k] * B[k]));
                      return (0.25f / n) + g; }
            case 5: { int r = (int) std::lround (std::sqrt ((float) n));                // glass (square-number partials)
                      return (r * r == n) ? 1.0f / std::sqrt ((float) n) : 0.0f; }
            case 6: return std::sin (kPi * n * 0.25f) / n;                           // 25 % pulse
            default: { float e = (n >= 3 && n <= 8) ? 1.6f : 1.0f;                   // brass buzz
                       return e / std::pow ((float) n, 0.8f); }
        }
    }

    Wavetables() : data ((size_t) kTables * kLevels * kSize, 0.0f)
    {
        std::vector<double> tmp (kSize);
        for (int t = 0; t < kTables; ++t)
        {
            double norm = 1.0;
            for (int l = 0; l < kLevels; ++l)
            {
                int maxH = 512 >> l;
                std::fill (tmp.begin(), tmp.end(), 0.0);
                for (int n = 1; n <= maxH; ++n)
                {
                    double a = partial (t, n);
                    if (a == 0.0) continue;
                    // gentle Lanczos sigma to avoid Gibbs ringing at the top of each mip level
                    double x = shem::kPiD * n / (maxH + 1), sigma = std::sin (x) / x;
                    for (int i = 0; i < kSize; ++i)
                        tmp[i] += a * sigma * std::sin (2.0 * shem::kPiD * n * i / kSize);
                }
                if (l == 0)
                {
                    double pk = 1e-9; for (double v : tmp) pk = std::max (pk, std::fabs (v));
                    norm = 1.0 / pk;
                }
                float* dst = &data[(t * kLevels + l) * kSize];
                for (int i = 0; i < kSize; ++i) dst[i] = (float) (tmp[i] * norm);
            }
        }
    }
};

// ------------------------------------------------------------------------------------
enum class OscModel { ASM1, CEM3340, MOOG };

struct SyncEvent { bool happened = false; float frac = 0; }; // frac = time since wrap, in samples (0..1)

class AnalogOsc
{
public:
    OscModel model = OscModel::ASM1;

    void reset (float startPhase = 0.0f)
    {
        phase = startPhase; pending = 0; subPending = 0; subState = 1.0f; lastOut = 0;
        warm.reset(); dcBlock.reset();
    }
    void setSampleRate (float fs)
    {
        warm.setCutoff (13000.0f, fs);
        dcBlock.setCutoff (8.0f, fs);
    }

    // shape index meaning depends on model (see ParamDefs)
    // dt: cycles per sample (may be negative for through-zero FM)
    inline float process (float dt, int shape, float pw, float wtPos, float curve,
                          const SyncEvent* syncIn, int syncMode, SyncEvent& wrapOut)
    {
        dt = clampf (dt, -0.45f, 0.45f);
        pw = clampf (pw, 0.02f, 0.98f);
        Mix m = mixFor (shape, pw);
        pw = m.pw;                       // effective pulse width (Moog rectangles are fixed)
        wrapOut.happened = false;

        float p0 = phase;
        float p1 = p0 + dt;
        float vNew;
        bool synced = false;

        // ---- sync (slave) ----
        if (syncIn && syncIn->happened && syncMode > 0)
        {
            float d = syncIn->frac;
            float pAt = p0 + dt * (1.0f - d);
            pAt -= std::floor (pAt);
            bool doReset = (syncMode == 1) || (pAt > 0.5f);   // soft: only late in the cycle (CEM3340 pin 9 feel)
            if (doReset)
            {
                synced = true;
                float before = naive (pAt, m, wtPos, dt, curve);
                float after  = naive (0.0f, m, wtPos, dt, curve);
                float h = after - before;
                p1 = dt * d; p1 -= std::floor (p1);
                vNew = naive (p1, m, wtPos, dt, curve);
                if (! m.isTable)
                {
                    pending += 0.5f * h * d * d;
                    vNew    -= 0.5f * h * (1.0f - d) * (1.0f - d);
                }
                phase = p1;
            }
        }

        if (! synced)
        {
            if (! m.isTable)
            {
                if (dt >= 0)
                {
                    // events in (p0, p1]
                    checkStep (p0, p1, pw,          dt, -2.0f * m.pulse);
                    checkStep (p0, p1, 1.0f + pw,   dt, -2.0f * m.pulse);
                    checkStep (p0, p1, 1.0f,        dt, -2.0f * m.saw + 2.0f * m.pulse);
                    checkCorner (p0, p1, 0.5f,      dt, -8.0f * m.tri * dt);
                    checkCorner (p0, p1, 1.5f,      dt, -8.0f * m.tri * dt);
                    checkCorner (p0, p1, 1.0f,      dt,  8.0f * m.tri * dt);
                }
                else
                {
                    float ad = -dt;
                    checkStepBack (p0, p1, pw,         ad,  2.0f * m.pulse);
                    checkStepBack (p0, p1, pw - 1.0f,  ad,  2.0f * m.pulse);
                    checkStepBack (p0, p1, 0.0f,       ad,  2.0f * m.saw - 2.0f * m.pulse);
                    checkCornerBack (p0, p1, 0.5f,     ad, -8.0f * m.tri * ad);
                    checkCornerBack (p0, p1, -0.5f,    ad, -8.0f * m.tri * ad);
                    checkCornerBack (p0, p1, 0.0f,     ad,  8.0f * m.tri * ad);
                }
            }
            if (p1 >= 1.0f) { wrapOut.happened = true; wrapOut.frac = (p1 - 1.0f) / std::max (dt, 1e-9f); }
            p1 -= std::floor (p1);
            phase = p1;
            vNew = naive (phase, m, wtPos, dt, curve) + accum;
            accum = 0;
        }
        else
        {
            wrapOut.happened = true; wrapOut.frac = syncIn->frac;
        }

        // ---- sub oscillator (square, one octave down) toggled by every wrap ----
        float subNew = subState;
        if (wrapOut.happened)
        {
            float d = wrapOut.frac, h = -2.0f * subState;
            subState = -subState;
            subNew = subState;
            subPending += 0.5f * h * d * d;
            subNew     -= 0.5f * h * (1.0f - d) * (1.0f - d);
        }
        subOut = subPending; subPending = subNew;

        float out = pending;
        pending = vNew;

        // model-specific output stage
        if (model == OscModel::MOOG)
            out = fastTanh (warm.process (out) * 0.85f) * 1.25f;   // warm, slightly compressed output stage
        lastOut = out;
        return out;
    }

    float sub() const { return subOut; }
    float last() const { return lastOut; }
    float getPhase() const { return phase; }

private:
    struct Mix { float saw = 0, tri = 0, pulse = 0, sine = 0; float pw = 0.5f; bool isTable = false; };

    float phase = 0, pending = 0, accum = 0, lastOut = 0;
    float subPending = 0, subState = 1.0f, subOut = 0;
    OnePoleLP warm; OnePoleHP dcBlock;

    Mix mixFor (int shape, float pw) const
    {
        Mix m;
        if (model == OscModel::MOOG)
        {
            switch (shape)
            {
                case 0: m.tri = 1; break;
                case 1: m.tri = 0.5f; m.saw = 0.5f; break;          // shark tooth
                case 2: m.saw = 1; break;
                case 3: m.pulse = 1; m.pw = 0.5f; break;
                case 4: m.pulse = 1; m.pw = 0.30f; break;           // wide rectangle
                default: m.pulse = 1; m.pw = 0.10f; break;          // narrow rectangle
            }
            return m;
        }
        switch (shape)
        {
            case 0: m.sine = 1; break;
            case 1: m.tri = 1; break;
            case 2: m.saw = 1; break;
            case 3: m.pulse = 1; m.pw = 0.5f; break;
            case 4: m.pulse = 1; m.pw = pw; break;
            default: m.isTable = true; break;
        }
        return m;
    }

    inline float naive (float p, const Mix& m, float wtPos, float dt, float curve) const
    {
        if (m.isTable) return Wavetables::get().read (wtPos, p, dt);
        float v = 0;
        if (m.saw != 0)
        {
            float s = 2.0f * p - 1.0f;
            if (model == OscModel::ASM1) s += curve * 0.25f * (p - p * p);  // integrator curvature
            v += m.saw * s;
        }
        if (m.tri != 0)   v += m.tri * (p < 0.5f ? (-1.0f + 4.0f * p) : (3.0f - 4.0f * p));
        if (m.pulse != 0) v += m.pulse * (p < m.pw ? 1.0f : -1.0f);
        if (m.sine != 0)  v += m.sine * std::sin (kTwoPi * p);
        return v;
    }

    // pw must be the mix pw for pulse events – handled by callers through mixFor
    inline void addStep (float d, float h) { pending += 0.5f * h * d * d; accum -= 0.5f * h * (1.0f - d) * (1.0f - d); }
    inline void addCorner (float d, float g)
    {
        float a = 1.0f - d;
        pending += g * d * d * d * (1.0f / 6.0f);
        accum   += g * a * a * a * (1.0f / 6.0f);
    }
    inline void checkStep (float p0, float p1, float at, float dt, float h)
    { if (h != 0 && p0 < at && p1 >= at) addStep ((p1 - at) / dt, h); }
    inline void checkCorner (float p0, float p1, float at, float dt, float g)
    { if (g != 0 && p0 < at && p1 >= at) addCorner ((p1 - at) / dt, g); }
    inline void checkStepBack (float p0, float p1, float at, float ad, float h)
    { if (h != 0 && p0 >= at && p1 < at) addStep ((at - p1) / ad, h); }
    inline void checkCornerBack (float p0, float p1, float at, float ad, float g)
    { if (g != 0 && p0 >= at && p1 < at) addCorner ((at - p1) / ad, g); }
};
} // namespace shem
