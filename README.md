# SHEMSINT — fiftyONE³ · v1.1.0

> Šta je novo u 1.1 i rezultati svih testova: **[docs/TECHNICAL_REPORT.md](docs/TECHNICAL_REPORT.md)**

## SHEMSINT – VST3 / AU sintisajzer

3 oscilatora · 8 glasova · analogno modelovanje na osnovu šema koje si poslao · 100 preseta ·
MIDI in/out · sync sa DAW-om · arpeggiator (Juno-60 stil + dodatni modovi) · GUI u stilu vintage industrijske konzole (paleta iz referentne fotografije), zoom 50–150 %, MIDI Learn.

![GUI](docs/SHEMSINT_GUI.png)

---

## 1. Kako se pravi (build)

Potrebno: **CMake 3.22+**, C++17 kompajler, internet pri prvom buildu (CMake sam skida JUCE 8).

**Windows (Visual Studio 2022)**
```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```
VST3 se automatski kopira u `C:\Program Files\Common Files\VST3\SHEMSINT.vst3`
(ako nema dozvole, uzmi ga iz `build\SHEMSINT_artefacts\Release\VST3\`).

**Linux** (Ubuntu/Debian): `sudo apt install libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev`, zatim isto kao gore (`-G Ninja` ili `Unix Makefiles`).

**macOS (Xcode)** – pravi Universal Binary (arm64 + x86_64, nativno za M1–M5)
```
cmake -B build -G Xcode
cmake --build build --config Release
```
Dobijaš VST3, AU i Standalone (`~/Library/Audio/Plug-Ins/...`).

Ako već imaš JUCE lokalno: `cmake -B build -DJUCE_DIR=/putanja/do/JUCE`.

**Testovi:** `ctest --test-dir build -C Release` (MIDI, DAW sync, MIDI Learn, preseti). CI za Windows / macOS / Linux: `.github/workflows/build.yml` (uključuje pluginval i auval).

---

## 2. Šta je iz koje šeme

| Modul | Šema / izvor | Kako je modelovano |
|---|---|---|
| **OSC 1 – ASM-1** | ASM-1 VCO (Gene Stopp / Elby, Electronotes) | Eksponencijalni saw core: integrator (CA3140 + C103) sa FET resetom (J108) i LM311 komparatorom. Pravougaonik se dobija iz sawa komparatorom (PWM), linearni FM ulaz, sync, sub oscilator (−1 okt). Blaga zakrivljenost rampe integratora. |
| **OSC 2 – CEM3340** | Digisound 80 VCO sa AS3340/CEM3340 (Eddy Bergman), Klein 1982 Fig. 4-19 | Saw core, trougao punotalasnim ispravljanjem sawa (pin 10), pulse komparator (pin 4, PWM pin 5), **hard sync** (pin 6) i **soft sync** (pin 9). Čist, „profesionalni" karakter. |
| **OSC 3 – MOOG** | Minimoog arhitektura | Triangle-core, 6 talasnih oblika kao na Minimoogu (Triangle, Shark, Saw, Square, Wide, Narrow), topli izlazni stepen, „Lo/Ctrl" prebacuje OSC3 u LFO opseg (bez praćenja klavijature) – kao Osc-3 Control. |
| **Mikser** | MFOS Quad Audio Mixer (Ray Wilson, TL074) | 6 ulaza (OSC1, OSC2, OSC3, sub, noise, ring) sa pojačanjem i realnim klipovanjem op-pojačala na šinama napajanja (±13.5 V za ±5 V signal). |
| **VCF – Steiner** | Steiner-Parker / Yusynth (Yves Usson), Nyle Steiner 1974 | 12 dB multimode, diodni most → asimetrično diodno klipovanje na ulazu i u rezonantnoj petlji, agresivna rezonanca, samooscilovanje. |
| **VCF – ASM-1 SVF** | ASM-1 VCF (ENS-76, 2× CA3080) | State-variable LP/BP/HP/Notch, OTA (tanh) integratori, SEM limiter (R230-R232, D201/D202) za čisto samooscilovanje. |
| **VCF – Ladder / Comb / Formant** | Moog ladder + dodatni moduli iz tvoje liste | Huovilainenov nelinearni 4-polni model; podešeni češljasti filter; formantni (A-E-I-O-U morf preko Cutoff knoba). |
| **VCA** | ASM-1 VCA (CA3080, Walter Jung trik) | Linearni odziv, velocity, stereo raspored glasova, Env/Gate mod (kao Juno). |
| **Envelopi** | ASM-1 ADSR (CD4053 + CD4002) | Eksponencijalne RC krive: attack puni kondenzator ka nivou iznad vrha (komparator P407), decay/release eksponencijalno. 1 ms – 10 s. |
| **Noise** | ASM-1 noise (reverzno polarisan tranzistor) | Bijeli, roze, braon i digitalni (pitched LFSR). |
| **Pojačalo** | **AX84 P1** (12AX7 + EL84, single-ended) | V1a trioda (asimetrična, pomjeranje biasa od grid-conduction) → coupling kondenzator → tone stack (Bass/Middle/Treble) → V1b → Master → EL84 klasa A sa **sag**-om napajanja → izlazni transformator. Mix knob za paralelno miješanje. |
| **Chorus** | Juno-60 BBD | I (0.513 Hz), II (0.863 Hz), I+II (9.75 Hz), invertovana modulacija desnog kanala. |

**Ostali moduli iz tvoje liste:** Wavetable + aditivna sinteza (8 tabela građenih sabiranjem parcijala, mip-mapirano), FM (OSC3→OSC1, kroz nulu), Phase Modulation (OSC1→OSC2), Cross Modulation (OSC1↔OSC2), Ring Modulator, Waveshaper (Čebiševljev), Wavefolder (sa Symmetry), Saturacija, Modulation Matrix (8 slotova, 15 izvora, 27 destinacija), Modulation Envelope (Delay-Attack-Hold-Decay-Sustain-Release + **Loop**), 3 LFO-a (Sine, Triangle, Square, Saw, Random, S&H; tempo sync; Free / Retrig / 1-Shot; Delay fade-in).

**Analogni karakter:** cijeli glas radi na 2× oversamplingu (polyBLEP/polyBLAMP antialiasing + 127-tap halfband decimator), svaki glas ima svoj spori pitch drift, toleranciju komponenti (cutoff, vremena envelopa) – knob **Analog** u sekciji VOICE.

---

## 3. MIDI i DAW sync

- **Prima:** note on/off, velocity, pitch bend, mod wheel (CC1), breath (CC2), expression (CC11), sustain (CC64), CC74 → cutoff, CC71 → rezonanca, channel i polyphonic aftertouch, program change (bira preset 1–100), All Notes Off / All Sound Off / Reset Controllers.
- **Šalje:** sve dolazne MIDI poruke prolaze na izlaz (thru, uključujući SysEx). Kad je arpeggiator uključen, na izlaz idu **note arpeggiatora** – možeš ih snimiti ili poslati drugom instrumentu.
- **Sync:** arpeggiator i LFO-i u Tempo modu prate BPM i poziciju DAW-a (kad transport stoji, rade po BPM-u na internom satu).
- Napomena: Ableton Live ne prosljeđuje MIDI izlaz iz VST3 instrumenata; Reaper, Bitwig, Cubase i FL Studio to podržavaju.

## 4. Arpeggiator

Modovi: Up, Down, Up&Down (Juno), Up+Down (ponavlja krajeve), Down&Up, Random, Played (redoslijed sviranja), Converge, Diverge, Chord.
Range 1–4 oktave, Rate od 4/1 do 1/32 (sa tačkastim i trioletama), Gate, Swing, Hold (latch).

## 5. Glasovi

Poly (1–8 glasova), Mono, Legato, Unison (svi glasovi na jednoj noti, Detune + stereo širina). Glide eksponencijalni ili linearni.

## 6. Preseti (100)

Bass 14 · Lead 14 · Pad 14 · Keys 12 · Pluck 10 · Brass 8 · Strings 8 · Arp 10 · FX 10.
Biraju se iz padajuće liste u GUI-ju, strelicama `<` `>`, iz DAW-ovog program menija ili MIDI Program Change porukom.
Preseti se generišu skriptom `tools/gen_presets.py` (lako ih mijenjaš ili dodaješ nove).

## 7. Struktura projekta

```
Source/dsp/ParamDefs.h     – svi parametri (jedno mjesto za DSP, GUI i presete)
Source/dsp/Oscillators.h   – ASM-1, CEM3340, Moog VCO + wavetable/aditivno
Source/dsp/Filters.h       – Steiner, ASM-1 SVF, Ladder, Comb, Formant
Source/dsp/Modulators.h    – ADSR, multi-stage env, LFO
Source/dsp/Voice.h         – glas: mikser, shaper, folder, VCF, VCA, mod matrix
Source/dsp/Effects.h       – AX84 P1 pojačalo, decimator, Juno chorus
Source/dsp/Arpeggiator.h   – arpeggiator
Source/dsp/SynthEngine.h   – 8 glasova, alokacija, MIDI, sync
Source/PluginProcessor.*   – JUCE plugin (parametri, MIDI in/out, preseti, stanje)
Source/PluginEditor.*      – GUI (antracit, knobovi, kašmir vrijednosti)
tools/                     – generator preseta i offline test
```

## 8. Napomena (v1.0)

Ovo su **bihevioralni modeli** napravljeni na osnovu šema (topologija, nelinearnosti, opsezi, karakteristične vrijednosti), a ne SPICE simulacija svake komponente. DSP jezgro je kompajlirano i testirano (svih 100 preseta renderovano, bez NaN-a, ujednačeni nivoi). JUCE dio (plugin + GUI) je napisan za JUCE 8, ali nije mogao biti kompajliran u okruženju gdje je nastao – ako kompajler prijavi grešku pri prvom buildu, pošalji mi poruku greške.
