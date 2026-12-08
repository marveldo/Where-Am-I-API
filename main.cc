#include <drogon/drogon.h>
#include "settings/Settings.h"
#include "controllers/TrailsController.h"
#include "services/Services.hpp"
#include "bootstrap/Bootstrap.hpp"
#include "utils/Errors.hpp"
#include "utils/ApiDocs.hpp"
#include "middleware/EditTokenMiddleware.hpp"


using namespace drogon;
int main() {

    AppContext* ctx = nullptr;

    try {
        ctx = bootstrap();
    } catch (const std::exception& e) {
        LOG_ERROR << "Failed to bootstrap application: " << e.what();
        return 1;
    }
    drogon::app().addListener(ctx->settings->host, ctx->settings->port);
    LOG_INFO << "Starting server on port " << ctx->settings->port << " with " << ctx->settings->threads << " threads in " << ctx->settings->environment << " mode.";
    drogon::app().setThreadNum(ctx->settings->threads);
    // No setFloatPrecisionInJson: it would round every latitude/longitude in the responses.
    drogon::app().setClientMaxBodySize(ctx->settings->trails.maxBodyBytes);
    drogon::app().setClientMaxMemoryBodySize(ctx->settings->trails.maxBodyBytes);

    const std::string corsOrigin = ctx->settings->corsOrigin;
    drogon::app().registerPreSendingAdvice([corsOrigin](const HttpRequestPtr &req, const HttpResponsePtr &resp) {
        resp->addHeader("Access-Control-Allow-Origin", corsOrigin);
        resp->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        resp->addHeader("Access-Control-Allow-Headers", "Content-Type, X-Edit-Token");
        resp->addHeader("Access-Control-Max-Age", "86400");

        const auto us = trantor::Date::now().microSecondsSinceEpoch() - req->creationDate().microSecondsSinceEpoch();
        LOG_INFO << "Request: " << req->methodString() << " " << req->path() << ", Response: " << resp->statusCode()
                 << ", took " << us << "us";
    });
    // Browsers ask first (an OPTIONS "preflight") before a PUT, a DELETE or a JSON POST from the
    // web app's own domain. Drogon's regex routes answer that with 404, so answer it here; the
    // advice above adds the CORS headers.
    drogon::app().registerPreRoutingAdvice([](const HttpRequestPtr &req, AdviceCallback &&answer, AdviceChainCallback &&pass) {
        if (req->method() != Options) return pass();
        auto resp = HttpResponse::newHttpResponse();
        resp->setStatusCode(k204NoContent);
        answer(resp);
    });
    drogon::app().registerHandler("/", [](HttpRequestPtr req) -> Task<HttpResponsePtr> {
        Json::Value json;
        json["message"] = "Where Am I trails API";
        json["status"]  = "success";
        co_return HttpResponse::newHttpJsonResponse(json);

    },{Get});

    // For an uptime pinger (cron-job.org every 10 minutes). One ping keeps the free Render service
    // awake, and its real read from the trails table counts as database activity, so a hosted
    // database that pauses idle projects (Supabase Free) stays active too. Answers 503 when the
    // database doesn't, so the pinger reports "server up, database down" as a failure.
    // Render's own health check stays on "/", so a database outage doesn't restart the server.
    drogon::orm::DbClientPtr db = ctx->db;
    drogon::app().registerHandler("/healthz", [db](HttpRequestPtr req) -> Task<HttpResponsePtr> {
        Json::Value json;
        try {
            // With no open connection, a query would wait for a reconnect, past the pinger's
            // 30-second limit; answer at once instead.
            if (!db->hasAvailableConnections()) throw std::runtime_error("no open database connection");
            co_await db->execSqlCoro("SELECT id FROM trails LIMIT 1");
            json["status"]   = "ok";
            json["database"] = "ok";
            auto ok = HttpResponse::newHttpJsonResponse(json);
            ok->addHeader("Cache-Control", "no-store");
            co_return ok;
        } catch (const std::exception& e) {
            LOG_ERROR << "Health check: database unreachable: " << e.what();
        }
        json["status"]   = "error";
        json["database"] = "unreachable";
        auto down = HttpResponse::newHttpJsonResponse(json);
        down->setStatusCode(k503ServiceUnavailable);
        down->addHeader("Cache-Control", "no-store");
        co_return down;
    }, {Get, Head});

    registerApiDocs();   // GET /openapi.json and GET /docs

    Services* service = getServices(ctx->db, *ctx->settings);
    drogon::app().registerMiddleware(std::make_shared<EditTokenMiddleware>(service));
    drogon::app().registerController(std::make_shared<TrailsController>(service));
    drogon::app().setExceptionHandler(handleException);
    drogon::app().setCustom404Page(res::notFound("Route not found"));
    drogon::app().run();

    delete ctx;
    return 0;
}
