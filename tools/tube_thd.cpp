// THD / level map of the AX84 stage (sine 220 Hz at 96 kHz internal rate)
#include "dsp/Effects.h"
#include <cstdio>
#include <vector>
#include <complex>
using namespace shem;
static double goertzel (const std::vector<float>& x, double f, double fs)
{ double w = 2 * shem::kPiD * f / fs, c = 2 * std::cos (w), s1 = 0, s2 = 0; for (float v : x) { double s = v + c * s1 - s2; s2 = s1; s1 = s; }
  return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (x.size() / 2.0); }
int main()
{
    const float fs = 96000, f0 = 220;
    printf ("gain  master | amp 0.10        amp 0.25        amp 0.50        amp 0.90   (THD %% / out-in level dB)\n");
    for (float g : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
      for (float m : { 0.6f })
    {
        printf ("%.2f  %.2f   |", g, m);
        for (float a : { 0.1f, 0.25f, 0.5f, 0.9f })
        {
            TubeAmp t; t.setSampleRate (fs); t.setParams (g, 0.5f, 0.5f, 0.5f, 0.3f, m, 1.0f);
            int N = (int) fs; std::vector<float> y; y.reserve (N);
            for (int i = 0; i < 2 * N; ++i) { float l = a * std::sin (2 * shem::kPiD * f0 * i / fs), r = l; t.process (l, r); if (i >= N) y.push_back (l); }
            double h1 = goertzel (y, f0, fs), hs = 0; for (int k = 2; k <= 15; ++k) { double h = goertzel (y, k * f0, fs); hs += h * h; }
            printf ("  %5.1f%% %+5.1f", 100 * std::sqrt (hs) / h1, 20 * std::log10 (h1 / a));
        }
        printf ("\n");
    }
}
