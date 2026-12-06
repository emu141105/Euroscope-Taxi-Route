#include "route_store.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif

namespace taxi {
namespace {

bool Fresh(std::int64_t updated, std::int64_t now) {
    // A little clock skew is acceptable; very old and future records are not.
    return updated <= now + 300 && now - updated <= kRetentionSeconds;
}

bool SafeKeyPart(const std::string& text) {
    return !text.empty() && text.size() <= 20 &&
           std::all_of(text.begin(), text.end(), [](unsigned char c) {
               return std::isalnum(c) || c == '-';
           });
}

}  // namespace

std::string Upper(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return text;
}

std::string NormalizeRoute(const std::string& text) {
    std::string result;
    bool spacePending = false;
    for (unsigned char c : text) {
        if (std::isspace(c)) {
            if (!result.empty()) spacePending = true;
            continue;
        }
        // Printable ASCII only: this protects the simple tab-separated file.
        if (c < 33 || c > 126) return {};
        if (spacePending) result += ' ';
        result += static_cast<char>(std::toupper(c));
        spacePending = false;
        if (result.size() > kMaxRouteLength) return {};
    }
    return result;
}

RouteStore::RouteStore(std::filesystem::path filename)
    : filename_(std::move(filename)) {}

std::string RouteStore::Key(const std::string& callsign, const std::string& origin) {
    const std::string a = Upper(callsign);
    const std::string b = Upper(origin);
    if (!SafeKeyPart(a) || !SafeKeyPart(b)) return {};
    return a + '\t' + b;
}

bool RouteStore::Load(std::int64_t now) {
    records_.clear();
    std::error_code ec;
    if (!std::filesystem::exists(filename_, ec)) return !ec;
    std::ifstream input(filename_, std::ios::binary);
    if (!input) return false;

    std::string line;
    std::size_t count = 0;
    while (count++ < 10000 && std::getline(input, line)) {
        std::istringstream parts(line);
        std::string callsign, origin, updatedText, route;
        if (!std::getline(parts, callsign, '\t') ||
            !std::getline(parts, origin, '\t') ||
            !std::getline(parts, updatedText, '\t') ||
            !std::getline(parts, route) || route.empty()) continue;
        const std::string key = Key(callsign, origin);
        if (key.empty() || NormalizeRoute(route) != route) continue;
        try {
            std::size_t pos = 0;
            auto stamp = std::stoll(updatedText, &pos);
            if (pos != updatedText.size() || !Fresh(stamp, now)) continue;
            records_[key] = {route, stamp};
        } catch (const std::exception&) {
            continue;
        }
    }
    return !input.bad();
}

bool RouteStore::Save() const {
    std::error_code ec;
    std::filesystem::create_directories(filename_.parent_path(), ec);
    if (ec) return false;
    const auto tmp = filename_.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        for (const auto& [key, record] : records_) {
            out << key << '\t' << record.updated << '\t' << record.route << '\n';
        }
        out.flush();
        if (!out.good()) return false;
    }
#ifdef _WIN32
    // Replaces the existing file on Windows, avoiding a gap between deletion
    // and replacement. Keep route_store.cpp Windows SDK independent elsewhere.
    const std::wstring source = std::filesystem::path(tmp).wstring();
    const std::wstring dest = filename_.wstring();
    return MoveFileExW(source.c_str(), dest.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::filesystem::rename(tmp, filename_, ec);
    return !ec;
#endif
}

std::string RouteStore::Get(const std::string& callsign,
                            const std::string& origin, std::int64_t now) const {
    const auto key = Key(callsign, origin);
    auto it = records_.find(key);
    if (it == records_.end() || !Fresh(it->second.updated, now)) return {};
    return it->second.route;
}

bool RouteStore::Set(const std::string& callsign, const std::string& origin,
                     const std::string& route, std::int64_t now) {
    const auto key = Key(callsign, origin);
    const auto normalized = NormalizeRoute(route);
    if (key.empty() || normalized.empty()) return false;
    records_[key] = {normalized, now};
    return true;
}

void RouteStore::Clear(const std::string& callsign, const std::string& origin) {
    records_.erase(Key(callsign, origin));
}

void RouteStore::Prune(std::int64_t now) {
    for (auto it = records_.begin(); it != records_.end();) {
        if (!Fresh(it->second.updated, now)) it = records_.erase(it);
        else ++it;
    }
}

}  // namespace taxi
