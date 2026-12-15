// SHEMSINT – global processing: AX84 P1 tube amp, 2× decimator, Juno-60 BBD chorus
#pragma once
#include "DspUtil.h"
#include <vector>

namespace shem
{
// ------------------------------------------------------------------------------------
// AX84 P1 – single-ended EL84 guitar amp, 12AX7 preamp, Gain / Bass / Mid / Treble /
// Master.  Modelled as: V1a triode (asymmetric, grid-conduction bias shift) → coupling
// cap → tone stack → V1b triode → master → EL84 class-A power stage with supply sag →
// output transformer band-limit.
// ------------------------------------------------------------------------------------
class TubeAmp
{
public:
    void setSampleRate (float sr)
    {
        fs = sr;
        for (int c = 0; c < 2; ++c)
        {
            ch[c].couple1.setCutoff (20.0f, fs);
            ch[c].couple2.setCutoff (35.0f, fs);
            ch[c].otHp.setCutoff (75.0f, fs);
            ch[c].otLp.lowPass (7800.0, fs, 0.65);
            ch[c].cathode.setCutoff (3.0f, fs);
            ch[c].reset();
        }
        sagEnv.setCutoff (9.0f, fs);
        lastB = lastM = lastT = -1;
    }

    void setParams (float gain, float bass, float mid, float treble, float sag_, float master_, float mix_)
    {
        if (bass != lastB || mid != lastM || treble != lastT)
        {
            for (auto& c : ch)
            {
                c.bass.lowShelf (110.0, fs, -12.0 + bass * 21.0);
                c.mid.peak (650.0, fs, -12.0 + mid * 18.0, 0.7);
                c.treb.highShelf (3200.0, fs, -12.0 + treble * 21.0);
            }
            lastB = bass; lastM = mid; lastT = treble;
        }
        // Gain knob = preamp drive (exponential, 0.5× … 30×).  Gain staging is calibrated so a
        // full 8-voice chord at nominal bus level stays in the warm region at Gain ≤ 0.3, and
        // makeup gain keeps the small-signal level of the amp at unity: Gain/Master change the
        // amount of saturation, not the loudness (so the amp cannot hide or cause level jumps).
        inGain = 0.22f * std::pow (130.0f, gain);
        stage2 = 1.0f + gain * 2.5f;
        master = 0.25f + master_ * 1.5f;
        sag = sag_; mix = mix_;
        // makeup: inverse of the amp's effective gain at nominal bus level (0.5); below
        // saturation this is the small-signal gain, in saturation the output is ~constant.
        const float ssg = inGain * 0.5f * stage2 * master * 1.25f;
        const float geff = ssg / std::sqrt (1.0f + (ssg * 0.62f) * (ssg * 0.62f));
        outGain = 1.0f / geff;
    }

    inline void process (float& l, float& r)
    {
        float sl = run (ch[0], l), sr = run (ch[1], r);
        // supply sag shared by both channels (one power supply)
        float e = sagEnv.process (0.5f * (std::fabs (sl) + std::fabs (sr)));
        sagGain = 1.0f / (1.0f + sag * 1.6f * e);
        l = l + mix * (sl * outGain - l);
        r = r + mix * (sr * outGain - r);
    }

private:
    struct Ch
    {
        OnePoleHP couple1, couple2, otHp; OnePoleLP cathode; Biquad bass, mid, treb, otLp;
        void reset() { couple1.reset(); couple2.reset(); otHp.reset(); cathode.reset(); bass.reset(); mid.reset(); treb.reset(); otLp.reset(); }
    } ch[2];
    float fs = 96000, inGain = 1, stage2 = 1, master = 1, sag = 0.3f, mix = 1, outGain = 1, sagGain = 1;
    float lastB, lastM, lastT;
    OnePoleLP sagEnv;

    // 12AX7: soft saturation toward plate-current saturation, earlier & harder cutoff side
    static inline float triode (float x)
    {
        return x >= 0 ? (1.0f - std::exp (-x)) : (fastTanh (1.5f * x) / 1.5f);
    }
    // EL84 pentode in single-ended class A
    static inline float pentode (float x)
    {
        return x >= 0 ? fastTanh (x) : fastTanh (1.25f * x) * 0.82f;
    }

    inline float run (Ch& c, float x)
    {
        float v = x * inGain * 0.5f;
        float bias = c.cathode.process (std::max (0.0f, v - 0.3f)) * 0.6f; // grid-conduction bias shift (only when the grid conducts)
        v = triode (v - bias);
        v = c.couple1.process (v);
        v = c.treb.process (c.mid.process (c.bass.process (v)));
        v = triode (v * stage2);
        v = c.couple2.process (v);
        v = pentode (v * master * sagGain) * (0.85f + 0.15f * sagGain);
        v = c.otLp.process (c.otHp.process (v));
        return v * 1.25f;
    }
};

// ------------------------------------------------------------------------------------
// 2× → 1× half-band FIR decimator (Kaiser windowed sinc, 127 taps)
// ------------------------------------------------------------------------------------
class Decimator2x
{
public:
    static constexpr int N = 127;
    Decimator2x()
    {
        const double beta = 8.6, fc = 0.5 * 22000.0 / 24000.0 * 0.5 * 2.0; // normalized to fs_in: 0.229
        double sum = 0;
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        for (int i = 0; i < N; ++i)
        {
            double m = i - (N - 1) / 2.0;
            double sinc = (m == 0) ? 2 * fc * 0.5 : std::sin (2 * shem::kPiD * fc * 0.5 * m) / (shem::kPiD * m);
            double w = bessel0 (beta * std::sqrt (1 - (2 * m / (N - 1)) * (2 * m / (N - 1)))) / bessel0 (beta);
            h[i] = (float) (sinc * w); sum += h[i];
        }
        for (auto& v : h) v = (float) (v / sum);
        reset();
    }
    void reset() { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }
    // push two input samples, get one output
    inline float process (float a, float b)
    {
        push (a); push (b);
        float acc = 0;
        int p = pos;
        for (int i = 0; i < N; ++i) { p = (p - 1) & (kBuf - 1); acc += h[i] * buf[p]; }
        return acc;
    }
private:
    static constexpr int kBuf = 256;
    float h[N]; float buf[kBuf]; int pos = 0;
    inline void push (float v) { buf[pos] = v; pos = (pos + 1) & (kBuf - 1); }
};

// ------------------------------------------------------------------------------------
// Juno-60 style BBD chorus.  I: 0.513 Hz, II: 0.863 Hz, I+II: 9.75 Hz shallow.
// Mono BBD signal, inverted modulation on the right channel.
// ------------------------------------------------------------------------------------
class JunoChorus
{
public:
    void setSampleRate (float sr)
    {
        fs = sr;
        buf.assign ((size_t) (fs * 0.02f) + 8, 0.0f);
        pre.lowPass (8500.0, fs, 0.7); postL.lowPass (8500.0, fs, 0.7); postR.lowPass (8500.0, fs, 0.7);
        w = 0;
    }
    void setMode (int m, float mx) { mode = m; mix = mx; }

    inline void process (float& l, float& r)
    {
        if (mode == 0) { fadeTo (0.0f); if (amt < 1e-4f) return; }
        else fadeTo (1.0f);
        float rate, lo, hi;
        switch (mode)
        {
            case 1: rate = 0.513f; lo = 1.66f; hi = 5.35f; break;
            case 2: rate = 0.863f; lo = 1.66f; hi = 5.35f; break;
            case 3: rate = 9.75f;  lo = 3.30f; hi = 3.70f; break;
            default: rate = 0.513f; lo = 1.66f; hi = 5.35f; break;
        }
        ph += rate / fs; if (ph >= 1) ph -= 1;
        float tri = ph < 0.5f ? (4 * ph - 1) : (3 - 4 * ph);
        float centre = 0.5f * (lo + hi) * 0.001f * fs, depth = 0.5f * (hi - lo) * 0.001f * fs;
        float in = pre.process (0.5f * (l + r));
        in = fastTanh (in * 0.8f) * 1.25f;                           // BBD compander saturation
        buf[w] = in;
        float wl = read (centre + depth * tri), wr = read (centre - depth * tri);
        w = (w + 1) % (int) buf.size();
        wl = postL.process (wl); wr = postR.process (wr);
        float m = mix * amt;
        l = l * (1.0f - 0.35f * m) + wl * m;
        r = r * (1.0f - 0.35f * m) + wr * m;
    }

private:
    float fs = 48000, ph = 0, mix = 0.5f, amt = 0; int mode = 0, w = 0;
    std::vector<float> buf; Biquad pre, postL, postR;
    inline void fadeTo (float t) { amt += (t - amt) * 0.0005f; }
    inline float read (float d) const
    {
        const int N = (int) buf.size();
        float rp = (float) w - d; while (rp < 0) rp += N;
        int i0 = (int) rp; float f = rp - i0; int i1 = (i0 + 1) % N;
        return buf[i0] + f * (buf[i1] - buf[i0]);
    }
};
} // namespace shem
