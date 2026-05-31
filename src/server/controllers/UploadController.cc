#include "UploadController.h"
#include "../AppContext.h"
#include "../adapters/presenters/GcsJsonPresenter.h"
#include "../services/UploadUseCases.h"
#include "../utils/url_helpers.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <sstream>
#include <string>

using namespace drogon;

static HttpResponsePtr jsonResp(const Json::Value &body, HttpStatusCode code = k200OK)
{
    auto r = HttpResponse::newHttpJsonResponse(body);
    r->setStatusCode(code);
    return r;
}

static std::string getHeader(const HttpRequestPtr &req, const std::string &name)
{
    return std::string(req->getHeader(name));
}

static std::string trim(const std::string &s)
{
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string UploadController::generateUploadId()
{
    return usecases::UploadUseCases::generateUploadId();
}

// ---------------------------------------------------------------------------
// POST /upload/storage/v1/b/{bucket}/o
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::insertObject(HttpRequestPtr req, std::string bucketName)
{
    auto &ctx = AppContext::instance();
    if (!ctx.buckets->getBucket(bucketName).ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "bucket not found"), k404NotFound);

    const std::string uploadType = req->getParameter("uploadType");
    const std::string objectName = req->getParameter("name");

    if (uploadType == "media")
        co_return co_await doSimpleUpload(req, bucketName, objectName);
    if (uploadType == "multipart")
        co_return co_await doMultipartUpload(req, bucketName);
    if (uploadType == "resumable")
        co_return co_await doResumableInit(req, bucketName, objectName);
    co_return jsonResp(adapters::makeErrorResponse(400, "invalid uploadType"), k400BadRequest);
}

// ---------------------------------------------------------------------------
// Simple upload
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::doSimpleUpload(
    HttpRequestPtr req, std::string bucketName, std::string objectName)
{
    if (objectName.empty())
        co_return jsonResp(adapters::makeErrorResponse(400, "object name required"), k400BadRequest);

    std::string body(req->body());
    std::vector<uint8_t> data(body.begin(), body.end());

    std::map<std::string, std::string> customMeta;
    for (const auto &[hname, hval] : req->getHeaders())
    {
        std::string lower = hname;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        const std::string prefix = "x-goog-meta-";
        if (lower.size() > prefix.size() && lower.substr(0, prefix.size()) == prefix)
            customMeta[lower.substr(prefix.size())] = hval;
    }

    domain::ObjectAttrs meta;
    meta.name               = objectName;
    meta.contentType        = getHeader(req, "Content-Type");
    meta.cacheControl       = getHeader(req, "Cache-Control");
    meta.contentDisposition = getHeader(req, "Content-Disposition");
    meta.contentLanguage    = getHeader(req, "Content-Language");
    meta.metadata           = std::move(customMeta);

    auto &ctx = AppContext::instance();
    auto result = ctx.uploads->simpleUploadWithMeta(bucketName, std::move(meta), data);
    if (!result.ok())
        co_return jsonResp(
            adapters::makeErrorResponse(500, domain::storageErrorMessage(result.error)),
            k500InternalServerError);
    co_return jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
}

// ---------------------------------------------------------------------------
// Multipart upload: multipart/related
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::doMultipartUpload(HttpRequestPtr req, std::string bucketName)
{
    const std::string ct = getHeader(req, "Content-Type");
    const std::string boundaryKey = "boundary=";
    size_t bPos = ct.find(boundaryKey);
    if (bPos == std::string::npos)
        co_return jsonResp(adapters::makeErrorResponse(400, "missing multipart boundary"), k400BadRequest);

    std::string boundary = ct.substr(bPos + boundaryKey.size());
    size_t semPos = boundary.find(';');
    if (semPos != std::string::npos) boundary = boundary.substr(0, semPos);
    size_t spPos = boundary.find(' ');
    if (spPos != std::string::npos) boundary = boundary.substr(0, spPos);
    if (!boundary.empty() && boundary.front() == '"')
        boundary = boundary.substr(1, boundary.rfind('"') - 1);
    boundary = trim(boundary);
    const std::string delimiter = "--" + boundary;

    std::string body(req->body());
    std::vector<std::string> parts;
    size_t pos = 0;
    while (true)
    {
        size_t found = body.find(delimiter, pos);
        if (found == std::string::npos) break;
        if (pos > 0)
        {
            std::string part = body.substr(pos, found - pos);
            if (part.size() >= 2 && part[0] == '\r' && part[1] == '\n')
                part = part.substr(2);
            if (part.size() >= 2 && part[part.size() - 2] == '\r' && part[part.size() - 1] == '\n')
                part = part.substr(0, part.size() - 2);
            if (!part.empty()) parts.push_back(part);
        }
        pos = found + delimiter.size();
        if (pos + 1 < body.size() && body[pos] == '-' && body[pos + 1] == '-') break;
        if (pos < body.size() && body[pos] == '\r') pos++;
        if (pos < body.size() && body[pos] == '\n') pos++;
    }

    if (parts.size() < 2)
        co_return jsonResp(
            adapters::makeErrorResponse(400, "multipart must have at least 2 parts"), k400BadRequest);

    auto splitPart = [](const std::string &part, std::string &hdrs, std::string &content) {
        size_t sep = part.find("\r\n\r\n");
        if (sep == std::string::npos)
        {
            sep = part.find("\n\n");
            if (sep == std::string::npos) { hdrs = {}; content = part; return; }
            hdrs = part.substr(0, sep); content = part.substr(sep + 2); return;
        }
        hdrs = part.substr(0, sep); content = part.substr(sep + 4);
    };

    std::string metaHdrs, metaBody, dataHdrs, dataBody;
    splitPart(parts[0], metaHdrs, metaBody);
    splitPart(parts[1], dataHdrs, dataBody);

    Json::CharReaderBuilder builder;
    Json::Value meta;
    std::string errs;
    std::istringstream metaStream(metaBody);
    if (!Json::parseFromStream(builder, metaStream, &meta, &errs))
        co_return jsonResp(
            adapters::makeErrorResponse(400, "invalid JSON metadata in multipart"), k400BadRequest);

    const std::string objectName = meta["name"].asString();
    if (objectName.empty())
        co_return jsonResp(
            adapters::makeErrorResponse(400, "object name required in metadata"), k400BadRequest);

    std::string dataContentType = meta.isMember("contentType") ? meta["contentType"].asString() : "";
    size_t ctPos = dataHdrs.find("Content-Type:");
    if (ctPos != std::string::npos)
    {
        size_t end = dataHdrs.find("\r\n", ctPos);
        dataContentType = trim(dataHdrs.substr(ctPos + 13,
            (end == std::string::npos ? dataHdrs.size() : end) - ctPos - 13));
    }

    domain::ObjectAttrs objMeta;
    objMeta.name               = objectName;
    objMeta.contentType        = dataContentType;
    objMeta.contentEncoding    = meta.isMember("contentEncoding")    ? meta["contentEncoding"].asString()    : "";
    objMeta.contentDisposition = meta.isMember("contentDisposition") ? meta["contentDisposition"].asString() : "";
    objMeta.contentLanguage    = meta.isMember("contentLanguage")    ? meta["contentLanguage"].asString()    : "";
    objMeta.cacheControl       = meta.isMember("cacheControl")       ? meta["cacheControl"].asString()       : "";
    objMeta.storageClass       = meta.isMember("storageClass")       ? meta["storageClass"].asString()       : "STANDARD";
    if (meta.isMember("metadata"))
        for (const auto &key : meta["metadata"].getMemberNames())
            objMeta.metadata[key] = meta["metadata"][key].asString();

    std::vector<uint8_t> content(dataBody.begin(), dataBody.end());
    auto &ctx = AppContext::instance();
    auto result = ctx.uploads->multipartUpload(bucketName, std::move(objMeta), content);
    if (!result.ok())
        co_return jsonResp(
            adapters::makeErrorResponse(500, domain::storageErrorMessage(result.error)),
            k500InternalServerError);
    co_return jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
}

// ---------------------------------------------------------------------------
// Resumable upload – initiate session
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::doResumableInit(
    HttpRequestPtr req, std::string bucketName, std::string objectName)
{
    domain::ObjectAttrs meta;
    meta.name         = objectName;
    meta.contentType  = getHeader(req, "X-Upload-Content-Type");
    meta.storageClass = "STANDARD";

    auto jsonBody = req->getJsonObject();
    if (jsonBody)
    {
        if (jsonBody->isMember("name"))               meta.name               = (*jsonBody)["name"].asString();
        if (jsonBody->isMember("contentType"))        meta.contentType        = (*jsonBody)["contentType"].asString();
        if (jsonBody->isMember("contentEncoding"))    meta.contentEncoding    = (*jsonBody)["contentEncoding"].asString();
        if (jsonBody->isMember("contentDisposition")) meta.contentDisposition = (*jsonBody)["contentDisposition"].asString();
        if (jsonBody->isMember("contentLanguage"))    meta.contentLanguage    = (*jsonBody)["contentLanguage"].asString();
        if (jsonBody->isMember("cacheControl"))       meta.cacheControl       = (*jsonBody)["cacheControl"].asString();
        if (jsonBody->isMember("storageClass"))       meta.storageClass       = (*jsonBody)["storageClass"].asString();
        if (jsonBody->isMember("metadata"))
            for (const auto &key : (*jsonBody)["metadata"].getMemberNames())
                meta.metadata[key] = (*jsonBody)["metadata"][key].asString();
    }

    if (meta.name.empty())
        co_return jsonResp(adapters::makeErrorResponse(400, "object name required"), k400BadRequest);

    auto &ctx = AppContext::instance();
    const std::string uploadId = ctx.uploads->initResumable(bucketName, meta);
    const std::string location = ctx.serverURL + "/upload/resumable/" + uploadId;

    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(k200OK);
    resp->addHeader("Location", location);
    resp->addHeader("X-Goog-Upload-URL", location);
    resp->addHeader("X-Goog-Upload-Status", "active");
    co_return resp;
}

// ---------------------------------------------------------------------------
// PUT /upload/storage/v1/b/{bucket}/o
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::uploadFileContent(HttpRequestPtr req, std::string bucketName)
{
    const std::string uploadId = req->getParameter("upload_id");
    if (!uploadId.empty())
        co_return co_await uploadById(req, uploadId);
    const std::string objectName = req->getParameter("name");
    if (objectName.empty())
        co_return jsonResp(adapters::makeErrorResponse(400, "object name required"), k400BadRequest);
    co_return co_await doSimpleUpload(req, bucketName, objectName);
}

// ---------------------------------------------------------------------------
// DELETE /upload/storage/v1/b/{bucket}/o  (cancel resumable)
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::deleteResumableUpload(
    HttpRequestPtr req, std::string /*bucketName*/)
{
    const std::string uploadId = req->getParameter("upload_id");
    if (!uploadId.empty())
        AppContext::instance().uploads->cancelUpload(uploadId);
    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(static_cast<HttpStatusCode>(499));
    co_return resp;
}

// ---------------------------------------------------------------------------
// Content-Range parser matching fake-gcs-server semantics.
// ---------------------------------------------------------------------------
struct ContentRangeParsed {
    bool    knownRange = false;
    bool    knownTotal = false;
    int64_t start      = -1;
    int64_t end        = -1;
    int64_t total      = -1;
};

static bool parseContentRange(const std::string &hdr, ContentRangeParsed &out)
{
    const std::string prefix = "bytes ";
    if (hdr.size() <= prefix.size() || hdr.substr(0, prefix.size()) != prefix)
        return false;

    const std::string rest = hdr.substr(prefix.size());
    size_t slashPos = rest.find('/');
    if (slashPos == std::string::npos) return false;

    const std::string rangePart = rest.substr(0, slashPos);
    const std::string totalPart = rest.substr(slashPos + 1);

    if (totalPart == "*") { out.knownTotal = false; out.total = -1; }
    else
    {
        try { out.total = std::stoll(totalPart); out.knownTotal = true; }
        catch (...) { return false; }
    }

    if (rangePart == "*") { out.knownRange = false; out.start = out.end = -1; }
    else
    {
        size_t dashPos = rangePart.find('-');
        if (dashPos == std::string::npos) return false;
        const std::string startStr = rangePart.substr(0, dashPos);
        const std::string endStr   = rangePart.substr(dashPos + 1);
        if (endStr == "*")
        {
            out.knownRange = false;
            try { out.start = std::stoll(startStr); } catch (...) { return false; }
            out.end = -1;
        }
        else
        {
            try {
                out.start = std::stoll(startStr);
                out.end   = std::stoll(endStr);
                out.knownRange = true;
            } catch (...) { return false; }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// PUT|POST /upload/resumable/{uploadId}
// ---------------------------------------------------------------------------
Task<HttpResponsePtr> UploadController::uploadById(HttpRequestPtr req, std::string uploadId)
{
    auto &ctx = AppContext::instance();
    if (ctx.uploads->uploadedBytes(uploadId) < 0)
        co_return jsonResp(adapters::makeErrorResponse(404, "upload not found"), k404NotFound);

    std::string body(req->body());
    std::vector<uint8_t> chunk(body.begin(), body.end());

    bool isFinal = true;
    std::string rangeResponseVal;

    const std::string crHeader = std::string(req->getHeader("Content-Range"));
    if (!crHeader.empty())
    {
        ContentRangeParsed parsed;
        if (parseContentRange(crHeader, parsed))
        {
            if (parsed.knownRange)
            {
                isFinal = parsed.knownTotal && (parsed.end + 1 >= parsed.total);
                rangeResponseVal = "bytes=0-" + std::to_string(parsed.end);
            }
            else
            {
                isFinal = parsed.knownTotal;
                int64_t already = ctx.uploads->uploadedBytes(uploadId);
                rangeResponseVal = "bytes=0-" + std::to_string(
                    already + static_cast<int64_t>(chunk.size()) - 1);
            }
        }
    }

    const std::string cmd = std::string(req->getHeader("X-Goog-Upload-Command"));
    if (cmd.find("finalize") != std::string::npos) isFinal = true;

    auto result = ctx.uploads->appendChunk(uploadId, chunk, isFinal);

    if (!isFinal)
    {
        if (!result.ok() && result.error != domain::StorageError::InProgress)
            co_return jsonResp(
                adapters::makeErrorResponse(404, "upload not found or cancelled"), k404NotFound);

        const bool no308 = !std::string(req->getHeader("X-Guploader-No-308")).empty();
        auto resp = HttpResponse::newHttpResponse();
        if (!rangeResponseVal.empty())
            resp->addHeader("Range", rangeResponseVal);
        if (no308)
        {
            resp->setStatusCode(k200OK);
            resp->addHeader("X-Http-Status-Code-Override", "308");
        }
        else
        {
            resp->setStatusCode(static_cast<HttpStatusCode>(308));
        }
        co_return resp;
    }

    if (!result.ok())
        co_return jsonResp(
            adapters::makeErrorResponse(500, domain::storageErrorMessage(result.error)),
            k500InternalServerError);

    auto jsonResponse = jsonResp(adapters::objectAttrsToJson(result.get().attrs, ctx.serverURL));
    jsonResponse->addHeader("X-Goog-Upload-Status", "final");
    co_return jsonResponse;
}
