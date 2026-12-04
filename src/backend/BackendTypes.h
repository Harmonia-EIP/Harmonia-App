/**
 * @file BackendTypes.h
 * @brief Defines backend-related data structures.
 *
 * This file contains all shared backend structures used
 * across the application.
 *
 * Included structures:
 * - UserSession
 * - AuthResult
 * - UserProfile
 * - ProfileResult
 * - AiResult
 */
#pragma once

#include <nlohmann/json.hpp>
#include "../config/String.h"
#include "../config/AppConfig.h"
#include <juce_core/juce_core.h>
#include <optional>

struct UserSession
{
    bool isGuest = true;

    int userId = 0;

    juce::String pseudo;
    juce::String email;
    juce::String avatarUrl;             // affiché sur le site seulement (le plugin garde le logo)
    juce::String accessToken;
    juce::Time   expiresAt;

    juce::StringArray paletteColours;   // 3 hex "#RRGGBB", vide = pas encore reçu du backend
    int paletteSlot = 0;                // 0..2 côté front (backend : last_color_id 1..3)

    // Info-bulles du compte (backend : tooltip_mode), choisies sur le site :
    // "all", "audio", "header" ou "none". Voir Tooltips::fromApi.
    juce::String tooltipMode { "all" };
};

struct HistoryEntry
{
    int id = 0;
    juce::String name, type, createdAt, lastUsedAt;
    juce::String modelId, modelName;     // modèle IA demandé ("latest", "charter_v1"...), vide si inconnu
    std::map<juce::String, float> parameters;
    juce::String prompt;                 // prompt d'origine ; vide si le serveur ne l'envoie pas
};

// Preset de « My presets » (GET /library, la même liste que sur le site) ou partagé avec
// moi (GET /presets/shared-with-me). Les paramètres manquent dans les résumés (partagés) :
// on les demande avec GET /presets/{id} au moment de charger.
struct SavedPreset
{
    int id = 0;
    juce::String name, createdAt;        // createdAt : ISO 8601 UTC (date d'ajout à ma liste)
    juce::String status;                 // "private" / "shared" / "published"
    bool isOwner = true;                 // false : preset de quelqu'un d'autre, ajouté à ma liste
    int  authorId = 0;
    juce::String author;                 // pseudo de l'auteur
    juce::String prompt;
    juce::String modelId, modelName;     // modèle IA qui a fait ce son ; vide si inconnu
    std::map<juce::String, float> parameters;   // id -> valeur normalisée [0..1]
};

struct PresetListResult
{
    bool success = false;
    bool networkError = false;
    juce::String errorCode, errorMessage;
    std::vector<SavedPreset> presets;
};

struct PresetResult
{
    bool success = false;
    bool networkError = false;
    juce::String errorCode, errorMessage;   // errorCode : "LIBRARY_FULL"...
    SavedPreset preset;
};

struct ProfileSnapshot
{
    UserSession session;                 // palette incluse
    std::vector<HistoryEntry> history;   // en mémoire seulement, jamais sur disque
};

struct AuthResult
{
    bool success = false;
    UserSession session;
    juce::String errorMessage;
};

struct UserProfile
{
    int         id = 0;
    std::string username;
    std::string email;
    std::string firstName;
    std::string lastName;
    std::string avatarUrl;
    std::string createdAt;
    std::string role;
    bool        isActive = true;

    juce::StringArray paletteColours;   // 3 hex "#RRGGBB"
    int paletteSlot = 0;                // 0..2
};

struct ProfileResult
{
    bool success = false;
    std::string errorMessage;
    UserProfile profile;

    static ProfileResult ok(const UserProfile& profile)
    {
        return { true, "", profile };
    }

    static ProfileResult error(const std::string& message)
    {
        return { false, message, {} };
    }
};

struct AiResult
{
    enum class Error
    {
        None,
        EmptyPrompt,
        NoSession,
        SessionExpired,
        Network,
        HttpError,
        EmptyResponse,
        Unknown
    };

    bool success = false;
    juce::String json;
    juce::String errorMessage;
    Error error = Error::Unknown;
    std::optional<HistoryEntry> historyEntry;

    static inline AiResult ok(const juce::String& json)
    {
        return AiResult{
            true,
            json,
            {},
            Error::None
        };
    }

    static inline AiResult failure(Error e, const juce::String& message)
    {
        return AiResult{
            false,
            {},
            message,
            e
        };
    }
};