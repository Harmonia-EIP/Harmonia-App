#pragma once

#include <juce_core/juce_core.h>
#include <array>

/**
 * Version MAJEUR.MINEUR.PATCH, comparable (voir docs/RELEASING.md).
 *
 *   SemVer::parse ("1.4.12") < SemVer::parse ("1.10.0")   // true : comparé nombre par nombre
 *
 * Tolère un « v » devant et un suffixe « -beta... » (ignoré). Texte illisible : valid == false.
 */
struct SemVer
{
    std::array<int, 3> parts { 0, 0, 0 };
    bool valid = false;

    static SemVer parse (const juce::String& text)
    {
        SemVer v;

        const auto core = text.trim()
                              .trimCharactersAtStart ("vV")
                              .upToFirstOccurrenceOf ("-", false, false)
                              .upToFirstOccurrenceOf ("+", false, false);

        juce::StringArray bits;
        bits.addTokens (core, ".", {});

        if (bits.isEmpty() || bits.size() > 3)
            return v;

        for (int i = 0; i < bits.size(); ++i)
        {
            if (bits[i].isEmpty() || ! bits[i].containsOnly ("0123456789") || bits[i].length() > 6)
                return v;

            v.parts[(size_t) i] = bits[i].getIntValue();
        }

        v.valid = true;
        return v;
    }

    juce::String toString() const
    {
        return juce::String (parts[0]) + "." + juce::String (parts[1]) + "." + juce::String (parts[2]);
    }

    bool operator<  (const SemVer& o) const { return parts <  o.parts; }
    bool operator>  (const SemVer& o) const { return parts >  o.parts; }
    bool operator== (const SemVer& o) const { return parts == o.parts; }
    bool operator!= (const SemVer& o) const { return parts != o.parts; }
};
