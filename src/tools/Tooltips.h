#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
 * Niveau d'affichage des info-bulles, commun à tout le plugin.
 *
 *   All         tout (défaut) : paramètres audio ET interface (boutons, chips...)
 *   HeaderOnly  seulement le header (prompt, historique, modèle, import / export...)
 *   AudioOnly   seulement les paramètres audio (formes d'onde, type de filtre...)
 *   None        aucune, pour qui connaît déjà l'interface
 *
 * Tout passe par Tooltips::Window (la fenêtre d'info-bulles du plugin) : une info-bulle
 * du header ou de ses menus est de type Header, sans rien à faire dans chaque bouton.
 * Les autres déclarent leur type (Kind) via Tooltips::filter().
 *
 * Le niveau est un réglage du compte (champ "tooltip_mode" du backend, choisi sur le
 * site) : MainComponent l'applique au démarrage et à chaque resynchro du profil.
 */
namespace Tooltips
{
    enum class Level { All, HeaderOnly, AudioOnly, None };
    enum class Kind  { Audio, Interface, Header };

    /** Niveau courant (global au plugin). */
    inline Level level = Level::All;

    /** Valeur du backend ("all", "audio", "header", "none") -> niveau. Inconnue : All. */
    inline Level fromApi (const juce::String& mode) noexcept
    {
        if (mode == "audio")  return Level::AudioOnly;
        if (mode == "header") return Level::HeaderOnly;
        if (mode == "none")   return Level::None;
        return Level::All;
    }

    /** Niveau -> valeur du backend. */
    inline juce::String toApi (Level l)
    {
        switch (l)
        {
            case Level::AudioOnly:  return "audio";
            case Level::HeaderOnly: return "header";
            case Level::None:       return "none";
            case Level::All:        break;
        }
        return "all";
    }

    /** Vrai pour une valeur que le backend peut renvoyer. */
    inline bool isApiMode (const juce::String& mode) noexcept
    {
        return mode == "all" || mode == "audio" || mode == "header" || mode == "none";
    }

    inline bool shows (Kind kind) noexcept
    {
        switch (level)
        {
            case Level::All:        return true;
            case Level::HeaderOnly: return kind == Kind::Header;
            case Level::AudioOnly:  return kind == Kind::Audio;
            case Level::None:       return false;
        }
        return true;
    }

    /** Le texte si ce type d'info-bulle est affiché au niveau courant, sinon une chaîne vide. */
    inline juce::String filter (Kind kind, const juce::String& text)
    {
        return shows (kind) ? text : juce::String();
    }

    /**
     * Fenêtre d'info-bulles du plugin : applique le niveau courant à TOUTES les info-bulles.
     *  - dans le header (ou un de ses calques, comme le panneau d'historique) : type Header ;
     *  - ailleurs : le composant a déjà filtré lui-même (Audio / Interface) s'il le fait ;
     *    en HeaderOnly ou None, rien ne passe.
     */
    class Window : public juce::TooltipWindow
    {
    public:
        Window (juce::Component* parent, int delayMs) : juce::TooltipWindow (parent, delayMs) {}

        /** Composants considérés comme "header" : le header lui-même et ses calques (menus...). */
        std::function<bool (juce::Component&)> isHeader;

        juce::String getTipFor (juce::Component& c) override
        {
            const auto tip = juce::TooltipWindow::getTipFor (c);

            if (tip.isEmpty())
                return {};

            if (isHeader && isHeader (c))
                return filter (Kind::Header, tip);

            if (level == Level::HeaderOnly || level == Level::None)
                return {};

            return tip;
        }
    };
}
