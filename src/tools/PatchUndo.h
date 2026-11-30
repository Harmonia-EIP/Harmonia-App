#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

#include "../parameters/HarmoniaParameters.h"

/**
 * Annuler / rétablir (Ctrl+Z / Ctrl+Y) sur le patch : uniquement les ACTIONS de
 * l'utilisateur, pas l'automation de l'hôte (un UndoManager sur l'APVTS enregistrerait
 * aussi l'automation, et Ctrl+Z la défairait pendant la lecture).
 *
 * Avant chaque action (knob / sélecteur touché, génération IA, chargement de preset ou
 * d'historique, aléatoire), l'appelant fait checkpoint() : on mémorise le patch actuel.
 * Seuls les paramètres de la charte sont concernés (pas le volume de sortie).
 *
 *   checkpoint ("arrow:filter_cutoff")  : les appuis répétés sur la même clé en moins de
 *                                         mergeWindowMs ne font qu'une étape d'annulation.
 */
class PatchUndo
{
public:
    static constexpr size_t maxSteps = 50;
    static constexpr juce::uint32 mergeWindowMs = 1500;

    explicit PatchUndo (juce::AudioProcessorValueTreeState& state)
    {
        for (const auto& spec : HarmoniaCharter::params)
            if (auto* p = state.getParameter (HarmoniaParams::toJuce (spec.id)))
                params.push_back (p);
    }

    /** À appeler AVANT une modification du patch. */
    void checkpoint (const juce::String& mergeKey = {})
    {
        const auto now = juce::Time::getMillisecondCounter();

        if (mergeKey.isNotEmpty() && mergeKey == lastKey && now - lastKeyMs < mergeWindowMs)
        {
            lastKeyMs = now;   // même geste qui continue (flèche maintenue...)
            return;
        }

        lastKey   = mergeKey;
        lastKeyMs = now;

        auto snap = capture();

        // clic sans changement : le patch mémorisé est déjà celui-ci
        if (! undoStack.empty() && undoStack.back() == snap)
            return;

        undoStack.push_back (std::move (snap));
        if (undoStack.size() > maxSteps)
            undoStack.erase (undoStack.begin());

        redoStack.clear();
    }

    /** Revient au patch d'avant la dernière action. false s'il n'y a rien à annuler. */
    bool undo()
    {
        const auto current = capture();

        // les étapes identiques au patch actuel (clic sans changement) ne comptent pas
        while (! undoStack.empty() && undoStack.back() == current)
            undoStack.pop_back();

        if (undoStack.empty())
            return false;

        redoStack.push_back (current);
        apply (undoStack.back());
        undoStack.pop_back();
        lastKey.clear();
        return true;
    }

    /** Refait ce qui vient d'être annulé. false s'il n'y a rien à rétablir. */
    bool redo()
    {
        if (redoStack.empty())
            return false;

        undoStack.push_back (capture());
        apply (redoStack.back());
        redoStack.pop_back();
        lastKey.clear();
        return true;
    }

    bool canUndo() const   { return ! undoStack.empty() && undoStack.back() != capture(); }
    bool canRedo() const   { return ! redoStack.empty(); }

    void clear()
    {
        undoStack.clear();
        redoStack.clear();
        lastKey.clear();
    }

private:
    using Snapshot = std::vector<float>;

    Snapshot capture() const
    {
        Snapshot s;
        s.reserve (params.size());
        for (auto* p : params)
            s.push_back (p->getValue());
        return s;
    }

    void apply (const Snapshot& s)
    {
        for (size_t i = 0; i < params.size() && i < s.size(); ++i)
        {
            if (params[i]->getValue() == s[i])
                continue;

            params[i]->beginChangeGesture();
            params[i]->setValueNotifyingHost (s[i]);
            params[i]->endChangeGesture();
        }
    }

    std::vector<juce::RangedAudioParameter*> params;
    std::vector<Snapshot> undoStack, redoStack;
    juce::String lastKey;
    juce::uint32 lastKeyMs = 0;
};
