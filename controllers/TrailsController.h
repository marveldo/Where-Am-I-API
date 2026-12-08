#pragma once

#include <drogon/HttpController.h>

#include "services/Services.hpp"

#include "Api.hpp"

using namespace drogon;

// A trail id in a URL: a UUID like 3f2b8c1e-9a4d-4e7f-b2c1-0d9e8f7a6b5c
#define TRAIL_ID "([0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})"

// Shared trails. Reading is public (anyone with the link); changing, deleting and adding photos
// need the X-Edit-Token the trail was created with.
class TrailsController : public drogon::HttpController<TrailsController, false>
{
  public:
    explicit TrailsController(Services* srv) : services_(srv) {}

    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(TrailsController::CreateTrail, API_V1 + "/trails", Post, "CreateTrailRateLimit");
    ADD_METHOD_VIA_REGEX(TrailsController::GetTrail, API_V1 + "/trails/" TRAIL_ID, Get);
    ADD_METHOD_VIA_REGEX(TrailsController::UpdateTrail, API_V1 + "/trails/" TRAIL_ID, Put, "TrailEditRateLimit", "EditTokenMiddleware");
    ADD_METHOD_VIA_REGEX(TrailsController::DeleteTrail, API_V1 + "/trails/" TRAIL_ID, Delete, "TrailEditRateLimit", "EditTokenMiddleware");
    ADD_METHOD_VIA_REGEX(TrailsController::PhotoSignature, API_V1 + "/trails/" TRAIL_ID "/photos/signature", Post, "PhotoSignatureRateLimit", "EditTokenMiddleware");
    METHOD_LIST_END

    Task<HttpResponsePtr> CreateTrail(HttpRequestPtr req);
    Task<HttpResponsePtr> GetTrail(HttpRequestPtr req, std::string trailId);
    Task<HttpResponsePtr> UpdateTrail(HttpRequestPtr req, std::string trailId);
    Task<HttpResponsePtr> DeleteTrail(HttpRequestPtr req, std::string trailId);
    Task<HttpResponsePtr> PhotoSignature(HttpRequestPtr req, std::string trailId);

  private:
    Json::Value toJson(const TrailWithMarks& trail) const;

    Services* services_;
};
