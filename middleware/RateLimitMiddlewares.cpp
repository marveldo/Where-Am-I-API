#include "RateLimitMiddlewares.hpp"
#include "utils/RateLimit.hpp"
#include <drogon/drogon.h>

using namespace drogon;

namespace {
    Task<HttpResponsePtr> limitBy(KeyedRateLimiter& limiter, const std::string& key, const char* message,
                                  MiddlewareNextAwaiter&& next) {
        if (!key.empty() && !limiter.allow(key)) co_return tooManyRequests(limiter, message);
        co_return co_await next;
    }
}

Task<HttpResponsePtr> CreateTrailRateLimit::invoke(const HttpRequestPtr&, MiddlewareNextAwaiter&& next) {
    co_return co_await limitBy(limits::createTrail(), "everyone",
                               "Lots of trails are being shared right now. Try again in a moment.", std::move(next));
}

Task<HttpResponsePtr> PhotoSignatureRateLimit::invoke(const HttpRequestPtr& req, MiddlewareNextAwaiter&& next) {
    const auto& params = req->getRoutingParameters();
    co_return co_await limitBy(limits::photoSignature(), params.empty() ? "" : params[0],
                               "Too many photo uploads for this trail in the last hour. Try again later.", std::move(next));
}

Task<HttpResponsePtr> TrailEditRateLimit::invoke(const HttpRequestPtr& req, MiddlewareNextAwaiter&& next) {
    const auto& params = req->getRoutingParameters();
    co_return co_await limitBy(limits::editTrail(), params.empty() ? "" : params[0],
                               "This trail is being changed too often. Wait a minute.", std::move(next));
}
