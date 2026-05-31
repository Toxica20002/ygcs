#include "InternalController.h"
#include "../AppContext.h"
#include "../adapters/presenters/GcsJsonPresenter.h"

using namespace drogon;

Task<HttpResponsePtr> InternalController::healthcheck(HttpRequestPtr /*req*/)
{
    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(k200OK);
    resp->setBody("OK");
    co_return resp;
}

Task<HttpResponsePtr> InternalController::deleteAll(HttpRequestPtr /*req*/)
{
    auto &ctx = AppContext::instance();
    auto result = ctx.repo->deleteAllFiles();
    if (!result.ok())
    {
        auto resp = HttpResponse::newHttpJsonResponse(
            adapters::makeErrorResponse(500, "failed to delete all files"));
        resp->setStatusCode(k500InternalServerError);
        co_return resp;
    }
    ctx.uploads->clearSessions();
    Json::Value v;
    v["message"] = "All files deleted successfully";
    auto resp = HttpResponse::newHttpJsonResponse(v);
    resp->setStatusCode(k200OK);
    co_return resp;
}
