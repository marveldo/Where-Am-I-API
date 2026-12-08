#pragma once
#include <drogon/HttpMiddleware.h>

// Rate limits for single routes (the limits themselves are in utils/RateLimit.hpp).
// Add one to a route's middleware list, e.g. "TrailEditRateLimit", "EditTokenMiddleware".

// New trails: one shared allowance for everyone (there are no accounts to key on).
class CreateTrailRateLimit : public drogon::HttpCoroMiddleware<CreateTrailRateLimit> {
public:
    drogon::Task<drogon::HttpResponsePtr> invoke(const drogon::HttpRequestPtr& req, drogon::MiddlewareNextAwaiter&& next) override;
};

// Photo upload signatures: per trail id. Goes before EditTokenMiddleware.
class PhotoSignatureRateLimit : public drogon::HttpCoroMiddleware<PhotoSignatureRateLimit> {
public:
    drogon::Task<drogon::HttpResponsePtr> invoke(const drogon::HttpRequestPtr& req, drogon::MiddlewareNextAwaiter&& next) override;
};

// Updates and deletes: per trail id. Goes before EditTokenMiddleware, so token guesses are limited too.
class TrailEditRateLimit : public drogon::HttpCoroMiddleware<TrailEditRateLimit> {
public:
    drogon::Task<drogon::HttpResponsePtr> invoke(const drogon::HttpRequestPtr& req, drogon::MiddlewareNextAwaiter&& next) override;
};
