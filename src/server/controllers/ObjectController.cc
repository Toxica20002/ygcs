#include "ObjectController.h"
#include "DownloadController.h"
#include "../AppContext.h"
#include "../adapters/presenters/GcsJsonPresenter.h"
#include "../utils/url_helpers.h"

using namespace drogon;

static HttpResponsePtr jsonResp(const Json::Value &body, HttpStatusCode code = k200OK)
{
    auto resp = HttpResponse::newHttpJsonResponse(body);
    resp->setStatusCode(code);
    return resp;
}

Task<HttpResponsePtr> ObjectController::getObjectMeta(
    HttpRequestPtr req, std::string bucketName, std::string objectName)
{
    const std::string decoded = gcs_utils::urlPathUnescape(objectName);

    if (req->getParameter("alt") == "media")
        co_return co_await DownloadController::serveContent(req, bucketName, decoded);

    int64_t generation = 0;
    const std::string genStr = req->getParameter("generation");
    if (!genStr.empty())
    {
        try { generation = std::stoll(genStr); }
        catch (...)
        {
            co_return jsonResp(adapters::makeErrorResponse(400, "invalid generation parameter"), k400BadRequest);
        }
    }

    auto &ctx = AppContext::instance();
    auto result = ctx.objects->getObject(bucketName, decoded, generation);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "object not found"), k404NotFound);
    co_return jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
}

Task<HttpResponsePtr> ObjectController::patchObject(
    HttpRequestPtr req, std::string bucketName, std::string objectName)
{
    const std::string decoded = gcs_utils::urlPathUnescape(objectName);
    auto &ctx = AppContext::instance();
    auto jsonBody = req->getJsonObject();
    if (!jsonBody)
        co_return jsonResp(adapters::makeErrorResponse(400, "invalid request body"), k400BadRequest);

    domain::ObjectAttrs patch;
    if (jsonBody->isMember("contentType"))        patch.contentType        = (*jsonBody)["contentType"].asString();
    if (jsonBody->isMember("contentEncoding"))    patch.contentEncoding    = (*jsonBody)["contentEncoding"].asString();
    if (jsonBody->isMember("contentDisposition")) patch.contentDisposition = (*jsonBody)["contentDisposition"].asString();
    if (jsonBody->isMember("contentLanguage"))    patch.contentLanguage    = (*jsonBody)["contentLanguage"].asString();
    if (jsonBody->isMember("cacheControl"))       patch.cacheControl       = (*jsonBody)["cacheControl"].asString();
    if (jsonBody->isMember("storageClass"))       patch.storageClass       = (*jsonBody)["storageClass"].asString();
    if (jsonBody->isMember("customTime"))         patch.customTime         = (*jsonBody)["customTime"].asString();
    if (jsonBody->isMember("metadata"))
        for (const auto &key : (*jsonBody)["metadata"].getMemberNames())
            patch.metadata[key] = (*jsonBody)["metadata"][key].asString();
    if (jsonBody->isMember("retention"))
    {
        patch.retentionMode        = (*jsonBody)["retention"]["mode"].asString();
        patch.retentionRetainUntil = (*jsonBody)["retention"]["retainUntilTime"].asString();
    }

    auto result = ctx.objects->patchObject(bucketName, decoded, patch);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "object not found"), k404NotFound);
    co_return jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
}

Task<HttpResponsePtr> ObjectController::deleteObject(
    HttpRequestPtr /*req*/, std::string bucketName, std::string objectName)
{
    const std::string decoded = gcs_utils::urlPathUnescape(objectName);
    auto result = AppContext::instance().objects->deleteObject(bucketName, decoded);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "object not found"), k404NotFound);
    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(k204NoContent);
    co_return resp;
}

Task<HttpResponsePtr> ObjectController::composeObject(
    HttpRequestPtr req, std::string bucketName, std::string destObject)
{
    std::string destName = gcs_utils::urlPathUnescape(destObject);
    const std::string suffix = "/compose";
    if (destName.size() >= suffix.size() &&
        destName.compare(destName.size() - suffix.size(), suffix.size(), suffix) == 0)
        destName = destName.substr(0, destName.size() - suffix.size());

    auto jsonBody = req->getJsonObject();
    if (!jsonBody)
        co_return jsonResp(adapters::makeErrorResponse(400, "invalid request body"), k400BadRequest);

    std::string contentType;
    if (jsonBody->isMember("destination") && (*jsonBody)["destination"].isMember("contentType"))
        contentType = (*jsonBody)["destination"]["contentType"].asString();

    std::vector<std::string> sourceNames;
    if (jsonBody->isMember("sourceObjects"))
        for (const auto &src : (*jsonBody)["sourceObjects"])
            sourceNames.push_back(src["name"].asString());

    auto &ctx = AppContext::instance();
    auto result = ctx.objects->composeObject(bucketName, destName, sourceNames, contentType);
    if (!result.ok())
        co_return jsonResp(
            adapters::makeErrorResponse(404, domain::storageErrorMessage(result.error)),
            k404NotFound);
    co_return jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
}

Task<HttpResponsePtr> ObjectController::rewriteObject(
    HttpRequestPtr req,
    std::string srcBucket, std::string srcObject,
    std::string copyType,
    std::string dstBucket, std::string dstObject)
{
    const std::string srcName = gcs_utils::urlPathUnescape(srcObject);
    const std::string dstName = gcs_utils::urlPathUnescape(dstObject);

    domain::ObjectAttrs metaOverride;
    auto jsonBody = req->getJsonObject();
    if (jsonBody)
    {
        if (jsonBody->isMember("contentType"))        metaOverride.contentType        = (*jsonBody)["contentType"].asString();
        if (jsonBody->isMember("contentEncoding"))    metaOverride.contentEncoding    = (*jsonBody)["contentEncoding"].asString();
        if (jsonBody->isMember("contentDisposition")) metaOverride.contentDisposition = (*jsonBody)["contentDisposition"].asString();
        if (jsonBody->isMember("contentLanguage"))    metaOverride.contentLanguage    = (*jsonBody)["contentLanguage"].asString();
        if (jsonBody->isMember("cacheControl"))       metaOverride.cacheControl       = (*jsonBody)["cacheControl"].asString();
        if (jsonBody->isMember("metadata"))
            for (const auto &key : (*jsonBody)["metadata"].getMemberNames())
                metaOverride.metadata[key] = (*jsonBody)["metadata"][key].asString();
    }

    auto &ctx = AppContext::instance();
    auto result = ctx.objects->rewriteObject(srcBucket, srcName, dstBucket, dstName, metaOverride);
    if (!result.ok())
    {
        const char *msg = (result.error == domain::StorageError::SrcBucketNotFound) ? "source bucket not found"
                        : (result.error == domain::StorageError::BucketNotFound)    ? "destination bucket not found"
                        :                                                              "source object not found";
        co_return jsonResp(adapters::makeErrorResponse(404, msg), k404NotFound);
    }

    const auto &stored = result.get();
    if (copyType == "copyTo")
        co_return jsonResp(adapters::objectAttrsToJson(stored.attrs, ctx.serverURL));

    Json::Value resp;
    resp["kind"]                = "storage#rewriteResponse";
    resp["totalBytesRewritten"] = std::to_string(stored.attrs.size);
    resp["objectSize"]          = std::to_string(stored.attrs.size);
    resp["done"]                = true;
    resp["rewriteToken"]        = "";
    resp["resource"]            = adapters::objectAttrsToJson(stored.attrs, ctx.serverURL);
    co_return jsonResp(resp);
}
