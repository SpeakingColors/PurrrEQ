#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "kit/Kit.h"

class EqProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    EqProcessor(); ~EqProcessor() override { stopTimer(); } void tellDelay();
    void prepareToPlay(double, int) override; void releaseResources() override {} void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b, false); } void processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b, true); }
    bool isBusesLayoutSupported(const BusesLayout&) const override; juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; } const juce::String getName() const override { return "PurrrEQ"; }
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return .2; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return "Default"; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override; juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }

    juce::AudioProcessorValueTreeState apvts; kit::Presets presets; eq::Live live; std::atomic<int> solo { -1 }; std::atomic<float> peak[4] {}; std::atomic<double> rate { 48000 };
    static const juce::StringArray& keys(); eq::Params params() const;
private:
    void timerCallback() override { tellDelay(); } static juce::AudioProcessorValueTreeState::ParameterLayout layout(); void run(juce::AudioBuffer<float>&, bool); eq::Engine engine; std::vector<std::atomic<float>*> raw; std::vector<float> spare;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqProcessor)
};
