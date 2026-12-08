#pragma once
#include "utils/Validation.hpp"
#include "settings/Settings.h"
#include <cmath>
#include <cstdint>
#include <optional>
#include <regex>
#include <set>
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

// One GPS reading, as the app records it: [lat, lng, time_ms, accuracy_m]
struct TrailPoint {
    double  lat;
    double  lng;
    int64_t t   = 0;
    int64_t acc = 0;
};

struct MarkInput {
    double                     lat;
    double                     lng;
    std::optional<int64_t>     t;
    std::string                type;
    std::optional<std::string> label;
    std::optional<std::string> note;
    bool                       autoFound = false;
    std::optional<std::string> photoId;   // a photo uploaded to trails/<trail id>/<photo id>, lowercase
};

struct CreateTrailInput {
    std::string             name;
    std::optional<int64_t>  recordedAt;   // ms since 1970; now when absent
    int64_t                 durationS = 0;
    std::vector<TrailPoint> points;
    std::vector<MarkInput>  marks;
};

struct UpdateTrailInput {                 // every field optional: nullopt = leave unchanged
    std::optional<std::string>             name;
    std::optional<int64_t>                 recordedAt;
    std::optional<int64_t>                 durationS;
    std::optional<std::vector<TrailPoint>> points;
    std::optional<std::vector<MarkInput>>  marks;   // replaces every mark when given
};

namespace trail_rules {
    inline const std::set<std::string> markTypes = {"start", "left", "right", "straight", "landmark", "dest"};
    inline const std::set<std::string> markFields = {"lat", "lng", "t", "type", "label", "note", "auto", "photo_id"};
    inline const std::regex uuid(R"([0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})");
    inline constexpr int64_t MAX_TIME_MS = 32503680000000;   // year 3000
    inline constexpr int64_t MAX_DURATION_S = 10000000;      // ~115 days

    inline bool isNumber(const nlohmann::json& j) { return j.is_number() && std::isfinite(j.get<double>()); }
    inline bool inRange(const nlohmann::json& j, double min, double max) {
        return isNumber(j) && j.get<double>() >= min && j.get<double>() <= max;
    }

    // The route. Stops at the first bad point, so a broken upload doesn't produce 60,000 errors.
    inline std::optional<std::vector<TrailPoint>> points(Validator& v, const nlohmann::json* raw, const TrailLimits& limits) {
        if (!raw) return std::nullopt;
        if (!raw->is_array())            { v.addError("points", "must be an array of [lat, lng, time_ms, accuracy_m]"); return std::nullopt; }
        if (raw->size() < 2)             { v.addError("points", "must have at least 2 points"); return std::nullopt; }
        if (raw->size() > limits.maxPoints) {
            v.addError("points", "must have at most " + std::to_string(limits.maxPoints) + " points");
            return std::nullopt;
        }

        std::vector<TrailPoint> out;
        out.reserve(raw->size());
        for (size_t i = 0; i < raw->size(); i++) {
            const auto& p = (*raw)[i];
            const std::string field = "points[" + std::to_string(i) + "]";
            if (!p.is_array() || p.size() < 2 || p.size() > 4) { v.addError(field, "must be [lat, lng, time_ms, accuracy_m]"); return std::nullopt; }
            if (!inRange(p[0], -90, 90))                        { v.addError(field, "latitude must be between -90 and 90"); return std::nullopt; }
            if (!inRange(p[1], -180, 180))                      { v.addError(field, "longitude must be between -180 and 180"); return std::nullopt; }
            TrailPoint point{p[0].get<double>(), p[1].get<double>()};
            if (p.size() > 2) {
                if (!inRange(p[2], 0, MAX_TIME_MS))             { v.addError(field, "time must be milliseconds since 1970"); return std::nullopt; }
                point.t = std::llround(p[2].get<double>());
            }
            if (p.size() > 3) {
                if (!inRange(p[3], 0, 100000))                  { v.addError(field, "accuracy must be between 0 and 100000 metres"); return std::nullopt; }
                point.acc = std::llround(p[3].get<double>());
            }
            out.push_back(point);
        }
        return out;
    }

    // Photos are uploaded straight to Cloudinary (POST /trails/{id}/photos/signature), so a mark only
    // carries the photo's id. That needs the trail to exist first: no photos when creating.
    inline std::optional<std::vector<MarkInput>> marks(Validator& v, const nlohmann::json* raw, const TrailLimits& limits,
                                                       bool allowPhotos) {
        if (!raw) return std::nullopt;
        if (!raw->is_array())            { v.addError("marks", "must be an array"); return std::nullopt; }
        if (raw->size() > limits.maxMarks) {
            v.addError("marks", "must have at most " + std::to_string(limits.maxMarks) + " marks");
            return std::nullopt;
        }

        std::vector<MarkInput> out;
        size_t photos = 0;
        const size_t errorsBefore = v.errors().size();
        for (size_t i = 0; i < raw->size(); i++) {
            const auto& m = (*raw)[i];
            const std::string at = "marks[" + std::to_string(i) + "]";
            if (!m.is_object()) { v.addError(at, "must be an object"); continue; }
            for (const auto& [key, _] : m.items())
                if (!markFields.count(key)) v.addError(at + "." + key, "is not allowed");

            MarkInput mark{};
            if (!m.contains("lat") || !inRange(m["lat"], -90, 90))    v.addError(at + ".lat", "must be a number between -90 and 90");
            else mark.lat = m["lat"].get<double>();
            if (!m.contains("lng") || !inRange(m["lng"], -180, 180))  v.addError(at + ".lng", "must be a number between -180 and 180");
            else mark.lng = m["lng"].get<double>();

            if (!m.contains("type") || !m["type"].is_string() || !markTypes.count(m["type"].get<std::string>()))
                v.addError(at + ".type", "must be one of: start, left, right, straight, landmark, dest");
            else mark.type = m["type"].get<std::string>();

            if (m.contains("t") && !m["t"].is_null()) {
                if (!inRange(m["t"], 0, MAX_TIME_MS)) v.addError(at + ".t", "must be milliseconds since 1970");
                else if (m["t"].get<double>() > 0) mark.t = std::llround(m["t"].get<double>());
            }

            const auto text = [&](const char* field, size_t max, std::optional<std::string>& out) {
                if (!m.contains(field) || m[field].is_null()) return;
                if (!m[field].is_string()) { v.addError(at + "." + field, "must be a string"); return; }
                auto value = m[field].get<std::string>();
                if (value.size() > max) { v.addError(at + "." + field, "must be at most " + std::to_string(max) + " characters"); return; }
                if (!value.empty()) out = std::move(value);
            };
            text("label", 60, mark.label);
            text("note", 400, mark.note);

            if (m.contains("auto") && !m["auto"].is_null()) {
                if (!m["auto"].is_boolean()) v.addError(at + ".auto", "must be true or false");
                else mark.autoFound = m["auto"].get<bool>();
            }

            if (m.contains("photo_id") && !m["photo_id"].is_null()) {
                if (!allowPhotos) {
                    v.addError(at + ".photo_id", "add photos after the trail is created (POST /trails/{id}/photos/signature)");
                } else if (!m["photo_id"].is_string() || !std::regex_match(m["photo_id"].get<std::string>(), uuid)) {
                    v.addError(at + ".photo_id", "must be the photo_id from a photo signature");
                } else {
                    std::string id = m["photo_id"].get<std::string>();
                    std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return std::tolower(c); });
                    mark.photoId = std::move(id);   // lowercase, the way Postgres returns UUIDs
                    photos++;
                }
            }
            out.push_back(std::move(mark));
        }
        if (photos > limits.maxPhotos)
            v.addError("marks", "must have at most " + std::to_string(limits.maxPhotos) + " photos");
        if (v.errors().size() > errorsBefore) return std::nullopt;
        return out;
    }
}

inline ParseResult<CreateTrailInput> parseCreateTrail(std::string_view raw, const TrailLimits& limits) {
    return parseInput<CreateTrailInput>(raw, [&](Validator& v) {
        v.onlyAllow({"name", "recorded_at", "duration_s", "points", "marks"});
        auto name     = v.requiredString("name", 1, 80);
        auto recorded = v.optionalInt("recorded_at", 0, trail_rules::MAX_TIME_MS);
        auto duration = v.optionalInt("duration_s", 0, trail_rules::MAX_DURATION_S);
        auto points   = trail_rules::points(v, v.raw("points", true), limits);
        auto marks    = trail_rules::marks(v, v.raw("marks", false), limits, false);
        return CreateTrailInput{name.value_or(""), recorded, duration.value_or(0),
                                points.value_or(std::vector<TrailPoint>{}), marks.value_or(std::vector<MarkInput>{})};
    });
}

inline ParseResult<UpdateTrailInput> parseUpdateTrail(std::string_view raw, const TrailLimits& limits) {
    return parseInput<UpdateTrailInput>(raw, [&](Validator& v) {
        v.onlyAllow({"name", "recorded_at", "duration_s", "points", "marks"});
        UpdateTrailInput in{
            v.optionalString("name", 1, 80),
            v.optionalInt("recorded_at", 0, trail_rules::MAX_TIME_MS),
            v.optionalInt("duration_s", 0, trail_rules::MAX_DURATION_S),
            trail_rules::points(v, v.raw("points", false), limits),
            trail_rules::marks(v, v.raw("marks", false), limits, true),
        };
        if (v.ok() && !in.name && !in.recordedAt && !in.durationS && !in.points && !in.marks)
            v.addError("body", "must contain at least one field to update");
        return in;
    });
}
