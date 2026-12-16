#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

namespace mountain
{
class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 55; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void prepareToPlay (double, int) override;
    void reset() override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> meter { 0 };
    std::atomic<uint64_t> keys { 0 };
    std::atomic<bool> silence { false };
    void play (int key, float velocity);
    Patch snapshot() const;
private:
    struct Preview { int note; float velocity; };
    juce::AbstractFifo fifo { 64 };
    std::array<Preview, 64> queue {};
    std::array<std::atomic<float>*, count> values {};
    Engine engine;
    juce::Reverb room;
    juce::SmoothedValue<float> volume, stereo, mute;
    bool clearRoom = false;
};
}
