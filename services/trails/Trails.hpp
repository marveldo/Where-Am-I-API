#pragma once
#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include "input/TrailInputs.hpp"
#include "models/Trails.h"
#include "models/TrailMarks.h"
#include "services/media/CloudinaryService.hpp"
#include "settings/Settings.h"
#include <string>
#include <vector>

struct TrailWithMarks {
    drogon_model::trails::Trails                  trail;
    std::vector<drogon_model::trails::TrailMarks> marks;
};

// What the app needs to upload one photo straight to Cloudinary.
struct PhotoUpload {
    std::string     photoId;     // put this in the mark's photo_id once the upload has finished
    UploadSignature signature;
};

struct CreatedTrail {
    TrailWithMarks trail;
    std::string    editToken;   // shown once, never stored
};

class TrailService {
    public:
       TrailService(drogon::orm::DbClientPtr dbClient, CloudinaryService* cloudinary, const Settings& settings)
           : dbClient_(std::move(dbClient)), cloudinary_(cloudinary), photosEnabled_(settings.cloudinary.enabled()) {}

       drogon::Task<CreatedTrail> createTrail(CreateTrailInput input);

       drogon::Task<TrailWithMarks> getTrail(std::string id);

       // For EditTokenMiddleware. Throws NotFound.
       drogon::Task<std::string> getEditTokenHash(std::string id);

       drogon::Task<TrailWithMarks> updateTrail(std::string id, UpdateTrailInput input);

       drogon::Task<bool> deleteTrail(std::string id);

       // A signed upload for a new photo of this trail, stored as trails/<id>/<photo id>.
       PhotoUpload signPhotoUpload(const std::string& id) const;

       // Walking distance along the points, in metres.
       static double pathLength(const std::vector<TrailPoint>& points);

    private:
       drogon::Task<drogon_model::trails::Trails> findTrail(const std::string& id, drogon::orm::DbClientPtr client);

       drogon::Task<> deletePhotos(std::vector<std::string> publicIds);

       drogon::orm::DbClientPtr dbClient_;
       CloudinaryService* cloudinary_;
       bool photosEnabled_;
};
