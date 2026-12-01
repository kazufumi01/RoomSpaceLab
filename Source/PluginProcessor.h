#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "RoomEngine.h"
#include <atomic>

class RoomSpaceProcessor final : public juce::AudioProcessor
{
public:
    RoomSpaceProcessor();
    ~RoomSpaceProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    roomspace::RoomScene buildSceneFromState() const;
    void setObjects(const std::vector<roomspace::RoomObject>& newObjects);
    std::vector<roomspace::RoomObject> getObjects() const;
    void applyPreset(roomspace::RoomPreset preset);
    void markSceneDirty() { sceneDirty.store(true, std::memory_order_release); }
    bool exportIR(const juce::File& file);

    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void syncEngineIfNeeded();

    roomspace::Engine engine;
    std::atomic<double> currentSampleRate { 48000.0 };
    std::atomic<bool> sceneDirty { true };

    mutable juce::SpinLock objectLock;
    std::vector<roomspace::RoomObject> objects;
    roomspace::RoomScene lastAppliedScene;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomSpaceProcessor)
};
