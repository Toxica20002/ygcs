#include "DownloadController.h"
#include "../AppContext.h"
#include "../adapters/presenters/GcsJsonPresenter.h"
#include "../utils/url_helpers.h"

#include <string>

using namespace drogon;

static HttpResponsePtr jsonResp(const Json::Value &body, HttpStatusCode code = k200OK)
{
    auto r = HttpResponse::newHttpJsonResponse(body);
    r->setStatusCode(code);
    return r;
}

Task<HttpResponsePtr> DownloadController::downloadObject(
    HttpRequestPtr req, std::string bucketName, std::string rawObjectName)
{
    co_return co_await serveContent(req, bucketName, gcs_utils::urlPathUnescape(rawObjectName));
}

Task<HttpResponsePtr> DownloadController::serveContent(
    HttpRequestPtr req, std::string bucketName, std::string objectName)
{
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

    auto result = AppContext::instance().objects->getObject(bucketName, objectName, generation);
    if (!result.ok())
        co_return jsonResp(adapters::makeErrorResponse(404, "object not found"), k404NotFound);

    const auto &obj = result.get();
    const int64_t contentSize = static_cast<int64_t>(obj.content.size());

    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(k200OK);
    resp->setContentTypeString(obj.attrs.contentType.empty()
                                   ? "application/octet-stream"
                                   : obj.attrs.contentType);

    if (!obj.attrs.contentEncoding.empty())
        resp->addHeader("Content-Encoding", obj.attrs.contentEncoding);
    if (!obj.attrs.contentDisposition.empty())
        resp->addHeader("Content-Disposition", obj.attrs.contentDisposition);
    if (!obj.attrs.cacheControl.empty())
        resp->addHeader("Cache-Control", obj.attrs.cacheControl);

    if (!obj.attrs.crc32c.empty() || !obj.attrs.md5Hash.empty())
    {
        std::string hashVal;
        if (!obj.attrs.crc32c.empty())
            hashVal += "crc32c=" + obj.attrs.crc32c;
        if (!obj.attrs.md5Hash.empty())
        {
            if (!hashVal.empty()) hashVal += ",";
            hashVal += "md5=" + obj.attrs.md5Hash;
        }
        resp->addHeader("X-Goog-Hash", hashVal);
    }
    resp->addHeader("X-Goog-Generation", std::to_string(obj.attrs.generation));
    resp->addHeader("X-Goog-Metageneration", "1");
    resp->addHeader("X-Goog-Stored-Content-Length", std::to_string(obj.attrs.size));
    resp->addHeader("X-Goog-Stored-Content-Encoding",
                    obj.attrs.contentEncoding.empty() ? "identity" : obj.attrs.contentEncoding);
    if (!obj.attrs.etag.empty())
        resp->addHeader("ETag", "\"" + obj.attrs.etag + "\"");
    resp->addHeader("Accept-Ranges", "bytes");
    resp->addHeader("Access-Control-Allow-Origin", "*");

    const std::string rangeHeader = std::string(req->getHeader("Range"));
    if (!rangeHeader.empty())
    {
        auto parseRange = [&](int64_t &start, int64_t &end) -> bool {
            if (rangeHeader.size() < 7 || rangeHeader.substr(0, 6) != "bytes=") return false;
            const std::string spec = rangeHeader.substr(6);
            if (spec.empty()) return false;
            if (spec[0] == '-') {
                try {
                    int64_t suffix = std::stoll(spec);
                    start = contentSize + suffix;
                    if (start < 0) start = 0;
                    end = contentSize - 1;
                } catch (...) { return false; }
                return true;
            }
            size_t dashPos = spec.find('-');
            if (dashPos == std::string::npos) return false;
            const std::string startStr = spec.substr(0, dashPos);
            const std::string endStr   = spec.substr(dashPos + 1);
            try {
                start = startStr.empty() ? 0 : std::stoll(startStr);
                end   = endStr.empty()   ? contentSize - 1 : std::stoll(endStr);
            } catch (...) { return false; }
            return true;
        };

        int64_t start = 0, end = contentSize - 1;
        if (!parseRange(start, end)) {
            resp->addHeader("Content-Length", std::to_string(contentSize));
            resp->setBody(std::string(obj.content.begin(), obj.content.end()));
            co_return resp;
        }
        if (end < start) {
            resp->addHeader("Content-Length", std::to_string(contentSize));
            resp->setBody(std::string(obj.content.begin(), obj.content.end()));
            co_return resp;
        }
        if (start >= contentSize) {
            resp->setStatusCode(k416RequestedRangeNotSatisfiable);
            resp->addHeader("Content-Range", "bytes */" + std::to_string(contentSize));
            co_return resp;
        }
        end = std::min(end, contentSize - 1);
        const int64_t rangeLen = end - start + 1;
        resp->setStatusCode(k206PartialContent);
        resp->addHeader("Content-Range",
                        "bytes " + std::to_string(start) + "-" + std::to_string(end) +
                            "/" + std::to_string(contentSize));
        resp->addHeader("Content-Length", std::to_string(rangeLen));
        resp->setBody(std::string(obj.content.begin() + start,
                                  obj.content.begin() + end + 1));
    }
    else
    {
        resp->addHeader("Content-Length", std::to_string(contentSize));
        resp->setBody(std::string(obj.content.begin(), obj.content.end()));
    }
    co_return resp;
}
