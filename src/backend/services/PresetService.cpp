#include "PresetService.h"

#include "../core/BackendLogger.h"
#include "../core/JsonUtil.h"
#include "../net/ApiError.h"
#include "../net/HttpClient.h"
#include "../storage/PresetMapper.h"
#include "../storage/SessionStore.h"

PresetService::PresetService (HttpClient& h, SessionStore& s, BackendLogger& l)
    : http (h), store (s), logger (l)
{
}

juce::String PresetService::token()
{
    const auto session = store.load();

    if (! session.has_value() || session->isGuest)
        return {};

    return session->accessToken;
}

namespace
{
    // Message affichable pour un échec (le code backend reste dans `code` pour la logique)
    template <typename Result>
    Result failure (const HttpResponse& response)
    {
        Result r;
        r.networkError = response.networkError;

        const auto err = parseApiError (response);
        r.errorCode    = err.code;
        r.errorMessage = err.message;
        return r;
    }
}

PresetListResult PresetService::fetchLibrary()
{
    const auto t = token();
    if (t.isEmpty())
        return {};

    const auto response = http.get ("/library", HttpOptions (HttpTimeouts::Profile).withToken (t));
    logger.info ("GET /library : " + response.describe());

    if (! response.isSuccess())
        return failure<PresetListResult> (response);

    const auto body = JsonUtil::parseObject (response.body);
    if (! body.has_value())
        return {};

    PresetListResult r;
    r.success = true;
    r.presets = PresetMapper::readLibrary (*body);
    return r;
}

PresetListResult PresetService::fetchSharedWithMe()
{
    const auto t = token();
    if (t.isEmpty())
        return {};

    const auto response = http.get ("/presets/shared-with-me?page=1&page_size=50",
                                    HttpOptions (HttpTimeouts::Profile).withToken (t));
    logger.info ("GET /presets/shared-with-me : " + response.describe());

    if (! response.isSuccess())
        return failure<PresetListResult> (response);

    const auto body = JsonUtil::parseObject (response.body);
    if (! body.has_value())
        return {};

    PresetListResult r;
    r.success = true;
    r.presets = PresetMapper::readPage (*body);
    return r;
}

PresetResult PresetService::fetchPreset (int presetId)
{
    const auto t = token();
    if (t.isEmpty() || presetId <= 0)
        return {};

    const auto path = "/presets/" + juce::String (presetId);
    const auto response = http.get (path, HttpOptions (HttpTimeouts::Profile).withToken (t));
    logger.info ("GET " + path + " : " + response.describe());

    if (! response.isSuccess())
        return failure<PresetResult> (response);

    const auto body = JsonUtil::parseObject (response.body);
    if (! body.has_value())
        return {};

    PresetResult r;
    r.success = true;
    r.preset = PresetMapper::readPreset (*body);
    return r;
}

PresetResult PresetService::savePreset (const juce::String& name,
                                        const std::map<juce::String, float>& parameters,
                                        const juce::String& modelId,
                                        const juce::String& modelName)
{
    const auto t = token();
    if (t.isEmpty())
        return {};

    const auto body = PresetMapper::toCreateBody (name, parameters, modelId, modelName).dump();
    const auto response = http.post ("/presets", body, HttpOptions (HttpTimeouts::Profile).withToken (t));
    logger.info ("POST /presets : " + response.describe());

    if (! response.isSuccess())
        return failure<PresetResult> (response);

    const auto json = JsonUtil::parseObject (response.body);
    if (! json.has_value())
        return {};

    PresetResult r;
    r.success = true;
    r.preset = PresetMapper::readPreset (*json);
    return r;
}

bool PresetService::removePreset (const SavedPreset& preset)
{
    const auto t = token();
    if (t.isEmpty() || preset.id <= 0)
        return false;

    const auto path = (preset.isOwner ? "/presets/" : "/library/") + juce::String (preset.id);
    const auto response = http.del (path, HttpOptions (HttpTimeouts::Profile).withToken (t));
    logger.info ("DELETE " + path + " : " + response.describe());

    // 404 = déjà supprimé ailleurs (sur le site par exemple) : l'état voulu est atteint
    return response.isSuccess() || response.statusCode == 404;
}
