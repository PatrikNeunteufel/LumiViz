/**
 ****************************************************************************************
 * @file   ShadertoyImport.hpp
 * @brief  URL/ID import through the official Shadertoy API (strand S, S3)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The network-free and GL-free half of the import (plan §S3): extract the ID from a URL or
 * raw input, build the API request URL, translate the JSON response into
 * ShadertoyParams — fully unit-testable; the actual GET is done by the panel
 * (Qt Network, ONLY at the press of a button, no auto-fetch).
 *
 * API: `https://www.shadertoy.com/api/v1/shaders/<ID>?key=<AppKey>` returns
 * `{Shader:{info:{name,username,...}, renderpass:[{type,code,inputs,...}]}}`
 * or `{Error:"..."}`. The API only sees shaders with the visibility
 * "public+api" — the fallback is still pasting the code (limit given in the report).
 *
 * Stage 1 limits (report, no hard fail): only the image pass is
 * taken over (a `common` pass is put in front — by definition it is
 * part of all passes); Buffer A–D/Sound = S4; texture/video/cubemap/
 * keyboard inputs ⇒ placeholder message (the iChannel stays black). A
 * music/musicstream input is mapped to our audio iChannel.
 *
 * License caveat (decision plan §S3): the Shadertoy default is CC BY-NC-SA —
 * the metadata (name/author/URL/license) travels in the node, the content stays
 * local (VisualsPresets external), nothing of it goes into the repo.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <array>
#include <vector>

namespace lumi::shadertoy {

/**
 * @brief Extract the shader ID from a Shadertoy URL or raw input
 *
 * Accepts `https://www.shadertoy.com/view/<ID>` (with/without scheme/www,
 * query/fragment do not matter) or the bare ID (alphanumeric, ≥5 characters).
 * Empty string = not detectable.
 */
[[nodiscard]] inline QString extractShaderId(const QString& urlOrId)
{
    const QString s = urlOrId.trimmed();
    static const QRegularExpression kView(
        QStringLiteral("shadertoy\\.com/view/([A-Za-z0-9]+)"));
    if (const auto m = kView.match(s); m.hasMatch()) return m.captured(1);
    static const QRegularExpression kBare(QStringLiteral("^[A-Za-z0-9]{5,12}$"));
    if (kBare.match(s).hasMatch()) return s;
    return {};
}

/// API request URL (the key comes from the local settings — NEVER into the preset)
[[nodiscard]] inline QUrl apiRequestUrl(const QString& shaderId, const QString& apiKey)
{
    QUrl url(QStringLiteral("https://www.shadertoy.com/api/v1/shaders/") + shaderId);
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("key"), apiKey);
    url.setQuery(q);
    return url;
}

/**
 * @brief Query URL of the browser (browser panel, S3): search + sorting
 *
 * `sort` ∈ popular|newest|hot|love (API contract); an empty search text lists
 * the top results of the sorting. Here too: only "public+api".
 */
[[nodiscard]] inline QUrl queryRequestUrl(const QString& searchText, const QString& sort,
                                          const QString& apiKey, int maxResults = 24)
{
    QString path = QStringLiteral("https://www.shadertoy.com/api/v1/shaders/query");
    const QString text = searchText.trimmed();
    if (!text.isEmpty())
        path += QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(text));
    QUrl url(path);
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("sort"), sort);
    q.addQueryItem(QStringLiteral("from"), QStringLiteral("0"));
    q.addQueryItem(QStringLiteral("num"), QString::number(maxResults));
    q.addQueryItem(QStringLiteral("key"), apiKey);
    url.setQuery(q);
    return url;
}

/// Official preview image of a shader (no API key needed)
[[nodiscard]] inline QUrl thumbnailUrl(const QString& shaderId)
{
    return QUrl(QStringLiteral("https://www.shadertoy.com/media/shaders/") + shaderId +
                QStringLiteral(".jpg"));
}

/// Result of the browser search: shader IDs in sorting order
struct QueryResult
{
    bool ok = false;
    int total = 0;       ///< Total matches according to the API ("Shaders")
    QStringList ids;     ///< the page delivered (from/num)
    QString error;
};

/// Parse the response of the query API: `{"Shaders":N,"Results":["id",...]}`
[[nodiscard]] inline QueryResult parseQueryReply(const QByteArray& bytes)
{
    QueryResult r;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
    {
        r.error = QStringLiteral("Reply is not JSON (%1)").arg(err.errorString());
        return r;
    }
    const QJsonObject root = doc.object();
    if (root.contains(QStringLiteral("Error")))
    {
        r.error = root.value(QStringLiteral("Error")).toString();
        return r;
    }
    r.total = root.value(QStringLiteral("Shaders")).toInt(0);
    for (const QJsonValue& v : root.value(QStringLiteral("Results")).toArray())
    {
        const QString id = v.toString();
        if (!id.isEmpty()) r.ids << id;
    }
    r.ok = true;
    return r;
}

/// Result of the response parser: ok + params + report of limits OR error
struct ImportResult
{
    bool ok = false;
    lumi::multieffect::ShadertoyParams params;
    QStringList report;  ///< Limits/hints (import report style, "ℹ " prefix)
    QString error;       ///< hard error (API error, broken JSON, no image pass)
};

/**
 * @brief Translate the JSON response of the API into ShadertoyParams (network-/GL-free)
 */
[[nodiscard]] inline ImportResult parseApiReply(const QByteArray& bytes,
                                                const QString& shaderId)
{
    ImportResult r;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
    {
        r.error = QStringLiteral("Reply is not JSON (%1)").arg(err.errorString());
        return r;
    }
    const QJsonObject root = doc.object();
    if (root.contains(QStringLiteral("Error")))
    {
        // typical: "Shader not found" — also for visibility without "+api"
        r.error = QStringLiteral("API: %1 (shader does not exist or is not "
                                 "'public+api' — then pasting the code is the way)")
                      .arg(root.value(QStringLiteral("Error")).toString());
        return r;
    }
    const QJsonObject shader = root.value(QStringLiteral("Shader")).toObject();
    const QJsonObject info = shader.value(QStringLiteral("info")).toObject();
    const QJsonArray passes = shader.value(QStringLiteral("renderpass")).toArray();
    if (passes.isEmpty())
    {
        r.error = QStringLiteral("Reply has no renderpass list");
        return r;
    }

    QString imageCode;
    QString commonCode;
    QStringList skippedPasses;
    QJsonArray imageInputs;
    struct RawBuffer
    {
        QString code;
        QJsonArray inputs;
        QString outputId;  ///< Asset ID of the output (consumers refer to it)
    };
    std::vector<RawBuffer> rawBuffers;
    // Depending on the API version, IDs arrive as a number OR a string — unify them
    const auto idToString = [](const QJsonValue& v) {
        return v.isDouble() ? QString::number(v.toInt()) : v.toString();
    };
    for (const QJsonValue& v : passes)
    {
        const QJsonObject pass = v.toObject();
        const QString type = pass.value(QStringLiteral("type")).toString().toLower();
        if (type == QLatin1String("image"))
        {
            imageCode = pass.value(QStringLiteral("code")).toString();
            imageInputs = pass.value(QStringLiteral("inputs")).toArray();
        }
        else if (type == QLatin1String("common"))
        {
            commonCode = pass.value(QStringLiteral("code")).toString();
        }
        else if (type == QLatin1String("buffer") && rawBuffers.size() < 4)
        {
            // Buffer pass (S4): order in the response = A..D
            RawBuffer b;
            b.code = pass.value(QStringLiteral("code")).toString();
            b.inputs = pass.value(QStringLiteral("inputs")).toArray();
            const QJsonArray outputs = pass.value(QStringLiteral("outputs")).toArray();
            if (!outputs.isEmpty())
                b.outputId =
                    idToString(outputs.first().toObject().value(QStringLiteral("id")));
            rawBuffers.push_back(std::move(b));
        }
        else
        {
            skippedPasses << (type.isEmpty() ? QStringLiteral("?") : type);
        }
    }
    if (imageCode.isEmpty())
    {
        r.error = QStringLiteral("no image pass in the reply (sound only?)");
        return r;
    }

    lumi::multieffect::ShadertoyParams& p = r.params;
    // common is by definition part of ALL passes — put it in front everywhere
    const auto withCommon = [&commonCode](const QString& code) {
        return commonCode.isEmpty() ? code.toStdString()
                                    : (commonCode + QStringLiteral("\n") + code)
                                          .toStdString();
    };
    p.code = withCommon(imageCode);
    p.origin.name = info.value(QStringLiteral("name")).toString().toStdString();
    p.origin.author =
        info.value(QStringLiteral("username")).toString().toStdString();
    p.origin.url =
        (QStringLiteral("https://www.shadertoy.com/view/") + shaderId).toStdString();
    // The API delivers no license — the Shadertoy default applies (plan §S3)
    p.origin.license = "CC BY-NC-SA 3.0 (Shadertoy default)";

    // Channel bindings: music → audio, buffer → buffer index (through the
    // output ID), everything else = placeholder message
    const auto bufferIndexForId = [&rawBuffers](const QString& id) {
        for (std::size_t i = 0; i < rawBuffers.size(); ++i)
        {
            if (!id.isEmpty() && rawBuffers[i].outputId == id)
                return static_cast<int>(i);
        }
        return -1;
    };
    const auto applyInputs = [&](const QJsonArray& inputs, std::array<int, 4>& out,
                                 const QString& passLabel) {
        for (const QJsonValue& v : inputs)
        {
            const QJsonObject input = v.toObject();
            // The API field name has varied over time: "ctype" (v1) or "type"
            QString ctype = input.value(QStringLiteral("ctype")).toString();
            if (ctype.isEmpty()) ctype = input.value(QStringLiteral("type")).toString();
            ctype = ctype.toLower();
            const int channel =
                std::clamp(input.value(QStringLiteral("channel")).toInt(0), 0, 3);
            if (ctype == QLatin1String("music") ||
                ctype == QLatin1String("musicstream") || ctype == QLatin1String("mic"))
            {
                out[static_cast<std::size_t>(channel)] =
                    lumi::multieffect::kShadertoyInputAudio;
                r.report << QStringLiteral("ℹ %1: audio input on iChannel%2 — bound "
                                           "to the LumiViz audio texture")
                                .arg(passLabel)
                                .arg(channel);
            }
            else if (ctype == QLatin1String("buffer"))
            {
                const int idx =
                    bufferIndexForId(idToString(input.value(QStringLiteral("id"))));
                if (idx >= 0)
                {
                    out[static_cast<std::size_t>(channel)] = idx;
                }
                else
                {
                    r.report << QStringLiteral("ℹ %1: iChannel%2 buffer reference "
                                               "cannot be resolved — placeholder")
                                    .arg(passLabel)
                                    .arg(channel);
                }
            }
            else if (!ctype.isEmpty())
            {
                r.report << QStringLiteral("ℹ %1: iChannel%2 input '%3' is not "
                                           "supported yet — placeholder (black)")
                                .arg(passLabel)
                                .arg(channel)
                                .arg(ctype);
            }
        }
    };

    p.imageInput = {-1, -1, -1, -1};
    applyInputs(imageInputs, p.imageInput, QStringLiteral("Image"));
    for (std::size_t i = 0; i < rawBuffers.size(); ++i)
    {
        lumi::multieffect::ShadertoyPass pass;
        pass.code = withCommon(rawBuffers[i].code);
        applyInputs(rawBuffers[i].inputs, pass.input,
                    QStringLiteral("Buffer %1")
                        .arg(QChar(static_cast<char16_t>('A' + i))));
        p.buffers.push_back(std::move(pass));
    }
    if (!p.buffers.empty())
    {
        r.report << QStringLiteral("ℹ Multipass: %1 buffer pass(es) imported "
                                   "(self-reference reads the previous frame)")
                        .arg(p.buffers.size());
    }
    if (!skippedPasses.isEmpty())
    {
        r.report << QStringLiteral("ℹ Unsupported passes skipped: %1")
                        .arg(skippedPasses.join(QStringLiteral(", ")));
    }

    r.ok = true;
    return r;
}

} // namespace lumi::shadertoy
