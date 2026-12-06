#include "FrequencyShifterDsp.h"

namespace
{
    // 90°-Allpasspaar nach Olli Niemitalo (breitbandig, ca. 20 Hz .. 20 kHz bei 44,1/48 kHz)
    constexpr double realCoeffs[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
    constexpr double imagCoeffs[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
}

void FrequencyShifterDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    for (auto& c : channels)
        for (size_t k = 0; k < 4; ++k)
        {
            c.real.coeff[k] = realCoeffs[k] * realCoeffs[k];
            c.imag.coeff[k] = imagCoeffs[k] * imagCoeffs[k];
        }

    for (auto* v : { &shift, &spread, &mix })
        v->reset (sr, 0.05);
    reset();
}

void FrequencyShifterDsp::reset()
{
    for (auto& c : channels)
    {
        c.real.clear();
        c.imag.clear();
        c.realDelayed = 0.0;
        c.phase = 0.0;
    }
    for (auto* v : { &shift, &spread, &mix })
        v->setCurrentAndTargetValue (v->getTargetValue());
}

void FrequencyShifterDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    shift.setTargetValue (juce::jlimit (-2000.0f, 2000.0f, s.shiftHz));
    spread.setTargetValue (juce::jlimit (0.0f, 1.0f, s.spread));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));

    const double twoPi = juce::MathConstants<double>::twoPi;

    for (int i = 0; i < numSamples; ++i)
    {
        const float sh = shift.getNextValue(), sp = spread.getNextValue(), m = mix.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& c = channels[(size_t) ch];
            auto* data = buffer.getWritePointer (ch);
            const double x = data[i];

            const double re = c.realDelayed;
            c.realDelayed = c.real.process (x);
            const double im = c.imag.process (x);

            // Diese Allpasskette liefert im = -Hilbert(x); analytisches Signal (re - j im) mal e^(j phi): Realteil = re cos + im sin
            const double angle = twoPi * c.phase;
            const float wet = (float) (re * std::cos (angle) + im * std::sin (angle));
            data[i] = (float) x + m * (wet - (float) x);

            const double hz = ch == 0 ? sh : rightShift (sh, sp);
            c.phase += hz / sampleRate;
            c.phase -= std::floor (c.phase);
        }
    }
}
