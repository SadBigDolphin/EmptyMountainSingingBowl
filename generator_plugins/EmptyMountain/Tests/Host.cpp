#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc != 2) return 1;
    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile (types, File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (types.size() != 1 || ! types[0]->isInstrument || types[0]->name != "Empty Mountain Singing Bowl") return 2;
    String error;
    auto p = format.createInstanceFromDescription (*types[0], 48000, 256, error);
    if (! p) { std::cerr << error << std::endl; return 3; }
    if (! p->acceptsMidi() || p->getTotalNumInputChannels() || p->getTotalNumOutputChannels() != 2) return 4;
    p->prepareToPlay (48000,256);
    for (auto name : { "Pressure", "Tuning" })
    {
        AudioProcessorParameter* param = nullptr;
        for (auto* q : p->getParameters())
            if (q->getName (128) == name)
            {
                if (param) return 7;
                param = q;
            }
        if (! param || ! param->isAutomatable()) return 5;
        const float value = String (name) == "Tuning" ? .4f : .77f;
        param->setValueNotifyingHost (value);
        MemoryBlock saved;
        p->getStateInformation (saved);
        param->setValueNotifyingHost (.1f);
        p->setStateInformation (saved.getData(), int (saved.getSize()));
        if (std::abs (param->getValue() - value) > .001f) return 6;
    }
    AudioBuffer<float> audio (2,256);
    audio.clear();
    MidiBuffer midi;
    midi.addEvent (MidiMessage::noteOn (1,57,.85f), 82);
    p->processBlock (audio,midi);
    if (audio.getMagnitude (0,82) != 0 || audio.getMagnitude (82,174) < .001f) return 8;
    p->releaseResources();
    std::cout << "VST3 scan, MIDI, automation and state passed." << std::endl;
}
