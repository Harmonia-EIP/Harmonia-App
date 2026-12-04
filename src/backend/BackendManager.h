/**
 * @file BackendManager.h
 * @brief Façade du backend : point d'entrée unique pour l'UI.
 *
 * Tout le travail est délégué à :
 *   - AuthService     login / signup / logout
 *   - ProfileService  profil, sync de session, palette
 *   - AiService       liste des modèles, génération / affinage de presets
 * qui utilisent HttpClient (réseau), SessionStore (fichier de session) et
 * BackendLogger (logs), et ne connaissent jamais BackendManager.
 */

#pragma once

#include <juce_core/juce_core.h>

#include <memory>
#include <optional>

#include "BackendTypes.h"
#include "core/BackendLogger.h"
#include "net/HttpClient.h"
#include "storage/SessionStore.h"

// Nécessaire ici : AiModelsResult (retour de fetchModels) est défini dans AiService.h.
// Astuce : si tu veux garder AiService opaque, déplace AiModelsResult dans BackendTypes.h
// et remets une simple forward declaration de AiService.
#include "services/AiService.h"

// Shim de compatibilité (voir le fichier) : l'ancien BackendManager.h incluait les managers.
#include "BackendAuthManager.h"

class AuthService;
class ProfileService;
class PresetService;

/**
 * Toujours créé par std::make_shared (voir HarmoniaAudioProcessor) : un thread de fond
 * garde une copie (shared_from_this()) et le backend vit jusqu'à la fin de la requête,
 * même si la fenêtre se ferme, qu'on se déconnecte ou que le plugin est retiré entre-temps.
 * Ne jamais capturer `this` (un composant) ni une référence au backend dans un thread.
 */
class BackendManager : public std::enable_shared_from_this<BackendManager>
{
public:
    BackendManager();
    ~BackendManager();

    BackendManager (const BackendManager&) = delete;
    BackendManager& operator= (const BackendManager&) = delete;

    // =========================================================
    // AUTHENTIFICATION
    // =========================================================

    /** Login. En cas de succès, la session est sauvegardée et la resync du profil part en arrière-plan. */
    AuthResult loginUser (const juce::String& usernameOrEmail,
                          const juce::String& password);

    /** Création de compte. Même comportement que loginUser en cas de succès. */
    AuthResult signupUser (const juce::String& username,
                           const juce::String& firstname,
                           const juce::String& lastname,
                           const juce::String& email,
                           const juce::String& password);

    std::optional<UserSession> loadSession();
    void saveSession (const UserSession& session);

    /** Supprime la session locale. Appeler flushPaletteIfPending() AVANT. */
    void clearSession();

    // =========================================================
    // IA
    // =========================================================

    /** GET /ai/models : liste des modèles disponibles. Bloquant, ne pas appeler depuis le thread UI. */
    AiModelsResult fetchAiModels();

    /** Retourne le JSON brut (format charter), à passer au PresetLoader. Invités refusés.
        backendName : id du modèle ("charter_v1", ...) ou "latest". */
    AiResult generatePreset (const juce::String& prompt,
                             const juce::String& backendName);

    AiResult refinePreset (const juce::String& prompt,
                           const juce::String& currentJson,
                           const juce::StringArray& lockedParamIds,
                           const juce::String& backendName);

    // =========================================================
    // PROFIL
    // =========================================================

    ProfileResult getProfile();

    /** Resync de la session depuis GET /profile/me, sur un thread de fond. */
    /** onFailed (optionnel, thread de fond) : profil non chargé ; true = serveur injoignable. */
    void syncProfileParamsInBackground (const UserSession& session, std::function<void (ProfileSnapshot)> onDone,
                                        std::function<void (bool networkError)> onFailed = {});

    /** Palette, bloquant. Refuse invités et palettes invalides. */
    ProfileResult updatePalette (const juce::StringArray& colours, int slot);

    /** Palette, en arrière-plan (debounce 2,5 s, ignore les PUT inutiles, invités ignorés). */
    void updatePaletteAsync (const juce::StringArray& colours, int slot);

    /** Envoie le changement de palette en attente, sans bloquer. */
    void flushPaletteIfPending();

    /** Définit l'état "connu du serveur" (palette de la session, vide pour un invité). */
    void resetPaletteSyncState (const juce::StringArray& colours, int slot);

    bool deleteHistoryEntry (int entryId);

    // =========================================================
    // PRESETS (« My presets », liste commune avec le site) — bloquant, thread de fond
    // =========================================================

    PresetListResult fetchLibrary();
    PresetListResult fetchSharedWithMe();
    PresetResult     fetchPreset (int presetId);
    PresetResult     savePreset (const juce::String& name, const std::map<juce::String, float>& parameters,
                                 const juce::String& modelId = {}, const juce::String& modelName = {});
    bool             removePreset (const SavedPreset& preset);

    bool clearHistory();
    bool touchHistoryEntry (int entryId);

    // =========================================================
    // CONFIGURATION / LOGS
    // (détails internes : à retirer de l'API publique une fois que l'UI ne les utilise plus)
    // =========================================================

    const juce::String& getApiUrl() const;
    const juce::File&   getSessionFile() const;
    const juce::File&   getLogFile() const;

    void writeLog (const juce::String& message) const;

private:
    // L'ordre de déclaration compte : les membres sont détruits en sens inverse,
    // donc les services (en dernier) disparaissent avant ce qu'ils utilisent.
    juce::SharedResourcePointer<BackendLogger> logger;
    juce::SharedResourcePointer<SessionStore>  sessionStore;
    HttpClient                                 http;

    std::unique_ptr<AuthService>    authService;
    std::unique_ptr<ProfileService> profileService;
    std::unique_ptr<AiService>      aiService;
    std::unique_ptr<PresetService>  presetService;
};