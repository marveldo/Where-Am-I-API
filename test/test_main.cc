#define DROGON_TEST_MAIN
#include <drogon/drogon_test.h>
#include <drogon/drogon.h>
#include "input/TrailInputs.hpp"
#include "utils/Token.hpp"

namespace {
    const TrailLimits LIMITS{2 * 1024 * 1024, 1000, 10, 2};
    const std::string PHOTO = "3f2b8c1e-9a4d-4e7f-b2c1-0d9e8f7a6b5c";

    template <typename T>
    bool hasError(const ParseResult<T>& result, const std::string& field) {
        const auto* errors = std::get_if<std::vector<FieldError>>(&result);
        if (!errors) return false;
        for (const auto& e : *errors) if (e.field == field) return true;
        return false;
    }

    const std::string ROUTE = R"("points": [[6.58, 3.38, 1765000000000, 5], [6.581, 3.381, 1765000010000, 6]])";
}

DROGON_TEST(CreateTrailAcceptsTheAppsFormat)
{
    auto result = parseCreateTrail(R"({
        "name": "Tunde's house from Ojota bus stop", "recorded_at": 1765000000000, "duration_s": 600, )" + ROUTE + R"(,
        "marks": [
            {"lat": 6.581, "lng": 3.381, "t": 1765000005000, "type": "right", "note": "Blue gate"},
            {"lat": 6.58, "lng": 3.38, "type": "start", "auto": true}
        ]})", LIMITS);
    REQUIRE(std::holds_alternative<CreateTrailInput>(result));
    const auto& in = std::get<CreateTrailInput>(result);
    CHECK(in.points.size() == 2);
    CHECK(in.points[1].acc == 6);
    CHECK(in.marks.size() == 2);
    CHECK(in.marks[0].note == "Blue gate");
    CHECK(!in.marks[0].photoId);
    CHECK(in.marks[1].autoFound);
}

DROGON_TEST(CreateTrailRejectsBadInput)
{
    CHECK(hasError(parseCreateTrail(R"({"points": []})", LIMITS), "name"));
    CHECK(hasError(parseCreateTrail(R"({"name": "x", "points": [[6.5, 3.3]]})", LIMITS), "points"));
    CHECK(hasError(parseCreateTrail(R"({"name": "x", "points": [[6.5, 3.3], [95, 3.3]]})", LIMITS), "points[1]"));
    CHECK(hasError(parseCreateTrail(R"({"name": "x", "owner": "me", )" + ROUTE + "}", LIMITS), "owner"));
    CHECK(hasError(parseCreateTrail(R"({"name": "x", )" + ROUTE + R"(, "marks": [{"lat": 1, "lng": 1, "type": "fly"}]})", LIMITS), "marks[0].type"));
    CHECK(hasError(parseCreateTrail(R"({"name": "x", )" + ROUTE + R"(, "marks": [{"lat": 1, "lng": 1, "type": "left", "colour": "red"}]})", LIMITS), "marks[0].colour"));
    // Photos need the trail to exist (they're uploaded to its folder), so none on create.
    CHECK(hasError(parseCreateTrail(R"({"name": "x", )" + ROUTE + R"(, "marks": [{"lat": 1, "lng": 1, "type": "left", "photo_id": ")" + PHOTO + R"("}]})", LIMITS), "marks[0].photo_id"));
    // The old way (the picture itself in the trail) is gone.
    CHECK(hasError(parseCreateTrail(R"({"name": "x", )" + ROUTE + R"(, "marks": [{"lat": 1, "lng": 1, "type": "left", "photo": "data:image/png;base64,AAAA"}]})", LIMITS), "marks[0].photo"));
}

DROGON_TEST(UpdateTrail)
{
    CHECK(hasError(parseUpdateTrail("{}", LIMITS), "body"));
    auto rename = parseUpdateTrail(R"({"name": "New name"})", LIMITS);
    REQUIRE(std::holds_alternative<UpdateTrailInput>(rename));
    CHECK(std::get<UpdateTrailInput>(rename).name == "New name");
    CHECK(!std::get<UpdateTrailInput>(rename).marks);

    auto photo = parseUpdateTrail(R"({"marks": [{"lat": 1, "lng": 1, "type": "left", "photo_id": "3F2B8C1E-9A4D-4E7F-B2C1-0D9E8F7A6B5C"}]})", LIMITS);
    REQUIRE(std::holds_alternative<UpdateTrailInput>(photo));
    CHECK(std::get<UpdateTrailInput>(photo).marks->at(0).photoId == PHOTO);   // lowercased

    CHECK(hasError(parseUpdateTrail(R"({"marks": [{"lat": 1, "lng": 1, "type": "left", "photo_id": "not-a-uuid"}]})", LIMITS), "marks[0].photo_id"));
    const std::string m = R"({"lat": 1, "lng": 1, "type": "left", "photo_id": ")" + PHOTO + R"("})";
    CHECK(hasError(parseUpdateTrail(R"({"marks": [)" + m + "," + m + "," + m + "]}", LIMITS), "marks"));   // more than 2 photos
}

DROGON_TEST(Tokens)
{
    token::init();
    const auto secret = token::newSecret();
    CHECK(secret.size() == 43);
    CHECK(token::newSecret() != secret);
    const auto hash = token::sha256Hex(secret);
    CHECK(hash.size() == 64);
    CHECK(token::matches(secret, hash));
    CHECK(!token::matches(secret + "x", hash));
    CHECK(!token::matches("", hash));
}

int main(int argc, char** argv)
{
    using namespace drogon;

    std::promise<void> p1;
    std::future<void> f1 = p1.get_future();

    // Start the main loop on another thread
    std::thread thr([&]() {
        // Queues the promise to be fulfilled after starting the loop
        app().getLoop()->queueInLoop([&p1]() { p1.set_value(); });
        app().run();
    });

    // The future is only satisfied after the event loop started
    f1.get();
    int status = test::run(argc, argv);

    // Ask the event loop to shutdown and wait
    app().getLoop()->queueInLoop([]() { app().quit(); });
    thr.join();
    return status;
}
