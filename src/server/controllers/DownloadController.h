#pragma once

#include <drogon/HttpController.h>
#include <drogon/utils/coroutine.h>

class DownloadController : public drogon::HttpController<DownloadController>
{
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(DownloadController::downloadObject,
                         "/download/storage/v1/b/([^/]+)/o/(.+)",
                         drogon::Get, drogon::Head, drogon::Options);
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> downloadObject(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string objectName);

    static drogon::Task<drogon::HttpResponsePtr> serveContent(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string objectName);
};
