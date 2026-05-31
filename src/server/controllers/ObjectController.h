#pragma once

#include <drogon/HttpController.h>
#include <drogon/utils/coroutine.h>

class ObjectController : public drogon::HttpController<ObjectController>
{
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(ObjectController::getObjectMeta,
                         "/storage/v1/b/([^/]+)/o/(.+)",
                         drogon::Get, drogon::Head, drogon::Options);
    ADD_METHOD_VIA_REGEX(ObjectController::patchObject,
                         "/storage/v1/b/([^/]+)/o/(.+)",
                         drogon::Patch, drogon::Options);
    ADD_METHOD_VIA_REGEX(ObjectController::deleteObject,
                         "/storage/v1/b/([^/]+)/o/(.+)",
                         drogon::Delete, drogon::Options);
    ADD_METHOD_VIA_REGEX(ObjectController::composeObject,
                         "/storage/v1/b/([^/]+)/o/(.+)/compose",
                         drogon::Post, drogon::Options);
    ADD_METHOD_VIA_REGEX(ObjectController::rewriteObject,
                         "/storage/v1/b/([^/]+)/o/(.+)/(rewriteTo|copyTo)/b/([^/]+)/o/(.+)",
                         drogon::Post, drogon::Options);
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> getObjectMeta(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string objectName);

    drogon::Task<drogon::HttpResponsePtr> patchObject(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string objectName);

    drogon::Task<drogon::HttpResponsePtr> deleteObject(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string objectName);

    drogon::Task<drogon::HttpResponsePtr> composeObject(
        drogon::HttpRequestPtr req,
        std::string bucketName,
        std::string destObject);

    drogon::Task<drogon::HttpResponsePtr> rewriteObject(
        drogon::HttpRequestPtr req,
        std::string srcBucket,
        std::string srcObject,
        std::string copyType,
        std::string dstBucket,
        std::string dstObject);
};
