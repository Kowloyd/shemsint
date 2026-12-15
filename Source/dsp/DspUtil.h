// SHEMSINT – small DSP helpers
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace shem
{
constexpr double kPiD  = 3.14159265358979323846;
constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

// fast 2^x (good to ~0.01 cent for |x| < 20)
inline float fastExp2 (float x)
{
    x = clampf (x, -30.0f, 30.0f);
    float ip = std::floor (x);
    float fp = x - ip;
    // 5th order minimax for 2^f on [0,1)
    float p = 1.0f + fp * (0.693147180f + fp * (0.240226507f + fp * (0.0555041087f
                    + fp * (0.00961812911f + fp * 0.00133335581f))));
    return std::ldexp (p, (int) ip);
}

inline float fastTanh (float x)
{
    x = clampf (x, -4.5f, 4.5f);
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// op-amp style rail clip: linear up to knee, rounded into rail
inline float railClip (float x, float rail)
{
    float k = 0.8f * rail;
    float a = std::fabs (x);
    if (a <= k) return x;
    float over = (a - k) / (rail - k);
    float y = k + (rail - k) * fastTanh (over);
    return x < 0 ? -y : y;
}

// asymmetric diode pair (forward voltage differs slightly per side → even harmonics)
inline float diodeClip (float x)
{
    return x >= 0 ? fastTanh (x) : 1.08f * fastTanh (x / 1.08f * 0.95f);
}

struct Rng
{
    uint32_t s = 0x12345678u;
    void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; }
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni()  { return (next() >> 8) * (1.0f / 16777216.0f); }          // [0,1)
    inline float bi()   { return uni() * 2.0f - 1.0f; }                          // [-1,1)
};

struct OnePoleLP
{
    float z = 0, a = 0;
    void setCutoff (float hz, float fs) { a = 1.0f - std::exp (-kTwoPi * hz / fs); }
    inline float process (float x) { z += a * (x - z); return z; }
    void reset (float v = 0) { z = v; }
};

struct OnePoleHP
{
    OnePoleLP lp;
    void setCutoff (float hz, float fs) { lp.setCutoff (hz, fs); }
    inline float process (float x) { return x - lp.process (x); }
    void reset() { lp.reset(); }
};

// RBJ biquad (transposed direct form II)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline float process (float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void setNorm (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    void lowShelf (double f, double fs, double gainDb, double S = 0.8)
    {
        double A = std::pow (10.0, gainDb / 40.0), w = 2 * shem::kPiD * f / fs, c = std::cos (w), s = std::sin (w);
        double al = s / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
        setNorm (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                 (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf (double f, double fs, double gainDb, double S = 0.8)
    {
        double A = std::pow (10.0, gainDb / 40.0), w = 2 * shem::kPiD * f / fs, c = std::cos (w), s = std::sin (w);
        double al = s / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
        setNorm (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                 (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    void peak (double f, double fs, double gainDb, double Q)
    {
        double A = std::pow (10.0, gainDb / 40.0), w = 2 * shem::kPiD * f / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        setNorm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowPass (double f, double fs, double Q)
    {
        double w = 2 * shem::kPiD * f / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        setNorm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double f, double fs, double Q)
    {
        double w = 2 * shem::kPiD * f / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        setNorm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

// tempo division table shared by LFO + arp (length in quarter notes)
inline double divisionToBeats (int idx)
{
    static const double t[] = { 16.0, 8.0, 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return t[std::max (0, std::min (11, idx))];
}
} // namespace shem
