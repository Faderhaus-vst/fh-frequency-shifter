// Messprogramm für FH Frequency Shifter - läuft im Release-CI, Release nur wenn alles grün ist.
#include "FrequencyShifterDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    void run (FrequencyShifterDsp& dsp, Buffer& b, const FrequencyShifterDsp::Settings& s, int start = 0, int length = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        for (int pos = start; pos < start + length; pos += 512)
        {
            const int n = juce::jmin (512, start + length - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            dsp.process (view, s);
        }
    }

    std::unique_ptr<FrequencyShifterDsp> make (const FrequencyShifterDsp::Settings& s, int channels = 2)
    {
        auto dsp = std::make_unique<FrequencyShifterDsp>();
        dsp->prepare (sr, 512, channels);
        auto warm = silence (0.3, sr, channels);
        run (*dsp, warm, s);
        dsp->reset();
        return dsp;
    }
}

int main()
{
    Report r ("FH Frequency Shifter");

    // Mix 0: unverändert, ohne Latenz
    {
        FrequencyShifterDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (*dsp, x, s);
        r.check (indexOfPeak (x) == 100 && near (x.getSample (0, 100), 1.0f, 1.0e-6f) && peak (x, 101) < 1.0e-6f,
                 "Mix 0: Signal unverändert, Latenz 0 Samples");
    }

    // Mix 100: kein Puffer - die Antwort beginnt sofort (die Allpässe verschieben nur die Phase)
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = 0.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (*dsp, x, s);
        r.check (peak (x, 0, 100) == 0.0f && peak (x, 100, 2) > 0.1f,
                 "Mix 100 %: Antwort beginnt sofort (innerhalb 1 Sample), kein Puffer");
    }

    // Verschiebung nach oben und unten, Unterdrückung des Spiegelbands
    for (auto [shift, inHz] : { std::pair<float, double> { 100.0f, 1000.0 }, { -300.0f, 1000.0 }, { 1500.0f, 200.0 }, { 25.0f, 5000.0 } })
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = shift;
        // gemessen über genau 1 s ab 0,5 s: jede ganzzahlige Frequenz passt ganz hinein, kein Übersprechen der Messung
        auto dsp = make (s);
        auto x = sine (inHz, 1.5, sr, 0.5f);
        run (*dsp, x, s);
        const double target = inHz + shift, mirror = inHz - shift;
        const float wanted = magnitudeAt (x, target, sr, 0, 24000, 48000);
        const float image = magnitudeAt (x, mirror, sr, 0, 24000, 48000);
        const float rest = magnitudeAt (x, inHz, sr, 0, 24000, 48000);
        const float rejection = toDb (juce::jmax (image, rest) / wanted);
        r.check (near (wanted, 0.5f, 0.01f) && rejection < -40.0f,
                 String (inHz, 0) + " Hz " + (shift > 0 ? "+" : "") + String (shift, 0) + " Hz -> " + String (target, 0) + " Hz bei "
                     + fmt (wanted, 3) + " (soll 0,5), Rest " + String (juce::roundToInt (rejection)) + " dB");
    }

    // Spread 100 %: rechts in die Gegenrichtung
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = 200.0f;
        s.spread = 1.0f;
        auto dsp = make (s);
        auto x = sine (1000.0, 1.5, sr, 0.5f);
        run (*dsp, x, s);
        const float left = magnitudeAt (x, 1200.0, sr, 0, 24000, 48000);
        const float right = magnitudeAt (x, 800.0, sr, 1, 24000, 48000);
        r.check (near (left, 0.5f, 0.01f) && near (right, 0.5f, 0.01f), "Spread 100 %: links 1200 Hz, rechts 800 Hz");
    }

    // Pegel auf Rauschen unverändert
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = 300.0f;
        auto dsp = make (s);
        auto x = noise (2.0, sr, 0.5f);
        const float inDb = rmsDb (x, 48000, 48000);
        run (*dsp, x, s);
        const float outDb = rmsDb (x, 48000, 48000);
        r.check (near (outDb, inDb, 1.0f), "Rauschen: Pegel " + fmt (outDb - inDb) + " dB zum Original (soll +-1)");
    }

    // Shift und Mix drehen ohne Knackser
    {
        FrequencyShifterDsp::Settings a, b;
        a.shiftHz = 0.0f; a.mix = 0.0f;
        b.shiftHz = 200.0f; b.mix = 1.0f; b.spread = 1.0f;
        auto dsp = make (a);
        auto x = sine (200.0, 2.0, sr, 0.25f);
        run (*dsp, x, a, 0, 48000);
        run (*dsp, x, b, 48000, 48000);
        const float step = juce::jmax (maxStep (x, 0), maxStep (x, 1));
        r.check (step < 0.03f, "Shift 0->200 Hz, Mix 0->100 %: ohne Sprung (größter Schritt " + fmt (step, 4) + ")");
    }

    // Mono, laut, Stille
    {
        FrequencyShifterDsp::Settings s;
        s.shiftHz = -2000.0f; s.spread = 0.5f;
        auto dsp = make (s, 1);
        auto mono = noise (1.0, sr, 1.0f, 1);
        run (*dsp, mono, s);
        r.check (allFinite (mono) && rms (mono, 24000, 24000) > 0.1f, "Mono, Extremwerte, lautes Rauschen: gültig");

        auto dsp2 = make (s);
        auto quiet = silence (0.5, sr);
        run (*dsp2, quiet, s);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    // Standardwerte wie die Referenz: Shift 0 Hz -> nicht verstimmt, Pegel gleich (1 kHz bei -18 dBFS)
    {
        FrequencyShifterDsp::Settings s;
        auto dsp = make (s);
        auto x = sine (1000.0, 1.5, sr, juce::Decibels::decibelsToGain (-18.0f));
        run (*dsp, x, s);
        const float level = rmsDb (x, 24000, 48000) + 21.0103f;
        const float atTone = toDb (magnitudeAt (x, 1000.0, sr, 0, 24000, 48000) / juce::Decibels::decibelsToGain (-18.0f));
        r.check (s.shiftHz == 0.0f && std::abs (level) < 0.1f && std::abs (atTone) < 0.1f,
                 "Standardwerte: Shift 0 Hz, 1 kHz bleibt 1 kHz, Pegel " + fmt (level, 2) + " dB (Referenz 0,0 dB)");
    }

    return r.finish();
}
