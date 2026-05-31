#pragma once

#include <drogon/HttpController.h>
#include <drogon/utils/coroutine.h>

class BucketController : public drogon::HttpController<BucketController>
{
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(BucketController::listBuckets,  "/storage/v1/b",       drogon::Get,    drogon::Options);
    ADD_METHOD_TO(BucketController::listBuckets,  "/storage/v1/b/",      drogon::Get,    drogon::Options);
    ADD_METHOD_TO(BucketController::createBucket, "/storage/v1/b",       drogon::Post,   drogon::Options);
    ADD_METHOD_TO(BucketController::createBucket, "/storage/v1/b/",      drogon::Post,   drogon::Options);
    ADD_METHOD_TO(BucketController::getBucket,    "/storage/v1/b/{1}",   drogon::Get,    drogon::Options);
    ADD_METHOD_TO(BucketController::updateBucket, "/storage/v1/b/{1}",   drogon::Patch,  drogon::Options);
    ADD_METHOD_TO(BucketController::deleteBucket, "/storage/v1/b/{1}",   drogon::Delete, drogon::Options);
    ADD_METHOD_TO(BucketController::listObjects,  "/storage/v1/b/{1}/o",  drogon::Get,   drogon::Options);
    ADD_METHOD_TO(BucketController::listObjects,  "/storage/v1/b/{1}/o/", drogon::Get,   drogon::Options);
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> listBuckets(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> createBucket(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> getBucket(drogon::HttpRequestPtr req, std::string bucketName);
    drogon::Task<drogon::HttpResponsePtr> updateBucket(drogon::HttpRequestPtr req, std::string bucketName);
    drogon::Task<drogon::HttpResponsePtr> deleteBucket(drogon::HttpRequestPtr req, std::string bucketName);
    drogon::Task<drogon::HttpResponsePtr> listObjects(drogon::HttpRequestPtr req, std::string bucketName);
};
