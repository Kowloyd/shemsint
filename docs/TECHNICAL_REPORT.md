# SHEMSINT — fiftyONE³ · Tehnički izvještaj (v1.1.0)

Datum: 15. 12. 2026 · Okruženje u kojem je rađeno: Linux x86_64 (GCC 13, JUCE 8.0.4, Xvfb), 2 CPU jezgra.

**Legenda statusa**
- ✅ **Implementirano i testirano** (test je stvarno izvršen, rezultat je u `docs/test-results/`)
- 🟡 **Implementirano, nije potpuno testirano**
- ❌ **Nije implementirano**
- ⛔ **Nije podržano zbog tehničkog ograničenja ovog okruženja**

---

## 1. Početno stanje projekta (v1.0)

| Oblast | Nalaz |
|---|---|
| Struktura | JUCE 8 / CMake, DSP jezgro odvojeno od JUCE-a (`Source/dsp`), 100 preseta, 3 oscilatora, 8 glasova. |
| Kompajliranje | v1.0 kod je **prvi put stvarno kompajliran** u ovoj fazi (Linux VST3 + Standalone): 0 grešaka, samo pedantna upozorenja (`-Wfloat-equal`, `-Wsign-conversion`). |
| Potpuno funkcionalno | oscilatori, filteri, envelope, LFO, matrica, arpeggiator, preseti, MIDI ulaz. |
| Bugovi pronađeni | (1) distorzija – vidi tačku 3; (2) skok/rampa nivoa pri promjeni preseta; (3) arp note-off-ovi se nisu slali na MIDI izlaz kad se arp ugasi → zaglavljene note kod prijemnika; (4) skok transporta (loop) ostavljao je note-off zakazan po staroj vremenskoj liniji; (5) slobodni arp je prvi korak palio na početku bloka umjesto na tipki; (6) arp koraci zaokruživani nadole (do 1 sample ranije); (7) Master bez smoothing-a (klikovi pri automaciji); (8) uključivanje/isključivanje Tube stepena bez crossfade-a (klik); (9) host-ov `setCurrentProgram` poslije učitavanja projekta mogao je prebrisati korisnikove izmjene; (10) alokacije memorije u audio niti (arp); (11) nije postojao bypass/reset tretman. |
| Nedostajalo | MIDI Learn, izbor MIDI kanala, kontrola MIDI izlaza, metering, zoom, Patch Level, testovi. |
| Duplikati | nema bitnog dupliranog koda; tekst „Signal Flow" uklonjen (tačka 10). |

## 2. DSP izmjene

- **Mikser (MFOS)**: ulazno slabljenje 0.6 (–4.4 dB) prije TL074 sabirača + kompenzacija iza njega → linearni nivo isti kao ranije, ali 3 oscilatora + sub više ne udaraju u „šine" na podrazumijevanom Mix Gain-u. Mix Gain i dalje namjerno vozi u zasićenje.
- **Kompenzacija polifonije**: izlaz glasa = 0.5·√(2/N) (N = broj glasova u upotrebi; Mono/Legato puni nivo). 8 glasova više ne preopterećuje sabirnicu.
- **AX84 P1** ponovo kalibrisan: krivulja Gain-a eksponencijalna (0.22·130^gain), makeup gain po efektivnom pojačanju → Gain/Master mijenjaju zasićenje, ne glasnoću. Bias-shift samo kad rešetka provodi.
- **Izlazni stepen**: uklonjen soft-clipper (sakrivao je preopterećenja). Novi lanac: *Patch Level* (dio preseta) × *Master* (globalni), oba sa 20 ms smoothing-om; kad je sve tiho nivo se postavlja odmah (bug br. 2). Preopterećenja se prikazuju na CLIP lampi, ne skrivaju se.
- **Tube ON/OFF** crossfade 15 ms.
- Nivoi preseta kalibrisani alatom `tools/calibrate_levels.cpp`: tipična fraza ≈ –6 dBFS, najgori slučaj (8 nota, velocity 127, tri registra, tri početna stanja) ≤ –1 dBFS.

## 3. Istraga distorzije — rezultati ✅

Metoda: sonde na 14 tačaka signalnog lanca (`Source/dsp/Probes.h`, `-DSHEM_PROBES=1`), test sa 1/4/8 glasova, rezonanca 1.0, maksimalna modulacija, unison 8, svih 100 preseta (`docs/test-results/stress_test_BEFORE.txt` / `_AFTER.txt`).

**Uzroci (v1.0), po važnosti:**
1. **AX84 stepen na polifonoj sumi** – na podrazumijevanom Gain-u 0.25 akord od 8 glasova je ulazio u triodu sa ~2× preko radne tačke → 15 % THD i intermodulacija (glavni uzrok „mutne" distorzije u demo snimcima, jer je Tube bio uključen na svim presetima).
2. **Sabirnica glasova** do +5.3 dBFS sa 8 glasova (fiksni nivo po glasu, bez kompenzacije polifonije).
3. **Klipovanje miksera unutar glasa** – 3 osc + sub: suma 3.3 prema pragu 2.16 (54 751 uzoraka u zoni klipovanja po testu).
4. **Izlazni soft-clipper** radio je na 11 preseta; preset trim-ovi su ranije podizali Master do 1.5 i gurali signal u njega.
5. **Rampa nivoa pri promjeni preseta** – prvi udarac novog preseta sviran je nivoom prethodnog (do +6.9 dBFS izmjereno; pronađeno tek testom u DAW-u sličnom hostu).

**Poslije ispravki (izmjereno):** 0/100 preseta preko 0 dBFS (8 nota, vel. 127); ekstremni init patch: –10.6 dBFS (1 glas), –4.1 dBFS (8 glasova), –2.7 dBFS (unison 8); mikser ne klipuje u normalnim uslovima; AX84 na Gain 0.25 = 3–5 % THD (topla boja), na Gain 1.0 = jaka distorzija kao prije.

## 4. Audio testovi ✅
- 100 preseta renderovano (`render_test.txt`): 0 problema, bez NaN/Inf.
- Novi demo `docs/SHEMSINT_demo_v1.1_15_presets.mp3`: najveći vrh –4.3 dBFS, **0 uzoraka na punoj skali**.
- Soak test 20 min nasumičnih nota/CC/promjena preseta/skokova parametara: 0 NaN/Inf, 11× brže od realnog vremena na 1 jezgru (~9 % jezgra prosječno).
- ⚠ Napomena: uz krajnje nasumične vrijednosti parametara (soak) izlaz može preći 0 dBFS — to se prikazuje CLIP lampom i nije ograničeno limiterom (po zahtjevu).
- Nisam mogao **slušati** snimke; procjena je instrumentalna (vrhovi, THD, klip-brojači, spektrogrami).

## 5. MIDI tok ✅ (`midi_sync_test.txt`, 17/17)
Note on/off, velocity (odziv provjeren), pitch bend, mod wheel, CC1/2/11/64/71/74/120/121/123, channel i poly aftertouch, program change. Testovi: zaglavljene note u sva 4 moda glasa sa sustain pedalom i nasumičnim preklapanjem → 0 aktivnih glasova; **MIDI kanal** (Omni/1–16) ✅; **MIDI Out** Off / Arp / Thru+Arp ✅ (Off = nema povratne petlje); arp-off šalje note-off ✅.

## 6. MIDI Learn ✅ (`midilearn_test.txt` 10/10 + host test)
- Dugme **MIDI LEARN** (mehaničko dugme sa lampom) → klik na kontrolu (crveni prsten) → pomjeri hardverski kontroler. Desni klik na bilo koju kontrolu: *MIDI Learn…*, *Clear mapping (CC x)*, *Clear all*.
- Jedan CC = jedan parametar; ponovno učenje premješta mapiranje. CC 0/32 i 120–127 se ne uče.
- Vrijednost djeluje odmah u audio niti, a hostu se šalje kao automacija (begin/endChangeGesture) → koegzistira sa DAW automacijom i može se snimiti.
- Mapiranja se čuvaju u stanju plugina i vraćaju (✅ provjereno kroz VST3 stanje). Naučeni CC ne pokreće ugrađenu CC funkciju (nema dupliranja).
- 🟡 Nije testirano sa fizičkim MIDI kontrolerom (nema hardvera); testirano simuliranim MIDI porukama kroz VST3 host.

## 7. DAW sinhronizacija ✅
Arp prati mrežu hosta: greška 0.00 uzoraka; promjena tempa 128→90 tokom reprodukcije: ≤0.33 uzorka; loop/relokacija, stop, ponovni start: 0 zaglavljenih nota; tempo-LFO poravnat sa taktom (rezolucija kontrolne stope); slobodni arp kreće tačno na tipki. Pri zaustavljenom transportu sve radi po BPM-u hosta. Bez dodatne latencije (0 uzoraka).

## 8. GUI izmjene ✅
- Paleta **izvađena iz fotografije** (vidi `docs/PALETTE.md`): sage emajl #b1ba98, krem #e0d4b6, svjetlo skale #f3cca8, bakelit #130904, crne ploče #1c110c, drvo #825739, crvena #933332.
- Brušeni metal okvir, drvene stranice, emajl sa reljefnom „orange-peel" teksturom, ogrebotine i prljavština (overlay), šrafovi, graviran rub modula, crne pločice sa naslovima.
- Crni bakelitni knobovi (veći, nazubljeni rub, kupola, krem indikator + štampana skala + tanak crveni luk položaja), metalni „bat" prekidači za sve ON/OFF parametre, mehanička dugmad.
- Radna površina povećana za ~1u: ćelija 60×80 → 66×92, osnovna veličina 1640×760 → **1796×904**.
- **Zoom 50/75/100/125/150 %** (padajući meni gore desno, čuva se u stanju; pri prvom otvaranju bira najveći korak koji staje na ekran). Testirano: veličina tačna i **pogodak miša 135/135 kontrola na svakom zoom-u**; snimci u `docs/gui/`.
- Fontovi Montserrat (ExtraBold / SemiBold / Regular, OFL licenca) ugrađeni u plugin.

## 9. Master Volume ✅
Postojao je u v1.0 (bez smoothing-a, mijenjao se sa presetima). Sada: veliki crni knob **MASTER** dolje desno, –∞ … +6 dB, 20 ms smoothing (bez klikova), automacija provjerena (0.593 → 0.000), **globalan** (preseti ga ne mijenjaju), djeluje samo na izlazu i ne sakriva klipovanje (nema clippera iza njega).

## 10. Signal Flow modul ✅
Tekst potpuno uklonjen. Novi modul **OUTPUT · MIDI** (sve je povezano sa DSP-om):
- dva VU instrumenta (L/R, dBFS, krem osvijetljena skala kao na fotografiji) + CLIP lampe,
- 8 lampica aktivnosti glasova (svjetlina = nivo envelope), MIDI lampica, prikaz BPM-a/transporta hosta,
- PATCH LVL (nivo zvuka, dio preseta), TUNE, MIDI CH, MIDI OUT, MIDI LEARN, MASTER.

## 11. Validacija parametara ✅ (automatski) / 🟡 (vizuelno pojedinačno)
- Svaki parametar ima jedan izvor istine (`ParamDefs.h`): GUI, DSP, preseti i stanje koriste isti ID → nema „mrtvih" kontrola po konstrukciji; 135/135 kontrola u GUI-ju vezano za APVTS.
- Provjereno stvarnim zvukom kroz VST3: VCA Level, Master, Cutoff tekst↔vrijednost, svi preseti. Prikazana vrijednost = ista funkcija formatiranja koju vidi host.
- 🟡 Nisam ručno odslušao svaki od 160 parametara pojedinačno.

## 12. Windows ✅ (CI) / 🟡 (DAW)
Izgrađeno i testirano na GitHub Actions (`windows-latest`, MSVC, Release), run 50096213392:
build VST3 + Standalone ✅, engine testovi 3/3 ✅, **pluginval strictness 10 ✅**.
Ispravke za Windows: `M_PI` zamijenjen vlastitom konstantom `shem::kPiD` (MSVC ga ne definiše);
pluginval se raspakuje Pythonom (Windows runner nema `unzip`).
🟡 Nije testirano u pravom DAW-u na Windowsu. Gotov plugin: Actions → Artifacts → `SHEMSINT-windows`.

## 13. Linux ✅
Izgrađeno: **VST3** i **Standalone** (x86_64, Release). Testovi: vlastiti VST3 host-validator **41/41 PASS**; Standalone pokrenut 12 s bez pada. ⚠ U ovom okruženju nisu postojala zaglavlja ALSA/Xrandr/Xinerama/Xcursor, pa je build napravljen sa tim opcijama isključenim (`JUCE_ALSA=0` …) — Standalone ovdje nema ALSA audio izlaz. Normalan Linux build (CI posao `ubuntu-22.04`) koristi sve opcije.

## 14. macOS Apple Silicon ⛔
Nije bilo moguće izgraditi (nema macOS-a). Pripremljeno: `CMAKE_OSX_ARCHITECTURES = arm64;x86_64` (Universal Binary, nativno M1–M5), minimalno macOS 11, AU + VST3 + Standalone, CI posao `macos-14` sa `lipo -info` provjerom. **Nije pokrenuto.**

## 15. AU validacija ⛔
Nije izvršena. CI sadrži `auval -strict -v aumu Shs1 Shem`. Kod: `AU_MAIN_TYPE kAudioUnitType_MusicDevice`, MIDI izlaz deklarisan.

## 16. Logic Pro ⛔
**Nije testirano.** Logic Pro nije dostupan u ovom okruženju. Ono što je testirano na Linuxu kroz VST3 host a odnosi se i na Logic scenarije: ponovno otvaranje projekta (stanje + program + MIDI map + zoom), duplirane instance, bypass/reaktivacija, promjena tempa, start/stop, `setCurrentProgram` poslije učitavanja. Logic napomena: Logic ne prima MIDI izlaz iz instrumenta (arp note iz plugina se tamo ne mogu snimiti), ali arp unutar plugina radi.

## 17. Preostala ograničenja
1. macOS, AU, Logic Pro: nisu izgrađeni/testirani (⛔) — sljedeći korak je macOS CI posao ili build na Macu. Windows nije testiran u DAW-u.
2. pluginval je pokrenut na GitHub Actions (Linux i Windows, strictness 10): prošao. Na macOS-u još nije pokrenut.
3. Bez fizičkog MIDI hardvera i bez slušanja (samo mjerenja).
4. Svaki VST3 instrument u JUCE-u izlaže i 2048 skrivenih „MIDI CC" parametara (način na koji VST3 prima CC) — normalno, ali vidljivo u nekim hostovima.
5. Tempo-LFO ima rezoluciju kontrolne stope (16 uzoraka na 2× oversamplingu).
6. Arpeggiator alocira male vektore pri promjeni akorda (rijetko, ne po uzorku).
7. Ableton ne prosljeđuje MIDI izlaz iz VST3 instrumenata.

## Lokacije buildova (ovo okruženje, Linux x86_64)
- VST3: `~/.vst3/SHEMSINT.vst3` (kopija u paketu: `builds/linux-x86_64/SHEMSINT.vst3/`)
- Standalone: `/tmp/build/SHEMSINT_artefacts/Release/Standalone/SHEMSINT` (kopija: `builds/linux-x86_64/SHEMSINT-standalone`)
- Windows: GitHub Actions artefakt `SHEMSINT-windows` (vidi 12). macOS: nema (vidi 14).

## Kako ponoviti testove
```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
ctest --test-dir build -C Release            # MIDI, sync, MIDI Learn, preseti
./build/shemsint_stress_test                 # gain staging po stepenima
cmake -S tools/validator -B vb -DJUCE_DIR=<JUCE> && cmake --build vb
SHEMSINT_SNAPSHOT_DIR=out ./vb/..../shemsint_validator path/to/SHEMSINT.vst3 out
```
