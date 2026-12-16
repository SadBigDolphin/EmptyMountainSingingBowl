#include "Processor.h"

namespace mountain
{
using namespace juce;
namespace
{
const Colour gold (0xffedca88), ivory (0xfffff3d9), mist (0xffa7c3c5), ink (0xff071720);
Font face (float height, float tracking = 0.f, bool serif = false)
{
    return Font (FontOptions (serif ? "Georgia" : "Segoe UI", height, Font::plain)).withExtraKerningFactor (tracking);
}

struct Skin final : LookAndFeel_V4
{
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float value,
                           float start, float end, Slider&) override
    {
        float cx = x + w * .5f, cy = y + h * .5f, angle = start + value * (end - start);
        Graphics::ScopedSaveState restore (g);
        float scale = jmin (1.f, jmin (w, h) / 78.f);
        g.addTransform (AffineTransform::scale (scale, scale, cx, cy));
        for (int i = 0; i <= 30; ++i)
        {
            float a = start + (end - start) * i / 30.f;
            g.setColour ((a <= angle ? gold : mist).withAlpha (a <= angle ? .8f : .42f));
            g.drawLine (Line<float>::fromStartAndAngle ({cx,cy}, i % 5 == 0 ? 37.f : 34.f, a)
                        .withShortenedStart (32.f), 1.2f);
        }
        g.setGradientFill (ColourGradient (Colour (0xff37535a), cx - 8, cy - 28, ink, cx + 5, cy + 26, false));
        g.fillEllipse (cx-27,cy-27,54,54);
        g.setColour (gold.withAlpha (.62f));
        g.drawEllipse (cx-27,cy-27,54,54,1);
        g.setColour (gold);
        g.drawLine (Line<float>::fromStartAndAngle ({cx,cy}, 24, angle).withShortenedStart (13), 2.3f);
    }
    Font getComboBoxFont (ComboBox&) override { return face (18, .035f); }
    Font getTextButtonFont (TextButton&, int) override { return face (15, .09f); }
};

class Panel final : public Component, private Timer
{
public:
    explicit Panel (Processor& processor) : proc (processor)
    {
        setLookAndFeel (&skin);
        for (int i = 0; i < 2; ++i)
        {
            auto& box = boxes[i];
            auto* param = static_cast<AudioParameterChoice*> (proc.getParameters()[i]);
            box.addItemList (param->choices, 1);
            box.setJustificationType (Justification::centred);
            box.setColour (ComboBox::backgroundColourId, ink.withAlpha (.7f));
            box.setColour (ComboBox::outlineColourId, gold.withAlpha (.42f));
            box.setColour (ComboBox::textColourId, ivory);
            box.setColour (ComboBox::arrowColourId, gold);
            box.setBounds (i ? 770 : 40, 43, 150, 34);
            box.setName (param->name);
            addAndMakeVisible (box);
            selections[i] = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, param->paramID, box);
        }
        for (int i = 0; i < int (dials.size()); ++i)
        {
            auto& s = dials[i];
            auto* param = static_cast<AudioParameterFloat*> (proc.getParameters()[order[i]]);
            s.setName (param->name);
            s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            const bool isTuning = order[i] == tuning;
            if (isTuning)
            {
                s.setTextBoxStyle (Slider::TextBoxRight, false, 72, 26);
                s.setBounds (394, 390, 126, 54);
                s.setMouseDragSensitivity (320);
                s.setColour (Slider::textBoxBackgroundColourId, ink.withAlpha (.65f));
                s.setColour (Slider::textBoxHighlightColourId, mist.withAlpha (.4f));
            }
            else
            {
                s.setTextBoxStyle (Slider::TextBoxBelow, true, 88, 20);
                s.setBounds (dialX (i) - 49, dialY (i), 98, 103);
            }
            s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            s.setColour (Slider::textBoxTextColourId, gold);
            addAndMakeVisible (s);
            attachments[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, param->paramID, s);
            s.textFromValueFunction = [unit = param->getLabel(), isTuning] (double x)
            {
                return String (x, isTuning ? 0 : 1) + " " + unit;
            };
            s.updateText();
        }
        stop.setBounds (545, 401, 110, 32);
        stop.setColour (TextButton::buttonColourId, ink.withAlpha (.85f));
        stop.setColour (TextButton::textColourOffId, gold);
        stop.onClick = [this] { proc.silence.store (true); };
        addAndMakeVisible (stop);
        material = int (proc.snapshot()[body]);
        setSize (960, 580);
        startTimerHz (30);
    }
    ~Panel() override { release(); setLookAndFeel (nullptr); }
    void paint (Graphics& g) override
    {
        if (! background.isValid())
        {
            background = Image (Image::RGB, 960, 580, true);
            Graphics scene (background);
            landscape (scene);
        }
        g.drawImageAt (background, 0, 0);
        auto label = [&] (String s, int x, int y, Font f, Colour c)
        {
            g.setColour (c); g.setFont (f); g.drawText (s, x - 200, y, 400, 24, Justification::centred);
        };
        label ("BODY", 115, 14, face (13, .21f), mist);
        label ("MODE", 845, 14, face (13, .21f), mist);
        label ("EMPTY MOUNTAIN", 480, 25, face (27, .19f, true), ivory);
        label ("S I N G I N G    B O W L", 480, 55, face (13, .125f), gold);
        for (int i = 0; i < int (dials.size()); ++i)
            if (order[i] != tuning)
                label (dials[i].getName().toUpperCase(), dialX (i), dialY (i) - 22, face (14, .085f), ivory);
        bowl (g);
        label ("A4 TUNING", 346, 405, face (14, .085f), ivory);
        g.setColour (mist); g.setFont (face (12, .14f));
        g.drawText ("MELANCHOLY DOLPHIN", 38, 427, 230, 22, Justification::centredLeft);
        g.drawText ("16 VOICES   /   CC1 PRESSURE", 666, 427, 256, 22, Justification::centredRight);
        for (bool black : {false,true})
            for (int k = 36; k < 84; ++k)
            {
                if (MidiMessage::isMidiNoteBlack (k) != black) continue;
                auto b = keyRect (k);
                bool active = down == k || (lit & (uint64_t (1) << (k-36))) != 0;
                g.setColour (active ? gold : black ? ink : Colour (0xffd3dcd6));
                g.fillRoundedRectangle (b, 3.f);
                if (k % 12 == 0)
                {
                    g.setColour (ink); g.setFont (face (13));
                    g.drawText ("C" + String (k / 12 - 1), b.toNearestInt().removeFromBottom (26), Justification::centred);
                }
            }
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (Rectangle<int> (303, 201, 354, 158).contains (e.getPosition()))
        {
            down = 57;
            proc.play (down, jlimit (.24f, 1.f, (365 - e.y) / 154.f));
            repaint();
        }
        else { dragging = true; mouseDrag (e); }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (! dragging) return;
        for (bool black : {true,false})
            for (int k = 36; k < 84; ++k)
                if (MidiMessage::isMidiNoteBlack (k) == black && keyRect (k).contains (e.position))
                {
                    if (k != down)
                    {
                        release();
                        down = k;
                        proc.play (k, jlimit (.3f, 1.f, .38f + (e.y - 460) * .0065f));
                        repaint();
                    }
                    return;
                }
    }
    void mouseUp (const MouseEvent&) override { dragging = false; release(); repaint(); }

private:
    int dialX (int i) const { return 78 + (i % 2) * 118 + (i / 4) * 646; }
    int dialY (int i) const { return 141 + (i % 4 / 2) * 149; }
    Rectangle<float> keyRect (int k) const
    {
        constexpr int offsets[] = {0,1,1,2,2,3,4,4,5,5,6,6};
        float x = 32.f + ((k - 36) / 12 * 7 + offsets[k % 12]) * 32;
        return MidiMessage::isMidiNoteBlack (k) ? Rectangle<float> (x-10,460,19,60)
                                               : Rectangle<float> (x,460,30.5f,95);
    }
    void release()
    {
        if (down >= 0) proc.play (down, 0);
        down = -1;
    }
    void timerCallback() override
    {
        auto keys = proc.keys.load();
        if (keys != lit)
        {
            lit = keys;
            repaint (30, 458, 900, 100);
        }
        float next = jmax (proc.meter.load(), glow * .9f);
        int style = int (proc.snapshot()[body]);
        if (next < .0001f) next = 0;
        if (next != glow || style != material)
        {
            material = style; glow = next;
            repaint (255, 122, 450, 280);
        }
    }
    static void landscape (Graphics& g)
    {
        g.fillAll (ink);
        g.setGradientFill (ColourGradient (Colour (0xff62949a),480,246,ink,480,-30,true));
        g.fillRect (0,0,960,460);
        Random rand (825);
        for (int i=0; i<115; ++i)
        {
            g.setColour (ivory.withAlpha (.12f + .42f * rand.nextFloat()));
            g.fillEllipse (rand.nextFloat()*960, rand.nextFloat()*215, 1.4f,1.4f);
        }
        g.setGradientFill (ColourGradient (ivory,480,107,Colour (0xff81a3a2),480,197,false));
        g.fillEllipse (440,106,80,80);
        for (int j = 0; j < 4; ++j)
        {
            Path path;
            path.startNewSubPath (0,330);
            float rough = 0;
            for (int x=0; x<=960; x+=3)
            {
                rough = rough*.88f + rand.nextFloat()*6-3;
                float y = 186.f + j*28.f + 26*std::sin (x*.017f+j*2.04f)
                        + 10*std::sin (x*.041f+j*2.35f) + rough;
                path.lineTo (float (x), y);
            }
            path.lineTo (960,330); path.closeSubPath();
            g.setGradientFill (ColourGradient (ink.interpolatedWith (Colour (0xff508285),.68f-.2f*j),
                                480,139+j*26.f,Colour (0xff87a2a0),480,350+j*41.f,false));
            g.fillPath (path);
        }
        g.setGradientFill (ColourGradient (Colour (0xff294f56),480,318,ink,480,448,false));
        g.fillRect (0,318,960,142);
        for (int i=0; i<490; ++i)
        {
            float x=rand.nextFloat()*960, y=319+rand.nextFloat()*106;
            g.setColour ((std::abs(x-480)<48 ? gold : mist).withAlpha (rand.nextFloat()*.19f));
            g.drawHorizontalLine (int(y), x, x+rand.nextFloat()*41);
        }
        for (float edge : {0.f,960.f})
        {
            float sign = edge == 0 ? 1.f : -1.f;
            ColourGradient shade (ink,edge,200,ink.withAlpha (0.f),edge+sign*375,200,false);
            shade.addColour (.58, ink.withAlpha (.91f));
            g.setGradientFill (shade); g.fillRect (int(edge == 0 ? 0 : 585),0,375,460);
        }
    }

    void bowl (Graphics& g) const
    {
        auto shine = material == 1 ? Colour (0xffd9fbff) : material == 2 ? Colour (0xffd69164) : gold;
        auto shadow = material == 1 ? Colour (0xff38687a) : material == 2 ? Colour (0xff391c19) : Colour (0xff482e1a);
        float light = jmin (1.f, 3 * glow);
        for (int i = 0; i < 4; ++i)
        {
            float w = 240.f + i*51 + light*35;
            g.setColour (shine.withAlpha ((.34f + light*.46f) / (i+1)));
            g.drawEllipse (480-w/2, 349-w*.072f, w, w*.144f, 1.2f);
        }
        g.setGradientFill (ColourGradient (shine.withAlpha (.22f+.56f*light),480,263,
                                           shine.withAlpha (0.f),480,401,true));
        g.fillRect (275,123,410,278);
        Path shape;
        shape.startNewSubPath (307,224);
        shape.cubicTo (319,299,369,362,480,359);
        shape.cubicTo (591,362,641,299,653,224);
        shape.closeSubPath();
        ColourGradient metal (shadow,307,237,shadow,653,248,false);
        metal.addColour (.05, shine); metal.addColour (.17, shadow.brighter (.46f));
        metal.addColour (.39, shine); metal.addColour (.52, shine.interpolatedWith (shadow,.24f));
        metal.addColour (.79, shadow); metal.addColour (.96, shine.darker (.38f));
        g.setGradientFill (metal); g.fillPath (shape);
        g.saveState();
        g.reduceClipRegion (shape);
        g.setGradientFill (ColourGradient (shadow.withAlpha (0.f),480,235,shadow.withAlpha (.92f),480,356,false));
        g.fillPath (shape);
        Random texture (331);
        for (int i=0; i<570; ++i)
        {
            g.setColour ((i%2 ? shine : ink).withAlpha (.095f));
            g.fillEllipse (309+texture.nextFloat()*342,237+texture.nextFloat()*120,6,2.9f);
        }
        for (int y : {232,235,242,244,278,281,308,311,319})
        {
            g.reduceClipRegion (290, y, 380, 150);
            g.setColour (shadow.withAlpha (.72f)); g.drawEllipse (296,float(y-24),368,48,1.4f);
            g.setColour (shine.withAlpha (.5f)); g.drawEllipse (296,float(y-23),368,48,.7f);
        }
        g.restoreState();
        g.setColour (shine); g.strokePath (shape, PathStrokeType (1.2f));
        g.setGradientFill (ColourGradient (shadow,480,201,shine.darker (.47f),480,249,false));
        g.fillEllipse (307,201,346,46);
        g.setColour (shine.interpolatedWith (Colours::white, light*.8f));
        g.drawEllipse (307,201,346,46,3.7f);
        g.drawEllipse (310,204,340,40,1);
    }
    Processor& proc;
    Skin skin;
    Image background;
    TextButton stop { "SILENCE" };
    static constexpr std::array order { decay, breath, hardness, position, pressure, space, width, output, tuning };
    std::array<Slider,order.size()> dials;
    std::array<ComboBox,2> boxes;
    std::array<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>,order.size()> attachments;
    std::array<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>,2> selections;
    float glow = 0;
    uint64_t lit = 0;
    int down = -1, material = 0;
    bool dragging = false;
};

struct Editor final : AudioProcessorEditor
{
    explicit Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
    {
        addAndMakeVisible (panel);
        setResizable (true, true);
        getConstrainer()->setFixedAspectRatio (960.0 / 580);
        setResizeLimits (768,464,1440,870);
        setSize (960,580);
    }
    void resized() override { panel.setTransform (AffineTransform::scale (getWidth()/960.f, getHeight()/580.f)); }
    Panel panel;
};
}
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}
