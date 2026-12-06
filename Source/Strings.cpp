// FH Frequency Shifter: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.shift",  "Shift",  "Shift" },
        { "param.spread", "Spread", "Spread" },
        { "param.mix",    "Mix",    "Mix" },

        // Werks-Presets
        { "Langsame Schwebung", "Slow Beating",    "Langsame Schwebung" },
        { "Schwebung",          "Beating",         "Schwebung" },
        { "Breite Schwebung",   "Wide Beating",    "Breite Schwebung" },
        { "Gesang verdichten",  "Thicken Vocals",  "Gesang verdichten" },
        { "Leicht verstimmt",   "Slightly Detuned", "Leicht verstimmt" },
        { "Tiefer Rumpler",     "Deep Rumble",     "Tiefer Rumpler" },
        { "Metallstimme",       "Metal Voice",     "Metallstimme" },
        { "Glasklang",          "Glass Tone",      "Glasklang" },
        { "Außer Kontrolle",    "Out of Control",  "Außer Kontrolle" },
    };
    return table;
}
