#include "HistoryPicker.h"
#include "HistoryOverlay.h"
#include "HistoryPanel.h"
#include "HistoryUtils.h"
#include "SavedStyle.h"
#include <cmath>
#include <memory>

//==============================================================================
HistoryPicker::HistoryPicker()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

HistoryPicker::~HistoryPicker()
{
    delete overlay.getComponent();
    stopTimer();
}

juce::String HistoryPicker::clean (const juce::String& s)
{
    auto t = s.replaceCharacters ("\r\n\t", "   ").trim();
    return t.isEmpty() ? juce::String ("(untitled)") : t;
}

//==============================================================================
void HistoryPicker::setItems (const HistoryItems& newItems)
{
    items = newItems;

    for (auto& it : items)
        it.title = clean (it.title);

    refreshPanel (false);
    repaint();
}

void HistoryPicker::setSavedItems (const HistoryItems& newItems)
{
    savedItems = newItems;

    for (auto& it : savedItems)
        it.title = clean (it.title);

    refreshPanel (false);
    repaint();
}

void HistoryPicker::setDefaultSaveName (const juce::String& name)
{
    defaultSaveName = name;

    if (overlay != nullptr)
        overlay->getPanel().setDefaultSaveName (name);
}

void HistoryPicker::setSharedItems (const HistoryItems& newItems)
{
    sharedItems = newItems;

    for (auto& it : sharedItems)
    {
        it.title = clean (it.title);
        it.shared = true;
    }

    refreshPanel (false);
    repaint();
}

void HistoryPicker::setListMode (ListMode m, bool notify)
{
    if (listMode == m)
        return;

    previousMode = listMode;
    listMode = m;
    fadeT = isShowing() ? 0.0f : 1.0f;

    refreshPanel (true);   // la liste ouverte suit l'onglet
    startTimerHz (60);     // fondu vers le nouveau mode

    if (notify && onListModeChanged)
        onListModeChanged (m);

    repaint();
}

void HistoryPicker::setInteractive (bool shouldBeInteractive)
{
    interactive = shouldBeInteractive;
    setMouseCursor (interactive || unavailable ? juce::MouseCursor::PointingHandCursor
                                               : juce::MouseCursor::NormalCursor);

    if (! interactive)
        closeMenu();

    repaint();
}

void HistoryPicker::setUnavailable (bool shouldBeUnavailable)
{
    if (unavailable == shouldBeUnavailable)
        return;

    unavailable = shouldBeUnavailable;

    setMouseCursor (unavailable || interactive ? juce::MouseCursor::PointingHandCursor
                                               : juce::MouseCursor::NormalCursor);
    refreshPanel (false);
    repaint();
}

void HistoryPicker::mouseDown (const juce::MouseEvent&)
{
    // hors ligne : la liste s'ouvre quand même (l'onglet Enregistrés reste utilisable)
    // et, sur l'historique, le header explique pourquoi il est vide
    if (interactive)
        showMenu();

    if (unavailable && listMode == ListMode::History && onUnavailableClick)
        onUnavailableClick();
}

void HistoryPicker::timerCallback()
{
    auto approach = [] (float& v, float target, float k)
    {
        v += (target - v) * k;
        if (std::abs (target - v) < 0.01f)
            v = target;
        return v == target;
    };

    const bool live = interactive || unavailable;
    bool done = true;
    done &= approach (hoverAnim, live && isMouseOver() ? 1.0f : 0.0f, 0.30f);
    done &= approach (openAnim,  interactive && menuOpen ? 1.0f : 0.0f, 0.25f);

    // fondu : avance linéaire (~450 ms), l'easing est appliqué au dessin
    fadeT = juce::jmin (1.0f, fadeT + 0.037f);
    done &= fadeT >= 1.0f;

    // horloge des icônes : avance liste ouverte (cartes qui flottent, oscilloscope,
    // égaliseur) et, plus lentement, au survol de la disquette (l'onde défile doucement)
    {
        const float hoverSpeed = listMode == ListMode::Saved ? 0.35f * hoverAnim : 0.0f;
        const float speed = juce::jmax (openAnim, hoverSpeed);

        if (speed > 0.001f)
        {
            animClock += speed / 60.0f;
            done = false;
        }
    }

    if (done)
        stopTimer();

    repaint();
}

//==============================================================================
void HistoryPicker::removeEntry (int index)
{
    auto& list = current();

    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;

    list.erase (list.begin() + index);
    refreshPanel (false);
    repaint();

    if (onDelete)
        onDelete (index);
}

void HistoryPicker::clearAll()
{
    items.clear();
    refreshPanel (false);
    repaint();

    if (onClear)
        onClear();
}

void HistoryPicker::closeMenu()
{
    if (overlay != nullptr)
        overlay->dismiss();
}

void HistoryPicker::refreshPanel (bool animateTabs)
{
    if (overlay == nullptr)
        return;

    auto& panel = overlay->getPanel();
    panel.setDefaultSaveName (defaultSaveName);
    panel.setCounts ((int) items.size(), (int) savedItems.size(), (int) sharedItems.size(), unavailable);
    panel.setMode ((int) listMode, animateTabs);
    panel.setItems (current());
}

void HistoryPicker::showMenu()
{
    if (overlay != nullptr)
    {
        closeMenu();
        return;
    }

    if (! interactive)
        return;

    auto* top = getTopLevelComponent();

    if (top == nullptr)
        return;

    using Safe = juce::Component::SafePointer<HistoryPicker>;
    Safe safe (this);

    auto* o = new HistoryOverlay (*top, *this);
    overlay = o;

    auto& panel = o->getPanel();

    panel.onTabChanged = [safe] (int tab)
    {
        juce::MessageManager::callAsync ([safe, tab]
        {
            if (safe != nullptr)
                safe->setListMode (static_cast<ListMode> (tab));
        });
    };

    panel.onSelect = [safe] (int index)
    {
        juce::MessageManager::callAsync ([safe, index]
        {
            if (safe == nullptr)
                return;

            safe->closeMenu();

            if (safe->onSelect)
                safe->onSelect (index);
        });
    };

    panel.onDelete = [safe] (int index)
    {
        juce::MessageManager::callAsync ([safe, index]
        {
            if (safe != nullptr)
                safe->removeEntry (index);
        });
    };

    panel.onClear = [safe]
    {
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                safe->clearAll();
        });
    };

    panel.onSaveCurrent = [safe] (const juce::String& name)
    {
        juce::MessageManager::callAsync ([safe, name]
        {
            if (safe != nullptr && safe->onSaveCurrent)
                safe->onSaveCurrent (name);
        });
    };

    panel.onClosed = [safe]
    {
        if (safe == nullptr)
            return;

        safe->menuOpen = false;
        safe->startTimerHz (60);

        if (safe->onMenuClosed)
            safe->onMenuClosed();
    };

    refreshPanel (false);

    menuOpen = true;
    startTimerHz (60);

    if (onMenuOpened)
        onMenuOpened();
}

//==============================================================================
namespace
{
    // courbe douce, sans accélération brusque au milieu : le pivot reste fluide
    float easeInOutSine (float t)
    {
        return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
    }

    // cartes empilées de l'historique, à l'échelle s, coin haut-gauche en (x, y)
    // o : écartement (survol : un peu, liste ouverte : complet) ; bob : flottement des
    // cartes du fond tant que la liste est ouverte (0 = immobile), time en secondes
    void drawCards (juce::Graphics& g, float x, float y, float s,
                    juce::Colour front, juce::Colour mid, juce::Colour back, float o,
                    float bob = 0.0f, float time = 0.0f)
    {
        const float cw = 17.0f * s, chh = 10.0f * s, rad = 3.0f * s;

        auto card = [&] (float dx, float dy, juce::Colour edge, juce::Colour tint)
        {
            const juce::Rectangle<float> rc (x + dx * s, y + dy * s, cw, chh);

            g.setColour (HarmoniaPalette::panel);
            g.fillRoundedRectangle (rc, rad);

            g.setColour (tint);
            g.fillRoundedRectangle (rc, rad);

            g.setColour (edge);
            g.drawRoundedRectangle (rc.reduced (0.6f), rad, 1.1f);
        };

        const float bobBack = 0.7f * bob * std::sin (time * 4.0f);
        const float bobMid  = 0.5f * bob * std::sin (time * 4.0f + 1.3f);

        card (3.0f + 1.8f * o, 0.0f - 1.2f * o + bobBack, back,  juce::Colours::transparentBlack);
        card (1.5f + 0.9f * o, 3.0f - 0.2f * o + bobMid,  mid,   juce::Colours::transparentBlack);
        card (0.0f,            7.0f,            front, front.withMultipliedAlpha (0.15f));
    }
}

void HistoryPicker::paintFaceContent (juce::Graphics& g, juce::Rectangle<float> face,
                                      ListMode mode, float lit, float alpha) const
{
    const bool historyMode = mode == ListMode::History;
    const auto& list = listFor (mode);
    const auto acc = HarmoniaPalette::accent;

    // dimmé : invité, ou historique vide (hors ligne : le "!" reste bien lisible)
    const bool offline = unavailable && historyMode;
    const bool dim = (! interactive || (list.empty() && historyMode)) && ! offline;
    g.beginTransparencyLayer ((dim ? 0.55f : 1.0f) * alpha);

    const auto txt = offline ? juce::String ("!")
                   : list.size() > 99 ? juce::String ("99+") : juce::String ((int) list.size());
    const auto font = juce::Font (juce::FontOptions (12.5f).withStyle ("Bold"));
    const float textW = (float) juce::GlyphArrangement::getStringWidthInt (font, txt);

    // Même emplacement pour les trois icônes (18 x 15) et une colonne de texte d'au moins
    // deux chiffres : l'icône ne bouge pas d'un mode à l'autre ni quand le nombre change.
    const float s = 0.86f;   // cartes : 20 x 17 unités -> ~17 x 15 px
    const float iconW = 18.0f, iconH = 15.0f, gapIT = 7.0f;
    const float textColW = juce::jmax (textW, (float) juce::GlyphArrangement::getStringWidthInt (font, "00"));
    const float startX = face.getCentreX() - (iconW + gapIT + textColW) * 0.5f;
    const float cy = face.getCentreY();
    const juce::Rectangle<float> slot (startX, cy - iconH * 0.5f, iconW, iconH);

    const auto iconCol = interactive ? acc.brighter (0.25f * lit)
                                     : HarmoniaPalette::textMuted.withAlpha (0.7f);

    if (mode == ListMode::Saved)
    {
        // la disquette n'occupe que 12/16 de sa grille : dessinée plus grande pour
        // avoir la même présence que les cartes
        SavedStyle::drawIcon (g, slot.withSizeKeepingCentre (19.0f, 19.0f), iconCol, 0.22f, 1.25f,
                             openAnim, animClock, hoverAnim);
    }
    else if (mode == ListMode::Shared)
    {
        // un peu plus large que l'emplacement (déborde de 1 px de chaque côté) : les deux
        // personnes et les barres respirent sans rapetisser
        SavedStyle::drawSharedIcon (g, slot.withSizeKeepingCentre (20.0f, iconH), iconCol, 0.22f, 1.25f,
                                    openAnim, animClock, hoverAnim);
    }
    else
    {
        drawCards (g, startX + (iconW - 20.0f * s) * 0.5f, cy - 17.0f * s * 0.5f, s,
                   iconCol,
                   iconCol.withMultipliedAlpha (0.55f),
                   HarmoniaPalette::textMuted.withAlpha (0.45f),
                   juce::jmax (openAnim, 0.45f * hoverAnim), openAnim, animClock);
    }

    const auto valueCol = offline ? HarmoniaPalette::warm
                                  : HarmoniaPalette::textPrimary.interpolatedWith (acc.brighter (0.3f), 0.5f * lit);

    g.setColour (valueCol);
    g.setFont (font);
    g.drawText (txt, juce::Rectangle<float> (startX + iconW + gapIT, face.getY(), textW + 4.0f, face.getHeight()),
                juce::Justification::centredLeft, false);

    g.endTransparencyLayer();
}

// Une seule capsule. À la bascule, le contenu de l'ancien mode s'efface (en rétrécissant
// très légèrement) puis celui du nouveau mode apparaît : fondu en deux temps, jamais
// les deux icônes l'une sur l'autre.
void HistoryPicker::paint (juce::Graphics& g)
{
    const auto b   = getLocalBounds().toFloat().reduced (1.0f);
    const auto acc = HarmoniaPalette::accent;
    const float r  = 10.0f;
    const float lit = juce::jmax (hoverAnim, openAnim);

    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (b, r);

    if (interactive && lit > 0.01f)
    {
        g.setColour (acc.withAlpha (0.07f * lit));
        g.fillRoundedRectangle (b, r);
    }

    g.setColour (HarmoniaPalette::border.interpolatedWith (acc.withAlpha (0.85f), interactive ? lit : 0.0f));
    g.drawRoundedRectangle (b.reduced (0.5f), r, 1.0f);


    auto drawLayer = [&] (ListMode mode, float t)   // t : 0 = invisible, 1 = visible
    {
        if (t <= 0.001f)
            return;

        const float e = easeInOutSine (t);
        const float scale = 0.92f + 0.08f * e;

        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (scale, scale, b.getCentreX(), b.getCentreY()));
        paintFaceContent (g, b, mode, lit, e);
    };

    // fadeT : 0 = ancien mode affiché, 1 = nouveau mode affiché
    if (previousMode != listMode)
        drawLayer (previousMode, juce::jlimit (0.0f, 1.0f, 1.0f - fadeT * 2.0f));   // s'efface d'abord

    drawLayer (listMode, previousMode != listMode ? juce::jlimit (0.0f, 1.0f, fadeT * 2.0f - 1.0f)
                                                  : 1.0f);                           // puis apparaît
}
