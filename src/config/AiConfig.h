#pragma once

#include <juce_core/juce_core.h>
#include <vector>

// Un modèle IA tel que renvoyé par GET /ai/models.
struct AIModelData
{
    juce::String id;                   // envoyé au backend dans "model_name" (ex: "charter_v1")
    juce::String name;                 // affiché dans l'UI
    bool         isLatest = false;     // true = dernier modèle déployé
    juce::String version  = "unknown";
    juce::String hash     = "unknown";
};

using AIModelList = std::vector<AIModelData>;

namespace AiConfig
{
    /** Longueur minimale d'un prompt (espaces autour ignorés) : "a" ou "ok" ne décrivent pas un son. */
    inline constexpr int minPromptLength = 3;

    /** Longueur maximale, la même que le backend (PROMPT_MAX_LENGTH, schemas/common.py). */
    inline constexpr int maxPromptLength = 500;

    inline bool isPromptLongEnough (const juce::String& prompt)
    {
        return prompt.trim().length() >= minPromptLength;
    }
}