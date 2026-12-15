// SHEMSINT – one synthesizer voice (runs at the oversampled internal rate)
//
// Signal path (mirrors the hardware chain you sent):
//   OSC1 ASM-1 ─┐
//   OSC2 3340 ──┼─ MFOS quad mixer (TL074, op-amp rail clipping) ─ Waveshaper ─ Wavefolder
//   OSC3 Moog ──┤      + sub, noise, ring modulator                         │
//   Noise/Ring ─┘                                                            ▼
//                       HPF ─ VCF (Steiner / ASM-1 SVF / Ladder / Comb / Formant)
//                                   ─ Saturation ─ VCA (CA3080, linear) ─ pan
#pragma once
#include "ParamDefs.h"
#include "Oscillators.h"
#include "Filters.h"
#include "Modulators.h"
#include "Probes.h"

namespace shem
{
struct VoiceContext
{
    const float* p = nullptr;      // parameter values (real units)
    float fs = 96000;              // internal (oversampled) rate
    float lfoGlobal[3] {};         // free / tempo-locked LFO values (shared by voices)
    float lfoGlobalPhase[3] {};    // shared phase (used when a voice LFO is in Free mode)
    float lfoInc[3] {};            // cycles per control tick
    bool  lfoTempoLocked[3] {};
    float modWheel = 0, aftertouch = 0, bend = 0, breath = 0, expression = 1, cc74 = 0, cc71 = 0;
    float voiceGain = 0.25f;       // polyphony-dependent output scaling (headroom for the voice sum)
};

class Voice
{
public:
    static constexpr int kCtrl = 16;   // control-rate divider

    void init (int index, float internalFs)
    {
        idx = index; fs = internalFs;
        rng.seed (0xC0FFEEu + 7919u * (uint32_t) index);
        osc[0].model = OscModel::ASM1; osc[1].model = OscModel::CEM3340; osc[2].model = OscModel::MOOG;
        for (auto& o : osc) { o.setSampleRate (fs); o.reset (rng.uni()); }
        filter.setSampleRate (fs);
        aenv.setSampleRate (fs); fenv.setSampleRate (fs); menv.setSampleRate (fs);
        for (int i = 0; i < 3; ++i) { lfo[i].seed (rng.next()); staticDetune[i] = rng.bi(); drift[i] = 0; driftTarget[i] = rng.bi(); }
        cutTol = rng.bi(); envTol = rng.bi();
        gateSmooth.setCutoff (300.0f, fs);
        brownZ = 0; for (auto& b : pinkB) b = 0; lfsr = 0x7ACEu ^ (uint32_t) index;
    }

    bool isActive() const { return active; }
    bool isGateOn() const { return gate; }
    int  getNote() const { return note; }
    uint64_t getAge() const { return age; }
    bool isReleasing() const { return active && ! gate; }
    float meterLevel() const { return active ? (gateModeLast ? (gate ? 1.0f : 0.0f) : aenv.value()) : 0.0f; }

    void noteOn (int n, float vel, float startPitch, bool legato, float unisonOffset, float panPos,
                 uint64_t stamp, const VoiceContext& ctx)
    {
        note = n; velocity = vel; age = stamp; gate = true;
        targetPitch = (float) n;
        unison = unisonOffset; pan0 = panPos;
        polyAT = 0;
        if (! active || ! legato)
        {
            curPitch = startPitch;
            glideStart = startPitch;
            noteRnd = rng.bi();
            const float* p = ctx.p;
            aenv.gateOn (true); fenv.gateOn (true); menv.gateOn();
            for (int i = 0; i < 3; ++i)
            {
                int mode = (int) p[L1_MODE + i * 6];
                lfoFadeTicks[i] = p[L1_DELAY + i * 6];
                lfo[i].reset (mode != 0 ? 0.0f : ctx.lfoGlobalPhase[i]);
            }
            resetFades (p);
            if (! active) { filter.reset(); ctrlCounter = 0; }
        }
        else
        {
            glideStart = curPitch;
        }
        active = true;
        ctrlCounter = 0;
    }

    void noteOff() { gate = false; aenv.gateOff(); fenv.gateOff(); menv.gateOff(); }
    void kill() { active = false; gate = false; aenv.kill(); }
    void setPolyAftertouch (float v) { polyAT = v; }

    // Render n internal-rate samples, ADDING to outL/outR
    void render (float* outL, float* outR, int n, const VoiceContext& ctx)
    {
        if (! active) return;
        const float* p = ctx.p;
        const int   shp1 = (int) p[O1_SHAPE], shp2 = (int) p[O2_SHAPE], shp3 = (int) p[O3_SHAPE];
        const int   syncMode = (int) p[O2_SYNC], noiseCol = (int) p[NOISE_COL];
        const bool  gateMode = p[AMP_MODE] > 0.5f;
        gateModeLast = gateMode;
        const float analog = p[V_ANALOG];

        for (int i = 0; i < n; ++i)
        {
            if (ctrlCounter <= 0) { controlTick (ctx); ctrlCounter = kCtrl; }
            --ctrlCounter;

            // ramps
            dt[0] += dtInc[0]; dt[1] += dtInc[1]; dt[2] += dtInc[2];
            ampG += ampInc; panL += panLInc; panR += panRInc;

            // ---------- oscillators ----------
            SyncEvent w1, w2, w3;
            float o3 = osc[2].process (dt[2], shp3, 0.5f, 0.0f, analog, nullptr, 0, w3);

            float d1 = dt[0];
            if (xmod > 0) d1 *= fastExp2 (xmod * 2.0f * o2prev);
            if (fmAmt > 0) d1 += d1 * fmAmt * 6.0f * o3;                      // linear (through-zero) FM
            float o1 = osc[0].process (d1, shp1, pw1, wt1, analog, nullptr, 0, w1);

            float d2 = dt[1];
            if (xmod > 0) d2 *= fastExp2 (xmod * 2.0f * o1prev);
            if (pmAmt > 0) { d2 += pmAmt * 0.35f * (o1 - o1prev); }           // phase modulation (Δφ)
            float o2 = osc[1].process (d2, shp2, pw2, wt2, analog, &w1, syncMode, w2);
            o1prev = o1; o2prev = o2;
            SHEM_PROBE (PR_OSC1, o1); SHEM_PROBE (PR_OSC2, o2); SHEM_PROBE (PR_OSC3, o3);

            // ---------- noise generator (white / pink / brown / digital) ----------
            float nz = 0;
            if (noiseLvl > 0)
            {
                float wv = rng.bi();
                switch (noiseCol)
                {
                    case 0: nz = wv; break;
                    case 1: // Paul Kellet pink
                        pinkB[0] = 0.99886f * pinkB[0] + wv * 0.0555179f; pinkB[1] = 0.99332f * pinkB[1] + wv * 0.0750759f;
                        pinkB[2] = 0.96900f * pinkB[2] + wv * 0.1538520f; pinkB[3] = 0.86650f * pinkB[3] + wv * 0.3104856f;
                        pinkB[4] = 0.55000f * pinkB[4] + wv * 0.5329522f; pinkB[5] = -0.7616f * pinkB[5] - wv * 0.0168980f;
                        nz = (pinkB[0] + pinkB[1] + pinkB[2] + pinkB[3] + pinkB[4] + pinkB[5] + pinkB[6] + wv * 0.5362f) * 0.2f;
                        pinkB[6] = wv * 0.115926f; break;
                    case 2: brownZ = 0.996f * brownZ + 0.06f * wv; nz = brownZ * 2.5f; break;
                    default: // pitched 15-bit LFSR ("digital")
                        digPhase += std::fabs (dt[0]) * 8.0f;
                        if (digPhase >= 1.0f)
                        {
                            digPhase -= std::floor (digPhase);
                            uint32_t bit = ((lfsr >> 0) ^ (lfsr >> 1)) & 1u;
                            lfsr = (lfsr >> 1) | (bit << 14);
                            digVal = (lfsr & 1u) ? 0.8f : -0.8f;
                        }
                        nz = digVal; break;
                }
            }

            // ---------- MFOS quad mixer (TL074, rails ≈ ±13.5 V for ±5 V signals) ----------
            float mix = o1 * lvl[0] + o2 * lvl[1] + o3 * lvl[2] + nz * noiseLvl
                      + o1 * o2 * ringLvl + osc[0].sub() * subLvl;
            // input attenuation (MFOS input pots at ~ -4.4 dB) gives the TL074 summing stage
            // headroom for 3 osc + sub at full level; the Mix Gain knob still drives it into the rails.
            SHEM_PROBE (PR_MIX_PRE, mix * mixGain * kMixIn);
            mix = railClip (mix * mixGain * kMixIn, 2.7f) * (mixComp / kMixIn);
            SHEM_PROBE (PR_MIX_RAIL, mix);

            // ---------- waveshaper ----------
            if (shaper > 0)
            {
                float xn = fastTanh (mix * 0.6f);
                float c3 = 4 * xn * xn * xn - 3 * xn;
                float ev = xn * std::fabs (xn);
                mix = (1 - shaper) * mix + shaper * 1.6f * (0.6f * c3 + 0.4f * ev);
            }
            // ---------- wavefolder ----------
            if (fold > 0)
            {
                float v = mix * (1.0f + 6.0f * fold) * 0.5f + foldSym * fold * 1.5f;
                float folded = std::sin (kPi * 0.5f * v) * 1.4f;
                float wmix = std::min (1.0f, fold * 3.0f);
                mix += wmix * (folded - mix);
            }

            // ---------- VCF ----------
            SHEM_PROBE (PR_FILTER_IN, mix);
            float y = filter.process (mix);
            SHEM_PROBE (PR_FILTER_OUT, y);

            // ---------- saturation ----------
            if (dist > 0)
            {
                float gdr = 1.0f + dist * 9.0f;
                y = diodeClip (y * gdr * 0.5f) * 2.0f / std::sqrt (gdr);
            }

            // ---------- VCA ----------
            float env = aenv.tick();
            fenv.tick(); menv.tick();
            float a;
            if (gateMode) a = gateSmooth.process (gate ? 1.0f : 0.0f);
            else a = env;
            float out = y * a * ampG;
            SHEM_PROBE (PR_VOICE_OUT, out);
            outL[i] += out * panL;
            outR[i] += out * panR;

            if (! gateMode && ! aenv.active()) { active = false; break; }
            if (gateMode && ! gate && a < 1.0e-4f && ! aenv.active()) { active = false; break; }
        }
    }

private:
    int idx = 0, note = 60; float fs = 96000;
    bool active = false, gate = false, gateModeLast = false;
    uint64_t age = 0;
    float velocity = 1, polyAT = 0, noteRnd = 0, unison = 0, pan0 = 0;
    float targetPitch = 60, curPitch = 60, glideStart = 60;
    Rng rng;
    AnalogOsc osc[3];
    VoiceFilter filter;
    ADSR aenv, fenv; MultiEnv menv;
    Lfo lfo[3]; float lfoFadeTicks[3] {}; float lfoVal[3] {};
    float staticDetune[3] {}, drift[3] {}, driftTarget[3] {}; int driftTimer = 0;
    float cutTol = 0, envTol = 0;
    OnePoleLP gateSmooth;
    // per-sample state & ramps
    int ctrlCounter = 0;
    float dt[3] {}, dtInc[3] {}, ampG = 0, ampInc = 0, panL = 0.7f, panR = 0.7f, panLInc = 0, panRInc = 0;
    float pw1 = 0.5f, pw2 = 0.5f, wt1 = 0, wt2 = 0, lvl[3] {}, noiseLvl = 0, ringLvl = 0, subLvl = 0;
    float fmAmt = 0, pmAmt = 0, xmod = 0, mixGain = 1, mixComp = 1, shaper = 0, fold = 0, foldSym = 0, dist = 0;
    float o1prev = 0, o2prev = 0;
    static constexpr float kMixIn = 0.6f;          // mixer input scaling (headroom)
    float pinkB[7] {}, brownZ = 0, digPhase = 0, digVal = 0; uint32_t lfsr = 1;

    static inline float semisToDt (float semis, float fs)
    {
        return 440.0f * fastExp2 ((semis - 69.0f) * (1.0f / 12.0f)) / fs;
    }

    void controlTick (const VoiceContext& ctx)
    {
        const float* p = ctx.p;
        const float ctrlRate = fs / kCtrl;
        const float analog = p[V_ANALOG];

        // ---- envelopes parameters (with per-voice component tolerance) ----
        float tol = 1.0f + 0.08f * analog * envTol;
        aenv.setTolerance (tol); fenv.setTolerance (tol);
        aenv.set (p[AE_A], p[AE_D], p[AE_S], p[AE_R]);
        fenv.set (p[FE_A], p[FE_D], p[FE_S], p[FE_R]);
        menv.set (p[ME_DLY], p[ME_A], p[ME_H], p[ME_D], p[ME_S], p[ME_R], p[ME_LOOP] > 0.5f);

        // ---- LFOs ----
        for (int i = 0; i < 3; ++i)
        {
            int mode = (int) p[L1_MODE + i * 6];
            int shape = (int) p[L1_SHAPE + i * 6];
            float fadeInc = lfoFadeTicks[i] > 0 ? 1.0f / (lfoFadeTicks[i] * ctrlRate) : 1.0f;
            float rateMul = 1.0f;
            if (i == 0) rateMul = fastExp2 (modAcc[MD_L1RATE] * 4.0f);
            if (i == 1) rateMul = fastExp2 (modAcc[MD_L2RATE] * 4.0f);
            if (mode == 0)
                lfoVal[i] = ctx.lfoGlobal[i] * fadeOnly (i, fadeInc);   // shared free-running / tempo LFO
            else
                lfoVal[i] = lfo[i].tick (ctx.lfoInc[i] * rateMul, shape, mode == 2, fadeInc);
        }

        // ---- modulation matrix ----
        float src[MS_NUM];
        src[MS_OFF] = 0; src[MS_LFO1] = lfoVal[0]; src[MS_LFO2] = lfoVal[1]; src[MS_LFO3] = lfoVal[2];
        src[MS_AENV] = aenv.value(); src[MS_FENV] = fenv.value(); src[MS_MENV] = menv.value();
        src[MS_VEL] = velocity; src[MS_MODWHEEL] = ctx.modWheel; src[MS_AT] = std::max (ctx.aftertouch, polyAT);
        src[MS_BEND] = ctx.bend; src[MS_KEY] = (note - 60) / 60.0f; src[MS_RND] = noteRnd;
        src[MS_OSC3] = osc[2].last(); src[MS_BREATH] = ctx.breath; src[MS_EXPR] = ctx.expression;
        for (auto& m : modAcc) m = 0;
        for (int s = 0; s < 8; ++s)
        {
            int si = (int) p[M1_SRC + s * 3], di = (int) p[M1_DST + s * 3];
            if (si <= 0 || di <= 0 || si >= MS_NUM || di >= MD_NUM) continue;
            modAcc[di] += src[si] * p[M1_AMT + s * 3];
        }

        // ---- glide ----
        float glideT = p[V_GLIDE] * fastExp2 (modAcc[MD_GLIDE] * 3.0f);
        if (glideT < 0.001f) curPitch = targetPitch;
        else if (p[V_GLMODE] < 0.5f)
            curPitch += (targetPitch - curPitch) * (1.0f - std::exp (-1.0f / (glideT * 0.4f * ctrlRate)));
        else
        {
            float step = std::max (std::fabs (targetPitch - glideStart), 0.5f) / (glideT * ctrlRate);
            if (curPitch < targetPitch) curPitch = std::min (targetPitch, curPitch + step);
            else curPitch = std::max (targetPitch, curPitch - step);
        }

        // ---- analog drift (slow random walk per oscillator) ----
        if (--driftTimer <= 0) { driftTimer = (int) (ctrlRate * (0.4f + rng.uni() * 1.6f)); for (auto& t : driftTarget) t = rng.bi(); }
        for (int k = 0; k < 3; ++k) drift[k] += (driftTarget[k] - drift[k]) * (2.0f / ctrlRate);

        // ---- pitch ----
        float common = curPitch + unison + ctx.bend * p[V_BEND] + p[MST_TUNE] * 0.01f
                     + lfoVal[0] * p[VIB_AMT] * p[VIB_AMT] * 1.5f + modAcc[MD_PITCH] * 24.0f;
        float det[3];
        for (int k = 0; k < 3; ++k) det[k] = analog * (0.04f * staticDetune[k] + 0.08f * drift[k]);
        float s1 = common + p[O1_OCT] * 12 + p[O1_SEMI] + p[O1_FINE] * 0.01f + det[0] + modAcc[MD_P1] * 24.0f;
        float s2 = common + p[O2_OCT] * 12 + p[O2_SEMI] + p[O2_FINE] * 0.01f + det[1] + modAcc[MD_P2] * 24.0f;
        float s3;
        if (p[O3_LOW] > 0.5f) s3 = 60.0f + p[O3_OCT] * 12 + p[O3_SEMI] + p[O3_FINE] * 0.01f - 84.0f + modAcc[MD_P3] * 24.0f; // LFO range, no key track
        else s3 = common + p[O3_OCT] * 12 + p[O3_SEMI] + p[O3_FINE] * 0.01f + det[2] + modAcc[MD_P3] * 24.0f;
        float tgt[3] = { semisToDt (s1, fs), semisToDt (s2, fs), semisToDt (s3, fs) };
        for (int k = 0; k < 3; ++k)
        {
            if (dt[k] == 0) dt[k] = tgt[k];
            dtInc[k] = (tgt[k] - dt[k]) / kCtrl;
        }

        // ---- oscillator / mixer controls ----
        pw1 = clampf (p[O1_PW] + p[PWM_AMT] * lfoVal[1] * 0.45f + modAcc[MD_PW1] * 0.45f, 0.03f, 0.97f);
        pw2 = clampf (p[O2_PW] + p[PWM_AMT] * lfoVal[1] * 0.45f + modAcc[MD_PW2] * 0.45f, 0.03f, 0.97f);
        wt1 = clampf (p[O1_WT] + modAcc[MD_WT1], 0, 1);
        wt2 = clampf (p[O2_WT] + modAcc[MD_WT2], 0, 1);
        lvl[0] = clampf (p[O1_LEVEL] + modAcc[MD_L1], 0, 1.5f);
        lvl[1] = clampf (p[O2_LEVEL] + modAcc[MD_L2], 0, 1.5f);
        lvl[2] = clampf (p[O3_LEVEL] + modAcc[MD_L3], 0, 1.5f);
        noiseLvl = clampf (p[NOISE_LVL] + modAcc[MD_NOISE], 0, 1.5f);
        ringLvl  = clampf (p[RING_LVL] + modAcc[MD_RING], 0, 1.5f);
        subLvl   = p[O1_SUB];
        fmAmt = clampf (p[FM_AMT] + modAcc[MD_FM], 0, 1); fmAmt *= fmAmt;
        pmAmt = clampf (p[PM_AMT] + modAcc[MD_PM], 0, 1);
        xmod  = clampf (p[XMOD_AMT] + modAcc[MD_XMOD], 0, 1);
        float md = p[MIX_DRIVE];
        mixGain = 0.6f + md * md * 5.0f;
        mixComp = 1.0f / std::sqrt (mixGain);
        shaper = clampf (p[SHP_AMT] + modAcc[MD_SHAPER], 0, 1);
        fold   = clampf (p[FOLD_AMT] + modAcc[MD_FOLD], 0, 1);
        foldSym = p[FOLD_SYM];
        dist = clampf (p[DIST_AMT] + modAcc[MD_DIST], 0, 1);

        // ---- filter ----
        float cutOct = std::log2 (std::max (20.0f, p[FLT_CUT]))
                     + fenv.value() * p[FLT_ENV] * 7.0f
                     + (curPitch - 60.0f) / 12.0f * p[FLT_KEY]
                     + (velocity - 0.6f) * p[FLT_VEL] * 2.5f
                     + lfoVal[0] * p[FLT_LFO] * p[FLT_LFO] * 3.0f
                     + modAcc[MD_CUTOFF] * 5.0f + ctx.cc74 * 4.0f
                     + analog * 0.05f * cutTol;
        float cutHz = fastExp2 (clampf (cutOct, 3.0f, 14.6f));
        float res = clampf (p[FLT_RES] + modAcc[MD_RES] + ctx.cc71, 0.0f, 1.0f);
        float fdrive = clampf (p[FLT_DRIVE] + modAcc[MD_FDRIVE], 0, 1);
        filter.set ((int) p[FLT_TYPE], (int) p[FLT_MODE], cutHz, res, fdrive, p[FLT_HPF]);

        // ---- VCA ----
        float velGain = 1.0f - p[AMP_VEL] * (1.0f - velocity);
        float g = p[AMP_LEVEL] * velGain * ctx.expression * clampf (1.0f + modAcc[MD_AMP], 0.0f, 2.0f) * ctx.voiceGain;
        ampInc = (g - ampG) / kCtrl;

        float pan = clampf (pan0 * p[AMP_SPREAD] + modAcc[MD_PAN], -1.0f, 1.0f);
        float th = (pan + 1.0f) * kPi * 0.25f;
        float tl = std::cos (th) * 1.41421f * 0.7071f, tr = std::sin (th) * 1.41421f * 0.7071f;
        panLInc = (tl - panL) / kCtrl; panRInc = (tr - panR) / kCtrl;
    }

    float modAcc[MD_NUM] {};
    float fadeLevel[3] { 1, 1, 1 };
    float fadeOnly (int i, float inc) { fadeLevel[i] = std::min (1.0f, fadeLevel[i] + inc); return fadeLevel[i]; }

public:
    void resetFades (const float* p)
    {
        for (int i = 0; i < 3; ++i) fadeLevel[i] = p[L1_DELAY + i * 6] > 0 ? 0.0f : 1.0f;
    }
};
} // namespace shem
