#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/SynthEngine.h"
#include "Presets.h"
#include "MidiLearn.h"

class ShemsintProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    ShemsintProcessor();
    ~ShemsintProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SHEMSINT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return shem::numPresets(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;          // host call (ignored if it would wipe a restored state)
    void loadPreset (int index);                          // explicit load (GUI / program change)
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    shem::MidiLearn midiLearn;

    // ---- metering for the GUI (written on the audio thread) ----
    std::atomic<float> meterL { 0 }, meterR { 0 };
    std::atomic<int>   overs { 0 };
    std::array<std::atomic<float>, shem::SynthEngine::kVoices> voiceLevels {};
    std::atomic<int>   activeVoices { 0 };
    std::atomic<int>   midiActivity { 0 };
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostPlaying { false };

    // GUI zoom (0.5 … 1.5), stored with the plugin state
    std::atomic<float> editorScale { 1.0f };
    std::function<void()> onMidiMapChanged;               // GUI refresh hook (message thread)

    static juce::String formatValue (int paramIndex, float v);
    juce::RangedAudioParameter* getParam (int i) const { return paramPtrs[(size_t) i]; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void applyPresetValues (int index);

    shem::SynthEngine engine;
    std::array<std::atomic<float>*, shem::NUM_PARAMS> raw {};
    std::array<juce::RangedAudioParameter*, shem::NUM_PARAMS> paramPtrs {};
    std::array<std::atomic<float>, shem::NUM_PARAMS> ccOverride {};   // learned CC value until the host param catches up (-1 = none)
    std::vector<shem::MidiMsg> midiIn, midiOut, chunkIn, chunkOut, learnedThru;
    std::vector<shem::MidiLearn::Change> learnChanges;
    std::vector<float> scratchR;
    int maxChunk = 512;
    std::atomic<int> currentProgram { 0 };
    std::atomic<int> pendingProgram { -1 };
    std::atomic<bool> panicRequested { false };
    bool stateRestored = false, wasBypassed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShemsintProcessor)
};
