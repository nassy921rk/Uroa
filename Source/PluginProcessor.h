// DAW とやりとりする部分
#pragma once
#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Engine.h"
#include "MidiMap.h"
#include "Presets.h"

class UroaProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    UroaProcessor();
    ~UroaProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Uroa"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override    { return uro::kNumPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadPreset (int index);
    void stepPreset (int delta);
    void flushPending() { handleUpdateNowIfNeeded(); midiMap->flush(); }   // 後回しの処理を今すぐ行う(テスト用)

    juce::RangedAudioParameter& param (int index) { return *parameters[static_cast<size_t> (index)]; }
    float value (int index) const                 { return rawValues[static_cast<size_t> (index)]->load(); }

    uro::MidiMap& getMidiMap()      { return *midiMap; }
    void setLearnTarget (int t)     { learnTarget = t; }
    int getLearnTarget() const      { return learnTarget.load(); }

    // 画面のメーター用(読むと 0 に戻る)
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }

    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateEngineParams();
    void handleMidi (const juce::MidiMessage&);
    void press (int target);
    void handleAsyncUpdate() override;

    uro::Engine engine;
    juce::SharedResourcePointer<uro::MidiMap> midiMap;
    std::array<std::atomic<float>*, uro::kNumParams> rawValues {};
    std::array<juce::RangedAudioParameter*, uro::kNumParams> parameters {};
    std::array<bool, 128> ccWasHigh {};
    std::atomic<int> currentPreset { 0 }, learnTarget { -1 }, pendingSteps { 0 };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UroaProcessor)
};
