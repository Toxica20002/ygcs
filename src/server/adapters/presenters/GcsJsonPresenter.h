#pragma once
// Adapter – presenter layer.
// Converts domain entities into GCS-compatible JSON (jsoncpp).
// Depends on domain entities and the two lightweight utility headers only.
// No Drogon headers here.

#include "../../core/entities.h"
#include "../../core/errors.h"
#include "../../utils/time_helpers.h"
#include "../../utils/url_helpers.h"

#include <json/json.h>
#include <string>

namespace adapters
{

    // ── Error response ─────────────────────────────────────────────────────────────

    inline Json::Value makeErrorResponse(int status, const std::string &message)
    {
        Json::Value errItem;
        errItem["domain"] = "global";
        errItem["reason"] = message;
        errItem["message"] = message;

        Json::Value errors(Json::arrayValue);
        errors.append(errItem);

        Json::Value err;
        err["code"] = status;
        err["message"] = message;
        err["status"] = message;
        err["errors"] = errors;

        Json::Value root;
        root["error"] = err;
        return root;
    }

    // ── Bucket → JSON ──────────────────────────────────────────────────────────────

    inline Json::Value bucketToJson(const domain::Bucket &b,
                                    const std::string &location,
                                    const std::string &externalURL)
    {
        const std::string ts = gcs_utils::formatTimestamp(b.timeCreated);

        Json::Value v;
        v["kind"] = "storage#bucket";
        v["id"] = b.name;
        v["name"] = b.name;
        v["defaultEventBasedHold"] = b.defaultEventBasedHold;
        v["storageClass"] = "STANDARD";
        v["projectNumber"] = "0";
        v["metageneration"] = "1";
        v["etag"] = "RVRhZw==";
        v["locationType"] = "region";
        v["timeCreated"] = ts;
        v["updated"] = ts;
        if (!location.empty())
            v["location"] = location;
        if (!externalURL.empty())
            v["selfLink"] = externalURL + "/storage/v1/b/" + gcs_utils::urlPathEscape(b.name);

        Json::Value versioning;
        versioning["enabled"] = b.versioningEnabled;
        v["versioning"] = versioning;

        return v;
    }

    // ── ObjectAttrs → JSON ─────────────────────────────────────────────────────────

    inline Json::Value objectAttrsToJson(const domain::ObjectAttrs &o,
                                         const std::string &externalURL)
    {
        Json::Value v;
        v["kind"] = "storage#object";
        v["id"] = o.idNoGen();
        v["bucket"] = o.bucketName;
        v["name"] = o.name;
        v["size"] = std::to_string(o.size);
        v["generation"] = std::to_string(o.generation);
        v["metageneration"] = "1";
        v["storageClass"] = o.storageClass.empty() ? "STANDARD" : o.storageClass;

        if (!o.contentType.empty())
            v["contentType"] = o.contentType;
        if (!o.contentEncoding.empty())
            v["contentEncoding"] = o.contentEncoding;
        if (!o.contentDisposition.empty())
            v["contentDisposition"] = o.contentDisposition;
        if (!o.contentLanguage.empty())
            v["contentLanguage"] = o.contentLanguage;
        if (!o.cacheControl.empty())
            v["cacheControl"] = o.cacheControl;
        if (!o.crc32c.empty())
            v["crc32c"] = o.crc32c;
        if (!o.md5Hash.empty())
            v["md5Hash"] = o.md5Hash;
        if (!o.etag.empty())
            v["etag"] = o.etag;
        if (!o.created.empty())
            v["timeCreated"] = o.created;
        if (!o.updated.empty())
        {
            v["updated"] = o.updated;
            v["timeStorageClassUpdated"] = o.updated;
        }
        if (!o.deleted.empty())
            v["timeDeleted"] = o.deleted;
        if (!o.customTime.empty())
            v["customTime"] = o.customTime;

        if (!o.metadata.empty())
        {
            Json::Value meta;
            for (const auto &[k, val] : o.metadata)
                meta[k] = val;
            v["metadata"] = meta;
        }

        if (!o.acl.empty())
        {
            Json::Value aclArr(Json::arrayValue);
            for (const auto &rule : o.acl)
            {
                Json::Value a;
                a["entity"] = rule.entity;
                a["entityId"] = rule.entityId;
                a["role"] = rule.role;
                if (!rule.domain.empty())
                    a["domain"] = rule.domain;
                if (!rule.email.empty())
                    a["email"] = rule.email;
                aclArr.append(a);
            }
            v["acl"] = aclArr;
        }

        if (!o.retentionMode.empty())
        {
            Json::Value ret;
            ret["mode"] = o.retentionMode;
            if (!o.retentionRetainUntil.empty())
                ret["retainUntilTime"] = o.retentionRetainUntil;
            v["retention"] = ret;
        }

        if (!externalURL.empty())
        {
            const std::string encodedBucket = gcs_utils::urlPathEscape(o.bucketName);
            const std::string encodedName = gcs_utils::urlPathEscape(o.name);
            v["selfLink"] = externalURL + "/storage/v1/b/" + encodedBucket + "/o/" + encodedName;
            v["mediaLink"] = externalURL + "/download/storage/v1/b/" + encodedBucket +
                             "/o/" + encodedName + "?alt=media";
        }

        return v;
    }

} // namespace adapters
