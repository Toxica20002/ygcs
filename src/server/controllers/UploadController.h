#pragma once

#include <drogon/HttpController.h>
#include <drogon/utils/coroutine.h>
#include <string>

class UploadController : public drogon::HttpController<UploadController>
{
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(UploadController::insertObject,          "/upload/storage/v1/b/{1}/o",  drogon::Post,   drogon::Options);
    ADD_METHOD_TO(UploadController::insertObject,          "/upload/storage/v1/b/{1}/o/", drogon::Post,   drogon::Options);
    ADD_METHOD_TO(UploadController::uploadFileContent,     "/upload/storage/v1/b/{1}/o",  drogon::Put,    drogon::Options);
    ADD_METHOD_TO(UploadController::uploadFileContent,     "/upload/storage/v1/b/{1}/o/", drogon::Put,    drogon::Options);
    ADD_METHOD_TO(UploadController::deleteResumableUpload, "/upload/storage/v1/b/{1}/o",  drogon::Delete, drogon::Options);
    ADD_METHOD_TO(UploadController::deleteResumableUpload, "/upload/storage/v1/b/{1}/o/", drogon::Delete, drogon::Options);
    ADD_METHOD_VIA_REGEX(UploadController::uploadById,
                         "/upload/resumable/(.+)",
                         drogon::Put, drogon::Post, drogon::Options);
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> insertObject(
        drogon::HttpRequestPtr req, std::string bucketName);

    drogon::Task<drogon::HttpResponsePtr> uploadFileContent(
        drogon::HttpRequestPtr req, std::string bucketName);

    drogon::Task<drogon::HttpResponsePtr> deleteResumableUpload(
        drogon::HttpRequestPtr req, std::string bucketName);

    drogon::Task<drogon::HttpResponsePtr> uploadById(
        drogon::HttpRequestPtr req, std::string uploadId);

private:
    drogon::Task<drogon::HttpResponsePtr> doSimpleUpload(
        drogon::HttpRequestPtr req, std::string bucketName, std::string objectName);

    drogon::Task<drogon::HttpResponsePtr> doMultipartUpload(
        drogon::HttpRequestPtr req, std::string bucketName);

    drogon::Task<drogon::HttpResponsePtr> doResumableInit(
        drogon::HttpRequestPtr req, std::string bucketName, std::string objectName);

    static std::string generateUploadId();
};
