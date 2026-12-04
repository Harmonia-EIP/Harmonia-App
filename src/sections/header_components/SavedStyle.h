#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../themes/HarmoniaPalette.h"

//==============================================================================
// Style des presets enregistrés (capsule en mode Enregistrés, tuiles, "+" du panneau) :
// couleur du plugin (thème), avec une disquette qui porte une onde ("mon son, sauvegardé").
// Presets partagés avec moi : deux personnes + des barres de son ("le son des autres").
//
// hover (0..1) : survol ; open (0..1) : la liste est ouverte ; time (secondes) avance
// au survol (lentement) et liste ouverte.
//   disquette : l'onde grandit et défile comme un oscilloscope (rien d'autre ne bouge) ;
//   personnes : immobiles, les barres rebondissent comme un égaliseur.
// open = 0 (tuiles, liste fermée) : icône immobile.
namespace SavedStyle
{
    inline juce::Colour colour() { return HarmoniaPalette::accent; }

    /** Disquette + onde sur une grille 16 x 16, ramenée au carré centré dans r. */
    inline void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c,
                          float fillAlpha = 0.22f, float stroke = 1.2f,
                          float open = 0.0f, float time = 0.0f, float hover = 0.0f)
    {
        const float side = juce::jmin (r.getWidth(), r.getHeight());
        const float k = side / 16.0f;
        const auto t = juce::AffineTransform::scale (k)
                           .translated (r.getCentreX() - side * 0.5f, r.getCentreY() - side * 0.5f);

        // corps, coin haut-droit coupé
        juce::Path body;
        body.startNewSubPath (2.0f, 2.0f);
        body.lineTo (11.5f, 2.0f);
        body.lineTo (14.0f, 4.5f);
        body.lineTo (14.0f, 14.0f);
        body.lineTo (2.0f, 14.0f);
        body.closeSubPath();
        body = body.createPathWithRoundedCorners (1.6f);
        body.applyTransform (t);

        // volet métallique en haut (fixe : seule l'onde s'anime)
        juce::Path shutter;
        shutter.startNewSubPath (5.0f, 2.0f);
        shutter.lineTo (5.0f, 5.2f);
        shutter.lineTo (10.0f, 5.2f);
        shutter.lineTo (10.0f, 2.0f);
        shutter.applyTransform (t);

        // onde (1,5 période) : au repos une sinusoïde fixe ; au survol elle grandit et se
        // met à défiler doucement ; liste ouverte, elle défile franchement (oscilloscope)
        const float cy = 10.0f, amp = 1.8f * (0.85f + juce::jmax (0.35f * open, 0.22f * hover));
        const float phase = time * 6.0f;   // time n'avance qu'au survol / liste ouverte : jamais en arrière
        const float x0 = 4.3f, x1 = 11.7f;
        constexpr int steps = 24;

        juce::Path wave;
        for (int i = 0; i <= steps; ++i)
        {
            const float u = (float) i / (float) steps;
            const float x = x0 + (x1 - x0) * u;
            const float y = cy - amp * std::sin (u * juce::MathConstants<float>::twoPi * 1.5f + phase);

            if (i == 0) wave.startNewSubPath (x, y);
            else        wave.lineTo (x, y);
        }
        wave.applyTransform (t);

        const juce::PathStrokeType st (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        g.setColour (c.withMultipliedAlpha (fillAlpha));
        g.fillPath (body);

        g.setColour (c);
        g.strokePath (body, st);
        g.strokePath (shutter, st);
        g.strokePath (wave, st);
    }

    /** Presets partagés avec moi : deux personnes (contour teinté) + barres de son,
        sur une grille 21,5 x 16 ramenée à r (même hauteur que les autres icônes).
        hover (0..1) : les deux personnes se redressent (la 2e un peu plus).
        open  (0..1) + time : elles sautillent l'une après l'autre et les barres
        rebondissent comme un égaliseur. */
    inline void drawSharedIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c,
                                float fillAlpha = 0.22f, float stroke = 1.2f,
                                float open = 0.0f, float time = 0.0f, float hover = 0.0f)
    {
        constexpr float gridW = 21.5f, gridH = 16.0f;
        const float k = juce::jmin (r.getWidth() / gridW, r.getHeight() / gridH);
        const auto t = juce::AffineTransform::scale (k)
                           .translated (r.getCentreX() - gridW * k * 0.5f, r.getCentreY() - gridH * k * 0.5f);

        auto person = [] (float hx, float hy, float hr, float bodyL, float bodyR, float bodyTop, float base)
        {
            juce::Path p;
            p.addEllipse (hx - hr, hy - hr, hr * 2.0f, hr * 2.0f);
            const float mid = (bodyL + bodyR) * 0.5f, h = base - bodyTop;
            p.startNewSubPath (bodyL, base);
            p.cubicTo (bodyL, base - h * 0.75f, mid - (bodyR - bodyL) * 0.25f, bodyTop, mid, bodyTop);
            p.cubicTo (mid + (bodyR - bodyL) * 0.25f, bodyTop, bodyR, base - h * 0.75f, bodyR, base);
            p.closeSubPath();
            return p;
        };

        // petits sauts en alternance (liste ouverte) + redressement au survol
        const float beat = time * 7.0f;
        const float hopFront = 0.8f * open * juce::jmax (0.0f, std::sin (beat));
        const float hopBack  = 0.8f * open * juce::jmax (0.0f, std::sin (beat + juce::MathConstants<float>::pi));
        const float dyF = -(0.4f * hover + hopFront);
        const float dyB = -(1.0f * hover + hopBack);

        // 2e personne, derrière : décalée à droite pour laisser respirer les deux silhouettes
        auto back = person (10.8f, 4.3f + dyB, 2.2f, 7.0f, 14.6f, 9.0f + dyB, 13.6f + dyB);
        back.applyTransform (t);

        // personne de devant
        auto front = person (5.6f, 5.8f + dyF, 2.6f, 0.9f, 10.3f, 10.6f + dyF, 15.2f + dyF);
        front.applyTransform (t);

        // découpe de la personne de devant (un peu élargie) : la 2e passe derrière proprement
        juce::Path cut;
        cut.addRectangle (r.expanded (6.0f));
        {
            auto halo = person (5.6f, 5.8f + dyF, 2.6f + 1.3f, 0.9f - 1.3f, 10.3f + 1.3f,
                                10.6f + dyF - 1.3f, 15.2f + dyF + 1.3f);
            halo.applyTransform (t);
            cut.addPath (halo);
        }
        cut.setUsingNonZeroWinding (false);   // rectangle MOINS la silhouette

        // barres de son, bien séparées de la 2e personne
        const float mid = 8.6f;
        juce::Path bars;
        auto bar = [&] (int i, float x, float h)
        {
            h *= 1.0f + open * 0.5f * std::sin (time * 6.0f + (float) i * 1.7f);
            h = juce::jlimit (1.2f, 7.5f, h);
            bars.startNewSubPath (x, mid - h * 0.5f);
            bars.lineTo (x, mid + h * 0.5f);
        };
        bar (0, 17.4f, 3.0f);
        bar (1, 19.0f, 6.0f);
        bar (2, 20.6f, 2.2f);
        bars.applyTransform (t);

        const juce::PathStrokeType st (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (cut);

            g.setColour (c.withMultipliedAlpha (fillAlpha * 0.7f));
            g.fillPath (back);
            g.setColour (c.withMultipliedAlpha (0.6f + 0.25f * hover));
            g.strokePath (back, st);
        }

        g.setColour (c.withMultipliedAlpha (fillAlpha));
        g.fillPath (front);
        g.setColour (c);
        g.strokePath (front, st);
        g.strokePath (bars, st);
    }
}
