#pragma once
#include <drogon/HttpMiddleware.h>
#include "services/Services.hpp"

// Lets a request through only if its X-Edit-Token header is the token the trail was created with.
// Expects the trail id as the route's first parameter.
class EditTokenMiddleware : public drogon::HttpCoroMiddleware<EditTokenMiddleware, false>
{
public:
    explicit EditTokenMiddleware(Services* service) : services_(service) {}

    drogon::Task<drogon::HttpResponsePtr> invoke(const drogon::HttpRequestPtr& req,
                                                 drogon::MiddlewareNextAwaiter&& next) override;

private:
    Services* services_;
};
