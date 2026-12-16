#include "Processor.h"

namespace mountain
{
using namespace juce;
using State = AudioProcessorValueTreeState;

static State::ParameterLayout layout()
{
    State::ParameterLayout list;
    auto dial = [&] (const char* id, const char* name, float initial, float low = 0, float high = 100,
                     const char* unit = "%")
    {
        list.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (low, high, .1f), initial, AudioParameterFloatAttributes().withLabel (unit)));
    };
    list.add (std::make_unique<AudioParameterChoice> (ParameterID { "body", 1 }, "Body", StringArray { "Bronze", "Crystal", "Ancient" }, 0));
    list.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Strike", "Rub", "Both" }, 0));
    dial ("hardness", "Hardness", 42);
    dial ("position", "Position", 35);
    dial ("decay", "Decay", 23, 3, 42, "s");
    dial ("breath", "Breath", 45);
    dial ("pressure", "Pressure", 55);
    dial ("space", "Space", 15);
    dial ("width", "Width", 65);
    dial ("output", "Output", -6, -48, 6, "dB");
    list.add (std::make_unique<AudioParameterFloat> (ParameterID { "tuning", 1 }, "Tuning",
        NormalisableRange<float> (400, 480, 1), 440, AudioParameterFloatAttributes().withLabel ("Hz")));
    return list;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "EmptyMountain", layout())
{
    int i = 0;
    for (auto* p : getParameters())
        values[i++] = state.getRawParameterValue (static_cast<AudioProcessorParameterWithID*> (p)->paramID);
}

Patch Processor::snapshot() const
{
    Patch p;
    for (int i = 0; i < count; ++i)
        p[i] = values[i]->load();
    return p;
}

bool Processor::isBusesLayoutSupported (const BusesLayout& b) const
{
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void Processor::prepareToPlay (double sr, int)
{
    engine.prepare (sr);
    room.setSampleRate (sr);
    volume.reset (sr, .025);
    stereo.reset (sr, .025);
    mute.reset (sr, .018);
    reset();
}

void Processor::reset()
{
    engine.reset();
    room.reset();
    meter.store (0);
    keys.store (0);
    const auto p = snapshot();
    volume.setCurrentAndTargetValue (Decibels::decibelsToGain (p[output]));
    stereo.setCurrentAndTargetValue (p[width] * .01f);
    mute.setCurrentAndTargetValue (1);
    clearRoom = false;
}

void Processor::play (int key, float velocity)
{
    const auto write = fifo.write (1);
    if (write.blockSize1 != 0) queue[write.startIndex1] = { key, velocity };
    else silence.store (true);
}

void Processor::processBlock (AudioBuffer<float>& audio, MidiBuffer& midi)
{
    ScopedNoDenormals guard;
    audio.clear();
    auto p = snapshot();
    auto* l = audio.getWritePointer (0);
    auto* r = audio.getWritePointer (1);
    const int n = audio.getNumSamples();
    volume.setTargetValue (Decibels::decibelsToGain (p[output]));
    stereo.setTargetValue (p[width] * .01f);
    Reverb::Parameters fx;
    fx.roomSize = .78f;
    fx.damping = .53f;
    fx.wetLevel = p[space] * .004f;
    fx.dryLevel = .5f - p[space] * .0015f;
    room.setParameters (fx);

    {
        auto events = fifo.read (fifo.getNumReady());
        events.forEach ([&] (int i)
        {
            auto [key, v] = queue[i];
            if (v > 0) engine.noteOn (0, key, v, p);
            else engine.noteOff (0, key);
        });
    }
    if (silence.exchange (false))
    {
        engine.damp();
        mute.setTargetValue (0);
        clearRoom = true;
    }

    int cursor = 0;
    auto renderTo = [&] (int end)
    {
        if (end > cursor) engine.render (l + cursor, r + cursor, end - cursor, p);
        cursor = end;
    };
    for (auto event : midi)
    {
        if (event.numBytes != 3) continue;
        renderTo (jlimit (cursor, n, event.samplePosition));
        auto m = event.getMessage();
        int ch = m.getChannel();
        if (m.isNoteOn()) engine.noteOn (ch, m.getNoteNumber(), m.getFloatVelocity(), p);
        else if (m.isNoteOff()) engine.noteOff (ch, m.getNoteNumber());
        else if (m.isController()) engine.controller (ch, m.getControllerNumber(), m.getControllerValue());
    }
    midi.clear();
    renderTo (n);
    room.processStereo (l, r, n);
    float level = 0;
    for (int i = 0; i < n; ++i)
    {
        float mid = (l[i] + r[i]) * .5f;
        float side = (l[i] - r[i]) * .5f * stereo.getNextValue();
        float gain = volume.getNextValue() * mute.getNextValue();
        l[i] = std::tanh ((mid + side) * gain);
        r[i] = std::tanh ((mid - side) * gain);
        level = jmax (level, std::abs (l[i]), std::abs (r[i]));
    }
    if (clearRoom && ! mute.isSmoothing())
    {
        room.reset();
        mute.setTargetValue (1);
        clearRoom = false;
    }
    meter.store (level);
    keys.store (engine.heldKeys());
}

void Processor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (state.state.getType())) return;
    auto tree = ValueTree::fromXml (*xml);
    for (auto* param : getParameters())
    {
        auto id = static_cast<AudioProcessorParameterWithID*> (param)->paramID;
        auto node = tree.getChildWithProperty ("id", id);
        if (! node.isValid())
        {
            node = ValueTree ("PARAM");
            node.setProperty ("id", id, nullptr);
            tree.appendChild (node, nullptr);
        }
        auto* q = state.getParameter (id);
        float val = node.getProperty ("value", q->convertFrom0to1 (q->getDefaultValue()));
        if (! std::isfinite (val)) return;
        node.setProperty ("value", q->convertFrom0to1 (q->convertTo0to1 (val)), nullptr);
    }
    state.replaceState (tree);
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mountain::Processor; }
