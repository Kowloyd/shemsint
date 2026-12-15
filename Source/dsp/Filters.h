// SHEMSINT – voltage controlled filters
//
//  0 Steiner   : Nyle Steiner / Yves Usson (yusynth) 12 dB multimode diode filter.
//                Diode ladder → asymmetric diode clipping at the input and on the
//                resonant state; screams and self-oscillates at full resonance.
//  1 ASM-1 SVF : Electronotes ENS-76 state variable (2 × CA3080 OTA integrators,
//                LP / BP / HP / Notch) with Gene Stopp's SEM-style diode limiter
//                (R230-R232, D201/D202) keeping self-oscillation clean.
//  2 Ladder    : Moog 4-pole transistor ladder (Huovilainen nonlinear model).
//  3 Comb      : tuned feedback delay, damped (positive / negative polarity by mode).
//  4 Formant   : three parallel band-passes morphing A-E-I-O-U with the cutoff knob.
#pragma once
#include "DspUtil.h"
#include <vector>

namespace shem
{
class VoiceFilter
{
public:
    void setSampleRate (float sr)
    {
        fs = sr;
        comb.assign (1 << 15, 0.0f);
        reset();
    }

    void reset()
    {
        ic1 = ic2 = 0; for (auto& y : ly) y = 0; for (auto& t : lt) t = 0; lfb = 0;
        std::fill (comb.begin(), comb.end(), 0.0f); cw = 0; combDamp = 0;
        for (auto& f : fmt) f.s1 = f.s2 = 0;
        hpf.reset();
    }

    // called at control rate
    void set (int t, int m, float cutoffHz, float r, float drv, float hpfAmt)
    {
        type = t; mode = m; res = clampf (r, 0.0f, 1.0f);
        drive = drv;
        fc = clampf (cutoffHz, 8.0f, 0.47f * fs);
        float hpHz = 15.0f * fastExp2 (hpfAmt * 7.0f);          // 15 Hz … ~1.9 kHz (Juno style)
        hpf.setCutoff (hpHz, fs);

        switch (type)
        {
            case 0: case 1:
            {
                g = std::tan (kPi * std::min (fc, 0.45f * fs) / fs);
                k = (type == 0) ? (2.0f - 2.08f * res) : (2.0f - 2.02f * res);
                k = std::max (k, -0.08f);
                a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
                break;
            }
            case 2:
            {
                float f = fc / fs;
                // Huovilainen tuning polynomial (good up to ~ fs/4)
                float fcr = 1.8730f * f * f * f + 0.4955f * f * f - 0.6490f * f + 0.9988f;
                lg = clampf (1.0f - std::exp (-kTwoPi * f * fcr), 0.0f, 0.99f);
                lres = res * 4.15f;
                break;
            }
            case 3:
            {
                combDelay = clampf (fs / fc, 2.0f, (float) comb.size() - 4);
                float pol = (mode >= 2) ? -1.0f : 1.0f;
                combFb = pol * res * 0.985f;
                combDampA = 1.0f - std::exp (-kTwoPi * std::min (12000.0f, 0.45f * fs) / fs * (0.35f + 0.65f * (1.0f - res * 0.5f)));
                break;
            }
            default:
            {
                setFormants();
                break;
            }
        }
    }

    inline float process (float x)
    {
        x = hpf.process (x);
        switch (type)
        {
            case 0: return steiner (x);
            case 1: return asm1 (x);
            case 2: return ladder (x);
            case 3: return combProc (x);
            default: return formant (x);
        }
    }

private:
    float fs = 96000, fc = 1000, res = 0, drive = 0.3f;
    int type = 0, mode = 0;
    // SVF
    float g = 0.1f, k = 2, a1 = 1, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    // ladder
    float ly[4] {}, lt[4] {}, lg = 0.1f, lres = 0, lfb = 0;
    // comb
    std::vector<float> comb; int cw = 0; float combDelay = 100, combFb = 0, combDamp = 0, combDampA = 0.5f;
    // formant
    struct Bp { float g, k, a1, a2, a3, s1, s2, gain; } fmt[3] {};
    OnePoleHP hpf;

    inline float svfCore (float x, float& low, float& band, float& high)
    {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        low = v2; band = v1; high = x - k * v1 - v2;
        return 0;
    }

    inline float pick (float low, float band, float high) const
    {
        switch (mode) { case 0: return low; case 1: return band; case 2: return high; default: return low + high; }
    }

    inline float steiner (float x)
    {
        float gin = 0.6f + drive * 3.4f;
        x = diodeClip (x * gin * 0.5f + 0.04f) - diodeClip (0.04f);   // diode bridge input, slight asymmetry
        float low, band, high;
        svfCore (x, low, band, high);
        // diode limiting on the resonant loop (Steiner's character: gritty, loud resonance)
        ic1 = 1.6f * diodeClip (ic1 * 0.625f);
        ic2 = 2.2f * fastTanh (ic2 * 0.4545f);
        float y = pick (low, band, high);
        return y * (2.0f / gin) * (1.0f + 0.35f * res);
    }

    inline float asm1 (float x)
    {
        float gin = 0.5f + drive * 2.5f;
        x = fastTanh (x * gin * 0.4f) * 2.5f;                       // CA3080 differential input limit
        float low, band, high;
        svfCore (x, low, band, high);
        // SEM-style limiter in the Q loop: soft, high threshold → clean oscillation
        float lim = 3.0f;
        if (std::fabs (ic1) > lim * 0.7f) ic1 = lim * fastTanh (ic1 / lim);
        float y = pick (low, band, high);
        return y / gin;
    }

    inline float ladder (float x)
    {
        float gin = 0.5f + drive * 3.0f;
        float in = x * gin * 0.5f;
        // feedback with gain compensation
        float u = in * (1.0f + 0.6f * lres) - lres * lfb;
        float t0 = fastTanh (u);
        ly[0] += lg * (t0 - lt[0]);    lt[0] = fastTanh (ly[0]);
        ly[1] += lg * (lt[0] - lt[1]); lt[1] = fastTanh (ly[1]);
        ly[2] += lg * (lt[1] - lt[2]); lt[2] = fastTanh (ly[2]);
        ly[3] += lg * (lt[2] - lt[3]); lt[3] = fastTanh (ly[3]);
        lfb = 0.5f * (ly[3] + lfb);                                 // half-sample average (Huovilainen)
        float lp24 = ly[3];
        float hp = u - 4.0f * ly[0] + 6.0f * ly[1] - 4.0f * ly[2] + ly[3];
        float y;
        switch (mode)
        {
            case 0: y = lp24; break;
            case 1: y = 2.0f * (ly[1] - ly[3]); break;
            case 2: y = hp; break;
            default: y = lp24 + hp; break;
        }
        return y * (2.0f / gin);
    }

    inline float combProc (float x)
    {
        const int N = (int) comb.size();
        float rp = (float) cw - combDelay;
        while (rp < 0) rp += N;
        int i0 = (int) rp; float fr = rp - i0; int i1 = (i0 + 1) % N;
        float d = comb[i0] + fr * (comb[i1] - comb[i0]);
        combDamp += combDampA * (d - combDamp);
        float in = fastTanh (x * (0.5f + drive)) ;
        float y = in + combFb * combDamp;
        y = railClip (y, 2.5f);
        comb[cw] = y;
        cw = (cw + 1) % N;
        return y * (1.0f - 0.45f * std::fabs (combFb)) * 1.2f;
    }

    void setFormants()
    {
        // F1 F2 F3 (Hz) and gains for A E I O U  (adult male)
        static const float V[5][6] = {
            { 730, 1090, 2440, 1.0f, 0.50f, 0.25f },
            { 530, 1840, 2480, 1.0f, 0.40f, 0.25f },
            { 270, 2290, 3010, 1.0f, 0.30f, 0.20f },
            { 570,  840, 2410, 1.0f, 0.45f, 0.15f },
            { 300,  870, 2240, 1.0f, 0.35f, 0.10f } };
        static const float scale[4] = { 1.0f, 1.17f, 1.38f, 0.82f };   // LP=male BP=female HP=child Notch=giant
        float pos = clampf (std::log2 (fc / 20.0f) / std::log2 (1000.0f), 0.0f, 1.0f) * 4.0f;
        int v0 = std::min ((int) pos, 3); float vf = pos - v0;
        float q = 4.0f + res * 22.0f;
        for (int i = 0; i < 3; ++i)
        {
            float f = (V[v0][i] + vf * (V[v0 + 1][i] - V[v0][i])) * scale[mode & 3];
            float gn = V[v0][i + 3] + vf * (V[v0 + 1][i + 3] - V[v0][i + 3]);
            auto& b = fmt[i];
            b.g = std::tan (kPi * std::min (f, 0.45f * fs) / fs);
            b.k = 1.0f / q;
            b.a1 = 1.0f / (1.0f + b.g * (b.g + b.k)); b.a2 = b.g * b.a1; b.a3 = b.g * b.a2;
            b.gain = gn;
        }
    }

    inline float formant (float x)
    {
        x = fastTanh (x * (0.5f + drive)) * 1.5f;
        float y = 0;
        for (auto& b : fmt)
        {
            float v3 = x - b.s2;
            float v1 = b.a1 * b.s1 + b.a2 * v3;
            float v2 = b.s2 + b.a2 * b.s1 + b.a3 * v3;
            b.s1 = 2.0f * v1 - b.s1; b.s2 = 2.0f * v2 - b.s2;
            y += b.gain * v1 * b.k * 4.0f;
        }
        return y * 1.4f;
    }
};
} // namespace shem
