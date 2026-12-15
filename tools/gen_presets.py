#!/usr/bin/env python3
"""Generates Source/Presets.cpp – 100 SHEMSINT factory presets.
Each preset = parameter defaults + overrides (ids from ParamDefs.h)."""
import os

P = []  # (name, category, dict)

def add(name, cat, **kw):
    P.append((name, cat, kw))

def mm(slot, src, dst, amt):
    return {f"m{slot}_src": src, f"m{slot}_dst": dst, f"m{slot}_amt": amt}

def merge(*ds, **kw):
    r = {}
    for d in ds: r.update(d)
    r.update(kw)
    return r

# shorthand constants
SINE, TRI, SAW, SQR, PULSE, WT = 0, 1, 2, 3, 4, 5
M_TRI, M_SHARK, M_SAW, M_SQR, M_WIDE, M_NARROW = 0, 1, 2, 3, 4, 5
STEINER, SVF, LADDER, COMB, FORMANT = 0, 1, 2, 3, 4
LP, BP, HP, NOTCH = 0, 1, 2, 3
POLY, MONO, LEGATO, UNISON = 0, 1, 2, 3
S_LFO1, S_LFO2, S_LFO3, S_AENV, S_FENV, S_MENV, S_VEL, S_MW, S_AT, S_BEND, S_KEY, S_RND, S_OSC3 = range(1, 14)
D_PITCH, D_P1, D_P2, D_P3, D_PW1, D_PW2, D_WT1, D_WT2, D_L1, D_L2, D_L3, D_NOISE, D_RING, D_FM, D_PM, D_XMOD, \
    D_SHAPER, D_FOLD, D_CUT, D_RES, D_FDRIVE, D_SAT, D_AMP, D_PAN, D_L1RATE, D_L2RATE, D_GLIDE = range(1, 28)

def env(prefix, a, d, s, r):
    return {f"{prefix}_a": a, f"{prefix}_d": d, f"{prefix}_s": s, f"{prefix}_r": r}

# ============================================================== BASS (14)
add("Steiner Sub", "Bass", o1_shape=SAW, o1_sub=0.6, o3_level=0.5, o3_shape=M_SQR, o3_oct=-1, v_mode=MONO,
    flt_type=STEINER, flt_cut=180, flt_res=0.35, flt_env=0.45, **env("fe", .002, .25, .1, .2), **env("ae", .002, .5, .8, .12), tb_gain=.35)
add("Moog Ladder Bass", "Bass", o1_level=.7, o2_level=.6, o2_fine=-6, o3_level=.7, o3_shape=M_SAW, o3_oct=-1, v_mode=MONO,
    flt_type=LADDER, flt_cut=140, flt_res=.45, flt_env=.5, flt_drive=.55, **env("fe", .001, .35, .05, .2), **env("ae", .001, .6, .9, .1))
add("ASM Acid", "Bass", o1_shape=SAW, v_mode=LEGATO, v_glide=.08, flt_type=SVF, flt_cut=320, flt_res=.82, flt_env=.6,
    flt_drive=.7, dist_amt=.35, **env("fe", .001, .18, 0, .1), **env("ae", .001, .3, .7, .05), tb_gain=.55)
add("Rubber Pulse", "Bass", o1_shape=PULSE, o1_pw=.22, o1_sub=.5, v_mode=MONO, flt_type=SVF, flt_cut=260, flt_res=.25,
    flt_env=.4, **env("fe", .003, .3, .2, .2), **merge(mm(1, S_FENV, D_PW1, .4)), pwm_amt=.15)
add("3340 Sync Bass", "Bass", o1_shape=SAW, o1_level=.0, o2_shape=SAW, o2_level=.9, o2_sync=1, o2_oct=1, o3_level=.6, o3_oct=-1,
    v_mode=MONO, flt_type=LADDER, flt_cut=400, flt_res=.2, flt_env=.35, **merge(mm(1, S_FENV, D_P2, .5)), **env("fe", .002, .3, .1, .2))
add("Fat Unison Bass", "Bass", o1_shape=SAW, o2_level=.8, o2_fine=-9, v_mode=UNISON, v_poly=4, v_unidet=.35, flt_type=LADDER,
    flt_cut=220, flt_res=.3, flt_env=.45, **env("fe", .002, .4, .15, .25), tb_gain=.45, amp_level=.6)
add("Sine Sub 808", "Bass", o1_shape=SINE, o1_level=1, v_mode=MONO, flt_type=SVF, flt_cut=1200, flt_res=0, flt_env=0,
    **env("ae", .001, 1.6, 0, .4), **merge(mm(1, S_FENV, D_PITCH, .25)), **env("fe", .001, .06, 0, .05), tb_gain=.6, tb_bass=.65)
add("Folded Growl", "Bass", o1_shape=TRI, o1_level=.9, fold_amt=.45, v_mode=MONO, flt_type=STEINER, flt_cut=600, flt_res=.4,
    flt_env=.25, **merge(mm(1, S_LFO1, D_FOLD, .35)), l1_sync=1, l1_div=7, l1_rate=2, tb_gain=.4)
add("Reese Drift", "Bass", o1_shape=SAW, o2_level=.9, o2_fine=-22, v_mode=MONO, v_analog=.8, flt_type=LADDER, flt_cut=480,
    flt_res=.15, flt_env=.1, ch_mode=1, ch_mix=.3, **env("ae", .01, .5, 1, .3))
add("Pluck Bass Juno", "Bass", o1_shape=PULSE, o1_pw=.35, o1_sub=.7, flt_type=SVF, flt_cut=200, flt_res=.2, flt_env=.55,
    **env("fe", .001, .22, 0, .15), **env("ae", .001, .35, .0, .2), ch_mode=1, ch_mix=.4, v_mode=MONO)
add("Digital Noise Bass", "Bass", o1_shape=SQR, noise_col=3, noise_lvl=.25, v_mode=MONO, flt_type=STEINER, flt_cut=300,
    flt_res=.3, flt_env=.5, **env("fe", .001, .2, .05, .1), **env("ae", .001, .4, .6, .1))
add("Wobble Ladder", "Bass", o1_shape=SAW, o3_level=.6, o3_oct=-1, o3_shape=M_SQR, v_mode=MONO, flt_type=LADDER, flt_cut=150,
    flt_res=.55, flt_env=.1, l1_sync=1, l1_div=7, l1_shape=0, flt_lfo=.75, tb_gain=.5)
add("Ring Metal Bass", "Bass", o1_shape=SQR, o2_shape=SAW, o2_semi=7, o2_level=.0, ring_lvl=.6, v_mode=MONO, flt_type=SVF,
    flt_cut=900, flt_res=.2, flt_env=.3, **env("fe", .001, .3, .1, .1))
add("Tube Pick Bass", "Bass", o1_shape=SAW, o1_sub=.4, o3_level=.5, o3_shape=M_SHARK, o3_oct=-1, v_mode=MONO, flt_type=LADDER,
    flt_cut=350, flt_res=.1, flt_env=.35, flt_vel=.6, tb_gain=.65, tb_bass=.6, tb_mid=.6, tb_sag=.6, **env("fe", .001, .25, .2, .2))

# ============================================================== LEAD (14)
add("Minimoog Lead", "Lead", o1_level=.8, o2_level=.7, o2_fine=6, o3_level=.7, o3_shape=M_SAW, o3_oct=0, o3_fine=-4, v_mode=LEGATO,
    v_glide=.06, flt_type=LADDER, flt_cut=900, flt_res=.35, flt_env=.35, flt_drive=.6, **env("fe", .01, .5, .4, .3), vib_amt=.0,
    **merge(mm(1, S_MW, D_CUT, .4), mm(2, S_AT, D_PITCH, .02)), tb_gain=.35)
add("Steiner Scream", "Lead", o1_shape=SAW, o2_level=.6, o2_shape=PULSE, o2_pw=.3, v_mode=LEGATO, v_glide=.05, flt_type=STEINER,
    flt_cut=1400, flt_res=.78, flt_env=.3, flt_drive=.6, **env("fe", .01, .6, .5, .3), tb_gain=.5, **merge(mm(1, S_MW, D_CUT, .5)))
add("Sync Lead 3340", "Lead", o1_level=.0, o2_shape=SAW, o2_level=.9, o2_sync=1, o2_oct=1, v_mode=LEGATO, v_glide=.04,
    flt_type=SVF, flt_cut=4000, flt_res=.15, **merge(mm(1, S_MENV, D_P2, .55), mm(2, S_MW, D_P2, .3)), me_a=.001, me_d=.9, me_s=.0, me_r=.4, tb_gain=.3)
add("Square Hollow", "Lead", o1_shape=SQR, o2_shape=SQR, o2_oct=1, o2_level=.3, v_mode=LEGATO, flt_type=SVF, flt_cut=2200,
    flt_res=.25, flt_env=.15, vib_amt=.35, l1_rate=5.5, l1_delay=.6)
add("Fold Lead", "Lead", o1_shape=SINE, o1_level=.9, fold_amt=.5, fold_sym=.2, v_mode=LEGATO, flt_type=SVF, flt_cut=5000,
    flt_res=.1, **merge(mm(1, S_FENV, D_FOLD, .4), mm(2, S_MW, D_FOLD, .4)), **env("fe", .02, .8, .3, .4), vib_amt=.3, l1_rate=5)
add("FM Bite", "Lead", o1_shape=SINE, o3_level=.0, o3_shape=M_TRI, o3_oct=1, fm_amt=.45, v_mode=LEGATO, flt_type=SVF,
    flt_cut=6000, **merge(mm(1, S_FENV, D_FM, .4)), **env("fe", .001, .4, .2, .3))
add("Unison Saw Lead", "Lead", o1_shape=SAW, o2_level=.7, o2_fine=-8, v_mode=UNISON, v_poly=6, v_unidet=.4, flt_type=LADDER,
    flt_cut=2500, flt_res=.2, flt_env=.2, ch_mode=2, ch_mix=.3, amp_level=.55, tb_gain=.35)
add("Shark Tooth Solo", "Lead", o1_level=0, o3_level=.9, o3_shape=M_SHARK, o3_oct=0, o2_level=.5, o2_shape=TRI, v_mode=LEGATO,
    v_glide=.1, flt_type=LADDER, flt_cut=1600, flt_res=.25, flt_env=.25, vib_amt=.3, l1_delay=.8, l1_rate=5.2)
add("Tube Overdrive Lead", "Lead", o1_shape=SAW, o2_shape=SQR, o2_level=.5, o2_oct=-1, v_mode=LEGATO, flt_type=STEINER,
    flt_cut=2500, flt_res=.3, tb_gain=.85, tb_master=.75, tb_mid=.7, tb_sag=.6, amp_level=.5)
add("Formant Voice Lead", "Lead", o1_shape=SAW, o2_level=.5, o2_fine=5, v_mode=LEGATO, flt_type=FORMANT, flt_cut=300, flt_res=.5,
    **merge(mm(1, S_LFO2, D_CUT, .25), mm(2, S_MW, D_CUT, .5)), l2_rate=.4, vib_amt=.3, l1_delay=.5, l1_rate=5)
add("X-Mod Chaos Lead", "Lead", o1_shape=TRI, o2_shape=SQR, o2_semi=5, o2_level=.5, xmod_amt=.35, v_mode=LEGATO, flt_type=SVF,
    flt_cut=3000, flt_res=.3, **merge(mm(1, S_MW, D_XMOD, .5)))
add("Pulse Width Solo", "Lead", o1_shape=PULSE, o1_pw=.5, pwm_amt=.7, l2_rate=3, v_mode=LEGATO, v_glide=.03, flt_type=SVF,
    flt_cut=2800, flt_res=.2, flt_env=.15)
add("Chiptune Lead", "Lead", o1_shape=PULSE, o1_pw=.125, amp_level=1.0, v_mode=MONO, tb_on=0, flt_type=SVF, flt_cut=12000, flt_res=0, flt_env=0,
    flt_key=0, vib_amt=.35, l1_rate=6, l1_delay=.3, **env("ae", .001, .2, .7, .05))
add("Wavetable Lead", "Lead", o1_shape=WT, o1_wt=.42, o2_shape=WT, o2_wt=.6, o2_level=.5, o2_fine=8, v_mode=LEGATO,
    flt_type=SVF, flt_cut=4500, flt_res=.15, **merge(mm(1, S_MW, D_WT1, .5), mm(2, S_LFO2, D_WT2, .3)), l2_rate=.3)

# ============================================================== PAD (14)
PADENV = env("ae", 1.2, 1.5, .85, 2.5)
add("Juno Strings Pad", "Pad", o1_shape=SAW, o1_sub=.25, o2_level=.0, flt_type=SVF, flt_cut=1800, flt_res=.1, flt_env=.1,
    ch_mode=2, ch_mix=.6, pwm_amt=.0, **PADENV, **env("fe", 1.0, 2, .6, 2), amp_spread=.6)
add("Warm Analog Pad", "Pad", o1_shape=SAW, o2_level=.7, o2_fine=-7, o3_level=.4, o3_shape=M_TRI, o3_oct=-1, flt_type=LADDER,
    flt_cut=900, flt_res=.15, flt_env=.25, v_analog=.6, **PADENV, **env("fe", 1.5, 3, .5, 2.5), ch_mode=1, ch_mix=.4)
add("PWM Choir Pad", "Pad", o1_shape=PULSE, o2_shape=PULSE, o2_level=.7, o2_fine=8, pwm_amt=.6, l2_rate=.45, flt_type=SVF,
    flt_cut=2200, flt_res=.1, **PADENV, ch_mode=3, ch_mix=.35)
add("Glass Additive Pad", "Pad", o1_shape=WT, o1_wt=.72, o2_shape=WT, o2_wt=.15, o2_level=.6, o2_oct=1, flt_type=SVF,
    flt_cut=6000, flt_res=.05, **merge(mm(1, S_LFO2, D_WT1, .2)), l2_rate=.15, **PADENV, ch_mode=1, ch_mix=.5)
add("Steiner Sweep Pad", "Pad", o1_shape=SAW, o2_level=.8, o2_fine=-10, flt_type=STEINER, flt_cut=400, flt_res=.55,
    **merge(mm(1, S_LFO2, D_CUT, .35)), l2_rate=.08, l2_shape=0, **PADENV, ch_mode=2, ch_mix=.5)
add("Dark Brown Noise Pad", "Pad", o1_shape=TRI, o1_level=.6, noise_col=2, noise_lvl=.5, flt_type=LADDER, flt_cut=500,
    flt_res=.35, **merge(mm(1, S_LFO2, D_CUT, .3)), l2_rate=.07, **env("ae", 2.5, 2, .9, 4))
add("Vowel Pad", "Pad", o1_shape=SAW, o2_level=.6, o2_fine=-6, flt_type=FORMANT, flt_cut=180, flt_res=.4, flt_mode=BP,
    **merge(mm(1, S_LFO2, D_CUT, .5)), l2_rate=.12, l2_shape=4, **PADENV, ch_mode=1, ch_mix=.5)
add("Evolving Wavetable", "Pad", o1_shape=WT, o1_wt=0, o2_shape=WT, o2_wt=1, o2_level=.6, o2_fine=7, flt_type=SVF, flt_cut=3500,
    **merge(mm(1, S_MENV, D_WT1, .9), mm(2, S_LFO2, D_WT2, -.4)), **env("me", 4, 4, .8, 3), l2_rate=.1, **PADENV)
add("Comb Shimmer Pad", "Pad", o1_shape=SAW, o1_level=.6, noise_lvl=.2, flt_type=COMB, flt_cut=440, flt_res=.75, flt_key=1,
    **PADENV, ch_mode=2, ch_mix=.5)
add("Unison Supersaw Pad", "Pad", o1_shape=SAW, o2_level=.7, o2_fine=-12, v_mode=UNISON, v_poly=8, v_unidet=.6, flt_type=SVF,
    flt_cut=3000, flt_res=.1, **PADENV, amp_level=.45, amp_spread=1)
add("Moog Swell", "Pad", o1_level=.6, o2_level=.6, o2_fine=5, o3_level=.6, o3_shape=M_SHARK, flt_type=LADDER, flt_cut=300,
    flt_res=.25, flt_env=.45, **env("fe", 3, 3, .6, 3), **env("ae", 2, 2, .9, 3))
add("Looping Pulse Pad", "Pad", o1_shape=SAW, o2_shape=TRI, o2_level=.5, flt_type=SVF, flt_cut=700, flt_res=.35,
    **merge(mm(1, S_MENV, D_CUT, .45)), me_loop=1, me_a=.4, me_d=.6, me_s=0, **PADENV)
add("Ice Bell Pad", "Pad", o1_shape=SINE, o2_shape=SINE, o2_semi=7, o2_oct=1, o2_level=.5, ring_lvl=.3, flt_type=SVF,
    flt_cut=8000, **env("ae", .8, 3, .5, 3), ch_mode=1, ch_mix=.6)
add("Tape Choir", "Pad", o1_shape=WT, o1_wt=.57, o2_shape=WT, o2_wt=.57, o2_fine=-9, o2_level=.8, flt_type=FORMANT, flt_cut=120,
    flt_res=.3, vib_amt=.2, l1_rate=4.5, v_analog=.9, **PADENV, ch_mode=2, ch_mix=.4)

# ============================================================== KEYS / POLY (12)
add("Juno Poly Brass Keys", "Keys", o1_shape=SAW, o1_sub=.3, flt_type=SVF, flt_cut=700, flt_res=.15, flt_env=.45,
    **env("fe", .02, .6, .3, .4), **env("ae", .01, .8, .7, .4), ch_mode=1, ch_mix=.5)
add("Analog E-Piano", "Keys", o1_shape=TRI, o2_shape=SINE, o2_oct=1, o2_level=.4, flt_type=SVF, flt_cut=1800, flt_env=.25,
    flt_vel=.7, amp_vel=.8, **env("fe", .001, 1, .1, .5), **env("ae", .001, 2.5, .0, .5), ch_mode=1, ch_mix=.4, tb_gain=.4)
add("Organ Drawbar", "Keys", o1_shape=WT, o1_wt=.143, o2_shape=WT, o2_wt=.143, o2_oct=1, o2_level=.4, flt_type=SVF,
    flt_cut=9000, flt_env=0, amp_mode=1, tb_gain=.55, ch_mode=3, ch_mix=.5)
add("Clav Pulse", "Keys", o1_shape=PULSE, o1_pw=.15, flt_type=SVF, flt_mode=BP, flt_cut=1200, flt_res=.3, flt_env=.4,
    flt_vel=.6, **env("fe", .001, .2, .1, .1), **env("ae", .001, .5, .2, .1), tb_gain=.5)
add("Poly Sync Keys", "Keys", o1_level=.0, o2_shape=SAW, o2_level=.8, o2_sync=1, o2_oct=1, flt_type=SVF, flt_cut=3000,
    **merge(mm(1, S_FENV, D_P2, .35)), **env("fe", .001, .5, 0, .3), **env("ae", .001, .9, .5, .3))
add("Hollow Clarinet", "Keys", o1_shape=WT, o1_wt=.286, flt_type=SVF, flt_cut=2500, flt_res=.1, **env("ae", .05, .5, .8, .3),
    vib_amt=.25, l1_delay=.5, l1_rate=5)
add("Velvet Keys", "Keys", o1_shape=SAW, o2_shape=PULSE, o2_level=.5, flt_type=LADDER, flt_cut=600, flt_env=.35, flt_vel=.8,
    amp_vel=.7, **env("fe", .005, .9, .25, .6), **env("ae", .003, 1.4, .4, .6), ch_mode=1, ch_mix=.45)
add("Bell Ring Keys", "Keys", o1_shape=SINE, o2_shape=SINE, o2_semi=-5, o2_oct=2, o2_level=0, ring_lvl=.7, o1_level=.5,
    flt_type=SVF, flt_cut=9000, **env("ae", .001, 2.5, 0, 1.5))
add("Steiner Stab", "Keys", o1_shape=SAW, o2_level=.7, o2_semi=7, flt_type=STEINER, flt_cut=500, flt_res=.5, flt_env=.5,
    **env("fe", .001, .25, 0, .2), **env("ae", .001, .35, 0, .25), ch_mode=2, ch_mix=.4)
add("Wurly Tube", "Keys", o1_shape=TRI, o1_level=.9, shp_amt=.35, flt_type=SVF, flt_cut=2500, flt_vel=.6, amp_vel=.8,
    **env("ae", .001, 1.8, .2, .4), tb_gain=.6, tb_mid=.65, l2_rate=5, **merge(mm(1, S_LFO2, D_AMP, .12)))
add("Harpsi Pulse", "Keys", o1_shape=PULSE, o1_pw=.1, o2_shape=SAW, o2_oct=1, o2_level=.4, flt_type=SVF, flt_mode=HP,
    flt_cut=300, **env("ae", .001, .9, 0, .4), tb_on=0)
add("Gate Organ Perc", "Keys", o1_shape=SQR, o2_shape=SQR, o2_semi=7, o2_oct=1, o2_level=.4, o3_level=.4, o3_shape=M_TRI, o3_oct=1,
    amp_mode=1, flt_type=SVF, flt_cut=4000, flt_env=.2, **env("fe", .001, .15, 0, .1), tb_gain=.5, ch_mode=3, ch_mix=.4)

# ============================================================== PLUCK (10)
PL = env("ae", .001, .45, 0, .3)
add("Juno Pluck", "Pluck", o1_shape=PULSE, o1_pw=.3, flt_type=SVF, flt_cut=400, flt_res=.25, flt_env=.6, **env("fe", .001, .25, 0, .2),
    **PL, ch_mode=1, ch_mix=.5)
add("Comb Harp", "Pluck", o1_shape=SAW, o1_level=.3, noise_lvl=.6, flt_type=COMB, flt_cut=440, flt_res=.9, flt_key=1,
    **env("ae", .001, 1.5, 0, 1), amp_level=.6)
add("Ladder Blip", "Pluck", o1_shape=SAW, o3_level=.5, o3_shape=M_SQR, flt_type=LADDER, flt_cut=250, flt_res=.55, flt_env=.65,
    **env("fe", .001, .15, 0, .1), **env("ae", .001, .3, 0, .2))
add("Glass Pluck", "Pluck", o1_shape=WT, o1_wt=.72, flt_type=SVF, flt_cut=1500, flt_env=.5, **env("fe", .001, .4, 0, .3),
    **env("ae", .001, .8, 0, .6), ch_mode=2, ch_mix=.4)
add("Fold Pluck", "Pluck", o1_shape=SINE, fold_amt=.0, **merge(mm(1, S_FENV, D_FOLD, .7)), flt_type=SVF, flt_cut=6000,
    **env("fe", .001, .3, 0, .2), **PL)
add("Steiner Pick", "Pluck", o1_shape=SQR, flt_type=STEINER, flt_mode=BP, flt_cut=600, flt_res=.6, flt_env=.5,
    **env("fe", .001, .2, 0, .1), **PL)
add("Koto FM", "Pluck", o1_shape=SINE, o3_shape=M_TRI, o3_oct=1, o3_semi=7, fm_amt=.0, **merge(mm(1, S_FENV, D_FM, .55)),
    flt_type=SVF, flt_cut=8000, **env("fe", .001, .35, 0, .2), **env("ae", .001, 1.1, 0, .5))
add("Mallet Tri", "Pluck", o1_shape=TRI, o2_shape=SINE, o2_oct=2, o2_level=.3, flt_type=SVF, flt_cut=3000,
    **env("ae", .001, .6, 0, .4), ch_mode=1, ch_mix=.4)
add("Digital Pluck", "Pluck", o1_shape=PULSE, o1_pw=.25, noise_col=3, noise_lvl=.3, flt_type=SVF, flt_cut=1200, flt_env=.4,
    **env("fe", .001, .1, 0, .1), **env("ae", .001, .25, 0, .15))
add("Tube Pluck", "Pluck", o1_shape=SAW, o2_level=.6, o2_fine=9, flt_type=LADDER, flt_cut=500, flt_env=.5, **env("fe", .001, .3, 0, .2),
    **PL, tb_gain=.7, tb_sag=.7)

# ============================================================== BRASS (8)
BR = env("fe", .08, .6, .45, .4)
add("Poly Brass", "Brass", o1_shape=SAW, o2_level=.7, o2_fine=-7, flt_type=SVF, flt_cut=500, flt_res=.1, flt_env=.5, **BR,
    **env("ae", .05, .6, .85, .4), ch_mode=1, ch_mix=.4)
add("Moog Horns", "Brass", o1_level=.7, o2_level=.6, o2_fine=6, o3_level=.6, o3_shape=M_SAW, flt_type=LADDER, flt_cut=400,
    flt_res=.15, flt_env=.5, **BR, **env("ae", .06, .5, .9, .4), tb_gain=.4)
add("Steiner Brass", "Brass", o1_shape=SAW, o2_shape=PULSE, o2_pw=.4, o2_level=.6, flt_type=STEINER, flt_cut=450, flt_res=.3,
    flt_env=.5, **BR, **env("ae", .04, .5, .85, .4))
add("Sync Brass", "Brass", o1_level=.0, o2_shape=SAW, o2_level=.8, o2_sync=1, o2_oct=1, **merge(mm(1, S_FENV, D_P2, .3)),
    flt_type=SVF, flt_cut=800, flt_env=.4, **BR)
add("Brass Swell", "Brass", o1_shape=SAW, o2_level=.8, o2_fine=-10, flt_type=LADDER, flt_cut=300, flt_env=.55,
    **env("fe", 1, 1, .7, 1), **env("ae", .8, 1, .9, 1), ch_mode=2, ch_mix=.4)
add("Trumpet Solo", "Brass", o1_shape=SAW, v_mode=LEGATO, v_glide=.02, flt_type=SVF, flt_cut=700, flt_env=.45,
    **env("fe", .05, .4, .5, .3), vib_amt=.3, l1_delay=.7, l1_rate=5.5)
add("Buzz Wavetable Brass", "Brass", o1_shape=WT, o1_wt=1, o2_shape=WT, o2_wt=1, o2_fine=-8, o2_level=.8, flt_type=SVF,
    flt_cut=600, flt_env=.5, **BR)
add("Tuba Low", "Brass", o1_shape=SAW, o1_oct=-1, o3_level=.6, o3_oct=-2, v_mode=MONO, flt_type=LADDER, flt_cut=250, flt_env=.4,
    **env("fe", .1, .5, .4, .3))

# ============================================================== STRINGS (8)
STR = env("ae", .6, 1, .9, 1.4)
add("Solina Strings", "Strings", o1_shape=SAW, o2_level=.7, o2_oct=1, o2_fine=-5, flt_type=SVF, flt_cut=2500, flt_mode=LP,
    **STR, ch_mode=3, ch_mix=.6, flt_hpf=.3)
add("Juno String Ens", "Strings", o1_shape=SAW, flt_type=SVF, flt_cut=3000, flt_hpf=.35, **STR, ch_mode=2, ch_mix=.65)
add("Cello Section", "Strings", o1_shape=SAW, o2_level=.6, o2_fine=-8, flt_type=LADDER, flt_cut=1200, **env("ae", .3, 1, .9, .8),
    vib_amt=.25, l1_rate=5, l1_delay=.5, ch_mode=1, ch_mix=.5)
add("Pizzicato", "Strings", o1_shape=SAW, o2_level=.5, o2_fine=7, flt_type=SVF, flt_cut=900, flt_env=.4, **env("fe", .001, .2, 0, .2),
    **env("ae", .001, .35, 0, .3), ch_mode=2, ch_mix=.4)
add("Bowed Formant", "Strings", o1_shape=SAW, o2_level=.6, o2_fine=-6, flt_type=FORMANT, flt_cut=250, flt_res=.25, flt_mode=BP,
    **STR, vib_amt=.25, l1_rate=4.8)
add("Dark Strings", "Strings", o1_shape=SAW, o2_level=.7, o2_fine=6, flt_type=LADDER, flt_cut=600, flt_res=.1, **STR,
    ch_mode=1, ch_mix=.5, v_analog=.6)
add("High Strings", "Strings", o1_shape=SAW, o1_oct=1, o2_shape=PULSE, o2_oct=1, o2_level=.5, pwm_amt=.4, flt_type=SVF,
    flt_cut=5000, flt_hpf=.45, **STR, ch_mode=3, ch_mix=.5)
add("Stack Strings", "Strings", o1_shape=SAW, o2_level=.7, o2_fine=-8, v_mode=UNISON, v_poly=8, v_unidet=.45, flt_type=SVF,
    flt_cut=3500, flt_hpf=.25, **STR, amp_level=.45)

# ============================================================== ARP / SEQ (10)
add("Juno Arp Up", "Arp", arp_on=1, arp_mode=0, arp_oct=2, arp_rate=9, o1_shape=PULSE, o1_pw=.35, flt_type=SVF, flt_cut=600,
    flt_res=.3, flt_env=.45, **env("fe", .001, .18, 0, .1), **env("ae", .001, .3, .2, .2), ch_mode=1, ch_mix=.5)
add("Arp UpDown Ladder", "Arp", arp_on=1, arp_mode=2, arp_oct=3, arp_rate=9, o1_shape=SAW, flt_type=LADDER, flt_cut=400,
    flt_res=.5, flt_env=.5, **env("fe", .001, .15, 0, .1), **env("ae", .001, .25, .1, .1))
add("Arp Random Glass", "Arp", arp_on=1, arp_mode=5, arp_oct=2, arp_rate=10, o1_shape=WT, o1_wt=.72, flt_type=SVF, flt_cut=4000,
    **env("ae", .001, .4, 0, .4), ch_mode=2, ch_mix=.5)
add("Arp Converge Pluck", "Arp", arp_on=1, arp_mode=7, arp_oct=2, arp_rate=9, o1_shape=SAW, o2_level=.5, o2_semi=12,
    flt_type=STEINER, flt_cut=700, flt_res=.5, flt_env=.4, **env("fe", .001, .12, 0, .1), **env("ae", .001, .25, 0, .2))
add("Arp Chord Stab", "Arp", arp_on=1, arp_mode=9, arp_rate=7, arp_gate=.3, o1_shape=SAW, o2_level=.6, o2_fine=-7,
    flt_type=SVF, flt_cut=1500, flt_env=.3, ch_mode=2, ch_mix=.4)
add("Arp Swing Bass", "Arp", arp_on=1, arp_mode=0, arp_oct=1, arp_rate=9, arp_swing=.3, o1_shape=SAW, o1_sub=.5, v_mode=MONO,
    flt_type=LADDER, flt_cut=300, flt_res=.4, flt_env=.5, **env("fe", .001, .2, 0, .1))
add("Arp Triplet Bells", "Arp", arp_on=1, arp_mode=3, arp_oct=2, arp_rate=8, o1_shape=SINE, o2_shape=SINE, o2_oct=2,
    o2_semi=7, ring_lvl=.4, o2_level=0, flt_type=SVF, flt_cut=9000, **env("ae", .001, .7, 0, .5))
add("Arp Diverge Sync", "Arp", arp_on=1, arp_mode=8, arp_oct=2, arp_rate=9, o1_level=0, o2_shape=SAW, o2_level=.8, o2_sync=1,
    **merge(mm(1, S_LFO3, D_P2, .4)), l3_sync=1, l3_div=5, l3_shape=4, flt_type=SVF, flt_cut=3000, **env("ae", .001, .3, .2, .2))
add("Arp Played Order", "Arp", arp_on=1, arp_mode=6, arp_oct=1, arp_rate=9, arp_gate=.7, o1_shape=SQR, flt_type=SVF,
    flt_cut=1800, flt_res=.2, ch_mode=1, ch_mix=.5)
add("Arp 32nd Shimmer", "Arp", arp_on=1, arp_mode=0, arp_oct=4, arp_rate=11, arp_gate=.4, o1_shape=TRI, flt_type=SVF,
    flt_cut=5000, **env("ae", .001, .15, 0, .2), ch_mode=3, ch_mix=.5)

# ============================================================== FX (10)
add("S&H Robot", "FX", o1_shape=SAW, flt_type=STEINER, flt_cut=800, flt_res=.7, **merge(mm(1, S_LFO3, D_CUT, .5)),
    l3_shape=5, l3_sync=1, l3_div=9)
add("Noise Wind", "FX", o1_level=0, noise_col=1, noise_lvl=.9, flt_type=SVF, flt_mode=BP, flt_cut=800, flt_res=.6,
    **merge(mm(1, S_LFO2, D_CUT, .45), mm(2, S_LFO1, D_RES, .2)), l2_rate=.1, l2_shape=4, l1_rate=.3, l1_shape=4,
    **env("ae", 2, 1, 1, 3))
add("Laser Zap", "FX", o1_shape=SAW, v_mode=MONO, **merge(mm(1, S_FENV, D_PITCH, 1.0)), **env("fe", .001, .25, 0, .1),
    flt_type=SVF, flt_cut=5000, flt_env=0, **env("ae", .001, .3, 0, .1))
add("Siren Rise", "FX", o1_shape=TRI, v_mode=MONO, **merge(mm(1, S_LFO1, D_PITCH, .3)), l1_rate=.5, l1_shape=1,
    flt_type=SVF, flt_cut=4000)
add("Metal Ring FM", "FX", o1_shape=SINE, o2_shape=SQR, o2_semi=11, o2_level=0, ring_lvl=.7, fm_amt=.5, o3_shape=M_TRI,
    o3_semi=5, flt_type=SVF, flt_cut=6000, **env("ae", .001, 3, 0, 2))
add("Self-Osc Whistle", "FX", o1_level=0, flt_type=SVF, flt_cut=600, flt_res=1, flt_key=1, flt_env=0, noise_lvl=.02,
    **env("ae", .2, 1, 1, 1), vib_amt=.3, l1_rate=5)
add("Comb Drone", "FX", o1_shape=SAW, o1_level=.4, noise_col=2, noise_lvl=.4, flt_type=COMB, flt_cut=110, flt_res=.92,
    **merge(mm(1, S_LFO2, D_CUT, .1)), l2_rate=.05, **env("ae", 3, 2, 1, 5))
add("Chaos X-Mod", "FX", o1_shape=SQR, o2_shape=SAW, o2_semi=-5, o2_level=.6, xmod_amt=.75, fm_amt=.3, o3_shape=M_SQR, o3_low=1,
    o3_level=0, flt_type=STEINER, flt_cut=1500, flt_res=.5, **merge(mm(1, S_OSC3, D_CUT, .4)))
add("Looping Space Env", "FX", o1_shape=WT, o1_wt=.85, flt_type=SVF, flt_cut=900, flt_res=.5, me_loop=1, me_a=.05, me_d=.25, me_s=0,
    **merge(mm(1, S_MENV, D_CUT, .6), mm(2, S_MENV, D_PAN, .8)), **env("ae", .5, 1, 1, 3), ch_mode=2, ch_mix=.5)
add("Formant Talker", "FX", o1_shape=SAW, o2_level=.6, o2_fine=5, flt_type=FORMANT, flt_cut=200, flt_res=.6,
    **merge(mm(1, S_LFO3, D_CUT, .55)), l3_shape=4, l3_sync=1, l3_div=7, v_mode=LEGATO)

assert len(P) == 100, len(P)
names = [p[0] for p in P]
assert len(set(names)) == 100, "duplicate names"

# ---------------------------------------------------------------- validate ids
here = os.path.dirname(os.path.abspath(__file__))
defs = open(os.path.join(here, "../Source/dsp/ParamDefs.h")).read()
import re
ids = set(re.findall(r'X\([A-Z0-9_]+,\s*"([a-z0-9_]+)"', defs))
for name, cat, d in P:
    for k in d:
        assert k in ids, f"{name}: unknown param {k}"

import json
tj = os.path.join(here, "trims.json")
if os.path.exists(tj):
    trims = json.load(open(tj))
    for i, (name, cat, d) in enumerate(P):
        if str(i) in trims:
            d["patch_lvl"] = round(min(4.0, trims[str(i)]), 3)

out = ['// Generated by tools/gen_presets.py – do not edit by hand', '#include "Presets.h"', '#include <cstring>', '',
       'namespace shem {', 'namespace {', 'struct Ov { const char* id; float v; };']
for i, (name, cat, d) in enumerate(P):
    items = ", ".join('{"%s", %sf}' % (k, repr(float(v))) for k, v in d.items())
    out.append('const Ov p%d[] = { %s, {nullptr, 0} };' % (i, items))
out.append('const PresetInfo infos[] = {')
for i, (name, cat, d) in enumerate(P):
    out.append('    { "%s", "%s" },' % (name, cat))
out.append('};')
out.append('const Ov* table[] = { ' + ", ".join("p%d" % i for i in range(len(P))) + ' };')
out.append('} // namespace')
out.append('''
int numPresets() { return (int) (sizeof (infos) / sizeof (infos[0])); }
const PresetInfo& presetInfo (int i) { return infos[i < 0 ? 0 : (i >= numPresets() ? numPresets() - 1 : i)]; }

void applyPreset (int index, float* params)
{
    const ParamDef* d = paramDefs();
    for (int i = 0; i < NUM_PARAMS; ++i) params[i] = d[i].def;
    if (index < 0 || index >= numPresets()) return;
    for (const Ov* o = table[index]; o->id != nullptr; ++o)
        for (int i = 0; i < NUM_PARAMS; ++i)
            if (std::strcmp (d[i].id, o->id) == 0) { params[i] = o->v; break; }
}
} // namespace shem
''')
open(os.path.join(here, "../Source/Presets.cpp"), "w").write("\n".join(out))
print("wrote", len(P), "presets")

# ---------------------------------------------------------------- loudness trim
# tools/levels.txt is written by:  render_test "" > tools/levels.txt
lv = os.path.join(here, "levels.txt")
if os.path.exists(lv) and os.environ.get("SHEM_TRIM"):
    import re as _re
    peaks = {}
    for line in open(lv):
        m = _re.match(r"\s*(\d+)\s+.*peak ([0-9.]+)", line)
        if m: peaks[int(m.group(1))] = float(m.group(2))
    trims = {}
    for i, (name, cat, d) in enumerate(P):
        if i not in peaks: continue
        target = 0.72 if cat not in ("Pluck", "Arp") else 0.78
        s = max(0.6, min(2.5, target / max(peaks[i], 1e-3)))
        trims[i] = s
    import json
    json.dump(trims, open(os.path.join(here, "trims.json"), "w"), indent=0)
    print("trims written")
