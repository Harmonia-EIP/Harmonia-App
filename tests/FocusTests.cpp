#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "PluginProcessor.h"
#include "MainComponent.h"
#include "backend/BackendTypes.h"

// Après un clic sur un knob / bouton, le clavier d'ordinateur doit jouer des notes
// tout de suite : le piano reprend le focus. Un clic dans un champ texte le garde.

namespace
{
    UserSession guest()
    {
        UserSession g;
        g.isGuest = true;
        g.pseudo  = "Guest";
        return g;
    }

    template <typename T>
    T* findFirst (juce::Component& c)
    {
        for (int i = 0; i < c.getNumChildComponents(); ++i)
        {
            auto* child = c.getChildComponent (i);
            if (auto* t = dynamic_cast<T*> (child))
                return t;
            if (auto* t = findFirst<T> (*child))
                return t;
        }
        return nullptr;
    }

    void pump (int ms = 50)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }

    // Relâchement de la souris sur `target`, tel que MainComponent le reçoit
    // de ses enfants (addMouseListener (this, true)).
    void releaseOn (MainComponent& ui, juce::Component& target)
    {
        const auto pos  = target.getLocalBounds().getCentre().toFloat();
        const auto now  = juce::Time::getCurrentTime();
        const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos,
                                  juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  &target, &target, now, pos, now, 1, false);
        ui.mouseUp (e.getEventRelativeTo (&ui));
    }

    struct OnScreen
    {
        HarmoniaAudioProcessor proc;
        MainComponent ui { proc, proc.getBackend(), guest() };

        OnScreen()
        {
            ui.setSize (AppConfig::DefaultWidth, AppConfig::DefaultHeight);
            ui.addToDesktop (0);
            ui.setVisible (true);
            // le header retire le focus du prompt 150 ms après son ouverture
            // (HeaderComponent, callAfterDelay) : on attend qu'il l'ait fait
            pump (300);
        }

        ~OnScreen() { ui.removeFromDesktop(); }
    };
}

TEST_CASE ("Focus: après un clic sur un knob, le piano reprend le focus", "[ui][focus]")
{
    OnScreen f;

    auto* piano  = findFirst<juce::MidiKeyboardComponent> (f.ui);
    auto* slider = findFirst<juce::Slider> (f.ui);
    REQUIRE (piano != nullptr);
    REQUIRE (slider != nullptr);

    slider->grabKeyboardFocus();   // comme si le clic l'avait pris
    releaseOn (f.ui, *slider);
    pump();

    CHECK (piano->hasKeyboardFocus (true));
}

TEST_CASE ("Focus: un clic dans le prompt garde le focus du prompt", "[ui][focus]")
{
    OnScreen f;

    auto* prompt = findFirst<juce::TextEditor> (f.ui);
    REQUIRE (prompt != nullptr);

    prompt->grabKeyboardFocus();
    releaseOn (f.ui, *prompt);
    pump();

    CHECK (prompt->hasKeyboardFocus (true));
}

TEST_CASE ("Clavier: la disposition AZERTY / QWERTY est retenue dans l'état du plugin", "[ui][keyboard]")
{
    HarmoniaAudioProcessor proc;
    proc.getAPVTS().state.setProperty (UiState::keyLayout, "qwerty", nullptr);

    MainComponent ui { proc, proc.getBackend(), guest() };
    auto* kb = findFirst<HarmoniaKeyboard> (ui);
    REQUIRE (kb != nullptr);

    CHECK (kb->getLayout() == HarmoniaKeyboard::Layout::Qwerty);   // restaurée

    kb->toggleLayout();
    CHECK (proc.getAPVTS().state.getProperty (UiState::keyLayout).toString() == "azerty");   // retenue
}

TEST_CASE ("Formes d'onde en grille 2 x 2 : chaque case choisit la bonne forme", "[ui][selector]")
{
    HarmoniaAudioProcessor proc;
    auto& a = proc.getAPVTS();

    WaveformSelector sel (a, HarmoniaParams::IDs::osc1Waveform);
    sel.setLockStripHeight (IconChoiceSelector::defaultLockStripH);
    sel.setColumns (2);
    sel.setBounds (0, 0, 100, 2 * 26 + IconChoiceSelector::defaultLockStripH);

    auto clickAt = [&] (float x, float y)
    {
        const juce::Point<float> pos (x, y);
        const auto now = juce::Time::getCurrentTime();
        sel.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos,
                                         juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &sel, &sel, now, pos, now, 1, false));
        pump (20);   // le sélecteur met à jour son index en asynchrone (callAsync), comme dans l'app
        return (int) a.getRawParameterValue (HarmoniaParams::IDs::osc1Waveform)->load();
    };

    // ordre de lecture : haut-gauche, haut-droite, bas-gauche, bas-droite
    CHECK (clickAt (75.0f, 13.0f) == 1);
    CHECK (clickAt (25.0f, 39.0f) == 2);
    CHECK (clickAt (75.0f, 39.0f) == 3);
    CHECK (clickAt (25.0f, 13.0f) == 0);

    // la bande du cadenas, sous la grille, ne change pas la forme
    CHECK (clickAt (25.0f, 60.0f) == 0);
}

TEST_CASE ("12 / 24 dB : le cadenas à gauche verrouille sans changer la pente", "[ui][selector]")
{
    HarmoniaAudioProcessor proc;
    auto& a = proc.getAPVTS();

    FilterSlopeSelector sel (a, "filter_slope");
    sel.setLockOnLeft (true);
    sel.setBounds (0, 0, 60 + IconChoiceSelector::lockColumnW, 15);
    sel.setLockUiVisible (true);

    auto clickAt = [&] (float x)
    {
        const juce::Point<float> pos (x, 7.0f);
        const auto now = juce::Time::getCurrentTime();
        sel.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos,
                                         juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &sel, &sel, now, pos, now, 1, false));
        pump (20);
    };

    const auto slope = [&] { return (int) a.getRawParameterValue ("filter_slope")->load(); };
    const int before = slope();

    clickAt (5.0f);   // colonne du cadenas
    CHECK (sel.isLocked());
    CHECK (slope() == before);

    clickAt (5.0f);
    CHECK_FALSE (sel.isLocked());

    // un clic sur la case active ne verrouille plus (le cadenas n'est plus dessus)
    const float activeX = IconChoiceSelector::lockColumnW + (before == 0 ? 15.0f : 45.0f);
    clickAt (activeX);
    CHECK_FALSE (sel.isLocked());

    clickAt (IconChoiceSelector::lockColumnW + (before == 0 ? 45.0f : 15.0f));   // l'autre case
    CHECK (slope() != before);
}

// ============================================================
// Flèches : réglage fin du dernier knob / sélecteur cliqué
// ============================================================

namespace
{
    template <typename T>
    T* findByParam (juce::Component& root, const juce::String& id)
    {
        for (auto* child : root.getChildren())
        {
            if (auto* t = dynamic_cast<T*> (child))
                if (t->getParamId() == id)
                    return t;
            if (auto* t = findByParam<T> (*child, id))
                return t;
        }
        return nullptr;
    }

    bool press (MainComponent& ui, int keyCode, juce::ModifierKeys mods = {})
    {
        auto* piano = findFirst<HarmoniaKeyboard> (ui);
        return piano->keyPressed (juce::KeyPress (keyCode, mods, 0));
    }
}

TEST_CASE ("Flèches : le knob cliqué se règle finement, le piano garde le focus", "[ui][arrows]")
{
    OnScreen f;
    auto& a = f.proc.getAPVTS();
    auto* param = a.getParameter (HarmoniaParams::IDs::oscMix);
    auto* knob  = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::oscMix);
    REQUIRE (knob != nullptr);

    param->setValueNotifyingHost (0.5f);

    // sans cible : les flèches ne font rien (et partent à l'hôte)
    CHECK_FALSE (press (f.ui, juce::KeyPress::upKey));

    releaseOn (f.ui, *knob);
    pump();
    CHECK (f.ui.getArrowTarget() == knob);
    CHECK (knob->isArrowTarget());

    CHECK (press (f.ui, juce::KeyPress::upKey));
    CHECK (param->getValue() == Catch::Approx (0.51f).margin (1e-4));

    press (f.ui, juce::KeyPress::leftKey);
    press (f.ui, juce::KeyPress::leftKey);
    CHECK (param->getValue() == Catch::Approx (0.49f).margin (1e-4));

    press (f.ui, juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier);   // Maj : pas fin
    CHECK (param->getValue() == Catch::Approx (0.492f).margin (1e-4));

    // les lettres jouent toujours des notes pendant ce temps
    auto* piano = findFirst<HarmoniaKeyboard> (f.ui);
    CHECK (piano->keyPressed (juce::KeyPress ('q', {}, 'q')));

    // Échap : plus de cible
    CHECK (press (f.ui, juce::KeyPress::escapeKey));
    CHECK (f.ui.getArrowTarget() == nullptr);
    CHECK_FALSE (knob->isArrowTarget());
}

TEST_CASE ("Flèches : un sélecteur avance d'un cran, butées respectées", "[ui][arrows]")
{
    OnScreen f;
    auto& a = f.proc.getAPVTS();
    auto* sel = findByParam<IconChoiceSelector> (f.ui, HarmoniaParams::IDs::osc2Waveform);
    REQUIRE (sel != nullptr);

    a.getParameter (HarmoniaParams::IDs::osc2Waveform)->setValueNotifyingHost (0.0f);
    releaseOn (f.ui, *sel);
    pump();

    const auto wave = [&] { return (int) a.getRawParameterValue (HarmoniaParams::IDs::osc2Waveform)->load(); };

    press (f.ui, juce::KeyPress::upKey);
    CHECK (wave() == 1);

    for (int i = 0; i < 10; ++i) press (f.ui, juce::KeyPress::upKey);
    CHECK (wave() == 3);   // butée : 4 formes d'onde

    CHECK (press (f.ui, juce::KeyPress::upKey));   // en butée : la touche reste à nous
}

TEST_CASE ("Flèches : un knob grisé (Spread à une voix) ne bouge pas", "[ui][arrows]")
{
    OnScreen f;
    auto& a = f.proc.getAPVTS();

    a.getParameter (HarmoniaParams::IDs::unisonVoices)->setValueNotifyingHost (0.0f);   // 1 voix -> Spread grisé
    pump();

    auto* spread = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::unisonDetune);
    REQUIRE (spread != nullptr);
    REQUIRE_FALSE (spread->isEnabled());

    const float before = a.getParameter (HarmoniaParams::IDs::unisonDetune)->getValue();
    releaseOn (f.ui, *spread);
    pump();

    CHECK_FALSE (press (f.ui, juce::KeyPress::upKey));
    CHECK (a.getParameter (HarmoniaParams::IDs::unisonDetune)->getValue() == before);
}

TEST_CASE ("Volume : jamais verrouillable pour l'IA, jamais cible des flèches", "[ui][output]")
{
    OnScreen f;

    // aucun contrôle verrouillable (donc envoyé à l'IA en Refine) ne porte le volume
    std::function<void (juce::Component&)> check = [&] (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (auto* l = dynamic_cast<LockableControl*> (child))
                CHECK (l->getParamId() != HarmoniaParams::Output::volumeId);
            check (*child);
        }
    };
    check (f.ui);

    // un clic sur le bandeau Output ne donne pas de cible aux flèches
    auto* strip = findFirst<OutputStrip> (f.ui);
    REQUIRE (strip != nullptr);
    releaseOn (f.ui, strip->getSlider());
    pump();
    CHECK (f.ui.getArrowTarget() == nullptr);
}

TEST_CASE ("Info-bulles : le choix survolé d'un sélecteur, selon le niveau", "[ui][selector][tooltips]")
{
    HarmoniaAudioProcessor proc;
    auto& a = proc.getAPVTS();

    FilterTypeSelector filter (a, HarmoniaParams::IDs::filterType);
    WaveformSelector   wave   (a, HarmoniaParams::IDs::osc1Waveform);

    filter.setHoveredIndexForTest (0);
    CHECK (filter.getTooltip() == "Filter Type: Low-pass");

    wave.setHoveredIndexForTest (2);
    CHECK (wave.getTooltip().endsWith ("Saw"));

    wave.setHoveredIndexForTest (-1);   // rien de survolé (ou bande du cadenas)
    CHECK (wave.getTooltip().isEmpty());

    // niveaux : "seulement l'audio" garde ces info-bulles, "aucune" les retire
    Tooltips::level = Tooltips::Level::AudioOnly;
    CHECK (filter.getTooltip() == "Filter Type: Low-pass");
    CHECK (Tooltips::filter (Tooltips::Kind::Interface, "x").isEmpty());

    Tooltips::level = Tooltips::Level::None;
    CHECK (filter.getTooltip().isEmpty());

    Tooltips::level = Tooltips::Level::All;   // ne pas laisser l'état global modifié
}

TEST_CASE ("Header : le pseudo affiché suit le profil du serveur", "[ui]")
{
    UserSession s;
    s.isGuest = false;
    s.pseudo  = "old_name";

    HeaderComponent header (s, {});
    header.setSize (900, 76);
    CHECK (header.getDisplayedUsername() == "OLD_NAME");

    header.setUsername ("new_name");
    CHECK (header.getDisplayedUsername() == "NEW_NAME");
}

TEST_CASE ("Ctrl+Z / Ctrl+Y depuis l'interface (le piano a le focus)", "[ui][undo]")
{
    OnScreen f;
    auto* knob = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::oscMix);
    auto* param = f.proc.getAPVTS().getParameter (HarmoniaParams::IDs::oscMix);
    REQUIRE (knob != nullptr);

    param->setValueNotifyingHost (0.3f);

    // clic sur le knob (point d'annulation) puis changement
    const auto pos = knob->getLocalBounds().getCentre().toFloat();
    const auto now = juce::Time::getCurrentTime();
    f.ui.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(),
                                      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, knob, knob, now, pos, now, 1, false));
    param->setValueNotifyingHost (0.8f);

    const juce::ModifierKeys ctrl (juce::ModifierKeys::commandModifier);
    CHECK (f.ui.keyPressed (juce::KeyPress ('Z', ctrl, 0)));
    CHECK (param->getValue() == Catch::Approx (0.3f).margin (1e-4));

    CHECK (f.ui.keyPressed (juce::KeyPress ('Y', ctrl, 0)));
    CHECK (param->getValue() == Catch::Approx (0.8f).margin (1e-4));

    // sans Ctrl : pas pour nous
    CHECK_FALSE (f.ui.keyPressed (juce::KeyPress ('Z', {}, 'z')));
}

TEST_CASE ("DX7 : les contrôles restent modifiables, seuls ceux des oscillateurs sont atténués", "[ui][tooltips]")
{
    OnScreen f;
    f.proc.getAPVTS().getParameter (HarmoniaParams::IDs::engine)->setValueNotifyingHost (1.0f);   // patch DX7
    pump();

    const juce::StringArray oscillatorOnly { HarmoniaParams::IDs::osc1Waveform, HarmoniaParams::IDs::oscMix,
                                             HarmoniaParams::IDs::osc2Waveform, HarmoniaParams::IDs::osc2Detune,
                                             HarmoniaParams::IDs::osc2Coarse };
    std::vector<std::pair<LockableControl*, juce::Component*>> controls;
    std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (auto* l = dynamic_cast<LockableControl*> (child))
                controls.emplace_back (l, child);
            CHECK (dynamic_cast<TooltipVeil*> (child) == nullptr);   // plus de calque qui bloque les clics
            collect (*child);
        }
    };
    collect (f.ui);

    int dimmed = 0;
    for (auto& [control, component] : controls)
    {
        if (control->getParamId() == HarmoniaParams::IDs::unisonDetune)
            continue;   // grisé avec une seule voix d'unisson, quel que soit le moteur
        CHECK (component->isEnabled());
        if (oscillatorOnly.contains (control->getParamId()))
        {
            CHECK (component->getAlpha() < 1.0f);
            ++dimmed;
        }
        else
        {
            CHECK (component->getAlpha() == 1.0f);
        }
    }
    CHECK (dimmed == oscillatorOnly.size());

    auto* badge = findFirst<EngineBadge> (f.ui);
    REQUIRE (badge != nullptr);
    CHECK (badge->isVisible());
    CHECK (badge->getTooltip().contains ("DX7"));

    // retour en analogique : tout est à pleine opacité
    f.proc.getAPVTS().getParameter (HarmoniaParams::IDs::engine)->setValueNotifyingHost (0.0f);
    pump();
    for (auto& [control, component] : controls)
        if (control->getParamId() != HarmoniaParams::IDs::unisonDetune)
            CHECK (component->getAlpha() == 1.0f);
    CHECK_FALSE (badge->isVisible());
}

// ============================================================
// Retours ATP : prompt de l'historique, historique hors ligne
// ============================================================

namespace
{
    UserSession account()
    {
        UserSession s;
        s.isGuest = false;
        s.pseudo  = "user";
        s.accessToken = "token";
        return s;
    }
}

TEST_CASE ("Historique : charger une entrée remet son prompt dans la barre", "[ui][history]")
{
    OnScreen f;
    auto* header = findFirst<HeaderComponent> (f.ui);
    REQUIRE (header != nullptr);
    REQUIRE (header->onHistorySelected);

    auto& prompt = header->getPromptEditor();
    prompt.setText ("something else", false);

    HistoryEntry e;
    e.id = 7;
    e.name = "Warm Pad";
    e.type = "generate";
    e.prompt = "warm analog pad with slow attack";
    e.parameters = { { "osc_mix", 0.25f } };

    header->onHistorySelected (e);
    pump();
    CHECK (prompt.getText() == e.prompt);

    // entrée sans prompt (ancienne entrée du serveur) : la barre n'est pas vidée
    HistoryEntry old = e;
    old.id = 8;
    old.prompt = {};
    header->onHistorySelected (old);
    pump();
    CHECK (prompt.getText() == e.prompt);
}

TEST_CASE ("Historique : le prompt d'une génération survit au rechargement de la liste", "[ui][history]")
{
    HeaderComponent header (account(), {});
    header.setSize (1200, 76);

    // génération faite depuis le plugin : le prompt est joint à l'entrée
    HistoryEntry fresh;
    fresh.id = 42;
    fresh.name = "Bass";
    fresh.type = "generate";
    fresh.prompt = "deep sub bass";
    header.addHistoryEntry (fresh);

    // puis GET /profile/me renvoie la même entrée, sans prompt (le serveur ne le stocke pas)
    HistoryEntry fromServer = fresh;
    fromServer.prompt = {};

    HistoryEntry selected;
    header.onHistorySelected = [&] (const HistoryEntry& e) { selected = e; };
    header.setHistory ({ fromServer });

    header.getHistoryPicker().onSelect (0);
    CHECK (selected.id == 42);
    CHECK (selected.prompt == "deep sub bass");
}

TEST_CASE ("Historique : serveur injoignable = état clair, puis retour à la normale", "[ui][history]")
{
    HeaderComponent header (account(), {});
    header.setSize (1200, 76);
    auto& picker = header.getHistoryPicker();

    CHECK_FALSE (picker.isUnavailable());
    CHECK (picker.getTooltip() == Strings::History::EmptyTip);

    header.setHistoryUnavailable (true);
    CHECK (picker.isUnavailable());
    CHECK (picker.getTooltip() == Strings::History::OfflineTip);
    CHECK (picker.getTooltip().contains ("connection"));

    // cliquable même vide : explique au lieu de ne rien faire
    bool explained = false;
    picker.onUnavailableClick = [&] { explained = true; };
    const juce::Point<float> pos (10.0f, 10.0f);
    const auto now = juce::Time::getCurrentTime();
    picker.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos,
                                        juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                        &picker, &picker, now, pos, now, 1, false));
    CHECK (explained);

    // la connexion revient : la liste arrive et l'état hors ligne disparaît
    HistoryEntry e;
    e.id = 1;
    e.name = "Pad";
    e.type = "generate";
    header.setHistory ({ e });
    CHECK_FALSE (picker.isUnavailable());
    CHECK (picker.getTooltip() == Strings::History::DefaultTip);
}

TEST_CASE ("Historique : un invité ne passe jamais en état hors ligne", "[ui][history]")
{
    HeaderComponent header (guest(), {});
    header.setHistoryUnavailable (true);
    CHECK_FALSE (header.getHistoryPicker().isUnavailable());
    CHECK (header.getHistoryPicker().getTooltip() == Strings::History::GuestTip);
}

// ============================================================
// Mode Refine : point lumineux par paramètre + point de section (tout garder d'un coup)
// ============================================================

namespace
{
    SectionPanel* panelOf (juce::Component* c)
    {
        for (auto* p = c != nullptr ? c->getParentComponent() : nullptr; p != nullptr; p = p->getParentComponent())
            if (auto* panel = dynamic_cast<SectionPanel*> (p))
                return panel;
        return nullptr;
    }

    std::vector<LockableControl*> lockablesUnder (juce::Component& root)
    {
        std::vector<LockableControl*> out;
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (auto* l = dynamic_cast<LockableControl*> (child))
                    out.push_back (l);
                walk (*child);
            }
        };
        walk (root);
        return out;
    }
}

TEST_CASE ("Section : le point n'apparaît qu'en mode Refine", "[ui][refine]")
{
    OnScreen f;
    auto* header = findFirst<HeaderComponent> (f.ui);
    auto* panel  = panelOf (findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::filterCutoff));
    REQUIRE (header != nullptr);
    REQUIRE (panel != nullptr);

    CHECK_FALSE (panel->isSectionLockVisible());

    header->setMode (HeaderComponent::Mode::Refine);
    CHECK (panel->isSectionLockVisible());
    CHECK (panel->getLocalBounds().toFloat().contains (panel->getSectionLockBounds()));   // en haut à droite, dans le panneau
    CHECK (panel->getSectionLockBounds().getCentreX() > panel->getWidth() * 0.5f);

    header->setMode (HeaderComponent::Mode::Generate);
    CHECK_FALSE (panel->isSectionLockVisible());
}

TEST_CASE ("Section : un clic garde toute la section, un second la libère", "[ui][refine]")
{
    OnScreen f;
    findFirst<HeaderComponent> (f.ui)->setMode (HeaderComponent::Mode::Refine);

    auto* cutoff = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::filterCutoff);
    auto* panel  = panelOf (cutoff);
    REQUIRE (panel != nullptr);
    REQUIRE (panel->onSectionLockClicked);

    const auto inFilter = lockablesUnder (*panel);
    REQUIRE (inFilter.size() >= 2);

    // un contrôle d'une autre section ne doit pas être touché
    auto* mix = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::oscMix);
    REQUIRE (mix != nullptr);
    REQUIRE (panelOf (mix) != panel);

    CHECK (panel->getSectionLockState() == SectionPanel::LockState::None);

    panel->onSectionLockClicked();
    for (auto* l : inFilter)
        CHECK (l->isLocked());
    CHECK_FALSE (mix->isLocked());
    CHECK (panel->getSectionLockState() == SectionPanel::LockState::All);

    panel->onSectionLockClicked();
    for (auto* l : inFilter)
        CHECK_FALSE (l->isLocked());
    CHECK (panel->getSectionLockState() == SectionPanel::LockState::None);
}

TEST_CASE ("Section : état partiel, puis le clic garde tout", "[ui][refine]")
{
    OnScreen f;
    findFirst<HeaderComponent> (f.ui)->setMode (HeaderComponent::Mode::Refine);

    auto* cutoff = findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::filterCutoff);
    auto* panel  = panelOf (cutoff);
    REQUIRE (panel != nullptr);

    cutoff->setLocked (true);   // un seul paramètre gardé
    CHECK (panel->getSectionLockState() == SectionPanel::LockState::Some);

    panel->onSectionLockClicked();   // partiel -> tout gardé (pas tout libéré)
    for (auto* l : lockablesUnder (*panel))
        CHECK (l->isLocked());
    CHECK (panel->getSectionLockState() == SectionPanel::LockState::All);

    // libérer un seul paramètre à la main repasse la section en partiel
    cutoff->setLocked (false);
    CHECK (panel->getSectionLockState() == SectionPanel::LockState::Some);
}

TEST_CASE ("Section : garder une section ne touche pas aux autres", "[ui][refine]")
{
    OnScreen f;
    auto* header = findFirst<HeaderComponent> (f.ui);
    header->setMode (HeaderComponent::Mode::Refine);

    auto* panel = panelOf (findByParam<KnobControl> (f.ui, HarmoniaParams::IDs::filterCutoff));
    REQUIRE (panel != nullptr);
    panel->onSectionLockClicked();

    // les points de toutes les sections restent cohérents avec les contrôles
    for (auto* l : lockablesUnder (f.ui))
    {
        auto* c = dynamic_cast<juce::Component*> (l);
        INFO (l->getParamId());
        CHECK (l->isLocked() == (panelOf (c) == panel));
    }
}
