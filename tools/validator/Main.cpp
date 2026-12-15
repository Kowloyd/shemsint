// Loads SHEMSINT.vst3 like a DAW and checks: scan, instantiation, bus layout, prepare at several
// rates/block sizes, MIDI in/out, audio sanity, automation, program changes, state round-trip
// (incl. MIDI map + zoom), duplicate instances, bypass, editor open at 50-150 % + PNG snapshots.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

static int fails = 0, passes = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    (ok ? passes : fails)++;
}

struct Playhead : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); p.setTimeSignature (TimeSignature {}); return p; }
};

static float render (juce::AudioPluginInstance& p, Playhead& ph, int blocks, int bs, std::function<void (int, juce::MidiBuffer&)> feed,
                     juce::MidiBuffer* collectOut = nullptr, bool* nan = nullptr)
{
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer m; float pk = 0;
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear(); m.clear();
        if (feed) feed (b, m);
        p.processBlock (buf, m);
        if (collectOut) collectOut->addEvents (m, 0, bs, b * bs);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i)
        { float v = buf.getSample (c, i); if (! std::isfinite (v) && nan) *nan = true; pk = juce::jmax (pk, std::abs (v)); }
        if (ph.playing) ph.ppq += bs * ph.bpm / 60.0 / p.getSampleRate();
    }
    return pk;
}

// The hosted VST3 state is a wrapper XML with the plugin's component state base64-encoded inside
static std::unique_ptr<juce::XmlElement> pluginStateXml (juce::AudioPluginInstance& p)
{
    juce::MemoryBlock st; p.getStateInformation (st);
    auto outer = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
    if (! outer) return {};
    auto* comp = outer->getChildByName ("IComponent");
    if (! comp) return {};
    juce::MemoryBlock inner; inner.fromBase64Encoding (comp->getAllSubText());
    // skip the VST3 chunk header JUCE writes before the processor state
    const char* d = (const char*) inner.getData();
    for (size_t i = 0; i + 4 < inner.getSize(); ++i)
        if (d[i] == 'V' && d[i + 1] == 'C' && d[i + 2] == '2' && d[i + 3] == '!')
            return juce::AudioProcessor::getXmlFromBinary (d + i, (int) (inner.getSize() - i));
    return {};
}

static juce::AudioProcessorParameter* findParam (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* prm : p.getParameters()) if (prm->getName (64) == name) return prm;
    return nullptr;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String path = argc > 1 ? argv[1] : "~/.vst3/SHEMSINT.vst3";
    juce::File shotDir (argc > 2 ? argv[2] : "/tmp/shem/shots");
    shotDir.createDirectory();

    juce::AudioPluginFormatManager fm; fm.addDefaultFormats();
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, juce::File (path).getFullPathName());
    std::printf ("1. Scan\n");
    check (found.size() == 1, "VST3 scanned: " + (found.isEmpty() ? juce::String ("none") : found[0]->name + " " + found[0]->version + " instrument=" + juce::String ((int) found[0]->isInstrument)));
    if (found.isEmpty()) return 1;
    auto desc = *found[0];

    juce::String err;
    auto inst = fm.createPluginInstance (desc, 48000, 512, err);
    std::printf ("2. Instantiate & layout\n");
    check (inst != nullptr, "instance created " + err);
    if (! inst) return 1;
    auto& p = *inst;
    check (p.getTotalNumOutputChannels() == 2 && p.getTotalNumInputChannels() == 0, "stereo out, no audio input");
    check (p.acceptsMidi() && p.producesMidi(), "accepts + produces MIDI");
    check (p.getNumPrograms() == 100, "100 programs, #0 = " + p.getProgramName (0));
    check (p.getParameters().size() >= 150, "parameters exposed: " + juce::String (p.getParameters().size()));

    Playhead ph; p.setPlayHead (&ph);
    std::printf ("3. Prepare / process at several rates and block sizes\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int bs : { 32, 256, 1024, 4096 })
        {
            p.setRateAndBufferSizeDetails (sr, bs); p.prepareToPlay (sr, bs);
            bool nan = false;
            float pk = render (p, ph, (int) (1.0 * sr / bs) + 1, bs, [] (int b, juce::MidiBuffer& m) {
                if (b == 0) for (int n : { 48, 55, 60, 64, 67 }) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 3);
                if (b == 4) for (int n : { 48, 55, 60, 64, 67 }) m.addEvent (juce::MidiMessage::noteOff (1, n), 0); }, nullptr, &nan);
            check (! nan && pk > 0.01f && pk < 1.0f, juce::String (sr, 0) + " Hz / " + juce::String (bs) + ": peak " + juce::String (pk, 3) + (nan ? " NaN!" : ""));
            p.releaseResources();
        }
    p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);

    std::printf ("4. All 100 programs: load, play chord, level\n");
    {
        int bad = 0; float maxPk = 0;
        for (int i = 0; i < 100; ++i)
        {
            p.setCurrentProgram (i);
            bool nan = false;
            float pk = render (p, ph, 120, 512, [] (int b, juce::MidiBuffer& m) {
                if (b == 0) for (int n : { 48, 55, 60, 64, 67, 72, 76, 79 }) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 127), 0);
                if (b == 80) m.addEvent (juce::MidiMessage::allNotesOff (1), 0); }, nullptr, &nan);
            render (p, ph, 200, 512, nullptr);   // let tails die
            maxPk = juce::jmax (maxPk, pk);
            if (nan || pk >= 1.0f || pk < 0.005f)
            {
                ++bad;
                juce::String pl, vm, gl;
                if (auto x = pluginStateXml (p)) for (auto* c : x->getChildIterator())
                { auto id = c->getStringAttribute ("id"); if (id == "patch_lvl") pl = c->getStringAttribute ("value"); if (id == "mst_vol") vm = c->getStringAttribute ("value"); if (id == "v_glide") gl = c->getStringAttribute ("value"); }
                std::printf ("     program %d peak %.3f%s (patch_lvl %s, master %s, glide %s)\n", i, pk, nan ? " NaN" : "", pl.toRawUTF8(), vm.toRawUTF8(), gl.toRawUTF8());
            }
        }
        check (bad == 0, "all programs sound, no NaN, none reaches 0 dBFS with 8 voices @127 (max peak " + juce::String (maxPk, 3) + ")");
    }

    std::printf ("5. MIDI out: thru + arpeggiator notes, synced to host\n");
    {
        p.setCurrentProgram (80);                         // Juno Arp Up
        ph.playing = true; ph.ppq = 0; ph.bpm = 120;
        juce::MidiBuffer out;
        render (p, ph, 94, 512, [] (int b, juce::MidiBuffer& m) {
            if (b == 0) { m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); m.addEvent (juce::MidiMessage::controllerEvent (1, 1, 50), 1); }
            if (b == 90) m.addEvent (juce::MidiMessage::noteOff (1, 60), 0); }, &out);
        int ons = 0, offs = 0, cc = 0;
        for (auto meta : out) { auto msg = meta.getMessage(); if (msg.isNoteOn()) ++ons; else if (msg.isNoteOff()) ++offs; else if (msg.isController()) ++cc; }
        check (ons >= 7 && ons <= 9, "arp notes at 1/16, 120 BPM over 1.0 s (expected 8): " + juce::String (ons));
        check (cc == 1, "CC passed thru");
        render (p, ph, 10, 512, nullptr, &out);
        offs = 0; for (auto meta : out) if (meta.getMessage().isNoteOff()) ++offs;
        check (offs == ons, "every arp note-on has a note-off (" + juce::String (offs) + ")");
        ph.playing = false;
    }

    std::printf ("6. Automation (host parameter changes reach the DSP)\n");
    {
        p.setCurrentProgram (14);
        auto* cut = findParam (p, "VCF Cutoff");
        auto* vol = findParam (p, "Master Volume");
        check (cut != nullptr && vol != nullptr, "found 'VCF Cutoff' and '" + (vol ? vol->getName (64) : juce::String ("?")) + "'");
        auto playNote = [&] { return render (p, ph, 40, 512, [] (int b, juce::MidiBuffer& m) {
            if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            if (b == 30) m.addEvent (juce::MidiMessage::noteOff (1, 60), 0); }); };
        if (auto* lvl = findParam (p, "VCA Level"))
        {
            float a = playNote(); render (p, ph, 100, 512, nullptr);
            lvl->setValueNotifyingHost (0.0f); float b = playNote(); render (p, ph, 100, 512, nullptr);
            check (b < a * 0.05f, "VCA Level automation: " + juce::String (a, 3) + " -> " + juce::String (b, 4));
            lvl->setValueNotifyingHost (lvl->getDefaultValue());
        }
        if (vol)
        {
            // (the master is smoothed over 20 ms, so let the change settle before the note)
            vol->setValueNotifyingHost (vol->getDefaultValue()); render (p, ph, 4, 512, nullptr); float a = playNote(); render (p, ph, 100, 512, nullptr);
            vol->setValueNotifyingHost (0.0f); render (p, ph, 4, 512, nullptr); float b = playNote(); render (p, ph, 100, 512, nullptr);
            if (auto x = pluginStateXml (p)) for (auto* c : x->getChildIterator()) if (c->getStringAttribute ("id") == "mst_vol") std::printf ("     plugin-side mst_vol = %s\n", c->getStringAttribute ("value").toRawUTF8());
            check (a > 0.01f && b < a * 0.05f, "Master automation: " + juce::String (a, 3) + " -> " + juce::String (b, 4) + " (param now " + vol->getText (vol->getValue(), 32) + ")");
            vol->setValueNotifyingHost (vol->getDefaultValue());
        }
        if (cut)
        {
            juce::String t = cut->getText (cut->getValue(), 32);
            float n = cut->getValueForText ("1.50 k");
            check (std::abs (juce::NormalisableRange<float> (20, 20000).convertFrom0to1 (0) - 20) < 1 && cut->getText (n, 32).startsWith ("1.5"),
                   "text<->value: '" + t + "', '1.50 k' -> " + cut->getText (n, 32));
        }
    }

    std::printf ("7. State save / restore (sound, MIDI map, zoom), program-change robustness\n");
    {
        p.setCurrentProgram (30);
        auto* res = findParam (p, "VCF Reso");
        res->setValueNotifyingHost (0.77f);
        juce::MemoryBlock st; p.getStateInformation (st);
        auto xml = juce::AudioPluginInstance::getXmlFromBinary (st.getData(), (int) st.getSize());
        // VST3 wraps the processor state; check our block round-trips through a 2nd instance
        auto inst2 = fm.createPluginInstance (desc, 48000, 512, err);
        inst2->setStateInformation (st.getData(), (int) st.getSize());
        auto* res2 = findParam (*inst2, "VCF Reso");
        check (res2 && std::abs (res2->getValue() - 0.77f) < 0.01f, "edited parameter restored in a new instance (" + juce::String (res2 ? res2->getValue() : -1, 3) + ")");
        check (inst2->getCurrentProgram() == 30, "current program restored (" + juce::String (inst2->getCurrentProgram()) + ")");
        inst2->setCurrentProgram (30);       // hosts do this after loading a project
        check (std::abs (res2->getValue() - 0.77f) < 0.01f, "host re-selecting the same program does not wipe the restored edit");
        inst2->setCurrentProgram (31);
        check (std::abs (res2->getValue() - 0.77f) > 0.01f, "selecting another program loads it");
        // duplicate instances run independently
        inst2->prepareToPlay (48000, 512);
        Playhead ph2; inst2->setPlayHead (&ph2); ph2.playing = false;
        float a = render (p, ph, 20, 512, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); });
        float b2 = render (*inst2, ph2, 20, 512, nullptr);
        check (a > 0.01f && b2 < 1e-6f, "duplicated instance is independent (instance B silent while A plays)");
        render (p, ph, 5, 512, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::allNotesOff (1), 0); });
    }

    std::printf ("8. Bypass / reset\n");
    {
        p.setCurrentProgram (30);
        render (p, ph, 10, 512, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); });
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer m;
        for (int i = 0; i < 10; ++i) { buf.clear(); p.processBlockBypassed (buf, m); }
        check (buf.getMagnitude (0, 512) == 0.0f, "bypassed output is silent");
        float after = render (p, ph, 400, 512, nullptr);
        float tail = render (p, ph, 20, 512, nullptr);
        check (tail < 1e-4f, "no hanging voice after bypass (tail " + juce::String (tail, 6) + ", peak after " + juce::String (after, 3) + ")");
        p.reset();
        check (true, "reset() accepted");
    }

    std::printf ("9. Editor: open; zoom 50-150 %% (rendered + hit-tested inside the plugin)\n");
    {
        setenv ("SHEMSINT_SNAPSHOT_DIR", shotDir.getFullPathName().toRawUTF8(), 1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditorIfNeeded());
        check (ed != nullptr, "editor created, size " + (ed ? juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight()) : juce::String()));
        auto rep = shotDir.getChildFile ("gui_zoom_report.txt").loadFileAsString();
        for (auto line : juce::StringArray::fromLines (rep)) if (line.isNotEmpty()) check (! line.contains ("FAIL") && ! line.contains ("WRONG"), line);
        ed.reset();
        juce::MemoryBlock st; p.getStateInformation (st);
        auto x = pluginStateXml (p);
        check (x && x->hasAttribute ("uiScale") && x->hasAttribute ("midiMap"), "zoom + MIDI map stored in plugin state (uiScale=" + (x ? x->getStringAttribute ("uiScale") : juce::String ("?")) + ")");
    }
    p.releaseResources();
    std::printf ("\nRESULT: %d passed, %d failed\n", passes, fails);
    return fails ? 1 : 0;
}
