#include "Bootstrap.hpp"
#include "utils/Token.hpp"
#include <drogon/drogon.h>
#include <cstdlib>
#include <ctime>
#include <string>

AppContext* bootstrap() {
    // Before anything reads the clock: see the database connection below.
#ifdef _WIN32
    _putenv_s("TZ", "UTC");
    _tzset();
#else
    setenv("TZ", "UTC", 1);
    tzset();
#endif

    AppContext* ctx = new AppContext();
    try {
        ctx->settings = new Settings(*getSettings());
        token::init();

        const DatabaseSettings& db = ctx->settings->db;
        // libpq accepts a postgresql:// URL as well as "key=value" pairs. Values are quoted so a
        // password with spaces, quotes or backslashes doesn't break the string.
        const auto quoted = [](const std::string& value) {
            std::string out = "'";
            for (char c : value) {
                if (c == '\\' || c == '\'') out += '\\';
                out += c;
            }
            return out + "'";
        };
        // Drogon's models send and read dates as local-time text with no offset, so this process and
        // its database sessions must agree on the timezone, or every time is off by the difference
        // (e.g. an hour between a Lagos laptop and a UTC database). Both run in UTC.
        std::string connection = !db.url.empty()
            ? db.url + (db.url.find('?') == std::string::npos ? "?" : "&") + "options=-c%20timezone%3DUTC"
            : "host=" + quoted(db.host) +
              " port=" + std::to_string(db.port) +
              " dbname=" + quoted(db.name) +
              " user=" + quoted(db.user) +
              " password=" + quoted(db.password) +
              " options='-c timezone=UTC'";
        ctx->db = drogon::orm::DbClient::newPgClient(connection, db.connections);
    } catch (...) {
        delete ctx;
        throw;
    }
    return ctx;
}
