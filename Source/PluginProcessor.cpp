#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace shem;

// ---------------------------------------------------------------------------------
static juce::String sectionPrefix (const juce::String& id)
{
    struct P { const char* pre; const char* name; };
    static const P map[] = { { "o1_", "OSC1 " }, { "o2_", "OSC2 " }, { "o3_", "OSC3 " }, { "flt_", "VCF " },
                             { "amp_", "VCA " }, { "ae_", "AmpEnv " }, { "fe_", "FiltEnv " }, { "me_", "ModEnv " },
                             { "l1_", "LFO1 " }, { "l2_", "LFO2 " }, { "l3_", "LFO3 " }, { "arp_", "Arp " },
                             { "v_", "Voice " }, { "tb_", "Tube " }, { "mst_", "Master " }, { "noise_", "Noise " },
                             { "m1_", "Matrix " }, { "m2_", "Matrix " }, { "m3_", "Matrix " }, { "m4_", "Matrix " },
                             { "m5_", "Matrix " }, { "m6_", "Matrix " }, { "m7_", "Matrix " }, { "m8_", "Matrix " } };
    for (auto& m : map) if (id.startsWith (m.pre)) return m.name;
    return {};
}

juce::String ShemsintProcessor::formatValue (int index, float v)
{
    const ParamDef& d = paramDefs()[index];
    const juce::String id (d.id);
    if (d.type == 2)
    {
        auto items = juce::StringArray::fromTokens (d.choices, "|", "");
        return items[juce::jlimit (0, items.size() - 1, (int) std::lround (v))];
    }
    if (d.type == 1) return (v > 0 && (id.endsWith ("oct") || id.endsWith ("semi")) ? "+" : "") + juce::String ((int) std::lround (v));
    if (id == "flt_cut") return v >= 1000 ? juce::String (v / 1000.0f, 2) + " k" : juce::String ((int) v) + " Hz";
    if (id.endsWith ("_rate") && id != "arp_rate") return juce::String (v, v < 1 ? 2 : 1) + " Hz";
    if (id.endsWith ("fine") || id == "mst_tune") return juce::String ((int) std::lround (v)) + " ct";
    bool isTime = id.endsWith ("_a") || id.endsWith ("_d") || id.endsWith ("_r") || id.endsWith ("_h")
               || id.endsWith ("dly") || id.endsWith ("delay") || id == "v_glide";
    if (isTime) return v < 1.0f ? juce::String ((int) std::lround (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
    if (id.endsWith ("_pw")) return juce::String ((int) std::lround (v * 100)) + " %";
    if (d.min < 0) return (v > 0 ? "+" : "") + juce::String (v, 2);
    if (id == "mst_vol" || id == "patch_lvl")
    {
        if (v < 0.001f) return "-inf dB";
        float db = juce::Decibels::gainToDecibels (v, -60.0f);
        if (std::abs (db) < 0.05f) db = 0.0f;                  // no "-0.0 dB"
        return (db > 0 ? "+" : "") + juce::String (db, 1) + " dB";
    }
    return juce::String ((int) std::lround (v / d.max * 100.0f)) + " %";
}

// text typed into a host's parameter field → real value (understands k, ms, s, dB, %, ct)
static float parseValue (int index, const juce::String& text)
{
    const ParamDef& d = paramDefs()[index];
    const juce::String id (d.id), t = text.trim().toLowerCase();
    float v = t.retainCharacters ("0123456789.-+").getFloatValue();
    if (id == "mst_vol" || id == "patch_lvl") return t.contains ("inf") ? 0.0f : juce::Decibels::decibelsToGain (v);
    if (t.endsWith ("k") || t.contains ("khz")) v *= 1000.0f;
    else if (t.endsWith ("ms")) v *= 0.001f;
    else if (t.endsWith ("%")) v = v * 0.01f * d.max;
    return juce::jlimit (d.min, d.max, v);
}

juce::AudioProcessorValueTreeState::ParameterLayout ShemsintProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const ParamDef* defs = paramDefs();
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        const ParamDef& d = defs[i];
        juce::ParameterID pid (d.id, 1);
        juce::String name = juce::String (d.id) == "mst_vol" ? juce::String ("Master Volume") : sectionPrefix (d.id) + d.name;
        if (d.type == 2)
        {
            auto items = juce::StringArray::fromTokens (d.choices, "|", "");
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, name, items, (int) d.def));
        }
        else if (d.type == 1)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (pid, name, (int) d.min, (int) d.max, (int) d.def,
                juce::AudioParameterIntAttributes().withStringFromValueFunction ([i] (int v, int) { return formatValue (i, (float) v); })));
        }
        else
        {
            juce::NormalisableRange<float> r (d.min, d.max);
            if (d.skewCentre > 0) r.setSkewForCentre (d.skewCentre);
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, name, r, d.def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })
                    .withValueFromStringFunction ([i] (const juce::String& t) { return parseValue (i, t); })));
        }
    }
    return layout;
}

// ---------------------------------------------------------------------------------
ShemsintProcessor::ShemsintProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SHEMSINT", createLayout())
{
    const ParamDef* defs = paramDefs();
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (defs[i].id);
        paramPtrs[(size_t) i] = apvts.getParameter (defs[i].id);
        ccOverride[(size_t) i].store (-1.0f);
        jassert (raw[(size_t) i] != nullptr);
    }
    for (auto& v : voiceLevels) v.store (0.0f);
    midiIn.reserve (1024); midiOut.reserve (2048); learnedThru.reserve (256); learnChanges.reserve (NUM_PARAMS);
    applyPresetValues (0);
    startTimerHz (30);
}

ShemsintProcessor::~ShemsintProcessor() { stopTimer(); cancelPendingUpdate(); }

bool ShemsintProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void ShemsintProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunk = juce::jmax (64, juce::jmin (samplesPerBlock, 2048));
    for (int i = 0; i < NUM_PARAMS; ++i) engine.params[i] = raw[(size_t) i]->load();
    engine.prepare (sampleRate, maxChunk);
    scratchR.assign ((size_t) juce::jmax (samplesPerBlock, 8192), 0.0f);
    chunkIn.reserve (1024); chunkOut.reserve (2048);
}

void ShemsintProcessor::reset() { panicRequested = true; }

void ShemsintProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Bypassed: silence, release everything once, let MIDI pass untouched
    buffer.clear();
    if (! wasBypassed) { engine.panic(); wasBypassed = true; }
    juce::ignoreUnused (midi);
    meterL = 0; meterR = 0; activeVoices = 0;
}

void ShemsintProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    wasBypassed = false;

    // ---- parameters: host values, then learned-CC values that the host has not caught up with ----
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        float o = ccOverride[(size_t) i].load (std::memory_order_relaxed);
        engine.params[i] = o >= 0.0f ? paramPtrs[(size_t) i]->convertFrom0to1 (o)
                                     : raw[(size_t) i]->load (std::memory_order_relaxed);
    }

    // ---- DAW transport (tempo + position) ----
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    hostBpm = (float) bpm; hostPlaying = playing;

    if (panicRequested.exchange (false)) engine.panic (&midiOut);

    // ---- collect incoming MIDI; learned CCs are consumed here ----
    juce::MidiBuffer passThroughLong;   // sysex and other long messages are forwarded untouched
    midiIn.clear(); learnedThru.clear();
    const int chSel = (int) engine.params[MIDI_CH];
    for (const auto meta : midi)
    {
        const auto& msg = meta.getMessage();
        const int off = juce::jlimit (0, numSamples - 1, meta.samplePosition);
        if (msg.isSysEx() || msg.getRawDataSize() > 3) { passThroughLong.addEvent (msg, off); continue; }
        const juce::uint8* d = msg.getRawData();
        const int sz = msg.getRawDataSize();
        MidiMsg m { off, d[0], (juce::uint8) (sz > 1 ? d[1] : 0), (juce::uint8) (sz > 2 ? d[2] : 0) };

        const bool chOk = chSel == 0 || ! (msg.getChannel() > 0) || msg.getChannel() == chSel;
        if (msg.isController() && chOk)
        {
            int p = -1; float norm = 0;
            if (midiLearn.handleCC (msg.getControllerNumber(), msg.getControllerValue(), p, norm))
            {
                if (p >= 0)
                {
                    ccOverride[(size_t) p].store (norm);
                    engine.params[p] = paramPtrs[(size_t) p]->convertFrom0to1 (norm);
                }
                learnedThru.push_back (m);      // still echoed when MIDI Out = Thru
                continue;
            }
        }
        midiIn.push_back (m);
        if (msg.isProgramChange() && chOk) { pendingProgram = msg.getProgramChangeNumber(); triggerAsyncUpdate(); }
        if (msg.isNoteOn()) midiActivity = 8;
    }

    // ---- render in chunks (engine buffers are sized for maxChunk) ----
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (! R && (int) scratchR.size() < numSamples) scratchR.resize ((size_t) numSamples);
    float* outR = R ? R : scratchR.data();

    engine.meterPeakL = 0; engine.meterPeakR = 0; engine.overCount = 0;
    size_t mi = 0;
    for (int start = 0; start < numSamples; start += maxChunk)
    {
        const int n = juce::jmin (maxChunk, numSamples - start);
        chunkIn.clear(); chunkOut.clear();
        while (mi < midiIn.size() && midiIn[mi].offset < start + n)
        {
            auto m = midiIn[mi++]; m.offset -= start; chunkIn.push_back (m);
        }
        engine.setTransport (bpm, ppq + start * bpm / 60.0 / getSampleRate(), playing);
        engine.process (L + start, outR + start, n, chunkIn, chunkOut);
        for (auto m : chunkOut) { m.offset += start; midiOut.push_back (m); }
    }
    if (! R) for (int i = 0; i < numSamples; ++i) L[i] = 0.5f * (L[i] + outR[i]);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    // ---- MIDI out (mode handled by the engine: Off | Arp | Thru+Arp) ----
    midi.clear();
    const int outMode = (int) engine.params[MIDI_OUT];
    if (outMode == 2) for (auto& m : learnedThru) midiOut.push_back (m);
    for (auto& m : midiOut)
    {
        const int len = juce::MidiMessage::getMessageLengthFromFirstByte (m.b0);
        juce::MidiMessage msg = len == 1 ? juce::MidiMessage (m.b0)
                              : len == 2 ? juce::MidiMessage (m.b0, m.b1)
                                         : juce::MidiMessage (m.b0, m.b1, m.b2);
        midi.addEvent (msg, juce::jlimit (0, numSamples - 1, m.offset));
    }
    midiOut.clear();
    if (outMode == 2) midi.addEvents (passThroughLong, 0, numSamples, 0);

    // ---- meters ----
    // peak-hold until the GUI reads it (exchange (0) on the message thread)
    if (engine.meterPeakL > meterL.load()) meterL = engine.meterPeakL;
    if (engine.meterPeakR > meterR.load()) meterR = engine.meterPeakR;
    if (engine.overCount > 0) overs += (int) engine.overCount;
    for (int v = 0; v < SynthEngine::kVoices; ++v) voiceLevels[(size_t) v] = engine.voiceLevel (v);
    activeVoices = engine.activeVoices();
}

// ---------------------------------------------------------------------------------
void ShemsintProcessor::timerCallback()
{
    // MIDI Learn: commit a learned CC, forward learned CC moves to the host as automation
    learnChanges.clear();
    const bool mapChanged = midiLearn.poll (learnChanges);
    for (auto& c : learnChanges)
        if (auto* p = paramPtrs[(size_t) c.param])
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (c.norm);
            p->endChangeGesture();
            ccOverride[(size_t) c.param].store (-1.0f);
        }
    if (mapChanged && onMidiMapChanged) onMidiMapChanged();
}

void ShemsintProcessor::applyPresetValues (int index)
{
    index = juce::jlimit (0, numPresets() - 1, index);
    float vals[NUM_PARAMS];
    applyPreset (index, vals);
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        if (i == MST_VOL || i == MIDI_CH || i == MIDI_OUT) continue;     // global settings, not part of a sound
        if (auto* p = paramPtrs[(size_t) i])
        {
            const float norm = p->convertTo0to1 (vals[i]);
            if (std::abs (p->getValue() - norm) > 1.0e-6f)
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (norm);
                p->endChangeGesture();
            }
        }
    }
    currentProgram = index;
}

void ShemsintProcessor::loadPreset (int index)
{
    applyPresetValues (index);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void ShemsintProcessor::setCurrentProgram (int index)
{
    // Some hosts call setCurrentProgram (current) right after restoring a project; that must not
    // overwrite the user's edited sound with the factory preset.
    if (stateRestored && index == currentProgram.load()) return;
    loadPreset (index);
}

const juce::String ShemsintProcessor::getProgramName (int index)
{
    const auto& info = presetInfo (index);
    return juce::String (info.category) + " - " + info.name;
}

void ShemsintProcessor::handleAsyncUpdate()
{
    int p = pendingProgram.exchange (-1);
    if (p >= 0) loadPreset (p);
}

void ShemsintProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("midiMap", juce::String (midiLearn.serialise()), nullptr);
    state.setProperty ("uiScale", editorScale.load(), nullptr);
    state.setProperty ("version", "1.1.0", nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ShemsintProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            midiLearn.deserialise (tree.getProperty ("midiMap", "").toString().toStdString());
            editorScale = juce::jlimit (0.5f, 1.5f, (float) tree.getProperty ("uiScale", 1.0f));
            apvts.replaceState (tree);
            stateRestored = true;
            if (onMidiMapChanged) onMidiMapChanged();
        }
}

juce::AudioProcessorEditor* ShemsintProcessor::createEditor() { return new ShemsintEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShemsintProcessor(); }
