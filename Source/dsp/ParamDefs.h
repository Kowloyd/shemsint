// SHEMSINT – parameter table (single source of truth for DSP, GUI, presets)
// X(enumName, "id", "Label", min, max, default, skewCentre(0 = linear), type, "choices")
// type: 0 = continuous, 1 = integer (stepped), 2 = choice (stepped, named)
#pragma once

#define SHEM_PARAMS(X) \
    /* ---------------- OSC 1 : ASM-1 (Electronotes saw core) ---------------- */ \
    X(O1_SHAPE, "o1_shape", "Shape",   0, 5, 2, 0, 2, "Sine|Triangle|Saw|Square|Pulse|Wavetable") \
    X(O1_OCT,   "o1_oct",   "Octave", -3, 3, 0, 0, 1, "") \
    X(O1_SEMI,  "o1_semi",  "Semi",  -12,12, 0, 0, 1, "") \
    X(O1_FINE,  "o1_fine",  "Fine",  -100,100,0, 0, 0, "") \
    X(O1_PW,    "o1_pw",    "PW",   0.05f,0.95f,0.5f,0,0,"") \
    X(O1_WT,    "o1_wt",    "WT Pos",  0, 1, 0, 0, 0, "") \
    X(O1_LEVEL, "o1_level", "Level",   0, 1, 0.8f, 0, 0, "") \
    X(O1_SUB,   "o1_sub",   "Sub",     0, 1, 0, 0, 0, "") \
    /* ---------------- OSC 2 : CEM3340 (Digisound 80) ---------------- */ \
    X(O2_SHAPE, "o2_shape", "Shape",   0, 5, 2, 0, 2, "Sine|Triangle|Saw|Square|Pulse|Wavetable") \
    X(O2_OCT,   "o2_oct",   "Octave", -3, 3, 0, 0, 1, "") \
    X(O2_SEMI,  "o2_semi",  "Semi",  -12,12, 0, 0, 1, "") \
    X(O2_FINE,  "o2_fine",  "Fine",  -100,100,7, 0, 0, "") \
    X(O2_PW,    "o2_pw",    "PW",   0.05f,0.95f,0.5f,0,0,"") \
    X(O2_WT,    "o2_wt",    "WT Pos",  0, 1, 0, 0, 0, "") \
    X(O2_LEVEL, "o2_level", "Level",   0, 1, 0.0f, 0, 0, "") \
    X(O2_SYNC,  "o2_sync",  "Sync",    0, 2, 0, 0, 2, "Off|Hard|Soft") \
    /* ---------------- OSC 3 : Moog style (triangle core) ---------------- */ \
    X(O3_SHAPE, "o3_shape", "Shape",   0, 5, 2, 0, 2, "Triangle|Shark|Saw|Square|Wide Rect|Narrow Rect") \
    X(O3_OCT,   "o3_oct",   "Octave", -3, 3, -1, 0, 1, "") \
    X(O3_SEMI,  "o3_semi",  "Semi",  -12,12, 0, 0, 1, "") \
    X(O3_FINE,  "o3_fine",  "Fine",  -100,100,-5,0, 0, "") \
    X(O3_LEVEL, "o3_level", "Level",   0, 1, 0.0f, 0, 0, "") \
    X(O3_LOW,   "o3_low",   "Lo/Ctrl", 0, 1, 0, 0, 2, "Audio|LFO") \
    /* ---------------- Cross modulation section ---------------- */ \
    X(FM_AMT,   "fm_amt",   "FM 3>1",  0, 1, 0, 0, 0, "") \
    X(PM_AMT,   "pm_amt",   "PM 1>2",  0, 1, 0, 0, 0, "") \
    X(XMOD_AMT, "xmod_amt", "X-Mod",   0, 1, 0, 0, 0, "") \
    X(RING_LVL, "ring_lvl", "Ring",    0, 1, 0, 0, 0, "") \
    /* ---------------- Noise + MFOS mixer ---------------- */ \
    X(NOISE_COL,"noise_col","Color",   0, 3, 0, 0, 2, "White|Pink|Brown|Digital") \
    X(NOISE_LVL,"noise_lvl","Noise",   0, 1, 0, 0, 0, "") \
    X(MIX_DRIVE,"mix_drive","Mix Gain",0, 1, 0.2f, 0, 0, "") \
    /* ---------------- Shaping ---------------- */ \
    X(SHP_AMT,  "shp_amt",  "Shaper",  0, 1, 0, 0, 0, "") \
    X(FOLD_AMT, "fold_amt", "Folder",  0, 1, 0, 0, 0, "") \
    X(FOLD_SYM, "fold_sym", "Symmetry",-1,1, 0, 0, 0, "") \
    X(DIST_AMT, "dist_amt", "Saturate",0, 1, 0, 0, 0, "") \
    /* ---------------- VCF ---------------- */ \
    X(FLT_TYPE, "flt_type", "Type",    0, 4, 0, 0, 2, "Steiner|ASM-1 SVF|Ladder|Comb|Formant") \
    X(FLT_MODE, "flt_mode", "Mode",    0, 3, 0, 0, 2, "LP|BP|HP|Notch") \
    X(FLT_CUT,  "flt_cut",  "Cutoff",  20, 20000, 2500, 1000, 0, "") \
    X(FLT_RES,  "flt_res",  "Reso",    0, 1, 0.2f, 0, 0, "") \
    X(FLT_ENV,  "flt_env",  "Env Amt", -1, 1, 0.3f, 0, 0, "") \
    X(FLT_KEY,  "flt_key",  "Key Trk", 0, 1, 0.5f, 0, 0, "") \
    X(FLT_VEL,  "flt_vel",  "Vel",     0, 1, 0.2f, 0, 0, "") \
    X(FLT_DRIVE,"flt_drive","Drive",   0, 1, 0.3f, 0, 0, "") \
    X(FLT_LFO,  "flt_lfo",  "LFO1",    0, 1, 0, 0, 0, "") \
    X(FLT_HPF,  "flt_hpf",  "HPF",     0, 1, 0, 0, 0, "") \
    /* ---------------- VCA ---------------- */ \
    X(AMP_LEVEL,"amp_level","Level",   0, 1, 0.7f, 0, 0, "") \
    X(AMP_VEL,  "amp_vel",  "Velocity",0, 1, 0.5f, 0, 0, "") \
    X(AMP_SPREAD,"amp_spread","Stereo",0, 1, 0.3f, 0, 0, "") \
    X(AMP_MODE, "amp_mode", "VCA",     0, 1, 0, 0, 2, "Env|Gate") \
    /* ---------------- Envelopes ---------------- */ \
    X(AE_A, "ae_a", "Attack",  0.001f, 10, 0.005f, 0.4f, 0, "") \
    X(AE_D, "ae_d", "Decay",   0.001f, 10, 0.4f,   0.6f, 0, "") \
    X(AE_S, "ae_s", "Sustain", 0, 1, 0.8f, 0, 0, "") \
    X(AE_R, "ae_r", "Release", 0.001f, 10, 0.3f,   0.6f, 0, "") \
    X(FE_A, "fe_a", "Attack",  0.001f, 10, 0.005f, 0.4f, 0, "") \
    X(FE_D, "fe_d", "Decay",   0.001f, 10, 0.5f,   0.6f, 0, "") \
    X(FE_S, "fe_s", "Sustain", 0, 1, 0.3f, 0, 0, "") \
    X(FE_R, "fe_r", "Release", 0.001f, 10, 0.4f,   0.6f, 0, "") \
    X(ME_DLY,"me_dly","Delay", 0, 5, 0, 0.5f, 0, "") \
    X(ME_A, "me_a", "Attack",  0.001f, 10, 0.2f,   0.4f, 0, "") \
    X(ME_H, "me_h", "Hold",    0, 5, 0, 0.5f, 0, "") \
    X(ME_D, "me_d", "Decay",   0.001f, 10, 0.5f,   0.6f, 0, "") \
    X(ME_S, "me_s", "Sustain", 0, 1, 0.0f, 0, 0, "") \
    X(ME_R, "me_r", "Release", 0.001f, 10, 0.5f,   0.6f, 0, "") \
    X(ME_LOOP,"me_loop","Loop",0, 1, 0, 0, 2, "Off|On") \
    /* ---------------- LFOs ---------------- */ \
    X(L1_SHAPE,"l1_shape","Shape",0,5,0,0,2,"Sine|Triangle|Square|Saw|Random|S&H") \
    X(L1_RATE, "l1_rate", "Rate", 0.01f,50,4,2,0,"") \
    X(L1_SYNC, "l1_sync", "Sync", 0,1,0,0,2,"Free|Tempo") \
    X(L1_DIV,  "l1_div",  "Div",  0,11,6,0,2,"4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32") \
    X(L1_MODE, "l1_mode", "Mode", 0,2,0,0,2,"Free|Retrig|1-Shot") \
    X(L1_DELAY,"l1_delay","Delay",0,5,0,0.5f,0,"") \
    X(L2_SHAPE,"l2_shape","Shape",0,5,1,0,2,"Sine|Triangle|Square|Saw|Random|S&H") \
    X(L2_RATE, "l2_rate", "Rate", 0.01f,50,0.6f,2,0,"") \
    X(L2_SYNC, "l2_sync", "Sync", 0,1,0,0,2,"Free|Tempo") \
    X(L2_DIV,  "l2_div",  "Div",  0,11,5,0,2,"4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32") \
    X(L2_MODE, "l2_mode", "Mode", 0,2,0,0,2,"Free|Retrig|1-Shot") \
    X(L2_DELAY,"l2_delay","Delay",0,5,0,0.5f,0,"") \
    X(L3_SHAPE,"l3_shape","Shape",0,5,5,0,2,"Sine|Triangle|Square|Saw|Random|S&H") \
    X(L3_RATE, "l3_rate", "Rate", 0.01f,50,6,2,0,"") \
    X(L3_SYNC, "l3_sync", "Sync", 0,1,1,0,2,"Free|Tempo") \
    X(L3_DIV,  "l3_div",  "Div",  0,11,9,0,2,"4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32") \
    X(L3_MODE, "l3_mode", "Mode", 0,2,0,0,2,"Free|Retrig|1-Shot") \
    X(L3_DELAY,"l3_delay","Delay",0,5,0,0.5f,0,"") \
    /* quick Juno-style routings */ \
    X(VIB_AMT, "vib_amt", "Vibrato", 0,1,0,0,0,"") \
    X(PWM_AMT, "pwm_amt", "PWM L2",  0,1,0,0,0,"") \
    /* ---------------- Modulation matrix (8 slots) ---------------- */ \
    X(M1_SRC,"m1_src","Src 1",0,15,0,0,2,MOD_SRC_LIST) X(M1_DST,"m1_dst","Dst 1",0,27,0,0,2,MOD_DST_LIST) X(M1_AMT,"m1_amt","Amt 1",-1,1,0,0,0,"") \
    X(M2_SRC,"m2_src","Src 2",0,15,0,0,2,MOD_SRC_LIST) X(M2_DST,"m2_dst","Dst 2",0,27,0,0,2,MOD_DST_LIST) X(M2_AMT,"m2_amt","Amt 2",-1,1,0,0,0,"") \
    X(M3_SRC,"m3_src","Src 3",0,15,0,0,2,MOD_SRC_LIST) X(M3_DST,"m3_dst","Dst 3",0,27,0,0,2,MOD_DST_LIST) X(M3_AMT,"m3_amt","Amt 3",-1,1,0,0,0,"") \
    X(M4_SRC,"m4_src","Src 4",0,15,0,0,2,MOD_SRC_LIST) X(M4_DST,"m4_dst","Dst 4",0,27,0,0,2,MOD_DST_LIST) X(M4_AMT,"m4_amt","Amt 4",-1,1,0,0,0,"") \
    X(M5_SRC,"m5_src","Src 5",0,15,0,0,2,MOD_SRC_LIST) X(M5_DST,"m5_dst","Dst 5",0,27,0,0,2,MOD_DST_LIST) X(M5_AMT,"m5_amt","Amt 5",-1,1,0,0,0,"") \
    X(M6_SRC,"m6_src","Src 6",0,15,0,0,2,MOD_SRC_LIST) X(M6_DST,"m6_dst","Dst 6",0,27,0,0,2,MOD_DST_LIST) X(M6_AMT,"m6_amt","Amt 6",-1,1,0,0,0,"") \
    X(M7_SRC,"m7_src","Src 7",0,15,0,0,2,MOD_SRC_LIST) X(M7_DST,"m7_dst","Dst 7",0,27,0,0,2,MOD_DST_LIST) X(M7_AMT,"m7_amt","Amt 7",-1,1,0,0,0,"") \
    X(M8_SRC,"m8_src","Src 8",0,15,0,0,2,MOD_SRC_LIST) X(M8_DST,"m8_dst","Dst 8",0,27,0,0,2,MOD_DST_LIST) X(M8_AMT,"m8_amt","Amt 8",-1,1,0,0,0,"") \
    /* ---------------- Arpeggiator (Juno-60 style +) ---------------- */ \
    X(ARP_ON,   "arp_on",   "Arp",    0,1,0,0,2,"Off|On") \
    X(ARP_MODE, "arp_mode", "Mode",   0,9,0,0,2,"Up|Down|Up&Down|Up+Down|Down&Up|Random|Played|Converge|Diverge|Chord") \
    X(ARP_OCT,  "arp_oct",  "Range",  1,4,1,0,1,"") \
    X(ARP_RATE, "arp_rate", "Rate",   0,11,9,0,2,"4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32") \
    X(ARP_GATE, "arp_gate", "Gate",   0.05f,1,0.5f,0,0,"") \
    X(ARP_SWING,"arp_swing","Swing",  0,0.75f,0,0,0,"") \
    X(ARP_LATCH,"arp_latch","Hold",   0,1,0,0,2,"Off|On") \
    /* ---------------- Voice ---------------- */ \
    X(V_MODE,   "v_mode",   "Voicing",0,3,0,0,2,"Poly|Mono|Legato|Unison") \
    X(V_POLY,   "v_poly",   "Voices", 1,8,8,0,1,"") \
    X(V_GLIDE,  "v_glide",  "Glide",  0,5,0,0.3f,0,"") \
    X(V_GLMODE, "v_glmode", "Gl.Curve",0,1,0,0,2,"Exp|Lin") \
    X(V_UNIDET, "v_unidet", "Detune", 0,1,0.25f,0,0,"") \
    X(V_ANALOG, "v_analog", "Analog", 0,1,0.35f,0,0,"") \
    X(V_BEND,   "v_bend",   "Bend",   0,24,2,0,1,"") \
    /* ---------------- AX84 P1 tube amp ---------------- */ \
    X(TB_ON,    "tb_on",    "Tube",   0,1,1,0,2,"Off|On") \
    X(TB_GAIN,  "tb_gain",  "Gain",   0,1,0.25f,0,0,"") \
    X(TB_BASS,  "tb_bass",  "Bass",   0,1,0.5f,0,0,"") \
    X(TB_MID,   "tb_mid",   "Middle", 0,1,0.5f,0,0,"") \
    X(TB_TREBLE,"tb_treble","Treble", 0,1,0.5f,0,0,"") \
    X(TB_SAG,   "tb_sag",   "Sag",    0,1,0.3f,0,0,"") \
    X(TB_MASTER,"tb_master","Master", 0,1,0.6f,0,0,"") \
    X(TB_MIX,   "tb_mix",   "Mix",    0,1,1,0,0,"") \
    /* ---------------- Chorus (Juno BBD) + master ---------------- */ \
    X(CH_MODE,  "ch_mode",  "Chorus", 0,3,0,0,2,"Off|I|II|I+II") \
    X(CH_MIX,   "ch_mix",   "Ch.Mix", 0,1,0.5f,0,0,"") \
    X(MST_TUNE, "mst_tune", "Tune",  -100,100,0,0,0,"") \
    X(MST_VOL,  "mst_vol",  "Master", 0,2.0f,1.0f,0.5f,0,"") \
    /* ---------------- Output / MIDI (right-hand module) ---------------- */ \
    X(PATCH_LVL,"patch_lvl","Patch Lvl",0,4.0f,1.0f,1.0f,0,"") \
    X(MIDI_CH,  "midi_ch",  "MIDI Ch", 0,16,0,0,2,"Omni|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16") \
    X(MIDI_OUT, "midi_out", "MIDI Out",0,2,2,0,2,"Off|Arp|Thru+Arp")

#define MOD_SRC_LIST "Off|LFO 1|LFO 2|LFO 3|Amp Env|Filt Env|Mod Env|Velocity|Mod Wheel|Aftertouch|Pitch Bend|Key Track|Note Rnd|Osc 3|Breath|Expression"
#define MOD_DST_LIST "Off|Pitch All|Osc1 Pitch|Osc2 Pitch|Osc3 Pitch|PW 1|PW 2|WT 1|WT 2|Osc1 Lvl|Osc2 Lvl|Osc3 Lvl|Noise Lvl|Ring Lvl|FM Amt|PM Amt|X-Mod|Shaper|Folder|Cutoff|Reso|Flt Drive|Saturate|Amp|Pan|LFO1 Rate|LFO2 Rate|Glide"

namespace shem
{
enum ParamId
{
#define SHEM_ENUM(e, id, name, mn, mx, df, sk, ty, ch) e,
    SHEM_PARAMS(SHEM_ENUM)
#undef SHEM_ENUM
    NUM_PARAMS
};

struct ParamDef
{
    const char* id; const char* name;
    float min, max, def, skewCentre; int type; const char* choices;
};

inline const ParamDef* paramDefs()
{
    static const ParamDef defs[] = {
#define SHEM_DEF(e, id, name, mn, mx, df, sk, ty, ch) { id, name, (float)(mn), (float)(mx), (float)(df), (float)(sk), ty, ch },
        SHEM_PARAMS(SHEM_DEF)
#undef SHEM_DEF
    };
    return defs;
}

enum ModSrc { MS_OFF, MS_LFO1, MS_LFO2, MS_LFO3, MS_AENV, MS_FENV, MS_MENV, MS_VEL, MS_MODWHEEL,
              MS_AT, MS_BEND, MS_KEY, MS_RND, MS_OSC3, MS_BREATH, MS_EXPR, MS_NUM };
enum ModDst { MD_OFF, MD_PITCH, MD_P1, MD_P2, MD_P3, MD_PW1, MD_PW2, MD_WT1, MD_WT2, MD_L1, MD_L2, MD_L3,
              MD_NOISE, MD_RING, MD_FM, MD_PM, MD_XMOD, MD_SHAPER, MD_FOLD, MD_CUTOFF, MD_RES, MD_FDRIVE,
              MD_DIST, MD_AMP, MD_PAN, MD_L1RATE, MD_L2RATE, MD_GLIDE, MD_NUM };
} // namespace shem
