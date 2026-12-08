#include "Trails.hpp"
#include <drogon/orm/CoroMapper.h>
#include <drogon/utils/Utilities.h>
#include <nlohmann/json.hpp>
#include <trantor/utils/Logger.h>
#include "utils/DbTransaction.hpp"
#include "utils/Errors.hpp"
#include "utils/Token.hpp"
#include <numbers>
#include <set>

using namespace drogon::orm;
using namespace drogon_model::trails;
using drogon::Task;
using std::vector;

namespace {
    std::string publicId(const std::string& trailId, const std::string& photoId) {
        return "trails/" + trailId + "/" + photoId;
    }

    // 7 decimal places is about 1 cm: more is GPS noise and wasted bytes.
    double round7(double v) { return std::round(v * 1e7) / 1e7; }

    // The whole route goes in one JSONB column: [[lat, lng, time_ms, accuracy_m], ...]
    std::string pointsJson(const vector<TrailPoint>& points) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& p : points) list.push_back({round7(p.lat), round7(p.lng), p.t, p.acc});
        return list.dump();
    }

    trantor::Date fromMs(int64_t ms) { return trantor::Date(ms * 1000); }

    void setPoints(Trails& trail, const vector<TrailPoint>& points) {
        trail.setPoints(pointsJson(points));
        trail.setPointCount(static_cast<int32_t>(points.size()));
        trail.setDistanceM(TrailService::pathLength(points));
    }

    TrailMarks toMark(const std::string& trailId, size_t seq, const MarkInput& in) {
        TrailMarks mark;
        mark.setTrailId(trailId);
        mark.setSeq(static_cast<int32_t>(seq));
        mark.setLat(round7(in.lat));
        mark.setLng(round7(in.lng));
        mark.setType(in.type);
        mark.setAuto(in.autoFound);
        if (in.t)                   mark.setMarkedAt(fromMs(*in.t));
        if (in.label)               mark.setLabel(*in.label);
        if (in.note)                mark.setNote(*in.note);
        if (in.photoId)             mark.setPhotoId(*in.photoId);
        return mark;
    }

    Task<> insertMarks(DbClientPtr client, const std::string& trailId, const vector<MarkInput>& marks) {
        CoroMapper<TrailMarks> mapper(client);
        for (size_t i = 0; i < marks.size(); i++) co_await mapper.insert(toMark(trailId, i, marks[i]));
    }

    Criteria marksOf(const std::string& trailId) {
        return Criteria(TrailMarks::Cols::_trail_id, CompareOperator::EQ, trailId);
    }

    Criteria photosOf(const std::string& trailId) {
        return marksOf(trailId) && Criteria(TrailMarks::Cols::_photo_id, CompareOperator::IsNotNull);
    }

}

double TrailService::pathLength(const vector<TrailPoint>& points) {
    constexpr double R = 6371000, RAD = std::numbers::pi / 180;
    double total = 0;
    for (size_t i = 1; i < points.size(); i++) {
        const auto& a = points[i - 1];
        const auto& b = points[i];
        const double dLat = (b.lat - a.lat) * RAD, dLng = (b.lng - a.lng) * RAD;
        const double h = std::pow(std::sin(dLat / 2), 2) +
                         std::cos(a.lat * RAD) * std::cos(b.lat * RAD) * std::pow(std::sin(dLng / 2), 2);
        total += 2 * R * std::asin(std::min(1.0, std::sqrt(h)));
    }
    return total;
}

Task<Trails> TrailService::findTrail(const std::string& id, DbClientPtr client) {
    CoroMapper<Trails> trails(client);
    try {
        co_return co_await trails.findByPrimaryKey(id);
    } catch (const UnexpectedRows&) {
        throw NotFound("Trail not found");
    }
}

Task<TrailWithMarks> TrailService::getTrail(std::string id) {
    auto trail = co_await findTrail(id, dbClient_);
    CoroMapper<TrailMarks> marks(dbClient_);
    co_return TrailWithMarks{trail, co_await marks.orderBy(TrailMarks::Cols::_seq).findBy(marksOf(id))};
}

Task<std::string> TrailService::getEditTokenHash(std::string id) {
    auto trail = co_await findTrail(id, dbClient_);
    co_return trail.getValueOfEditTokenHash();
}

PhotoUpload TrailService::signPhotoUpload(const std::string& id) const {
    if (!photosEnabled_) throw BadRequest("This server isn't set up to store photos.");
    const std::string photoId = drogon::utils::getUuid();
    return PhotoUpload{photoId, cloudinary_->signUpload(publicId(id, photoId), CloudinaryService::PHOTO_SIZE)};
}

Task<> TrailService::deletePhotos(vector<std::string> publicIds) {
    // Photo ids are UUIDs, all the same length, so a photo's public id is never the prefix of another's.
    for (const auto& id : publicIds) {
        try {
            co_await cloudinary_->deleteByPrefix(id);
        } catch (const std::exception& e) {
            LOG_WARN << "Could not delete photo " << id << ": " << e.what();
        }
    }
}

Task<CreatedTrail> TrailService::createTrail(CreateTrailInput input) {
    const std::string id = drogon::utils::getUuid();
    const std::string secret = token::newSecret();

    Trails trail;
    trail.setId(id);
    trail.setEditTokenHash(token::sha256Hex(secret));
    trail.setName(input.name);
    trail.setRecordedAt(input.recordedAt ? fromMs(*input.recordedAt) : trantor::Date::now());
    trail.setDurationS(static_cast<int32_t>(input.durationS));
    setPoints(trail, input.points);

    auto tx = co_await dbClient_->newTransactionCoro();
    try {
        CoroMapper<Trails> trails(tx);
        co_await trails.insert(trail);
        co_await insertMarks(tx, id, input.marks);
    } catch (...) {
        tx->rollback();
        throw;
    }
    if (!co_await CommitAwaiter(std::move(tx))) throw std::runtime_error("Transaction failed to commit");

    co_return CreatedTrail{co_await getTrail(id), secret};
}

Task<TrailWithMarks> TrailService::updateTrail(std::string id, UpdateTrailInput input) {
    auto trail = co_await findTrail(id, dbClient_);

    vector<std::string> removed;
    if (input.marks) {

        CoroMapper<TrailMarks> marks(dbClient_);
        std::set<std::string> existing, used;
        for (const auto& m : co_await marks.findBy(photosOf(id))) existing.insert(m.getValueOfPhotoId());
        for (size_t i = 0; i < input.marks->size(); i++) {
            const auto& photo = (*input.marks)[i].photoId;
            if (!photo) continue;
            const std::string field = "marks[" + std::to_string(i) + "].photo_id";
            if (used.count(*photo)) throw BadRequest(field + " is already used by another mark");
            if (!existing.count(*photo)) {
                if (!photosEnabled_) throw BadRequest("This server isn't set up to store photos.");
                if (!co_await cloudinary_->exists(publicId(id, *photo)))
                    throw BadRequest(field + ": no uploaded photo found. Upload it with a signature from "
                                             "POST /trails/{id}/photos/signature first");
            }
            used.insert(*photo);
        }
        for (const auto& photo : existing)
            if (!used.count(photo)) removed.push_back(publicId(id, photo));
    }

    if (input.name)       trail.setName(*input.name);
    if (input.recordedAt) trail.setRecordedAt(fromMs(*input.recordedAt));
    if (input.durationS)  trail.setDurationS(static_cast<int32_t>(*input.durationS));
    if (input.points)     setPoints(trail, *input.points);
    trail.setUpdatedAt(trantor::Date::now());   // so the row is saved (and updated_at moves) when only the marks change

    auto tx = co_await dbClient_->newTransactionCoro();
    try {
        CoroMapper<Trails> trails(tx);
        co_await trails.update(trail);
        if (input.marks) {
            CoroMapper<TrailMarks> marks(tx);
            co_await marks.deleteBy(marksOf(id));
            co_await insertMarks(tx, id, *input.marks);
        }
    } catch (...) {
        tx->rollback();
        throw;
    }
    if (!co_await CommitAwaiter(std::move(tx))) throw std::runtime_error("Transaction failed to commit");

    co_await deletePhotos(removed);
    co_return co_await getTrail(id);
}

Task<bool> TrailService::deleteTrail(std::string id) {
    CoroMapper<TrailMarks> marks(dbClient_);
    const bool hasPhotos = co_await marks.count(photosOf(id)) > 0;

    CoroMapper<Trails> trails(dbClient_);
    if (co_await trails.deleteByPrimaryKey(id) == 0) co_return false;   // marks go with it (ON DELETE CASCADE)

    if (hasPhotos) {
        try {
            co_await cloudinary_->deleteByPrefix("trails/" + id + "/");
        } catch (const std::exception& e) {
            LOG_WARN << "Trail " << id << " deleted, but its photos could not be: " << e.what();
        }
    }
    co_return true;
}
