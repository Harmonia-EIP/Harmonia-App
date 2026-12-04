#pragma once

#include <juce_core/juce_core.h>

#include "../BackendTypes.h"

class HttpClient;
class SessionStore;
class BackendLogger;

/**
 * Presets enregistrés, la même liste que « My presets » sur le site.
 *
 * Endpoints :
 *   GET    /library                  ma liste (mes presets + ceux ajoutés), avec paramètres
 *   POST   /presets                  « Save » du plugin : crée un preset Private et l'ajoute à la liste
 *   DELETE /presets/{id}             supprime MON preset partout
 *   DELETE /library/{id}             retire le preset de quelqu'un d'autre de ma liste
 *   GET    /presets/shared-with-me   presets que mes amis partagent avec moi (sans paramètres)
 *   GET    /presets/{id}             détail (avec paramètres), pour charger un preset partagé
 *
 * Tout est bloquant : à appeler depuis un thread de fond. Invités refusés.
 */
class PresetService
{
public:
    PresetService (HttpClient& http, SessionStore& store, BackendLogger& logger);

    PresetListResult fetchLibrary();
    PresetListResult fetchSharedWithMe();
    PresetResult     fetchPreset (int presetId);

    PresetResult savePreset (const juce::String& name, const std::map<juce::String, float>& parameters,
                            const juce::String& modelId = {}, const juce::String& modelName = {});

    /** Mon preset : DELETE /presets/{id} ; celui d'un autre : DELETE /library/{id}. */
    bool removePreset (const SavedPreset& preset);

private:
    juce::String token();

    HttpClient&    http;
    SessionStore&  store;
    BackendLogger& logger;
};
