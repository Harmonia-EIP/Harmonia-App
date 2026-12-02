#pragma once

#include <algorithm>
#include <cmath>

/**
 * Étage de sortie du plugin (C++ pur, sans JUCE) : marge, volume, puis limiteur doux.
 *
 * Marge (engineHeadroomDb) : les moteurs sortent chaud (une seule note vers +2 dBFS),
 * donc un accord ou un preset IA fort passait presque toujours dans le limiteur, qui
 * écrasait la dynamique et colorait le son. -12 dB fixes avant le volume laissent la
 * place aux accords : le limiteur ne sert plus qu'aux vrais excès. Même valeur pour les
 * deux moteurs (analogique et DX7) : leur équilibre ne change pas.
 *
 * Le limiteur est transparent sous -1 dBFS ; au-dessus, il arrondit les crêtes
 * (courbe tanh) sans jamais dépasser 0 dBFS. Il protège des presets générés ou
 * aléatoires trop forts (unisson, résonance, distorsion empilés), pas un outil de son.
 */
namespace harmonia::output
{
    inline constexpr float limiterThreshold = 0.891f;   // -1 dBFS
    inline constexpr float silenceDb        = -60.0f;
    inline constexpr float engineHeadroomDb = -12.0f;   // appliqué avant le volume de sortie

    inline float dbToGain (float db) noexcept
    {
        return db <= silenceDb ? 0.0f : std::pow (10.0f, db / 20.0f);
    }

    /** NaN / infini -> silence. Un NaN qui entre dans une boucle de réinjection (réverbération,
        écho) y reste pour toujours : il ne doit jamais atteindre la sortie de l'hôte. */
    inline float sanitize (float x) noexcept
    {
        return std::isfinite (x) ? x : 0.0f;
    }

    inline float softLimit (float x) noexcept
    {
        const float a = std::abs (x);

        if (a <= limiterThreshold)
            return x;

        constexpr float knee = 1.0f - limiterThreshold;
        const float y = limiterThreshold + knee * std::tanh ((a - limiterThreshold) / knee);

        return std::copysign (y, x);
    }
}
