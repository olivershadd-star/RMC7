#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

MCR7Processor::MCR7Processor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    project = std::make_unique<mcr7::Project>();
    engine  = std::make_unique<mcr7::MachineEngine> (*project);
    control = std::make_unique<mcr7::ControlSurface> (*project, *engine);
    control->file = workFolder().getChildFile ("controleur.xml");
    control->load();
}

juce::File MCR7Processor::workFolder()
{
    // Documents/RMC7 (on y recopie l'ancien Documents/MCR7 la premiere fois)
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    auto dir = docs.getChildFile ("RMC7");
    static bool checked = false;
    if (! checked)
    {
        checked = true;
        const auto old = docs.getChildFile ("MCR7");
        if (! dir.exists() && old.isDirectory()) old.copyDirectoryTo (dir);
    }
    dir.createDirectory();
    return dir;
}

void MCR7Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine->prepare (sampleRate, samplesPerBlock);
}

bool MCR7Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    const bool inOk = in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
    return inOk && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

void MCR7Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    mcr7::HostTransport host;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto ppq = pos->getPpqPosition())
            {
                host.valid = true;
                host.ppq = *ppq;
                host.playing = pos->getIsPlaying();
            }
            if (auto bpm = pos->getBpm())
                host.bpm = *bpm;
            else
                host.bpm = 0.0;
        }
    }

    // L'application autonome n'a pas de transport : horloge interne + BPM du projet
    if (wrapperType == wrapperType_Standalone)
        host = {};

    hostTransport.store (host.valid);
    hostPlaying.store (host.valid && host.playing);

    // entree audio (source INPUT de la piste LOOPER) : copiee avant que la sortie ne l'ecrase
    if (getTotalNumInputChannels() > 0)
    {
        auto in = getBusBuffer (buffer, true, 0);
        if (in.getNumChannels() > 0)
            engine->captureInput (in.getReadPointer (0), in.getNumChannels() > 1 ? in.getReadPointer (1) : nullptr,
                                  buffer.getNumSamples());
    }

    control->filterMidi (midi);          // commandes assignees au controleur
    engine->process (buffer, midi, host);
    midi.clear();
}

juce::AudioProcessorEditor* MCR7Processor::createEditor()
{
    return new mcr7::ui::MCR7Editor (*this);
}

void MCR7Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto vt = project->toValueTree();
    vt.setProperty ("selectedTrack", engine->selectedTrack.load(), nullptr);
    if (auto xml = vt.createXml())
        copyXmlToBinary (*xml, destData);
}

void MCR7Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto vt = juce::ValueTree::fromXml (*xml);
        if (vt.hasType ("MCR7"))
        {
            mcr7::UiEvent panic;
            panic.kind = mcr7::UiEvent::Panic;
            engine->push (panic);

            project->fromValueTree (vt);
            engine->selectedTrack.store (juce::jlimit (0, mcr7::kNumTracks - 1, (int) vt.getProperty ("selectedTrack", 0)));
            ++projectGeneration;
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MCR7Processor();
}
