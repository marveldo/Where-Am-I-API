#pragma once
#include "trails/Trails.hpp"
#include "media/CloudinaryService.hpp"
#include "settings/Settings.h"
#include <drogon/orm/DbClient.h>

class Services {
    public:
        const Settings* settings;
        CloudinaryService* cloudinaryService;
        TrailService* trailService;

    explicit Services(drogon::orm::DbClientPtr dbClient, const Settings& settings) : settings(&settings) {
        cloudinaryService = new CloudinaryService(
            settings.cloudinary.cloudName,
            settings.cloudinary.apiKey,
            settings.cloudinary.apiSecret,
            settings.cloudinary.apiUrl,
            settings.cloudinary.deliveryUrl
        );
        trailService = new TrailService(dbClient, cloudinaryService, settings);
    }

    ~Services() {
        delete trailService;
        delete cloudinaryService;
    }
};

Services* getServices(drogon::orm::DbClientPtr dbClient, const Settings& settings);
