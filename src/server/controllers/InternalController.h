#pragma once

#include <drogon/HttpController.h>
#include <drogon/utils/coroutine.h>

class InternalController : public drogon::HttpController<InternalController>
{
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(InternalController::healthcheck, "/_internal/healthcheck", drogon::Get, drogon::Options);
    ADD_METHOD_TO(InternalController::deleteAll, "/_internal/delete_all", drogon::Post, drogon::Options);
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> healthcheck(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> deleteAll(drogon::HttpRequestPtr req);
};
