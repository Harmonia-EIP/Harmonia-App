#include "HeaderComponent.h"
#include "header_components/HistoryUtils.h"
#include <BinaryData.h>

#include <algorithm>

//==============================================================================
HeaderComponent::HeaderComponent (const UserSession& s, AIModelList initialModels)
    : session (s), models (std::move (initialModels))
{
    // Titre
    setUsername (session.pseudo);
    titleLabel.setFont (juce::Font (juce::FontOptions (17.0f).withStyle ("Bold"))
                            .withExtraKerningFactor (0.10f));
    titleLabel.setBorderSize ({ 0, 0, 0, 5 });
    titleLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (titleLabel);

    // Preset
    presetLabel.setText (Strings::Labels::UnsetPreset.toUpperCase(), juce::dontSendNotification);
    presetLabel.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold"))
                             .withExtraKerningFactor (0.18f));
    presetLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (presetLabel);


    // Home
    homeButton.setTooltip (session.isGuest ? Strings::Buttons::Back
                                           : Strings::Buttons::Logout);
    addAndMakeVisible (homeButton);

    // Load / Export
    loadButton.setTooltip ("Import a preset");
    saveButton.setTooltip ("Export current preset");
    addAndMakeVisible (loadButton);
    addAndMakeVisible (saveButton);

    // Modèle IA : invité -> capsule figée, connecté -> liste du serveur
    rebuildModelPicker ({});
    addAndMakeVisible (modelPicker);

    // Mise à jour : cachée tant que MainComponent n'en a pas trouvé une
    addChildComponent (updateBadge);
    updateBadge.onClick = [this] { if (onUpdateClicked) onUpdateClicked(); };

    // Historique : vide au départ, rempli par setHistory() quand le profil arrive.
    // Toujours cliquable pour un compte (les onglets du menu basculent vers les presets enregistrés).
    historyPicker.setInteractive (! session.isGuest);
    historyPicker.onListModeChanged = [this] (HistoryPicker::ListMode) { updateHistoryTooltip(); };
    historyPicker.onMenuOpened = [this]
    {
        if (onPresetListOpened)
            onPresetListOpened();
    };

    // fenêtres flottantes fermées : le clavier revient au plugin
    historyPicker.onMenuClosed     = [this] { if (onPopupClosed) onPopupClosed(); };
    modelPicker.onMenuClosed       = [this] { if (onPopupClosed) onPopupClosed(); };
    paletteSelector.onEditorClosed = [this] { if (onPopupClosed) onPopupClosed(); };

    historyPicker.onSaveCurrent = [this] (const juce::String& name)
    {
        if (onSaveCurrent)
            onSaveCurrent (name);
    };
    updateHistoryTooltip();

    // Serveur injoignable : un clic explique pourquoi l'historique est vide
    historyPicker.onUnavailableClick = [this]
    {
        HarmoniaAlert::warning (this, Strings::History::OfflineTitle,
                                Strings::History::OfflineAdvice,
                                HarmoniaAlert::Position::TopCenter);
    };

    // Le picker ne renvoie que des index : on les traduit ici en entrées complètes
    historyPicker.onSelect = [this] (int index)
    {
        if (historyPicker.getListMode() == HistoryPicker::ListMode::Shared)
        {
            if (juce::isPositiveAndBelow (index, (int) sharedPresets.size()) && onSharedSelected)
                onSharedSelected (sharedPresets[(size_t) index]);
            return;
        }

        if (historyPicker.getListMode() == HistoryPicker::ListMode::Saved)
        {
            if (juce::isPositiveAndBelow (index, (int) savedPresets.size()) && onSavedSelected)
                onSavedSelected (savedPresets[(size_t) index]);
            return;
        }

        if (juce::isPositiveAndBelow (index, (int) historyEntries.size()) && onHistorySelected)
            onHistorySelected (historyEntries[(size_t) index]);
    };

    historyPicker.onDelete = [this] (int index)
    {
        if (historyPicker.getListMode() == HistoryPicker::ListMode::Shared)
        {
            if (! juce::isPositiveAndBelow (index, (int) sharedPresets.size()))
                return;

            const auto preset = sharedPresets[(size_t) index];
            sharedPresets.erase (sharedPresets.begin() + index);
            updateHistoryTooltip();

            if (onSharedRemoved)
                onSharedRemoved (preset);
            return;
        }

        if (historyPicker.getListMode() == HistoryPicker::ListMode::Saved)
        {
            if (! juce::isPositiveAndBelow (index, (int) savedPresets.size()))
                return;

            const auto preset = savedPresets[(size_t) index];
            savedPresets.erase (savedPresets.begin() + index);
            updateHistoryTooltip();

            if (onSavedDeleted)
                onSavedDeleted (preset);
            return;
        }

        if (! juce::isPositiveAndBelow (index, (int) historyEntries.size()))
            return;

        const auto entry = historyEntries[(size_t) index];   // copie, pour l'id côté backend
        historyEntries.erase (historyEntries.begin() + index);

        if (onHistoryDeleted)
            onHistoryDeleted (entry);
    };

    historyPicker.onClear = [this]
    {
        historyEntries.clear();

        if (onHistoryCleared)
            onHistoryCleared();
    };

    // Bouton aléatoire : ne fait que prévenir le parent, la logique est dans ParamRandomizer
    randomButton.onClick = [this]
    {
        if (onRandomize)
            onRandomize();
    };
    addAndMakeVisible (randomButton);

    addAndMakeVisible (historyPicker);

    // Palette : 3 pastilles libres (le thème est toujours Custom)
    addAndMakeVisible (paletteSelector);

    // Restauration : uniquement depuis ce que le backend a renvoyé (stocké dans la session)
    if (! session.isGuest && session.paletteColours.size() == 3)
    {
        std::array<juce::Colour, 3> cols;

        for (int i = 0; i < 3; ++i)
            cols[(size_t) i] = BackendPalette::fromHex (session.paletteColours[i]);

        paletteSelector.setSlots (cols, session.paletteSlot);
    }
    else
    {
        paletteSelector.resetToDefaults();   // invité, ou pas encore de palette backend
    }

    // Doit venir APRÈS la restauration
    HarmoniaPalette::setTheme (paletteSelector.getCurrentTheme());

    paletteSelector.onThemeUpdated = [this]
    {
        auto theme = paletteSelector.getCurrentTheme();
        HarmoniaPalette::setTheme (theme);

        applyColours();

        if (onThemeChanged)
            onThemeChanged (theme);

        // Un compte connecté synchronise à chaque changement (couleur OU pastille),
        // sauf si le changement vient du serveur lui-même
        if (! applyingServerPalette && ! session.isGuest && onPaletteChanged)
        {
            juce::StringArray hex;

            for (auto c : paletteSelector.getSlotColours())
                hex.add (BackendPalette::toHex (c));

            onPaletteChanged (hex, paletteSelector.getActiveSlot());
        }

        repaint();
    };

    // Prompt bar
    promptEditor.setMultiLine (false);
    promptEditor.setReturnKeyStartsNewLine (false);
    promptEditor.setFont (juce::Font (juce::FontOptions (14.0f)));
    promptEditor.setJustification (juce::Justification::centredLeft);
    promptEditor.setBorder (juce::BorderSize<int> (0));
    promptEditor.setIndents (4, 0);
    promptEditor.onReturnKey = [this] { actionButton.triggerClick(); };
    promptEditor.onFocusChanged = [this] { startTimerHz (60); };
    addAndMakeVisible (promptEditor);

    logoButton.onClick = [this]
    {
        setMode (mode == Mode::Generate ? Mode::Refine : Mode::Generate);
    };
    addAndMakeVisible (logoButton);
    logoButton.setTooltip ("Refine mode (coming soon)");
    addAndMakeVisible (actionButton);

    // Logo chargé directement ici (plus besoin de setLogo depuis le parent)
    {
        auto img = juce::ImageCache::getFromMemory (BinaryData::harmonia_logo_png,
                                                    BinaryData::harmonia_logo_pngSize);
        jassert (img.isValid());
        defaultLogo = img;
        logoButton.setLogo (img);
    }

    // Avatar du compte : invité ou pas d'avatar -> le logo Harmonia reste
    setAvatarUrl (session.avatarUrl);

    // Clic ailleurs que sur la barre => le curseur disparaît et le placeholder revient
    juce::Desktop::getInstance().addGlobalMouseListener (this);

    // Pas de focus sur la barre au démarrage
    juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<HeaderComponent> (this)]
    {
        if (safe != nullptr)
            safe->promptEditor.giveAwayKeyboardFocus();
    });

    applyColours();
    updateModeTexts();

    // Generate : l'égaliseur ondule en continu dès le démarrage
    startTimerHz (30);
}

HeaderComponent::~HeaderComponent()
{
    juce::Desktop::getInstance().removeGlobalMouseListener (this);
}

void HeaderComponent::setAvatarUrl (const juce::String& rawUrl)
{
    const auto url = session.isGuest ? juce::String() : rawUrl.trim();

    if (url == currentAvatarUrl)
        return;

    currentAvatarUrl = url;
    const int requestId = ++avatarRequestId;

    // Pas d'avatar (ou supprimé depuis le site) : logo Harmonia
    if (! AvatarLoader::isUsableUrl (url))
    {
        logoButton.setLogo (defaultLogo);
        return;
    }

    // Déjà en cache : affiché tout de suite, sans flash du logo
    const auto cached = AvatarLoader::loadFromCache (url);

    if (cached.isValid())
    {
        logoButton.setLogo (cached);
        return;
    }

    logoButton.setLogo (defaultLogo);   // le temps du téléchargement

    AvatarLoader::fetchAsync (url,
        [safe = juce::Component::SafePointer<HeaderComponent> (this), requestId] (juce::Image img)
        {
            if (safe == nullptr || ! img.isValid() || safe->avatarRequestId != requestId)
                return;

            safe->logoButton.setLogo (img);
        });
}

//==============================================================================
// Données du profil reçues du MainComponent
//==============================================================================
void HeaderComponent::setHistory (const HistoryList& entries)
{
    historyEntries = entries;

    // prompts connus localement, pour les entrées que le serveur renvoie sans prompt
    for (auto& e : historyEntries)
    {
        if (e.prompt.isNotEmpty())
            knownPrompts[e.id] = e.prompt;
        else if (const auto it = knownPrompts.find (e.id); it != knownPrompts.end())
            e.prompt = it->second;
    }

    historyPicker.setUnavailable (false);   // une liste est arrivée : le serveur répond

    DBG ("HeaderComponent: " << (int) historyEntries.size() << " history entries received");

    HistoryItems items;
    items.reserve (historyEntries.size());

    for (const auto& e : historyEntries)
    {
        HistoryItem it;
        it.title = e.name.isNotEmpty() ? e.name : e.type;   // repli sur le type si pas de nom
        it.type  = e.type;
        it.date  = HistoryUtils::formatDate (e.lastUsedAt.isNotEmpty() ? e.lastUsedAt : e.createdAt);
        it.model = HistoryUtils::formatModel (e.modelName, e.modelId, models);
        items.push_back (std::move (it));
    }

    historyPicker.setItems (items);
    historyPicker.setInteractive (! session.isGuest);
    updateHistoryTooltip();
}

void HeaderComponent::setSavedPresets (const SavedList& presets)
{
    savedPresets = presets;

    HistoryItems items;
    items.reserve (savedPresets.size());

    for (const auto& p : savedPresets)
    {
        HistoryItem it;
        it.title = p.name;
        it.type  = {};   // pas de badge GEN / REF sur un preset enregistré
        it.date  = HistoryUtils::formatDate (p.createdAt);

        // mon preset : son statut (comme sur le site) ; celui d'un autre : son auteur
        if (p.isOwner)
            it.model = p.status == "published" ? "Published"
                     : p.status == "shared"    ? "Shared with friends"
                                               : "Private";
        else
            it.model = p.author.isNotEmpty() ? "By " + p.author : juce::String ("Added from the gallery");

        it.confirmDelete = p.isOwner;   // supprimé partout : 2 clics
        items.push_back (std::move (it));
    }

    historyPicker.setSavedItems (items);
    updateHistoryTooltip();
}

void HeaderComponent::setSharedPresets (const SavedList& presets)
{
    sharedPresets = presets;

    HistoryItems items;
    items.reserve (sharedPresets.size());

    for (const auto& p : sharedPresets)
    {
        HistoryItem it;
        it.title  = p.name;
        it.type   = {};   // pas de badge GEN / REF
        it.date   = HistoryUtils::formatDate (p.createdAt);
        it.model  = p.author.isNotEmpty() ? "Shared by " + p.author : juce::String ("Shared with you");
        it.shared = true;
        it.canDelete = false;   // seul l'auteur peut arrêter le partage (sur le site)
        items.push_back (std::move (it));
    }

    historyPicker.setSharedItems (items);
    updateHistoryTooltip();
}

void HeaderComponent::setHistoryUnavailable (bool unavailable)
{
    if (session.isGuest)
        return;

    historyPicker.setUnavailable (unavailable);
    updateHistoryTooltip();
}

void HeaderComponent::updateHistoryTooltip()
{
    namespace H = Strings::History;

    if (session.isGuest)
        historyPicker.setTooltip (H::GuestTip);
    else if (historyPicker.getListMode() == HistoryPicker::ListMode::Saved)
        historyPicker.setTooltip (savedPresets.empty() ? H::SavedEmptyTip : H::SavedTip);
    else if (historyPicker.getListMode() == HistoryPicker::ListMode::Shared)
        historyPicker.setTooltip (sharedPresets.empty() ? H::SharedEmptyTip : H::SharedTip);
    else if (historyPicker.isUnavailable())
        historyPicker.setTooltip (H::OfflineTip);
    else if (historyEntries.empty())
        historyPicker.setTooltip (H::EmptyTip);
    else
        historyPicker.setTooltip (H::DefaultTip);
}

void HeaderComponent::setPromptText (const juce::String& text)
{
    promptEditor.setText (text, false);
    promptEditor.applyFontToAllText (PromptFont::make (mode == Mode::Refine));
    promptEditor.moveCaretToEnd();
    startTimerHz (60);   // l'égaliseur s'efface : il y a du texte
}

void HeaderComponent::moveHistoryToTop (int id)
{
    auto it = std::find_if (historyEntries.begin(), historyEntries.end(),
                            [id] (const auto& e) { return e.id == id; });

    if (it == historyEntries.end())
        return;

    // Si l'entrée est déjà en tête, rotate ne change rien
    std::rotate (historyEntries.begin(), it, it + 1);
    setHistory (historyEntries);
}

void HeaderComponent::addHistoryEntry (const HistoryEntry& e)
{
    historyEntries.insert (historyEntries.begin(), e);

    // Même plafond que le serveur : la plus ancienne sort de la liste
    if (historyEntries.size() > maxHistoryEntries)
        historyEntries.resize (maxHistoryEntries);

    setHistory (historyEntries);
}

void HeaderComponent::setUsername (const juce::String& username)
{
    const auto shown = username.isNotEmpty() ? username : Strings::Errors::NoUserConnected;

    if (shown.toUpperCase() == titleLabel.getText())
        return;

    titleLabel.setText (shown.toUpperCase(), juce::dontSendNotification);
    titleLabel.setTooltip (shown);   // pseudo complet, s'il est coupé à l'affichage

    if (getWidth() > 0)
        resized();   // la largeur du pseudo est bornée par le layout de gauche
}

void HeaderComponent::setPaletteFromServer (const juce::StringArray& hexColours, int activeSlot)
{
    if (session.isGuest || hexColours.size() != 3)
        return;

    std::array<juce::Colour, 3> cols;

    for (int i = 0; i < 3; ++i)
        cols[(size_t) i] = BackendPalette::fromHex (hexColours[i]);

    {
        // Pendant ce bloc, onThemeUpdated ne renvoie rien au serveur
        const juce::ScopedValueSetter<bool> guard (applyingServerPalette, true);
        paletteSelector.setSlots (cols, juce::jlimit (0, 2, activeSlot));
    }

    // Même application que dans le constructeur / reapplyTheme
    const auto theme = paletteSelector.getCurrentTheme();
    HarmoniaPalette::setTheme (theme);
    applyColours();

    if (onThemeChanged)
        onThemeChanged (theme);

    repaint();
}

//==============================================================================
void HeaderComponent::restoreSlot (int slot)
{
    paletteSelector.setSlots (paletteSelector.getSlotColours(),
                              juce::jlimit (0, 2, slot));
    reapplyTheme();
}

void HeaderComponent::reapplyTheme()
{
    // remet la couleur globale à celle de la pastille active de CETTE instance
    paletteSelector.setSlots (paletteSelector.getSlotColours(),
                              paletteSelector.getActiveSlot());

    HarmoniaPalette::setTheme (paletteSelector.getCurrentTheme());
    applyColours();
    repaint();
}

void HeaderComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.originalComponent != &promptEditor && ! promptEditor.isParentOf (e.originalComponent))
        promptEditor.giveAwayKeyboardFocus();
}

//==============================================================================
// La couleur ne dépend plus du mode : seul le style de la barre change
juce::Colour HeaderComponent::modeColour() const
{
    return paletteSelector.getActiveColour();
}

void HeaderComponent::setMode (Mode m, bool notify)
{
    if (m == mode)
        return;

    mode = m;
    targetAnim = (m == Mode::Refine) ? 1.0f : 0.0f;

    logoButton.setRefine (m == Mode::Refine);   // no-op, le logo ne change pas
    updateModeTexts();
    startTimerHz (60);

    if (notify && onModeChanged)
        onModeChanged (mode);
}

void HeaderComponent::timerCallback()
{
    modeAnim += (targetAnim - modeAnim) * 0.25f;

    const bool modeSettled = std::abs (targetAnim - modeAnim) < 0.01f;

    if (modeSettled)
        modeAnim = targetAnim;

    const float focusTarget = promptEditor.hasKeyboardFocus (true) ? 1.0f : 0.0f;
    focusAnim += (focusTarget - focusAnim) * 0.25f;

    const bool focusSettled = std::abs (focusTarget - focusAnim) < 0.01f;

    if (focusSettled)
        focusAnim = focusTarget;

    // L'égaliseur s'efface (fondu) dès qu'il y a le focus ou du texte dans la barre
    const bool  hasText    = promptEditor.getTotalNumChars() > 0;
    const float waveTarget = (promptEditor.hasKeyboardFocus (true) || hasText) ? 0.0f : 1.0f;
    waveAnim += (waveTarget - waveAnim) * 0.25f;

    const bool waveSettled = std::abs (waveTarget - waveAnim) < 0.01f;

    if (waveSettled)
        waveAnim = waveTarget;

    // Les transitions sont finies : on repasse à 30 Hz (Generate : l'égaliseur ondule,
    // Refine : le faisceau tourne). Le timer ne s'arrête plus.
    if (modeSettled && focusSettled && waveSettled && getTimerInterval() != 33)
        startTimerHz (30);

    const auto c = modeColour();
    promptEditor.setColour (juce::CaretComponent::caretColourId, c);
    promptEditor.setColour (juce::TextEditor::highlightColourId, c.withAlpha (0.30f));
    actionButton.setTint (c);
    actionButton.setSharpness (modeAnim);
    logoButton.setTint (c);
    randomButton.setTint (c);

    repaint (promptBounds.expanded (30));
}

void HeaderComponent::applyColours()
{
    const auto c = modeColour();

    presetLabel.setColour (juce::Label::textColourId, HarmoniaPalette::textMuted);

    promptEditor.setColour (juce::TextEditor::backgroundColourId,     juce::Colours::transparentBlack);
    promptEditor.setColour (juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
    promptEditor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    promptEditor.setColour (juce::TextEditor::shadowColourId,         juce::Colours::transparentBlack);
    promptEditor.setColour (juce::CaretComponent::caretColourId,      c);
    promptEditor.setColour (juce::TextEditor::highlightColourId,      c.withAlpha (0.30f));

    actionButton.setTint (c);
    logoButton.setTint (c);
    randomButton.setTint (c);
    updateModeTexts();
}

void HeaderComponent::updateModeTexts()
{
    const bool refine = (mode == Mode::Refine);

    // Placeholder (textes dans Strings::Placeholders)
    if (refine)
        promptEditor.setHint (Strings::Placeholders::Refine,
                              HarmoniaPalette::accent,   // pas de transparence : 4.2:1 en violet sinon
                              true);
    else
        promptEditor.setHint (Strings::Placeholders::Prompt,
                              HarmoniaPalette::textMuted.brighter (0.25f),
                              false);

    actionButton.setButtonText (refine ? Strings::Buttons::Refine
                                       : Strings::Buttons::Generate);

    logoButton.setTooltip (refine ? "Switch to Generate mode"
                                  : "Switch to Refine mode");

    // Refine : police monospace (look terminal) / Generate : police normale
    promptEditor.applyFontToAllText (PromptFont::make (refine));
    promptEditor.repaint();
}

//==============================================================================
// Modèles IA
//==============================================================================
void HeaderComponent::setModels (const AIModelList& newModels)
{
    // On lit le choix de l'utilisateur AVANT de remplacer la liste
    const auto* current = getSelectedModel();
    const juce::String keepId = current != nullptr ? current->id : juce::String();

    models = newModels;
    rebuildModelPicker (keepId);

    // Les noms des modèles de l'historique viennent de cette liste : on les remet à jour
    setHistory (historyEntries);
}

void HeaderComponent::rebuildModelPicker (const juce::String& keepId)
{
    modelPicker.clearItems();

    if (session.isGuest)
    {
        modelPicker.setPlaceholder ("Harmonia AI");
        modelPicker.setInteractive (false);
        modelPicker.setTooltip ("Sign in to choose an AI model");
        return;
    }

    if (models.empty())
    {
        // Liste pas encore chargée ou échec réseau : "latest" marche quand même côté serveur
        modelPicker.setPlaceholder ("Latest model");
        modelPicker.setInteractive (false);
        modelPicker.setTooltip ("Using the latest AI model");
        return;
    }

    int sel = -1;

    for (size_t i = 0; i < models.size(); ++i)
    {
        modelPicker.addItem (models[i].name, (int) i + 1);

        if (keepId.isNotEmpty() && models[i].id == keepId)
            sel = (int) i;
    }

    // Pas de choix précédent : on prend le dernier déployé
    if (sel < 0)
        for (size_t i = 0; i < models.size(); ++i)
            if (models[i].isLatest)
            {
                sel = (int) i;
                break;
            }

    if (sel < 0)
        sel = 0;

    modelPicker.setSelectedId (sel + 1);
    modelPicker.setInteractive (true);
    modelPicker.setTooltip ("Choose the AI model");
}

const AIModelData* HeaderComponent::getSelectedModel() const
{
    if (session.isGuest)
        return nullptr;

    const int idx = modelPicker.getSelectedId() - 1;

    return juce::isPositiveAndBelow (idx, (int) models.size()) ? &models[(size_t) idx]
                                                               : nullptr;
}

juce::String HeaderComponent::getSelectedModelName() const
{
    const auto* m = getSelectedModel();
    return m != nullptr ? m->name : juce::String();
}

juce::String HeaderComponent::getSelectedBackendName() const
{
    const auto* m = getSelectedModel();

    if (m == nullptr)
        return "latest";

    // Le dernier déployé -> "latest" : l'app suit les nouveaux déploiements toute seule
    return m->isLatest ? "latest" : m->id;
}

//==============================================================================
void HeaderComponent::paintPromptBar (juce::Graphics& g)
{
    auto b = promptBounds.toFloat();
    const auto col = modeColour();
    const float m = modeAnim;          // 0 = Generate, 1 = Refine
    const float f = focusAnim;         // 1 = en cours de saisie

    // Generate = pilule, Refine = quasi carré
    const float radius = juce::jmap (m, b.getHeight() * 0.5f, 3.0f);

    juce::Path shape;
    shape.addRoundedRectangle (b, radius);

    // halo : gros en Generate (et encore plus pendant la saisie), presque éteint en Refine
    juce::DropShadow (col.withAlpha ((0.24f + 0.18f * f) * (1.0f - 0.75f * m)), 14, { 0, 0 })
        .drawForPath (g, shape);

    // fond (plus sombre et plat en Refine)
    juce::ColourGradient fill (HarmoniaPalette::panel.darker (0.55f + 0.15f * m), 0.0f, b.getY(),
                               HarmoniaPalette::panel.darker (0.25f + 0.25f * m), 0.0f, b.getBottom(),
                               false);
    g.setGradientFill (fill);
    g.fillPath (shape);

    g.setColour (col.withAlpha (0.05f + 0.05f * m + 0.03f * f));
    g.fillPath (shape);

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);

        if (m < 0.98f)
        {
            // Generate : lueur derrière le logo
            const float lx = b.getX() + b.getHeight() * 0.5f;
            juce::ColourGradient aura (col.withAlpha ((0.16f + 0.08f * f) * (1.0f - m)), lx, b.getCentreY(),
                                       col.withAlpha (0.0f), lx + 130.0f, b.getCentreY(),
                                       true);
            g.setGradientFill (aura);
            g.fillRect (b);

            // Generate : reflet doux sur la moitié haute
            juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.07f * (1.0f - m)), 0.0f, b.getY(),
                                        juce::Colours::white.withAlpha (0.0f),               0.0f, b.getCentreY(),
                                        false);
            g.setGradientFill (gloss);
            g.fillRect (b);

            // Generate : fin liseré lumineux le long du bord haut
            g.setColour (juce::Colours::white.withAlpha (0.10f * (1.0f - m)));
            g.fillRect (b.getX() + radius * 0.6f, b.getY() + 1.0f, b.getWidth() - radius * 1.2f, 1.0f);

            // Generate : mini égaliseur qui ondule, à droite du texte
            // (s'efface en fondu pendant la saisie)
            if (waveAnim > 0.01f)
            {
                const auto eb = promptEditor.getBounds().toFloat();
                const float now = (float) (juce::Time::getMillisecondCounterHiRes() / 1000.0);

                constexpr int   nBars = 10;
                constexpr float step  = 5.0f;
                const float x0   = eb.getRight() - nBars * step - 6.0f;
                const float maxH = b.getHeight() * 0.5f;

                g.setColour (col.withAlpha (0.28f * (1.0f - m) * waveAnim));

                for (int i = 0; i < nBars; ++i)
                {
                    const float v1 = 0.5f + 0.5f * std::sin (now * 4.4f + (float) i * 0.55f);
                    const float v2 = 0.5f + 0.5f * std::sin (now * 7.5f + (float) i * 1.30f);
                    const float h  = 3.0f + (maxH - 3.0f) * 0.55f * (0.6f * v1 + 0.4f * v2);

                    g.fillRoundedRectangle (x0 + (float) i * step, b.getCentreY() - h * 0.5f, 2.0f, h, 1.0f);
                }
            }
        }

        // Refine : lignes de scan + faisceau qui balaie la barre
        if (m > 0.02f)
        {
            g.setColour (col.withAlpha (0.10f * m));

            for (float y = b.getY() + 3.0f; y < b.getBottom(); y += 4.0f)
                g.fillRect (b.getX(), y, b.getWidth(), 1.0f);

            const double t = std::fmod (juce::Time::getMillisecondCounterHiRes() / 2600.0, 1.0);
            const float x = b.getX() - 60.0f + (float) t * (b.getWidth() + 120.0f);

            juce::ColourGradient beam (col.withAlpha (0.0f), x - 50.0f, 0.0f,
                                       col.withAlpha (0.0f), x + 50.0f, 0.0f,
                                       false);
            beam.addColour (0.5, col.withAlpha (0.22f * m));
            g.setGradientFill (beam);
            g.fillRect (b);
        }
    }

    // bordure Generate : dégradé accent -> accent éclairci, plus vive pendant la saisie
    if (m < 0.98f)
    {
        juce::ColourGradient edge (col.withAlpha ((0.85f + 0.15f * f) * (1.0f - m)), b.getX(), 0.0f,
                                   col.brighter (0.35f).withAlpha ((0.30f + 0.40f * f) * (1.0f - m)), b.getRight(), 0.0f,
                                   false);
        g.setGradientFill (edge);
        g.strokePath (shape, juce::PathStrokeType (1.4f));
    }

    // bordure Refine : pointillée
    if (m > 0.02f)
    {
        juce::Path dashed;
        const float dashes[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, shape, dashes, 2);

        g.setColour (col.withAlpha ((0.70f + 0.25f * f) * m));
        g.fillPath (dashed);
    }

    // séparateur logo | input
    g.setColour (col.withAlpha (0.25f));
    g.fillRect (juce::Rectangle<float> ((float) logoButton.getRight() + 7.0f,
                                        b.getY() + 12.0f,
                                        1.0f,
                                        b.getHeight() - 24.0f));
}

void HeaderComponent::paint (juce::Graphics& g)
{
    auto header = getLocalBounds();

    juce::ColourGradient hbg (HarmoniaPalette::panelTop, 0.0f, 0.0f,
                              HarmoniaPalette::panel,    0.0f, (float) header.getHeight(),
                              false);
    g.setGradientFill (hbg);
    g.fillRect (header);

    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.fillRect (header.getX(), header.getY() + 1, header.getWidth(), 1);

    g.setColour (HarmoniaPalette::border);
    g.fillRect (header.getX(), header.getBottom() - 2, header.getWidth(), 1);

    g.setColour (modeColour().withAlpha (0.40f));
    g.fillRect (header.getX(), header.getBottom() - 1, header.getWidth(), 1);

    // capsule Load | Export
    {
        // même géométrie que ModelPicker::paint (reduced 1 px) => même hauteur visible
        auto r = fileGroupBounds.toFloat().reduced (1.0f);

        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (r, 10.0f);

        g.setColour (HarmoniaPalette::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

        g.fillRect (juce::Rectangle<float> (r.getCentreX() - 0.5f, r.getY() + 8.0f,
                                            1.0f, r.getHeight() - 16.0f));
    }

    paintPromptBar (g);
}

void HeaderComponent::setPresetName (const juce::String& name)
{
    presetLabel.setText (name.toUpperCase(), juce::dontSendNotification);

    // nom proposé à l'enregistrement : rien tant qu'aucun preset n'est chargé
    const bool unset = name.trim().isEmpty()
                    || name.trim().equalsIgnoreCase (Strings::Labels::UnsetPreset);
    historyPicker.setDefaultSaveName (unset ? juce::String() : name.trim());
}

void HeaderComponent::setUpdateAvailable (const juce::String& version, const juce::String& current, bool mandatory)
{
    updateBadge.show (version, current, mandatory);
    resized();   // largeur selon le texte
}

void HeaderComponent::clearUpdate()
{
    updateBadge.hide();
}

void HeaderComponent::resized()
{
    auto row = getLocalBounds().reduced (16, 16);
    const int cy = row.getCentreY();

    // ---------- GAUCHE : maison + pseudo, puis couleurs dessous ----------
    const int homeSize   = 30;
    const int topY       = 6;
    const int titleNudge = 1;
    const int homeGap    = 4;     // pseudo collé à la maison
    const int leftZoneW  = 120;   // largeur FIXE de la zone gauche, quel que soit le pseudo

    homeButton.setBounds (row.getX(), topY, homeSize, homeSize);

    const int titleX    = homeButton.getRight() + homeGap;
    const int titleMaxW = row.getX() + leftZoneW - titleX;
    const int textW     = titleLabel.getFont().getStringWidth (titleLabel.getText()) + 4;

    titleLabel.setBounds (titleX, topY + titleNudge, juce::jmin (titleMaxW, textW), homeSize);

    paletteSelector.setBounds (row.getX(), homeButton.getBottom() + 6, 118, 24);

    // Ne dépend plus du pseudo : le reste du layout ne bouge plus
    const int leftEdge = row.getX() + leftZoneW;

    // ---------- Même axe pour la barre et les boutons ----------
    const int rowH  = 34;
    const int barCy = cy - 6;      // <- descends/monte la barre ET les boutons ici

    // Barre de prompt : 392 px max, toujours centrée dans la fenêtre
    const int barH = 42, labelH = 14, gap = 4;
    const int barMaxHalf = 196;
    const int top = barCy - barH / 2;
    const int cx  = getWidth() / 2;

    // Droite : [barre] aléatoire, modèle, import | export (serrés)
    const int fileW = 56, fileGap = 8;
    const int randomW = 24, randomGap = 6;
    const int pickerGap = 8, pickerMinW = 104, pickerMaxW = 140;

    // Gauche : capsule historique / enregistrés, avec un peu d'air avant la barre
    const int historyMinW = 64, historyMaxW = 68, historyGap = 16, leftGap = 4;

    fileGroupBounds = { row.getRight() - fileW, barCy - rowH / 2, fileW, rowH };
    loadButton.setBounds (fileGroupBounds.withWidth (fileW / 2));
    saveButton.setBounds (fileGroupBounds.withTrimmedLeft (fileW / 2));

    const int halfLeft  = cx - (leftEdge + leftGap + historyMinW + historyGap);
    const int halfRight = fileGroupBounds.getX() - fileGap - pickerMinW - pickerGap
                          - randomW - randomGap - cx;
    const int half      = juce::jmin (halfLeft, halfRight, barMaxHalf);

    if (half >= 170)   // barre >= 340 px
    {
        // Barre parfaitement centrée ; la place qui reste va aux capsules autour
        promptBounds = { cx - half, top, half * 2, barH };

        const int histRight = promptBounds.getX() - historyGap;
        const int histW     = juce::jlimit (historyMinW, historyMaxW,
                                            histRight - (leftEdge + leftGap));

        historyPicker.setBounds (histRight - histW, barCy - rowH / 2, histW, rowH);

        randomButton.setBounds (promptBounds.getRight() + randomGap,
                                barCy - randomW / 2, randomW, randomW);

        const int modelX = randomButton.getRight() + pickerGap;
        const int modelW = juce::jlimit (pickerMinW, pickerMaxW,
                                         fileGroupBounds.getX() - fileGap - modelX);

        modelPicker.setBounds (modelX, barCy - rowH / 2, modelW, rowH);
    }
    else
    {
        // Fenêtre étroite : capsules à leur place, la barre prend ce qui reste entre les deux
        modelPicker.setBounds (fileGroupBounds.getX() - fileGap - pickerMaxW,
                               barCy - rowH / 2, pickerMaxW, rowH);

        historyPicker.setBounds (leftEdge + leftGap, barCy - rowH / 2, historyMaxW, rowH);

        randomButton.setBounds (modelPicker.getX() - pickerGap - randomW,
                                barCy - randomW / 2, randomW, randomW);

        const int barX = historyPicker.getRight() + historyGap;
        promptBounds = { barX, top,
                         juce::jmax (0, randomButton.getX() - randomGap - barX), barH };
    }

    // pastille de mise à jour : sous import / export, calée à droite
    {
        const int w = updateBadge.getIdealWidth();
        updateBadge.setBounds (fileGroupBounds.getRight() - w, fileGroupBounds.getBottom() + 6, w, 22);
    }

    // nom du preset : du bord gauche du logo au bord droit du bouton GENERATE
    presetLabel.setBounds (promptBounds.getX() + 6, promptBounds.getBottom() + gap,
                           promptBounds.getWidth() - 12, labelH);

    auto bar = promptBounds.reduced (6, 5);

    logoButton.setBounds (bar.removeFromLeft (bar.getHeight()));
    bar.removeFromLeft (14);

    actionButton.setBounds (bar.removeFromRight (100).withSizeKeepingCentre (100, 30));
    bar.removeFromRight (10);

    promptEditor.setBounds (bar);
}