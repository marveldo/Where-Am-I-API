#pragma once
#include <cstddef>
#include <string>

struct DatabaseSettings {
    std::string url;            // DB_URL (e.g. on Render). When set, the fields below are ignored.
    std::string host;
    int         port;
    std::string name;
    std::string user;
    std::string password;
    int         connections;
};

struct CloudinarySettings {
    std::string cloudName;       // empty = photo uploads are turned off (trails without photos still work)
    std::string apiKey;
    std::string apiSecret;
    std::string apiUrl;          // https://api.cloudinary.com unless overridden (e.g. a mock in tests)
    std::string deliveryUrl;     // https://res.cloudinary.com unless overridden; used to check an upload exists

    bool enabled() const { return !cloudName.empty() && !apiKey.empty() && !apiSecret.empty(); }
};

struct TrailLimits {
    size_t maxBodyBytes;         // biggest request body (photos go straight to Cloudinary, not through here)
    size_t maxPoints;            // GPS points in one trail
    size_t maxMarks;             // marks in one trail
    size_t maxPhotos;            // marks with a photo in one trail
};

struct Settings {
    int                port;
    int                threads;
    std::string        host;
    std::string        environment;
    std::string        appUrl;        // the web app, for share links: <APP_URL>/t/<id>
    std::string        corsOrigin;    // Access-Control-Allow-Origin
    DatabaseSettings   db;
    CloudinarySettings cloudinary;
    TrailLimits        trails;

    bool isProduction() const { return environment == "production"; }
};


Settings* getSettings();
