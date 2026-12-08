#pragma once
#include <drogon/HttpClient.h>
#include <drogon/utils/coroutine.h>
#include <atomic>
#include <string>
#include <utility>
#include <vector>

using Params = std::vector<std::pair<std::string, std::string>>;

struct UploadSignature {
    std::string uploadUrl;
    Params fields;
};

// An image the server uploads itself (pictures extracted from PDFs).
struct ImageUpload {
    std::string publicId;
    const std::string* data;   // the encoded file; must stay alive until the upload finishes
    std::string mime;          // e.g. image/png
};

class CloudinaryService {
public:
    CloudinaryService(std::string cloudName, std::string apiKey, std::string apiSecret,
                      std::string apiUrl = "https://api.cloudinary.com",
                      std::string deliveryUrl = "https://res.cloudinary.com");

    // Browser uploads (trail photos): the app sends the file straight to Cloudinary.
    // `transformation` is applied as it's stored (it caps the size).
    UploadSignature signUpload(const std::string& publicId, const std::string& transformation = COVER_SIZE) const;
    drogon::Task<bool> exists(std::string publicId);

    // Server uploads, stored as WebP. Runs up to `parallel` uploads at once; throws if any fails
    // (after the others have finished).
    drogon::Task<> uploadAll(std::vector<ImageUpload> images, size_t parallel = 4);

    // Deletes every image whose public id starts with `prefix` (e.g. "books/<book>/<job>/").
    drogon::Task<> deleteByPrefix(std::string prefix);

    static std::string sign(Params params, const std::string& secret);

private:
    drogon::HttpRequestPtr uploadRequest(const ImageUpload& image) const;
    const drogon::HttpClientPtr& apiClient();

    std::string cloudName_;
    std::string apiKey_;
    std::string apiSecret_;
    drogon::HttpClientPtr delivery_;
    std::vector<drogon::HttpClientPtr> api_;   // one connection each, so uploads can run side by side
    std::atomic<size_t> nextClient_{0};

    static constexpr const char* ALLOWED_FORMATS = "jpg,jpeg,png,webp";
public:
    static constexpr const char* COVER_SIZE      = "c_limit,w_1200,h_1800";
    static constexpr const char* PAGE_IMAGE_SIZE = "c_limit,w_1600,h_1600";
    static constexpr const char* PHOTO_SIZE      = "c_limit,w_1280,h_1280";   // trail photos: plenty to spot a gate
private:
    static constexpr size_t API_CONNECTIONS = 4;
};
