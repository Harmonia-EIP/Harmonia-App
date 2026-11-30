#pragma once

#include <juce_core/juce_core.h>

/**
 * Niveau d'affichage des info-bulles, commun à tout le plugin.
 *
 *   All        tout (défaut) : paramètres audio ET interface (boutons, chips...)
 *   AudioOnly  seulement les paramètres audio (formes d'onde, type de filtre...)
 *   None       aucune, pour qui connaît déjà l'interface
 *
 * Chaque info-bulle déclare son type (Kind) et passe par Tooltips::filter() : le
 * futur réglage "mode d'info-bulles" n'aura qu'à changer Tooltips::level.
 * (Info-bulles déjà branchées : sélecteurs d'icônes, IconChoiceSelector.)
 */
namespace Tooltips
{
    enum class Level { All, AudioOnly, None };
    enum class Kind  { Audio, Interface };

    /** Niveau courant (global au plugin). */
    inline Level level = Level::All;

    inline bool shows (Kind kind) noexcept
    {
        switch (level)
        {
            case Level::All:       return true;
            case Level::AudioOnly: return kind == Kind::Audio;
            case Level::None:      return false;
        }
        return true;
    }

    /** Le texte si ce type d'info-bulle est affiché au niveau courant, sinon une chaîne vide. */
    inline juce::String filter (Kind kind, const juce::String& text)
    {
        return shows (kind) ? text : juce::String();
    }
}
