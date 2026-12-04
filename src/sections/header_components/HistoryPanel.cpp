#include "HeaderIncludes.h"
#include "HistoryPanel.h"
#include "HistoryUtils.h"
#include "SavedStyle.h"

namespace
{
    constexpr float panelRadius = 10.0f;
    constexpr int   scrollW     = 6;   // épaisseur de la scrollbar
    constexpr int   scrollInset = 2;   // espace entre la scrollbar et le bord du panneau

    // trait horizontal qui s'estompe sur les bords
    void drawFadeLine (juce::Graphics& g, int y, int w)
    {
        const auto line = HarmoniaPalette::border;
        juce::ColourGradient grad (line.withAlpha (0.0f), 0.0f, (float) y,
                                   line.withAlpha (0.0f), (float) w, (float) y, false);
        grad.addColour (0.5, line);
        g.setGradientFill (grad);
        g.fillRect (0, y, w, 1);
    }

    // petite poubelle dessinée en vectoriel, centrée sur c
    void drawTrash (juce::Graphics& g, juce::Point<float> c, juce::Colour col)
    {
        g.setColour (col);

        // couvercle + poignée
        g.drawLine (c.x - 5.0f, c.y - 3.5f, c.x + 5.0f, c.y - 3.5f, 1.3f);
        g.drawLine (c.x - 1.6f, c.y - 5.5f, c.x + 1.6f, c.y - 5.5f, 1.3f);
        g.drawLine (c.x - 1.6f, c.y - 5.5f, c.x - 1.6f, c.y - 3.5f, 1.3f);
        g.drawLine (c.x + 1.6f, c.y - 5.5f, c.x + 1.6f, c.y - 3.5f, 1.3f);

        // corps
        juce::Path body;
        body.startNewSubPath (c.x - 4.0f, c.y - 2.0f);
        body.lineTo (c.x - 3.4f, c.y + 5.5f);
        body.lineTo (c.x + 3.4f, c.y + 5.5f);
        body.lineTo (c.x + 4.0f, c.y - 2.0f);
        g.strokePath (body, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));

        // deux traits intérieurs
        g.drawLine (c.x - 1.4f, c.y, c.x - 1.4f, c.y + 3.5f, 1.0f);
        g.drawLine (c.x + 1.4f, c.y, c.x + 1.4f, c.y + 3.5f, 1.0f);
    }
}

//==============================================================================
HistoryPanel::HistoryPanel()
{
    const auto acc = HarmoniaPalette::accent;

    setOpaque (false);

    auto styleEditor = [&acc] (juce::TextEditor& ed, const juce::String& placeholder)
    {
        ed.setMultiLine (false);
        ed.setReturnKeyStartsNewLine (false);
        ed.setFont (juce::Font (juce::FontOptions (13.0f)));
        ed.setJustification (juce::Justification::centredLeft);
        ed.setBorder (juce::BorderSize<int> (0));
        ed.setIndents (2, 0);
        ed.setTextToShowWhenEmpty (placeholder, HarmoniaPalette::textMuted);
        ed.setColour (juce::TextEditor::backgroundColourId,     juce::Colours::transparentBlack);
        ed.setColour (juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
        ed.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        ed.setColour (juce::TextEditor::shadowColourId,         juce::Colours::transparentBlack);
        ed.setColour (juce::TextEditor::textColourId,           HarmoniaPalette::textPrimary);
        ed.setColour (juce::TextEditor::highlightColourId,      acc.withAlpha (0.30f));
        ed.setColour (juce::CaretComponent::caretColourId,      acc);
    };

    styleEditor (search, "Search");
    search.onTextChange = [this] { rebuild(); repaint(); };
    addAndMakeVisible (search);

    styleEditor (nameEditor, "Preset name");
    nameEditor.setInputRestrictions (60);
    nameEditor.onReturnKey = [this] { confirmNaming(); };
    nameEditor.onEscapeKey = [this] { cancelNaming(); };
    nameEditor.onFocusLost = [this] { repaint(); };
    addChildComponent (nameEditor);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (scrollW);

    {
        auto& sb = viewport.getVerticalScrollBar();
        sb.setColour (juce::ScrollBar::thumbColourId,      acc.withAlpha (0.55f));
        sb.setColour (juce::ScrollBar::trackColourId,      acc.withAlpha (0.08f));
        sb.setColour (juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
    }

    addAndMakeVisible (viewport);

    setSize (panelW, topH + curListH + bottomH);

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<HistoryPanel> (this)]
    {
        if (safe != nullptr)
            safe->search.grabKeyboardFocus();
    });
}

HistoryPanel::~HistoryPanel()
{
    if (onClosed)
        onClosed();
}

void HistoryPanel::setItems (const HistoryItems& newItems)
{
    items = newItems;
    rebuild();
    repaint();
}

//==============================================================================
void HistoryPanel::paint (juce::Graphics& g)
{
    const auto acc = HarmoniaPalette::accent;
    const int w = getWidth();

    const auto bounds = getLocalBounds().toFloat();

    juce::Path shape;
    shape.addRoundedRectangle (bounds, panelRadius);

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);

        g.setColour (HarmoniaPalette::panel.darker (0.45f));
        g.fillPath (shape);

        g.setGradientFill (juce::ColourGradient (acc.withAlpha (0.08f), 0.0f, 0.0f,
                                                 acc.withAlpha (0.0f),  0.0f, (float) topH + 30.0f,
                                                 false));
        g.fillRect (0, 0, w, topH + 30);

        // --- recherche : pilule + loupe ---
        {
            const auto box = searchBox().toFloat();
            const bool focused = search.hasKeyboardFocus (true) || nameEditor.hasKeyboardFocus (true) || naming;

            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillRoundedRectangle (box, box.getHeight() * 0.5f);

            if (focused)
            {
                g.setColour (acc.withAlpha (0.10f));
                g.fillRoundedRectangle (box, box.getHeight() * 0.5f);
            }

            g.setColour (focused ? acc.withAlpha (0.85f) : HarmoniaPalette::border);
            g.drawRoundedRectangle (box.reduced (0.5f), box.getHeight() * 0.5f, 1.0f);

            // icône de gauche : loupe (recherche) qui laisse place à la disquette (nom)
            const juce::Point<float> lens (box.getX() + 16.0f, box.getCentreY() - 1.0f);
            {
                juce::Graphics::ScopedSaveState state (g);
                g.setOpacity (1.0f - nameAnim);
                g.setColour ((focused && ! naming ? acc : HarmoniaPalette::textMuted).withMultipliedAlpha (1.0f - nameAnim));
                g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (lens), 1.4f);
                g.drawLine (lens.x + 2.8f, lens.y + 2.8f, lens.x + 5.2f, lens.y + 5.2f, 1.4f);
            }

            if (nameAnim > 0.01f)
                SavedStyle::drawIcon (g, juce::Rectangle<float> (16.0f, 16.0f)
                                             .withCentre ({ box.getX() + 16.0f + 6.0f * (1.0f - nameAnim), box.getCentreY() }),
                                      acc.withMultipliedAlpha (nameAnim), 0.22f, 1.1f);
        }

        // --- Enregistrés : "+" pour enregistrer le son actuel ---
        if (savedMode)
        {
            const auto zone = clearZone().toFloat();
            const auto col = SavedStyle::colour();   // couleur du thème

            g.setColour (col.withAlpha (clearHover ? 0.22f : 0.10f));
            g.fillEllipse (zone);

            const auto c = zone.getCentre();
            const auto ink = clearHover ? col.brighter (0.2f) : col.withAlpha (0.85f);

            // "+" : tourne et s'efface pendant que le ✓ apparaît
            if (nameAnim < 0.99f)
            {
                juce::Path plus;
                plus.addRoundedRectangle (-5.0f, -0.75f, 10.0f, 1.5f, 0.75f);
                plus.addRoundedRectangle (-0.75f, -5.0f, 1.5f, 10.0f, 0.75f);
                plus.applyTransform (juce::AffineTransform::rotation (nameAnim * juce::MathConstants<float>::halfPi)
                                         .translated (c.x, c.y));
                g.setColour (ink.withMultipliedAlpha (1.0f - nameAnim));
                g.fillPath (plus);
            }

            if (nameAnim > 0.01f)
            {
                juce::Path tick;
                tick.startNewSubPath (c.x - 4.5f, c.y + 0.2f);
                tick.lineTo (c.x - 1.3f, c.y + 3.3f);
                tick.lineTo (c.x + 4.6f, c.y - 3.4f);
                g.setColour (ink.withMultipliedAlpha (nameAnim));
                g.strokePath (tick, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
            }
        }

        // --- poubelle : discrète, éclaircie au survol ---
        if (mode == 0)
        {
            const auto zone = clearZone().toFloat();

            if (clearHover)
            {
                g.setColour (HistoryUtils::danger().withAlpha (0.12f));
                g.fillEllipse (zone);
            }

            drawTrash (g, zone.getCentre(),
                       clearHover ? HistoryUtils::danger()
                                  : HarmoniaPalette::textMuted.withAlpha (0.7f));
        }

        paintTabs (g);
        drawFadeLine (g, topH - 1, w);

        if (tiles.isEmpty())
        {
            g.setColour (HarmoniaPalette::textMuted);
            g.setFont (juce::Font (juce::FontOptions (12.0f)));
            g.drawText (search.getText().isNotEmpty() ? "No results"
                                                      : savedMode ? "No saved presets: + saves this sound"
                                                      : mode == 2 ? "Nothing shared with you yet"
                                                      : offline   ? "History unavailable: server unreachable"
                                                                  : "No history",
                        0, topH, w, curListH, juce::Justification::centred, false);
        }
    }

    g.setColour (HarmoniaPalette::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), panelRadius, 1.0f);
}

void HistoryPanel::resized()
{
    layoutEditors();

    viewport.setBounds (0, topH + 1, getWidth() - scrollInset, curListH - 3);
    layoutTiles();
}

//==============================================================================
void HistoryPanel::mouseMove (const juce::MouseEvent& e)
{
    const bool over = hasAction() && clearZone().contains (e.getPosition());
    const int  tab  = tabAt (e.getPosition());

    if (over != clearHover || tab != tabHover)
    {
        clearHover = over;
        tabHover = tab;
        const bool clickable = over || (tab >= 0 && tab != mode);
        setMouseCursor (clickable ? juce::MouseCursor::PointingHandCursor
                                  : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void HistoryPanel::mouseExit (const juce::MouseEvent&)
{
    if (clearHover || tabHover >= 0)
    {
        clearHover = false;
        tabHover = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void HistoryPanel::mouseUp (const juce::MouseEvent& e)
{
    const int tab = tabAt (e.getPosition());

    if (tab >= 0)
    {
        if (tab != mode && onTabChanged)
            onTabChanged (tab);
        return;
    }

    if (! hasAction() || ! clearZone().contains (e.getPosition()))
        return;

    if (savedMode)
    {
        if (naming)
            confirmNaming();
        else
            startNaming();
    }
    else if (onClear)
    {
        onClear();
    }
}

//==============================================================================
juce::Rectangle<int> HistoryPanel::searchBox() const
{
    // la barre laisse la place de la poubelle / du "+" à droite (toute la largeur en Partagés)
    return { pad, tabsH + 7, getWidth() - 2 * pad - (hasAction() ? clearSize + 6 : 0), 26 };
}

juce::Rectangle<int> HistoryPanel::clearZone() const
{
    return { getWidth() - pad - clearSize, tabsH + 7, clearSize, 26 };
}

juce::Rectangle<int> HistoryPanel::tabsBox() const
{
    return { pad, 8, getWidth() - 2 * pad, 26 };
}

juce::Rectangle<int> HistoryPanel::tabBounds (int tab) const
{
    const auto b = tabsBox();
    const int x0 = b.getX() + b.getWidth() * tab / numTabs;
    const int x1 = b.getX() + b.getWidth() * (tab + 1) / numTabs;
    return { x0, b.getY(), x1 - x0, b.getHeight() };
}

int HistoryPanel::tabAt (juce::Point<int> p) const
{
    if (! tabsBox().contains (p))
        return -1;

    for (int i = 0; i < numTabs; ++i)
        if (tabBounds (i).contains (p))
            return i;

    return -1;
}

void HistoryPanel::timerCallback()
{
    auto approach = [] (float& v, float target, float k)
    {
        v += (target - v) * k;
        if (std::abs (target - v) < 0.005f)
            v = target;
        return v == target;
    };

    bool done = approach (tabPos, (float) mode, 0.28f);
    done &= approach (nameAnim, naming ? 1.0f : 0.0f, 0.25f);

    if (done)
        stopTimer();

    layoutEditors();
    repaint();
}

//==============================================================================
void HistoryPanel::layoutEditors()
{
    // les deux champs occupent la pilule ; la recherche glisse vers la gauche en s'effaçant,
    // le nom arrive de la droite (12 px de course)
    const auto area = searchBox().withTrimmedLeft (30).withTrimmedRight (12);
    const int slide = 12;

    search.setBounds (area.translated (-juce::roundToInt (slide * nameAnim), 0));
    search.setAlpha (1.0f - nameAnim);
    search.setVisible (nameAnim < 0.99f);

    nameEditor.setBounds (area.translated (juce::roundToInt (slide * (1.0f - nameAnim)), 0));
    nameEditor.setAlpha (nameAnim);
    nameEditor.setVisible (nameAnim > 0.01f || naming);
}

void HistoryPanel::startNaming()
{
    if (naming)
        return;

    naming = true;
    nameEditor.setText (defaultSaveName, juce::dontSendNotification);
    nameEditor.setVisible (true);
    nameEditor.grabKeyboardFocus();
    nameEditor.selectAll();
    startTimerHz (60);
}

void HistoryPanel::confirmNaming()
{
    if (! naming)
        return;

    const auto name = nameEditor.getText().trim();

    // la recherche se vide : le nouveau preset apparaît en haut de la liste
    search.setText ({}, juce::sendNotification);
    cancelNaming();

    if (onSaveCurrent)
        onSaveCurrent (name);
}

void HistoryPanel::cancelNaming (bool animate)
{
    if (! naming)
        return;

    naming = false;

    if (! animate)
        nameAnim = 0.0f;

    layoutEditors();
    search.grabKeyboardFocus();
    startTimerHz (60);
    repaint();
}

void HistoryPanel::paintTabs (juce::Graphics& g)
{
    const auto acc = HarmoniaPalette::accent;
    const auto box = tabsBox().toFloat();
    const float r  = box.getHeight() * 0.5f;

    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (box, r);
    g.setColour (HarmoniaPalette::border);
    g.drawRoundedRectangle (box.reduced (0.5f), r, 1.0f);

    // fond lumineux qui glisse vers l'onglet actif
    {
        const auto first = tabBounds (0).toFloat().reduced (2.5f);
        const float tabW = tabsBox().toFloat().getWidth() / (float) numTabs;
        const juce::Rectangle<float> hl (first.getX() + tabW * tabPos,
                                         first.getY(), first.getWidth(), first.getHeight());

        g.setColour (acc.withAlpha (0.18f));
        g.fillRoundedRectangle (hl, hl.getHeight() * 0.5f);
        g.setColour (acc.withAlpha (0.45f));
        g.drawRoundedRectangle (hl.reduced (0.5f), hl.getHeight() * 0.5f, 1.0f);
    }

    auto drawTab = [&] (int tab)
    {
        const auto tb = tabBounds (tab).toFloat();
        const float active = juce::jmax (0.0f, 1.0f - std::abs (tabPos - (float) tab));
        const float hover  = tabHover == tab ? 1.0f : 0.0f;
        const float lit    = juce::jlimit (0.0f, 1.0f, active + 0.4f * hover);

        static const char* labels[numTabs] = { "History", "Saved", "Shared" };
        const juce::String label = labels[tab];
        const bool offlineTab = tab == 0 && offline;
        const juce::String count = offlineTab ? juce::String ("!")
                                 : counts[tab] > 99 ? juce::String ("99+") : juce::String (counts[tab]);

        const auto fLabel = juce::Font (juce::FontOptions (12.0f).withStyle ("Bold"));
        const auto fCount = juce::Font (juce::FontOptions (11.0f));
        const float wL = (float) juce::GlyphArrangement::getStringWidthInt (fLabel, label);
        const float wC = (float) juce::GlyphArrangement::getStringWidthInt (fCount, count);
        const float gapLC = 6.0f;
        float x = tb.getCentreX() - (wL + gapLC + wC) * 0.5f;

        g.setFont (fLabel);
        g.setColour (HarmoniaPalette::textMuted.interpolatedWith (HarmoniaPalette::textPrimary, lit));
        g.drawText (label, juce::Rectangle<float> (x, tb.getY(), wL + 2.0f, tb.getHeight()),
                    juce::Justification::centredLeft, false);
        x += wL + gapLC;

        g.setFont (fCount);
        g.setColour (offlineTab ? HarmoniaPalette::warm
                                          : HarmoniaPalette::textMuted.interpolatedWith (acc.brighter (0.2f), lit));
        g.drawText (count, juce::Rectangle<float> (x, tb.getY(), wC + 4.0f, tb.getHeight()),
                    juce::Justification::centredLeft, false);
    };

    for (int i = 0; i < numTabs; ++i)
        drawTab (i);
}

bool HistoryPanel::matches (int i, const juce::String& q) const
{
    const auto& it = items[(size_t) i];

    return q.isEmpty()
        || it.title.containsIgnoreCase (q)
        || it.type.containsIgnoreCase (q)
        || it.date.containsIgnoreCase (q)
        || it.model.containsIgnoreCase (q);
}

void HistoryPanel::rebuild()
{
    tiles.clear();

    const auto q = search.getText().trim();

    for (int i = 0; i < (int) items.size(); ++i)
    {
        if (! matches (i, q))
            continue;

        auto* t = tiles.add (new HistoryTile (i, items[(size_t) i]));
        t->onSelect = [this] (int idx) { if (onSelect) onSelect (idx); };
        t->onDelete = [this] (int idx) { if (onDelete) onDelete (idx); };
        content.addAndMakeVisible (t);
    }

    layoutTiles();
}

void HistoryPanel::layoutTiles()
{
    if (getWidth() <= 0)
        return;

    // place les tuiles pour une largeur donnée et renvoie la hauteur du contenu
    auto place = [this] (int tileW)
    {
        int y = pad;

        for (auto* t : tiles)
        {
            const int h = t->layoutForWidth (tileW);
            t->setBounds (pad, y, tileW, h);
            y += h + gap;
        }

        return tiles.isEmpty() ? 0 : y - gap + pad;
    };

    // 1re passe : alignées sur la barre de recherche (bord droit à getWidth() - pad)
    int tileW    = getWidth() - 2 * pad;
    int contentH = place (tileW);

    const int newListH = juce::jlimit (minListH, listH, contentH);

    // 2e passe si ça défile : on laisse 4 px de respiration avant la scrollbar
        // 2e passe si ça défile : 2 px de respiration avant la scrollbar
    if (contentH > newListH - 3)
    {
        tileW    = getWidth() - 2 * pad - scrollW;
        contentH = place (tileW);
    }

    content.setSize (viewport.getWidth() - scrollW, contentH);

    if (newListH != curListH)
    {
        curListH = newListH;
        setSize (getWidth(), topH + curListH + bottomH);
    }
}