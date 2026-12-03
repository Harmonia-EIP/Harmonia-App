#pragma once

#include "../BackendTypes.h"
#include "../core/JsonUtil.h"
#include "HistoryMapper.h"

#include <nlohmann/json.hpp>

/** JSON des routes /presets et /library -> SavedPreset. */
namespace PresetMapper
{
    // PresetSummarySchema / PresetDetailSchema (les paramètres ne sont que dans le détail)
    inline SavedPreset readPreset (const nlohmann::json& p)
    {
        auto str = [&p] (const char* key) { return JsonUtil::toJuce (JsonUtil::getString (p, key)); };

        SavedPreset s;
        s.id        = JsonUtil::getInt (p, "id");
        s.name      = str ("name");
        s.status    = str ("status");
        s.modelId   = str ("model_id");
        s.modelName = str ("model_name");
        s.createdAt = str ("created_at");
        s.isOwner   = JsonUtil::getBool (p, "is_owner", false);

        const auto author = p.find ("author");
        if (author != p.end() && author->is_object())
        {
            s.authorId = JsonUtil::getInt (*author, "id");
            s.author   = JsonUtil::toJuce (JsonUtil::getString (*author, "username"));
        }

        if (p.contains ("parameters"))
            s.parameters = HistoryMapper::readParameters (p["parameters"]);

        return s;
    }

    // GET /library : { count, limit, items: [ { added_at, preset: {...} } ] }
    inline std::vector<SavedPreset> readLibrary (const nlohmann::json& body)
    {
        std::vector<SavedPreset> out;

        const auto items = body.find ("items");
        if (items == body.end() || ! items->is_array())
            return out;

        for (const auto& item : *items)
        {
            if (! item.is_object())
                continue;

            const auto preset = item.find ("preset");
            if (preset == item.end() || ! preset->is_object())
                continue;

            auto s = readPreset (*preset);
            const auto added = JsonUtil::toJuce (JsonUtil::getString (item, "added_at"));
            if (added.isNotEmpty())
                s.createdAt = added;   // la liste est triée par date d'ajout

            out.push_back (std::move (s));
        }

        return out;
    }

    // Page de résumés : { items: [ {...} ], total, page, page_size }
    inline std::vector<SavedPreset> readPage (const nlohmann::json& body)
    {
        std::vector<SavedPreset> out;

        const auto items = body.find ("items");
        if (items == body.end() || ! items->is_array())
            return out;

        for (const auto& item : *items)
            if (item.is_object())
                out.push_back (readPreset (item));

        return out;
    }

    // Modèle IA envoyé seulement s'il est connu (preset fait à la main : rien)
    inline nlohmann::json toCreateBody (const juce::String& name,
                                        const std::map<juce::String, float>& parameters,
                                        const juce::String& modelId = {},
                                        const juce::String& modelName = {})
    {
        nlohmann::json params = nlohmann::json::object();

        for (const auto& [id, value] : parameters)
            params[id.toStdString()] = value;

        nlohmann::json body = { { "name", name.toStdString() }, { "parameters", params } };

        if (modelId.trim().isNotEmpty())
            body["model_id"] = modelId.trim().substring (0, 100).toStdString();
        if (modelName.trim().isNotEmpty())
            body["model_name"] = modelName.trim().substring (0, 200).toStdString();

        return body;
    }
}
