#include "EditTokenMiddleware.hpp"
#include "controllers/Api.hpp"
#include "utils/Errors.hpp"
#include "utils/Token.hpp"
#include <optional>

using namespace drogon;

Task<HttpResponsePtr> EditTokenMiddleware::invoke(const HttpRequestPtr& req, MiddlewareNextAwaiter&& next) {
    const auto& params = req->getRoutingParameters();
    if (params.empty()) {
        co_return res::error(k400BadRequest, "Trail id is required");
    }

    const std::string& secret = req->getHeader("x-edit-token");
    if (secret.empty()) {
        co_return res::error(k401Unauthorized, "The X-Edit-Token header is required to change a trail");
    }

    std::string storedHash;
    std::optional<AppError> failure;
    try {
        storedHash = co_await services_->trailService->getEditTokenHash(params[0]);
    } catch (const AppError& e) {
        failure = e;
    }
    if (failure) {
        co_return res::error(failure->status, failure->what());
    }

    if (!token::matches(secret, storedHash)) {
        co_return res::error(k403Forbidden, "Only the person who shared this trail can change it");
    }
    co_return co_await next;
}
