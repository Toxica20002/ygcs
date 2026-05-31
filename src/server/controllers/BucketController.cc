#include "BucketController.h"
#include "../AppContext.h"
#include "../adapters/presenters/GcsJsonPresenter.h"

#include <algorithm>
#include <set>
#include <string>

using namespace drogon;

static HttpResponsePtr jsonResp(const Json::Value &body, HttpStatusCode code = k200OK)
{
    auto resp = HttpResponse::newHttpJsonResponse(body);
    resp->setStatusCode(code);
    return resp;
}

Task<HttpResponsePtr> BucketController::listBuckets(HttpRequestPtr /*req*/)
{
    auto result = AppContext::instance().buckets->listBuckets();
    Json::Value resp;
    resp["kind"] = "storage#buckets";
    Json::Value items(Json::arrayValue);
    if (result.ok())
    {
        auto &ctx = AppContext::instance();
        for (const auto &b : result.get())
            items.append(adapters::bucketToJson(b, ctx.bucketsLocation, ctx.serverURL));
    }
    resp["items"] = items;
    resp["prefixes"] = Json::nullValue;
    co_return jsonResp(resp);
}

Task<HttpResponsePtr> BucketController::createBucket(HttpRequestPtr req)
{
    auto &ctx = AppContext::instance();
    auto jsonBody = req->getJsonObject();
    if (!jsonBody)
        co_return jsonResp(adapters::makeErrorResponse(400, "invalid request body"), k400BadRequest);

    std::string name = (*jsonBody)["name"].asString();
    if (name.empty())
        co_return jsonResp(adapters::makeErrorResponse(400, "bucket name is required"), k400BadRequest);

    domain::BucketAttrs attrs;
    if (jsonBody->isMember("versioning"))
        attrs.versioningEnabled = (*jsonBody)["versioning"]["enabled"].asBool();
    if (jsonBody->isMember("defaultEventBasedHold"))
        attrs.defaultEventBasedHold = (*jsonBody)["defaultEventBasedHold"].asBool();

    auto result = ctx.buckets->createBucket(name, attrs);
    if (!result.ok())
    {
        if (result.error == domain::StorageError::AlreadyExists)
            co_return jsonResp(
                adapters::makeErrorResponse(409, "A Cloud Storage bucket named '" + name + "' already exists."),
                k409Conflict);
        if (result.error == domain::StorageError::InvalidName)
            co_return jsonResp(adapters::makeErrorResponse(400, "invalid bucket name"), k400BadRequest);
        co_return jsonResp(
            adapters::makeErrorResponse(500, domain::storageErrorMessage(result.error)),
            k500InternalServerError);
    }
    co_return jsonResp(adapters::bucketToJson(result.get(), ctx.bucketsLocation, ctx.serverURL));
}

Task<HttpResponsePtr> BucketController::getBucket(HttpRequestPtr /*req*/, std::string bucketName)
{
    auto &ctx = AppContext::instance();
    auto result = ctx.buckets->getBucket(bucketName);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);
    co_return jsonResp(adapters::bucketToJson(result.get(), ctx.bucketsLocation, ctx.serverURL));
}

Task<HttpResponsePtr> BucketController::updateBucket(HttpRequestPtr req, std::string bucketName)
{
    auto &ctx = AppContext::instance();

    // Read current state first so unspecified fields are not reset to false
    auto current = ctx.buckets->getBucket(bucketName);
    if (!current.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);

    domain::BucketAttrs attrs;
    attrs.versioningEnabled     = current.get().versioningEnabled;
    attrs.defaultEventBasedHold = current.get().defaultEventBasedHold;

    auto jsonBody = req->getJsonObject();
    if (jsonBody)
    {
        if (jsonBody->isMember("versioning"))
            attrs.versioningEnabled = (*jsonBody)["versioning"]["enabled"].asBool();
        if (jsonBody->isMember("defaultEventBasedHold"))
            attrs.defaultEventBasedHold = (*jsonBody)["defaultEventBasedHold"].asBool();
    }

    auto result = ctx.buckets->updateBucket(bucketName, attrs);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);
    co_return jsonResp(adapters::bucketToJson(result.get(), ctx.bucketsLocation, ctx.serverURL));
}

Task<HttpResponsePtr> BucketController::deleteBucket(HttpRequestPtr /*req*/, std::string bucketName)
{
    auto result = AppContext::instance().buckets->deleteBucket(bucketName);
    if (!result.ok())
    {
        if (result.error == domain::StorageError::BucketNotEmpty)
            co_return jsonResp(
                adapters::makeErrorResponse(412, "bucket must be empty prior to deletion"),
                k412PreconditionFailed);
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);
    }
    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(k204NoContent);
    co_return resp;
}

Task<HttpResponsePtr> BucketController::listObjects(HttpRequestPtr req, std::string bucketName)
{
    const std::string prefix      = req->getParameter("prefix");
    const std::string delimiter   = req->getParameter("delimiter");
    const std::string startOffset = req->getParameter("startOffset");
    const std::string endOffset   = req->getParameter("endOffset");
    const std::string pageToken   = req->getParameter("pageToken");
    const std::string maxResStr   = req->getParameter("maxResults");
    const bool versions = req->getParameter("versions") == "true";

    auto &ctx = AppContext::instance();
    usecases::ListObjectsParams params;
    params.prefix      = prefix;
    params.delimiter   = delimiter;
    params.startOffset = startOffset;
    params.endOffset   = endOffset;
    params.pageToken   = pageToken;
    params.versions    = versions;
    if (!maxResStr.empty())
    {
        try { params.maxResults = std::stoi(maxResStr); }
        catch (...)
        {
            co_return jsonResp(adapters::makeErrorResponse(400, "invalid maxResults parameter"), k400BadRequest);
        }
    }

    auto listResult = ctx.objects->listObjects(bucketName, params);
    if (!listResult.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);

    const auto &lr = listResult.get();
    Json::Value resp;
    resp["kind"] = "storage#objects";

    Json::Value items(Json::arrayValue);
    for (const auto &obj : lr.items)
        items.append(adapters::objectAttrsToJson(obj, ctx.serverURL));
    resp["items"] = items;

    Json::Value prefixes(Json::arrayValue);
    for (const auto &p : lr.prefixes)
        prefixes.append(p);
    resp["prefixes"] = prefixes;

    if (!lr.nextPageToken.empty())
        resp["nextPageToken"] = lr.nextPageToken;

    co_return jsonResp(resp);
}
