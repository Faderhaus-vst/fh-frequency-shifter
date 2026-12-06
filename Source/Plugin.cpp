#include "PbPlugin.h"
#include "FrequencyShifterDsp.h"

using namespace juce;

namespace
{
    String hzText (float v)
    {
        const auto sign = v > 0.0f ? "+" : (v < 0.0f ? "-" : "");
        const float a = std::abs (v);
        return sign + (a >= 1000.0f ? String (a / 1000.0f, 2) + " kHz" : String (a, a < 10.0f ? 1 : 0) + " Hz");
    }

    /** Verschiebung in Hz: symmetrisch, um 0 fein auflösend. */
    std::unique_ptr<AudioParameterFloat> shiftParam()
    {
        return std::make_unique<pb::Translated<AudioParameterFloat>> (
            ParameterID { "shift", 1 }, "param.shift", NormalisableRange<float> (-2000.0f, 2000.0f, 0.0f, 0.35f, true), 0.0f,
            AudioParameterFloatAttributes()
                .withLabel ("Hz")
                .withStringFromValueFunction ([] (float v, int) { return hzText (v); })
                .withValueFromStringFunction ([] (const String& s)
                {
                    const float v = s.retainCharacters ("0123456789.,-").replaceCharacter (',', '.').getFloatValue();
                    return s.containsIgnoreCase ("k") ? v * 1000.0f : v;
                }));
    }
}

/** FH Frequency Shifter: Shift, Spread, Mix - ohne Latenz. */
class FrequencyShifterProcessor : public pb::Processor
{
public:
    FrequencyShifterProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (shiftParam());
        layout.add (pb::percentParam ("spread", "param.spread", 0.0f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "shift", "spread", "mix" }; }
    std::unique_ptr<Component> createDisplay() override;
    Colour getPluginColour() const override { return Colour (0xFFFF9A3C); }
    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard (Shift 0 Hz, Spread 0, Mix 100 %).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Bewegung", "Langsame Schwebung", { { "shift", 0.5f }, { "mix", 50 } } },
            { "Bewegung", "Schwebung",          { { "shift", 1.5f }, { "mix", 50 } } },
            { "Bewegung", "Breite Schwebung",   { { "shift", 3 }, { "spread", 100 }, { "mix", 50 } } },

            { "Gesang", "Gesang verdichten",    { { "shift", 8 }, { "spread", 50 }, { "mix", 30 } } },

            { "Kreativ", "Leicht verstimmt",    { { "shift", 25 } } },
            { "Kreativ", "Tiefer Rumpler",      { { "shift", -80 } } },
            { "Kreativ", "Metallstimme",        { { "shift", 150 } } },
            { "Kreativ", "Glasklang",           { { "shift", 580 }, { "spread", 40 } } },
            { "Kreativ", "Außer Kontrolle", { { "shift", 1500 }, { "spread", 100 } } },
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, currentSettings());
    }

    FrequencyShifterDsp::Settings currentSettings() const
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = param ("shift");
        s.spread = param ("spread");
        s.mix = param ("mix");
        return s;
    }

    FrequencyShifterDsp dsp;
};

/** Anzeige: Obertonreihe eines Tons (blass) und wohin jeder Oberton wandert - alle um dieselben Hz. */
class FrequencyShifterDisplay : public pb::Display, private Timer
{
public:
    explicit FrequencyShifterDisplay (FrequencyShifterProcessor& p) : processor (p) { startTimerHz (15); }

    void paintBackground (Graphics& g, Rectangle<float> bounds, const ds::AluTheme& t, Colour) override
    {
        const auto area = bounds.reduced (16.0f, 10.0f);
        const auto plot = plotFor (bounds);

        g.setFont (ds::alu::scaleFont());
        for (float hz = 0.0f; hz <= maxHz; hz += 500.0f)
        {
            const bool major = std::fmod (hz, 1000.0f) == 0.0f;
            g.setColour (major ? t.gridStrong : t.grid);
            g.fillRect (Rectangle<float> (xFor (plot, hz), plot.getY(), 1.0f, plot.getHeight()));
            if (major)
            {
                g.setColour (t.scale);
                const auto label = hz == 0.0f ? String ("0") : String ((int) (hz / 1000.0f)) + " kHz";
                g.drawText (label, Rectangle<float> (xFor (plot, hz) - 30.0f, plot.getBottom() + 2.0f, 60.0f, 14.0f).constrainedWithin (area),
                            hz == 0.0f ? Justification::left : (hz == maxHz ? Justification::right : Justification::centred));
            }
        }
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (plot.getX(), plot.getBottom(), plot.getWidth(), 1.0f));
    }

    void paintContent (Graphics& g, Rectangle<float> bounds, const ds::AluTheme& t, Colour pc) override
    {
        const auto s = processor.currentSettings();
        const float rightHz = FrequencyShifterDsp::rightShift (s.shiftHz, s.spread);
        const bool stereo = std::abs (rightHz - s.shiftHz) > 0.5f;

        // Statuszeile oben rechts (Schema 7a, Kit)
        drawStatus (g, bounds, stereo ? "L " + hzText (s.shiftHz) + "   R " + hzText (rightHz) : hzText (s.shiftHz));

        const auto plot = plotFor (bounds);
        auto xAt = [&] (float hz) { return xFor (plot, hz); };

        const float top = plot.getY(), bottom = plot.getBottom();
        for (int k = 1; fundamental * (float) k <= maxHz; ++k)
        {
            const float level = 1.0f / std::sqrt ((float) k);
            const float h = (bottom - top) * level;
            const float in = fundamental * (float) k;

            g.setColour (t.reference);
            g.fillRect (Rectangle<float> (xAt (in) - 1.0f, bottom - h, 2.0f, h));

            auto drawShifted = [&] (float shiftHz, bool main)
            {
                const float out = std::abs (in + shiftHz);   // unter 0 Hz klappt die Frequenz zurück
                if (out > maxHz)
                    return;
                const auto bar = Rectangle<float> (xAt (out) - 1.5f, bottom - h * 0.92f, 3.0f, h * 0.92f);
                if (main)
                {
                    Path p;
                    p.addRectangle (bar);
                    ds::alu::fillGlow (g, p, pc, 2.2f);
                }
                else
                {
                    g.setColour (pc.withAlpha (0.4f));   // rechter Kanal (Spread) gedämpft
                    g.fillRect (bar);
                }
            };

            if (stereo)
                drawShifted (rightHz, false);
            drawShifted (s.shiftHz, true);
        }
    }

private:
    static constexpr float maxHz = 3000.0f, fundamental = 220.0f;

    static Rectangle<float> plotFor (Rectangle<float> bounds)
    {
        return bounds.reduced (16.0f, 10.0f).withTrimmedTop (22.0f).withTrimmedBottom (16.0f);
    }

    static float xFor (Rectangle<float> plot, float hz) { return plot.getX() + plot.getWidth() * hz / maxHz; }

    void timerCallback() override { repaint(); }

    FrequencyShifterProcessor& processor;
};

std::unique_ptr<Component> FrequencyShifterProcessor::createDisplay() { return std::make_unique<FrequencyShifterDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FrequencyShifterProcessor(); }
