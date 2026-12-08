#include "TrailsController.h"
#include "input/TrailInputs.hpp"
#include "utils/TrailJson.hpp"

Json::Value TrailsController::toJson(const TrailWithMarks& trail) const {
    return trailJson(trail, services_->settings->cloudinary.cloudName, services_->settings->appUrl);
}

Task<HttpResponsePtr> TrailsController::CreateTrail(HttpRequestPtr req) {
    auto parsed = parseCreateTrail(req->body(), services_->settings->trails);
    if (auto* errors = std::get_if<std::vector<FieldError>>(&parsed)) {
        co_return res::badRequest(*errors);
    }

    auto created = co_await services_->trailService->createTrail(std::move(std::get<CreateTrailInput>(parsed)));

    Json::Value data;
    data["trail"]      = toJson(created.trail);
    data["edit_token"] = created.editToken;   // only time it's ever sent: the app keeps it to edit or delete later
    co_return res::success(data, k201Created);
}

Task<HttpResponsePtr> TrailsController::GetTrail(HttpRequestPtr, std::string trailId) {
    auto trail = co_await services_->trailService->getTrail(trailId);
    co_return res::success(toJson(trail));
}

Task<HttpResponsePtr> TrailsController::UpdateTrail(HttpRequestPtr req, std::string trailId) {
    auto parsed = parseUpdateTrail(req->body(), services_->settings->trails);
    if (auto* errors = std::get_if<std::vector<FieldError>>(&parsed)) {
        co_return res::badRequest(*errors);
    }

    auto trail = co_await services_->trailService->updateTrail(trailId, std::move(std::get<UpdateTrailInput>(parsed)));
    co_return res::success(toJson(trail));
}

Task<HttpResponsePtr> TrailsController::DeleteTrail(HttpRequestPtr, std::string trailId) {
    if (!co_await services_->trailService->deleteTrail(trailId)) {
        co_return res::notFound("Trail not found");
    }
    co_return res::success(Json::Value());
}

// Photos don't go through this server: the app asks for a signature here, uploads the file
// straight to Cloudinary with it, then puts the returned photo_id on a mark (PUT /trails/{id}).
Task<HttpResponsePtr> TrailsController::PhotoSignature(HttpRequestPtr, std::string trailId) {
    PhotoUpload upload = services_->trailService->signPhotoUpload(trailId);

    Json::Value data;
    data["photo_id"]   = upload.photoId;
    data["upload_url"] = upload.signature.uploadUrl;
    for (size_t i = 0; i < upload.signature.fields.size(); i++) {
        data["fields"][upload.signature.fields[i].first] = upload.signature.fields[i].second;
    }
    co_return res::success(data);
}
