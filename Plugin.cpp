#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Art.h"

using namespace juce;
static String ru (const char* s) { return String::fromUTF8 (s); }

struct Knob { const char* id; const char* name; const char* hint; float def; };
static const Knob knobs[] = {
    { "clean", "ЧИСТКА",  "гейт + срез низа",  0.30f },
    { "guts",  "КИШКИ",   "компрессия",        0.50f },
    { "hiss",  "ШЁПОТ",   "де-эссер",          0.35f },
    { "nails", "НОГТИ",   "яркость и воздух",  0.45f },
    { "blood", "КРОВЬ",   "дисторшн",          0.20f },
    { "rot",   "ГНИЛЬ",   "биткраш",           0.00f },
    { "ghost", "ПРИЗРАК", "дилей в темп",      0.20f },
    { "grave", "МОГИЛА",  "реверб",            0.25f },
    { "out",   "ГРОБ",    "громкость",         0.50f }
};
constexpr int numKnobs = 9;

struct Preset { const char* name; float v[numKnobs]; };
static const Preset presets[] = {
    { "СВЕЖИЙ ТРУП",   { .30f,.50f,.35f,.45f,.20f,.00f,.20f,.25f,.50f } },
    { "РЕЙДЖ В СКЛЕПЕ",{ .40f,.80f,.50f,.60f,.75f,.15f,.15f,.15f,.42f } },
    { "ПРИЗРАК СОСЫ",  { .35f,.55f,.40f,.55f,.15f,.00f,.60f,.70f,.50f } },
    { "ГНИЛОЙ ТЕЛЕФОН",{ .90f,.70f,.30f,.20f,.55f,.70f,.10f,.10f,.45f } }
};

class Proc : public AudioProcessor
{
public:
    AudioProcessorValueTreeState state;
    Proc() : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo())
                                              .withOutput ("Out", AudioChannelSet::stereo())),
             state (*this, nullptr, "KN", layout()) {}

    static AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        for (auto& k : knobs)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { k.id, 1 }, ru (k.name),
                                                          NormalisableRange<float> (0.f, 1.f), k.def));
        return l;
    }

    void prepareToPlay (double rate, int block) override
    {
        sr = rate;
        dsp::ProcessSpec spec { rate, (uint32) jmax (1, block), 2 };
        gate.prepare (spec); hp.prepare (spec); comp.prepare (spec); air.prepare (spec);
        split.prepare (spec); delay.prepare (spec);
        split.setCutoffFrequency (6000.f);
        delay.setMaximumDelayInSamples ((int) (rate * 2.0) + 1);
        reverb.setSampleRate (rate);
        gate.reset(); hp.reset(); comp.reset(); air.reset(); split.reset(); delay.reset(); reverb.reset();
        env[0] = env[1] = held[0] = held[1] = tone[0] = tone[1] = 0.f;
        counter = 0;
        time.reset (rate, 0.2); gain.reset (rate, 0.05);
        time.setCurrentAndTargetValue ((float) rate * 0.32f);
        gain.setCurrentAndTargetValue (1.f);
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& b) const override
    {
        auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet()
            && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo());
    }

    float get (int i) const { return state.getRawParameterValue (knobs[i].id)->load(); }

    void processBlock (AudioBuffer<float>& buf, MidiBuffer&) override
    {
        ScopedNoDenormals nd;
        const int n = buf.getNumSamples(), ch = jmin (2, buf.getNumChannels());
        const float clean = get (0), guts = get (1), hiss = get (2), nails = get (3),
                    blood = get (4), rot = get (5), ghost = get (6), grave = get (7);

        gate.setThreshold (-90.f + clean * 45.f); gate.setRatio (4.f);
        gate.setAttack (2.f); gate.setRelease (120.f);
        hp.setType (dsp::StateVariableTPTFilterType::highpass);
        hp.setCutoffFrequency (40.f + clean * 180.f);
        comp.setThreshold (-8.f - guts * 28.f); comp.setRatio (1.5f + guts * 6.5f);
        comp.setAttack (5.f); comp.setRelease (90.f);
        *air.state = dsp::IIR::ArrayCoefficients<float>::makeHighShelf (
            sr, 7500.f, 0.7f, Decibels::decibelsToGain (nails * 10.f));

        dsp::AudioBlock<float> block (buf);
        auto sub = block.getSubsetChannelBlock (0, (size_t) ch);
        dsp::ProcessContextReplacing<float> ctx (sub);
        gate.process (ctx); hp.process (ctx); comp.process (ctx); air.process (ctx);

        const float makeup = Decibels::decibelsToGain (guts * 9.f);
        const float drive = 1.f + blood * 14.f;
        const float norm = 1.f / std::pow (drive, 0.6f);
        const int hold = 1 + (int) (rot * rot * 14.f);
        const float steps = std::pow (2.f, 15.f - rot * 10.f);
        const float thresh = Decibels::decibelsToGain (-18.f - hiss * 24.f);
        const float atk = std::exp (-1.f / (float) (sr * 0.001));
        const float rel = std::exp (-1.f / (float) (sr * 0.06));

        double bpm = 140.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm()) bpm = *b;
        // восьмая с точкой
        time.setTargetValue ((float) jmin (sr * 1.9, sr * 45.0 / jmax (30.0, bpm)));
        gain.setTargetValue (Decibels::decibelsToGain ((get (8) - 0.5f) * 24.f));

        for (int i = 0; i < n; ++i)
        {
            const float d = time.getNextValue(), g = gain.getNextValue();
            const bool grab = (counter == 0);
            counter = (counter + 1) % hold;
            for (int c = 0; c < ch; ++c)
            {
                float x = buf.getSample (c, i) * makeup, lo, hi;
                split.processSample (c, x, lo, hi);
                const float a = std::abs (hi);
                const float k = a > env[c] ? atk : rel;
                env[c] = k * env[c] + (1.f - k) * a;
                if (hiss > 0.f && env[c] > thresh) hi *= std::pow (thresh / env[c], hiss);
                x = lo + hi;

                if (blood > 0.f)
                {
                    const float wet = std::tanh (x * drive) * norm;
                    x += (wet - x) * jmin (1.f, blood * 2.f);
                }
                if (rot > 0.f)
                {
                    if (grab || hold == 1) held[c] = std::round (x * steps) / steps;
                    x = held[c];
                }

                const float echo = delay.popSample (c, d);
                tone[c] += 0.35f * (echo - tone[c]);
                delay.pushSample (c, x * ghost + tone[c] * (0.2f + ghost * 0.45f));
                buf.setSample (c, i, (x + tone[c] * 0.8f) * g);
            }
        }
        split.snapToZero();

        Reverb::Parameters r;
        r.roomSize = 0.5f + grave * 0.45f; r.damping = 0.6f; r.width = 1.f;
        r.wetLevel = grave * 0.35f; r.dryLevel = 0.5f - grave * 0.1f;
        reverb.setParameters (r);
        if (ch == 2) reverb.processStereo (buf.getWritePointer (0), buf.getWritePointer (1), n);
        else         reverb.processMono (buf.getWritePointer (0), n);

        // мягкий лимитер, чтобы не рвало уши
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i)
            {
                float x = buf.getSample (c, i), a = std::abs (x);
                if (a > 0.8f) x = std::copysign (0.8f + 0.18f * std::tanh ((a - 0.8f) / 0.18f), x);
                buf.setSample (c, i, x);
            }
    }

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Kladbishche Normis0v"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& m) override
    {
        if (auto x = state.copyState().createXml()) copyXmlToBinary (*x, m);
    }
    void setStateInformation (const void* d, int s) override
    {
        if (auto x = getXmlFromBinary (d, s)) state.replaceState (ValueTree::fromXml (*x));
    }

private:
    double sr = 44100.0;
    dsp::NoiseGate<float> gate;
    dsp::StateVariableTPTFilter<float> hp;
    dsp::Compressor<float> comp;
    dsp::ProcessorDuplicator<dsp::IIR::Filter<float>, dsp::IIR::Coefficients<float>> air;
    dsp::LinkwitzRileyFilter<float> split;
    dsp::DelayLine<float, dsp::DelayLineInterpolationTypes::Linear> delay;
    Reverb reverb;
    SmoothedValue<float> time, gain;
    float env[2] {}, held[2] {}, tone[2] {};
    int counter = 0;
};

//==============================================================================
struct CryptLook : LookAndFeel_V4
{
    CryptLook()
    {
        setColour (ComboBox::backgroundColourId, Colour (0xff0a0909));
        setColour (ComboBox::outlineColourId, Colour (0xff5a0a0e));
        setColour (ComboBox::textColourId, Colour (0xffcfc8bd));
        setColour (ComboBox::arrowColourId, Colour (0xff9b0f16));
        setColour (PopupMenu::backgroundColourId, Colour (0xff0a0909));
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff5a0a0e));
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, Slider&) override
    {
        auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = jmin (w, h) * 0.315f, a = a0 + pos * (a1 - a0);

        Path back, arc;
        back.addCentredArc (c.x, c.y, r + 8, r + 8, 0, a0, a1, true);
        arc.addCentredArc (c.x, c.y, r + 8, r + 8, 0, a0, a, true);
        g.setColour (Colour (0xff231d1c)); g.strokePath (back, PathStrokeType (3.f));
        g.setColour (Colour (0x55d0101c)); g.strokePath (arc, PathStrokeType (9.f));
        g.setColour (Colour (0xffb80d17)); g.strokePath (arc, PathStrokeType (3.f));

        g.setGradientFill (ColourGradient (Colour (0xff35302e), c.x - r, c.y - r,
                                           Colour (0xff030303), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0xff4a4441));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.f);

        // длинный чёрный коготь вместо стрелки
        Path nail;
        nail.startNewSubPath (-7.f, -2.f);
        nail.quadraticTo (-9.f, -r * 0.8f, 2.f, -r - 17.f);
        nail.quadraticTo (10.f, -r * 0.7f, 7.f, -2.f);
        nail.quadraticTo (0.f, 8.f, -7.f, -2.f);
        auto t = AffineTransform::rotation (a).translated (c.x, c.y);
        g.setColour (Colours::black); g.fillPath (nail, t);
        g.setColour (Colour (0xffd8d2c8)); g.strokePath (nail, PathStrokeType (0.9f), t);
        Path shine;
        shine.startNewSubPath (-3.f, -8.f);
        shine.quadraticTo (-5.f, -r * 0.7f, 0.f, -r - 6.f);
        g.setColour (Colours::white.withAlpha (0.55f)); g.strokePath (shine, PathStrokeType (1.4f), t);
    }
};

class Editor : public AudioProcessorEditor
{
public:
    explicit Editor (Proc& p) : AudioProcessorEditor (p), proc (p)
    {
        setLookAndFeel (&look);
        for (int i = 0; i < numKnobs; ++i)
        {
            auto& s = sliders[i];
            s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
            s.setPopupDisplayEnabled (true, false, this);
            addAndMakeVisible (s);
            att[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, knobs[i].id, s);
            s.setDoubleClickReturnValue (true, knobs[i].def);
            s.textFromValueFunction = [] (double v) { return String (roundToInt (v * 100)) + "%"; };
        }
        for (int i = 0; i < numElementsInArray (presets); ++i) box.addItem (ru (presets[i].name), i + 1);
        box.setTextWhenNothingSelected (ru ("выбери способ захоронения"));
        box.onChange = [this]
        {
            const int i = box.getSelectedId() - 1;
            if (i < 0) return;
            for (int k = 0; k < numKnobs; ++k)
                sliders[k].setValue (presets[i].v[k], sendNotificationSync);
        };
        addAndMakeVisible (box);
        setSize (1180, 640);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void resized() override
    {
        box.setBounds (450, 126, 280, 28);
        for (int i = 0; i < numKnobs; ++i) sliders[i].setBounds (cell (i).withHeight (96));
    }

    void paint (Graphics& g) override
    {
        if (bg.isNull()) render();
        g.drawImage (bg, getLocalBounds().toFloat());
    }

private:
    static Rectangle<int> cell (int i)
    {
        if (i < 5) return { 260 + i * 132, 180, 132, 140 };
        return { 326 + (i - 5) * 132, 350, 132, 140 };
    }

    void render()
    {
        bg = Image (Image::ARGB, 2360, 1280, true);
        Graphics g (bg);
        g.addTransform (AffineTransform::scale (2.f));
        Random rnd (666);

        g.setGradientFill (ColourGradient (Colour (0xff171313), 590, 240, Colour (0xff000000), 0, 640, true));
        g.fillAll();
        for (int i = 0; i < 13000; ++i)
        {
            g.setColour (Colours::white.withAlpha (rnd.nextFloat() * 0.07f));
            g.fillRect (rnd.nextFloat() * 1180, rnd.nextFloat() * 640, 1.f, 1.f);
        }
        // трещины в бетоне
        for (int i = 0; i < 26; ++i)
        {
            Path p; float x = rnd.nextFloat() * 1180, y = rnd.nextFloat() * 640;
            p.startNewSubPath (x, y);
            for (int j = 0; j < 9; ++j) p.lineTo (x += rnd.nextFloat() * 26 - 13, y += rnd.nextFloat() * 18 - 4);
            g.setColour (Colour (0x30807870)); g.strokePath (p, PathStrokeType (0.7f));
        }
        // надгробия и кресты
        for (int i = 0; i < 19; ++i)
        {
            const float x = i * 66.f + rnd.nextFloat() * 20, h = 35 + rnd.nextFloat() * 50, y = 600 - h;
            g.setColour (Colour (0xff100e0e));
            if (i % 3 == 0) { g.fillRect (x + 14, y, 9.f, h); g.fillRect (x, y + 14, 37.f, 8.f); }
            else            g.fillRoundedRectangle (x, y, 38.f, h + 20, 17.f);
        }
        art::rick (g, AffineTransform::translation (2.f, 20.f));
        // кишки
        for (int i = 0; i < 5; ++i)
        {
            Path p; float x = -30, y = 580 + i * 13.f;
            p.startNewSubPath (x, y);
            while (x < 1210)
            {
                const float nx = x + 55 + rnd.nextFloat() * 50, ny = 565 + rnd.nextFloat() * 75;
                p.cubicTo (x + 50, y - 45, nx - 50, ny + 45, nx, ny);
                x = nx; y = ny;
            }
            const float th = 12 + rnd.nextFloat() * 8;
            g.setColour (Colour (0xff120102)); g.strokePath (p, PathStrokeType (th + 3, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colour (0xff4a0d13)); g.strokePath (p, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colour (0x66b04a50)); g.strokePath (p, PathStrokeType (th * 0.25f), AffineTransform::translation (0, -th * 0.22f));
        }
        // кровавые подтёки сверху
        g.setColour (Colour (0xff6e060b));
        g.fillRect (0, 0, 1180, 9);
        for (float x = 0; x < 1180; x += 7 + rnd.nextFloat() * 17)
        {
            const bool side = x < 40 || (x > 235 && x < 300) || x > 1120;
            const float len = 8 + std::pow (rnd.nextFloat(), 2.5f) * (side ? 150.f : 34.f);
            const float w = 2.5f + rnd.nextFloat() * 5;
            g.setColour (Colour (0xff6e060b));
            g.fillRoundedRectangle (x, 0, w, len, w / 2);
            g.fillEllipse (x - 1.5f, len - w, w + 3, w + 4);
            g.setColour (Colour (0x55ff6a6a));
            g.fillEllipse (x + 0.5f, len - w + 2, 2.f, 2.5f);
        }
        // брызги
        for (int s = 0; s < 6; ++s)
        {
            const float cx = rnd.nextFloat() * 1180, cy = 150 + rnd.nextFloat() * 350;
            for (int i = 0; i < 40; ++i)
            {
                const float d = std::pow (rnd.nextFloat(), 2.f) * 70, a = rnd.nextFloat() * 6.283f;
                const float r = 0.7f + rnd.nextFloat() * (70 - d) / 20;
                g.setColour (Colour (0x7767050a));
                g.fillEllipse (cx + std::cos (a) * d, cy + std::sin (a) * d, r, r);
            }
        }

        art::hand (g, AffineTransform::translation (918.f, 40.f));
        art::gothic (g, ru ("КЛАДБИЩЕ НОРМИС0В"), 590.f, 46.f, 38.f, Colour (0xffe6dfd3), Colour (0xff8c0910));
        g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 13.f, Font::plain)));
        g.setColour (Colour (0xff8f877e));
        g.drawText (ru ("†  владелец: lovesosa4ever  †"), 0, 100, 1180, 18, Justification::centred);

        for (int i = 0; i < numKnobs; ++i)
        {
            auto c = cell (i);
            art::gothic (g, ru (knobs[i].name), (float) c.getCentreX(), c.getY() + 101.f, 14.f,
                         Colour (0xffe6dfd3), Colour (0xff8c0910));
            g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 11.f, Font::plain)));
            g.setColour (Colour (0xff8f877e));
            g.drawText (ru (knobs[i].hint), c.getX(), c.getY() + 124, c.getWidth(), 15, Justification::centred);
        }
        g.setColour (Colour (0xff3a3331));
        g.drawRect (14, 14, 1152, 612, 1);
    }

    Proc& proc;
    CryptLook look;
    Image bg;
    Slider sliders[numKnobs];
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> att[numKnobs];
    ComboBox box;
};

AudioProcessorEditor* Proc::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
