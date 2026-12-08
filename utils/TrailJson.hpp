#pragma once
#include <json/json.h>
#include <memory>
#include <string>
#include "services/trails/Trails.hpp"

// A trail as the API sends it: the models' own toJson(), plus what they can't know.
inline Json::Value trailJson(const TrailWithMarks& t, const std::string& cloudName, const std::string& appUrl) {
    Json::Value json = t.trail.toJson();
    json.removeMember("edit_token_hash");   // never leaves the server

    // The JSONB column comes back as text: send it as a real array.
    Json::Value points;
    const std::string& raw = t.trail.getValueOfPoints();
    std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
    if (!reader->parse(raw.data(), raw.data() + raw.size(), &points, nullptr)) points = Json::arrayValue;
    json["points"] = points;

    Json::Value marks(Json::arrayValue);
    for (const auto& m : t.marks) {
        Json::Value mark = m.toJson();
        if (m.getPhotoId() && !cloudName.empty()) {
            mark["photo_url"] = "https://res.cloudinary.com/" + cloudName + "/image/upload/f_auto,q_auto/trails/" +
                                t.trail.getValueOfId() + "/" + m.getValueOfPhotoId();
        }
        marks.append(mark);
    }
    json["marks"] = marks;

    if (!appUrl.empty()) json["share_url"] = appUrl + "/t/" + t.trail.getValueOfId();
    return json;
}
