#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace taxi {

// A route is stored per callsign + departure aerodrome, not per callsign alone.
// Records expire after 24 hours to avoid using yesterday's clearance.
constexpr std::int64_t kRetentionSeconds = 24 * 60 * 60;
constexpr std::size_t kMaxRouteLength = 200;

std::string Upper(std::string text);
std::string NormalizeRoute(const std::string& text);

class RouteStore {
public:
    explicit RouteStore(std::filesystem::path filename);

    bool Load(std::int64_t now);
    bool Save() const;

    std::string Get(const std::string& callsign, const std::string& origin,
                    std::int64_t now) const;
    // Empty routes are not valid: use Clear to remove an assignment.
    bool Set(const std::string& callsign, const std::string& origin,
             const std::string& route, std::int64_t now);
    void Clear(const std::string& callsign, const std::string& origin);
    void Prune(std::int64_t now);

private:
    struct Record {
        std::string route;
        std::int64_t updated;
    };
    static std::string Key(const std::string& callsign, const std::string& origin);
    std::filesystem::path filename_;
    std::map<std::string, Record> records_;
};

}  // namespace taxi
