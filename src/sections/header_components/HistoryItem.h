#pragma once

#include <juce_core/juce_core.h>

#include <vector>

//==============================================================================
// Une ligne de l'historique telle qu'affichée (déjà formatée par le header) :
// le picker, le panneau et les cartes se passent cette structure plutôt que
// des listes parallèles (titres / types / dates / modèles).
struct HistoryItem
{
    juce::String title;   // nom du preset (ou type en repli), jamais vide
    juce::String type;    // "generate" / "refine" ; vide = preset enregistré (pas de badge)
    juce::String date;    // "28 Oct 14:03" (heure locale)
    juce::String model;   // nom affiché du modèle IA ("Harmonia V3", "Latest"...)
    bool shared = false;  // preset partagé avec moi (icône personne au lieu de la disquette)
    bool canDelete = true;      // false : pas de croix (preset partagé avec moi)
    bool confirmDelete = false; // true : 1er clic arme la croix, 2e clic supprime (mon preset, supprimé partout)
};

using HistoryItems = std::vector<HistoryItem>;
