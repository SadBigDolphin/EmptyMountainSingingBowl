#include "../Source/Processor.h"
#include <complex>
#include <iostream>

using namespace juce;
using namespace mountain;

static void check (bool ok, const String& reason)
{
    if (! ok) throw std::runtime_error (reason.toStdString());
}

static void verifyManifest (Processor& p, const File& file)
{
    auto root = JSON::parse (file);
    auto* params = root["parameters"].getArray();
    check (root["plugin"].toString() == p.getName() && root["version"].toString() == JucePlugin_VersionString
           && params && params->size() == count && p.getParameters().size() == count, "Manifest header");
    StringArray ids, names;
    for (int i = 0; i < count; ++i)
    {
        auto item = (*params)[i];
        auto id = item["id"].toString(), name = item["name"].toString();
        auto* q = p.state.getParameter (id);
        check (q && q == p.getParameters()[i] && name == q->getName (128) && ! names.contains (name)
               && ! ids.contains (id) && q->isAutomatable(), id + " registration");
        ids.add (id); names.add (name);
        auto r = q->getNormalisableRange();
        check (std::abs (q->convertFrom0to1 (q->getDefaultValue()) - float (item["default"])) < .001f, id + " default");
        if (auto* c = dynamic_cast<AudioParameterChoice*> (q))
        {
            check (item["type"].toString() == "choice" && item["choices"].size() == c->choices.size(), id);
            for (int k = 0; k < c->choices.size(); ++k)
                check (c->choices[k] == item["choices"][k].toString()
                    && std::abs (q->convertTo0to1 (float(k)) - float(k)/(c->choices.size()-1)) < .0001f, id);
        }
        else
        {
            check (item["type"].toString() == "float" && item["unit"].toString() == q->getLabel()
                && r.start == float (item["min"]) && r.end == float (item["max"])
                && r.interval == float (item["step"]) && r.skew == float (item["skew"]), id + " range");
        }
        for (float x : {0.f,.5f,1.f})
            check (std::abs (q->convertTo0to1 (q->convertFrom0to1 (x)) - x) <= .002f, id + " round trip");
    }
}

// Compare the phase of the fundamental in two consecutive Hann windows.
// Disable modal splitting so the reference pitch is directly measurable.
static void verifyTuning (Processor& p)
{
    constexpr int sr = 48000, block = 256;
    p.setRateAndBufferSizeDetails (sr, block);
    p.prepareToPlay (sr, block);
    auto* tune = p.state.getParameter ("tuning");
    check (p.snapshot()[tuning] == 440 && tune->convertTo0to1 (432) == .4f, "Tuning mapping");
    p.state.getParameter ("breath")->setValueNotifyingHost (0);
    p.state.getParameter ("space")->setValueNotifyingHost (0);
    AudioBuffer<float> b (2,block);
    MidiBuffer midi;
    auto measure = [&] (double hz)
    {
        for (int k = 0; k < 20; ++k) p.processBlock (b, midi);
        constexpr int window = 48 * block;
        std::complex<double> phase[2] {};
        for (int t = 0; t < 2*window; t += block)
        {
            p.processBlock (b, midi);
            for (int i = 0; i < block; ++i)
            {
                double a = MathConstants<double>::twoPi * (t + i);
                double w = .5 - .5 * std::cos (a / window);
                phase[t / window] += std::polar (w, -a * hz / sr) * double (b.getSample (0,i));
            }
        }
        const double error = std::arg (phase[1] * std::conj (phase[0])) * sr / (window * MathConstants<double>::twoPi);
        check (std::abs (phase[1]) > 10 && std::abs (error) < .02, "Pitch " + String (hz));
        std::cout << "Measured " << hz + error << " Hz" << std::endl;
    };
    p.reset();
    midi.addEvent (MidiMessage::noteOn (1,69,.8f),0);
    measure (440);
    for (float hz : {432.f,441.f,400.f,480.f})
    {
        tune->setValueNotifyingHost (tune->convertTo0to1 (hz));
        measure (hz);
    }
    midi.addEvent (MidiMessage::noteOff (1,69),0);
    tune->setValueNotifyingHost (.4f);
    measure (432);
    p.reset();
    midi.addEvent (MidiMessage::noteOn (1,57,.8f),0);
    measure (216);
}

int main (int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check (argc == 3, "Expected manifest and output directory");
    Processor p;
    auto cwd = File::getCurrentWorkingDirectory();
    auto out = cwd.getChildFile (argv[2]);
    check (out.createDirectory().wasOk(), "Output");
    verifyManifest (p, cwd.getChildFile (argv[1]));
    MemoryBlock initial, saved;
    p.getStateInformation (initial);
    for (auto* param : p.getParameters()) param->setValueNotifyingHost (.82f);
    auto expected = p.snapshot();
    p.getStateInformation (saved);
    p.setStateInformation (initial.getData(), int (initial.getSize()));
    check (p.snapshot() != expected, "Initial state");
    p.setStateInformation (saved.getData(), int (saved.getSize()));
    check (p.snapshot() == expected, "Recall");
    auto old = AudioProcessor::getXmlFromBinary (saved.getData(), int (saved.getSize()));
    old->removeChildElement (old->getChildByAttribute ("id", "output"), true);
    old->removeChildElement (old->getChildByAttribute ("id", "tuning"), true);
    MemoryBlock partial;
    AudioProcessor::copyXmlToBinary (*old, partial);
    p.setStateInformation (partial.getData(), int (partial.getSize()));
    check (p.snapshot()[output] == -6, "Missing value fallback");
    check (p.snapshot()[tuning] == 440, "Legacy tuning");
    p.setStateInformation (initial.getData(), int (initial.getSize()));
    verifyTuning (p);
    p.setStateInformation (initial.getData(), int (initial.getSize()));
    auto set = [&] (const String& id, float val)
    {
        auto* q = p.state.getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (val));
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass) { set ("pressure", 72); set ("tuning", 432); }
        std::unique_ptr<AudioProcessorEditor> ui (p.createEditor());
        int controls = 0;
        for (auto* c : ui->getChildComponent (0)->getChildren())
        {
            if (auto* s = dynamic_cast<Slider*> (c))
            {
                auto val = s->getValue();
                if (s->getName() == "Tuning")
                {
                    check (val == (pass ? 432 : 440) && s->getInterval() == 1, "Tuning reopen");
                    check (s->isDoubleClickReturnEnabled() && s->getDoubleClickReturnValue() == 440, "Tuning reset");
                    check (s->getTextFromValue (440) == "440 Hz" && s->getValueFromText ("432 Hz") == 432, "Tuning text");
                }
                if (pass && s->getName() == "Pressure") check (std::abs (val - 72) < .01, "Reopen");
                s->setValue (s->getMaximum(), sendNotificationSync);
                check (p.state.getParameter (s->getName().toLowerCase())->getValue() > .999f, "UI mapping");
                s->setValue (val, sendNotificationSync);
                ++controls;
            }
        }
        check (controls == 9, "Controls");
        if (! pass)
        {
            FileOutputStream png (out.getChildFile ("EmptyMountain.png"));
            png.setPosition (0); png.truncate();
            check (PNGImageFormat().writeImageToStream (ui->createComponentSnapshot (ui->getLocalBounds()), png), "Screenshot");
        }
    }
    for (int sr : {44100,48000,96000})
    {
        p.setRateAndBufferSizeDetails (sr,257);
        p.prepareToPlay (sr,257);
        AudioBuffer<float> b (2,257);
        MidiBuffer midi;
        for (int k=0; k<350; ++k)
        {
            if (k < 36)
            {
                set ("mode", float(k%3)); set ("body", float(k%3));
                midi.addEvent (MidiMessage::noteOn (1, 36+k, .9f), 85);
            }
            if (k == 48) p.silence.store (true);
            p.processBlock (b,midi);
            if (! k) check (! b.getMagnitude (0,85) && b.getMagnitude (85,172) > 0, "Onset");
            for (int ch=0; ch<2; ++ch)
                for (int i=0; i<257; ++i)
                    check (std::abs (b.getSample (ch,i)) <= 1.f, "Audio bounds");
        }
        check (b.getMagnitude (0,257) < .00001f, "Silence");
    }
    p.setStateInformation (initial.getData(), int (initial.getSize()));
    constexpr int sr = 48000;
    p.setRateAndBufferSizeDetails (sr,256);
    p.prepareToPlay (sr,256);
    {
        set ("mode", 1);
        set ("decay", 3);
        set ("pressure", 0);
        set ("space", 0);
        set ("width", 0);
        p.reset();
        AudioBuffer<float> b (2,256);
        MidiBuffer midi;
        midi.addEvent (MidiMessage::noteOn (1,57,.85f), 0);
        for (int k=0; k<20; ++k) p.processBlock (b,midi);
        check (p.keys.load() == (uint64_t (1) << 21) && ! b.getMagnitude (0,256), "Rub at zero pressure");
        midi.addEvent (MidiMessage::controllerEvent (1,1,127),0);
        midi.addEvent (MidiMessage::controllerEvent (1,64,127),1);
        midi.addEvent (MidiMessage::noteOff (1,57),2);
        for (int k=0; k<800; ++k) p.processBlock (b,midi);
        check (! p.keys.load() && b.getMagnitude (0,256) > .01f, "Mod wheel and sustain");
        for (int k=0; k<256; ++k) check (b.getSample (0,k) == b.getSample (1,k), "Mono");
        midi.addEvent (MidiMessage::controllerEvent (1,64,0),0);
        for (int k=0; k<1000; ++k) p.processBlock (b,midi);
        check (b.getMagnitude (0,256) < .0001f, "Pedal release");
        p.setStateInformation (initial.getData(), int (initial.getSize()));
    }
    AudioBuffer<float> demo (2, sr*30);
    for (int segment = 0; segment < 3; ++segment)
    {
        set ("body", float(segment)); set ("mode", float(segment));
        set ("space", segment == 0 ? 0.f : 20.f);
        p.reset();
        for (int t = 0; t < 10*sr; t += 256)
        {
            AudioBuffer<float> b (demo.getArrayOfWritePointers(), 2, segment*10*sr+t, 256);
            MidiBuffer midi;
            auto add = [&] (int at, MidiMessage m) { if (at >= t && at < t+256) midi.addEvent (m, at-t); };
            add (0, MidiMessage::noteOn (1,57,segment ? .74f : .59f));
            add (segment ? 5*sr : sr/2, MidiMessage::noteOff (1,57));
            if (segment != 1)
            {
                add (sr*3, MidiMessage::noteOn (1,segment ? 64 : 57,.94f));
                add (sr*4, MidiMessage::noteOff (1,segment ? 64 : 57));
            }
            p.processBlock (b,midi);
        }
        int start = segment*10*sr;
        check (demo.getRMSLevel (0,start+sr,sr) > .003f, "Silent segment");
        if (segment == 1) check (demo.getRMSLevel (0,start,sr/8) < .015f, "Rub onset");
        demo.applyGainRamp (start+8*sr,sr*2,1,0);
    }
    std::unique_ptr<OutputStream> stream = out.getChildFile ("EmptyMountain.wav").createOutputStream();
    check (stream && stream->setPosition (0), "Audio file");
    static_cast<FileOutputStream*> (stream.get())->truncate();
    auto writer = WavAudioFormat().createWriterFor (stream, AudioFormatWriterOptions().withSampleRate (sr)
                                                     .withNumChannels (2).withBitsPerSample (24));
    check (writer && writer->writeFromAudioSampleBuffer (demo,0,demo.getNumSamples()), "Audio export");
    std::cout << "All checks passed. Peak " << demo.getMagnitude (0,demo.getNumSamples()) << std::endl;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
