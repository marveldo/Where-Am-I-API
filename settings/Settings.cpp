#include "Settings.h"
#include "../utils/dotenv.hpp"
#include <memory>
#include <stdexcept>

namespace {
    std::unique_ptr<Settings> g_settings;

    int toInt(const std::string& key, const std::string& fallback) {
        const std::string raw = dotenv::get_or(key, fallback);
        try { return std::stoi(raw); }
        catch (...) { throw std::runtime_error(key + " must be a number, got '" + raw + "'"); }
    }

    size_t toSize(const std::string& key, const std::string& fallback, size_t min = 1) {
        const int value = toInt(key, fallback);
        if (value < static_cast<int>(min)) throw std::runtime_error(key + " must be at least " + std::to_string(min));
        return static_cast<size_t>(value);
    }

    std::string withoutTrailingSlash(std::string url) {
        while (!url.empty() && url.back() == '/') url.pop_back();
        return url;
    }
}

Settings* getSettings() {
    if (g_settings) return g_settings.get();

    dotenv::load_dotenv();
    auto s = std::make_unique<Settings>();
    s->port        = toInt("PORT", "10000");
    s->threads     = toInt("THREADS", "4");
    s->environment = dotenv::get_or("APP_ENV", "development");
    s->host        = dotenv::get_or("APP_HOST", "127.0.0.1");
    s->appUrl      = withoutTrailingSlash(dotenv::get_or("APP_URL", ""));
    s->corsOrigin  = dotenv::get_or("CORS_ORIGIN", "*");
    // Either one connection URL (Render) or separate fields (local .env).
    s->db.url         = dotenv::get_or("DB_URL", "");
    if (s->db.url.empty()) {
        s->db.host     = dotenv::require("DB_HOST");
        s->db.port     = toInt("DB_PORT", "5432");
        s->db.name     = dotenv::require("DB_NAME");
        s->db.user     = dotenv::require("DB_USER");
        s->db.password = dotenv::require("DB_PASSWORD");
    }
    s->db.connections = toInt("DB_CONNECTIONS", "4");
    s->cloudinary.cloudName = dotenv::get_or("CLOUDINARY_CLOUD_NAME", "");
    s->cloudinary.apiKey    = dotenv::get_or("CLOUDINARY_API_KEY", "");
    s->cloudinary.apiSecret = dotenv::get_or("CLOUDINARY_API_SECRET", "");
    s->cloudinary.apiUrl    = dotenv::get_or("CLOUDINARY_API_URL", "https://api.cloudinary.com");
    s->cloudinary.deliveryUrl = dotenv::get_or("CLOUDINARY_DELIVERY_URL", "https://res.cloudinary.com");
    s->trails.maxBodyBytes  = toSize("TRAIL_MAX_MB", "2") * 1024 * 1024;
    s->trails.maxPoints     = toSize("TRAIL_MAX_POINTS", "60000", 2);
    s->trails.maxMarks      = toSize("TRAIL_MAX_MARKS", "300");
    s->trails.maxPhotos     = toSize("TRAIL_MAX_PHOTOS", "50", 0);

    if (s->port < 1 || s->port > 65535) throw std::runtime_error("PORT out of range");
    if (s->isProduction() && !s->cloudinary.enabled())
        LOG_WARN << "CLOUDINARY_* is not set: photo uploads are turned off";

    g_settings = std::move(s);
    return g_settings.get();
}
