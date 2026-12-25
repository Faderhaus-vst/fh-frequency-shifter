#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

/** DSP von FH Frequency Shifter - ohne JUCE-Processor, damit der Test ihn direkt messen kann.
    Einseitenband-Verschiebung: Zwei Allpass-Ketten (IIR) erzeugen zwei um 90° versetzte Fassungen des Signals
    (Hilbert-Paar), die mit Kosinus/Sinus der Verschiebefrequenz gemischt werden. Alle Frequenzen wandern um
    denselben Betrag in Hz - Obertöne werden unharmonisch. Kein Puffer, keine Vorausschau: Latenz 0.
    Spread: rechts wird die Verschiebung bis zur Gegenrichtung gedreht (100 % = links hoch, rechts runter). */
class FrequencyShifterDsp
{
public:
    struct Settings
    {
        float shiftHz = 0.0f;     // -2000..2000 Hz (Standard 0 wie die Referenz: unverstimmt)
        float spread = 0.0f;      // 0..1
        float mix = 1.0f;         // 0..1
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Verarbeitet den Block an Ort und Stelle. Einstellungen werden pro Block übernommen und geglättet. */
    void process (juce::AudioBuffer<float>&, const Settings&);

    static float rightShift (float shiftHz, float spread) noexcept { return shiftHz * (1.0f - 2.0f * spread); }

private:
    /** Allpass-Kette 2. Ordnung je Stufe: y[n] = a² (x[n] + y[n-2]) - x[n-2]. */
    struct AllpassChain
    {
        std::array<double, 4> coeff {};
        std::array<double, 4> x1 {}, x2 {}, y1 {}, y2 {};

        double process (double x) noexcept
        {
            for (size_t k = 0; k < 4; ++k)
            {
                const double y = coeff[k] * (x + y2[k]) - x2[k];
                x2[k] = x1[k]; x1[k] = x;
                y2[k] = y1[k]; y1[k] = y;
                x = y;
            }
            return x;
        }

        void clear() noexcept { x1 = {}; x2 = {}; y1 = {}; y2 = {}; }
    };

    struct Channel
    {
        AllpassChain real, imag;
        double realDelayed = 0.0;   // die reale Kette ist um ein Sample versetzt
        double phase = 0.0;
    };

    double sampleRate = 44100.0;
    std::array<Channel, 2> channels;
    juce::SmoothedValue<float> shift { 0.0f }, spread { 0.0f }, mix { 1.0f };
};
