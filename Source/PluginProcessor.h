#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/Sequencer.h"

class MCR7Processor : public juce::AudioProcessor
{
public:
    MCR7Processor();
    ~MCR7Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MCR7"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "MCR7"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- utilise par l'interface
    mcr7::Project& getProject() { return *project; }
    mcr7::MachineEngine& getEngine() { return *engine; }
    bool hostIsPlaying() const { return hostPlaying.load(); }
    bool hasHostTransport() const { return hostTransport.load(); }

    // Incremente a chaque rechargement complet (l'interface se remet a jour)
    std::atomic<int> projectGeneration { 0 };

private:
    std::unique_ptr<mcr7::Project> project;
    std::unique_ptr<mcr7::MachineEngine> engine;
    std::atomic<bool> hostPlaying { false }, hostTransport { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MCR7Processor)
};
