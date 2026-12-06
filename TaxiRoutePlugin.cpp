#define NOMINMAX
#include <Windows.h>
#include <EuroScopePlugIn.h>

#include "route_store.h"
#include "taxi_command.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>

namespace {
constexpr int kTagTaxiRoute = 1101;
constexpr int kEditTaxiRoute = 1102;
constexpr int kCommitTaxiRoute = 1103;

std::filesystem::path StoragePath() {
    // %APPDATA% is the user's roaming profile, not the EuroScope profile.
    DWORD size = GetEnvironmentVariableW(L"APPDATA", nullptr, 0);
    if (!size) return std::filesystem::temp_directory_path() /
                      L"EuroScope" / L"TaxiRoute" / L"taxi_routes.tsv";
    std::wstring appdata(size, L'\0');
    DWORD copied = GetEnvironmentVariableW(L"APPDATA", appdata.data(), size);
    if (!copied || copied >= size) {
        return std::filesystem::temp_directory_path() /
               L"EuroScope" / L"TaxiRoute" / L"taxi_routes.tsv";
    }
    appdata.resize(copied);
    return std::filesystem::path(appdata) / L"EuroScope" / L"TaxiRoute" /
           L"taxi_routes.tsv";
}

std::int64_t Now() { return static_cast<std::int64_t>(std::time(nullptr)); }

std::string StripWhitespace(const std::string& value) {
    const auto begin = value.find_first_not_of(" \r\n\t");
    if (begin == std::string::npos) return {};
    const auto end = value.find_last_not_of(" \r\n\t");
    return value.substr(begin, end - begin + 1);
}

std::string Safe(const char* value) { return value ? value : ""; }

std::string Origin(const EuroScopePlugIn::CFlightPlan& fp) {
    return Safe(fp.GetFlightPlanData().GetOrigin());
}

class TaxiRoutePlugin final : public EuroScopePlugIn::CPlugIn {
public:
    TaxiRoutePlugin()
        : CPlugIn(EuroScopePlugIn::COMPATIBILITY_CODE,
                  "TaxiRoute", "1.1.1", "Community", "MIT"),
          routes_(StoragePath()) {
        RegisterTagItemType("TaxiRoute / Taxi route", kTagTaxiRoute);
        RegisterTagItemFunction("TaxiRoute / Edit taxi route", kEditTaxiRoute);
        if (!routes_.Load(Now())) {
            Message("Could not read stored taxi routes; new routes will still work.");
        }
    }

    void OnGetTagItem(EuroScopePlugIn::CFlightPlan fp,
                      EuroScopePlugIn::CRadarTarget /*radar*/,
                      int itemCode, int /*tagData*/, char itemString[16],
                      int* colorCode, COLORREF* /*rgb*/, double* /*fontSize*/) override {
        if (itemCode != kTagTaxiRoute || !fp.IsValid()) return;
        const auto route = routes_.Get(Safe(fp.GetCallsign()), Origin(fp), Now());
        // EuroScope's OnGetTagItem string buffer holds a maximum of 15 chars.
        const auto preview = route.empty() ? std::string("SET") : route.substr(0, 15);
        std::memcpy(itemString, preview.c_str(), preview.size());
        itemString[preview.size()] = '\0';
        if (colorCode) *colorCode = EuroScopePlugIn::TAG_COLOR_DEFAULT;
    }

    void OnFunctionCall(int functionId, const char* itemString,
                        POINT /*pt*/, RECT area) override {
        if (functionId == kEditTaxiRoute) {
            auto fp = FlightPlanSelectASEL();
            if (!fp.IsValid()) {
                Message("ASEL-select an aircraft first, or use .t CALLSIGN ROUTE");
                return;
            }
            pendingCallsign_ = Safe(fp.GetCallsign());
            pendingOrigin_ = Origin(fp);
            const auto oldRoute = routes_.Get(pendingCallsign_, pendingOrigin_, Now());
            OpenPopupEdit(area, kCommitTaxiRoute, oldRoute.c_str());
            return;
        }
        if (functionId != kCommitTaxiRoute || pendingCallsign_.empty()) return;
        const std::string callsign = pendingCallsign_;
        const std::string origin = pendingOrigin_;
        pendingCallsign_.clear();
        pendingOrigin_.clear();
        auto fp = FlightPlanSelect(callsign.c_str());
        if (!fp.IsValid() || taxi::Upper(Origin(fp)) != taxi::Upper(origin)) {
            Message("Taxi route not changed: the selected flight plan has changed.");
            return;
        }
        SetRoute(callsign, origin, Safe(itemString));
    }

    bool OnCompileCommand(const char* commandLine) override {
        const auto selected = FlightPlanSelectASEL();
        const std::string selectedCallsign =
            selected.IsValid() ? Safe(selected.GetCallsign()) : "";

        const auto cmd = taxi::ParseTaxiCommand(
            Safe(commandLine), selectedCallsign,
            [this](const std::string& callsign) {
                return FlightPlanSelect(callsign.c_str()).IsValid();
            });
        if (cmd.action == taxi::TaxiCommandAction::NotHandled) return false;
        if (cmd.action == taxi::TaxiCommandAction::Error) {
            Message(cmd.error);
            return true;
        }

        // Resolve again before editing: an aircraft may have disappeared.
        const auto fp = FlightPlanSelect(cmd.callsign.c_str());
        if (!fp.IsValid()) {
            Message("Flight plan no longer available: " + cmd.callsign);
            return true;
        }
        const auto origin = Origin(fp);
        if (cmd.action == taxi::TaxiCommandAction::Show) {
            const auto route = routes_.Get(cmd.callsign, origin, Now());
            Message(cmd.callsign + ": " +
                    (route.empty() ? "No taxi route set." : route));
        } else if (cmd.action == taxi::TaxiCommandAction::Clear) {
            SetRoute(cmd.callsign, origin, "-");
        } else if (cmd.action == taxi::TaxiCommandAction::Set) {
            SetRoute(cmd.callsign, origin, cmd.route);
        }
        return true;
    }

    void OnTimer(int counter) override {
        // Prune expired callsigns occasionally, without file IO on every tag draw.
        if (counter > 0 && counter % 3600 == 0) {
            routes_.Prune(Now());
            routes_.Save();
        }
    }

private:
    void SetRoute(const std::string& callsign,
                  const std::string& origin, const std::string& input) {
        const auto trimmed = StripWhitespace(input);
        if (trimmed.empty() || trimmed == "-") {
            routes_.Clear(callsign, origin);
            const bool saved = routes_.Save();
            Message(callsign + ": taxi route cleared" +
                    std::string(saved ? "." : " (save failed; memory only)."));
            return;
        }
        if (!routes_.Set(callsign, origin, trimmed, Now())) {
            Message("Taxi route invalid (max 200 printable ASCII characters).");
            return;
        }
        const bool saved = routes_.Save();
        Message(callsign + ": taxi via " + routes_.Get(callsign, origin, Now()) +
                (saved ? "" : " [WARNING: cannot save to disk]"));
    }

    void Message(const std::string& text) {
        DisplayUserMessage("TaxiRoute", "TaxiRoute", text.c_str(),
                           true, true, false, false, false);
    }

    taxi::RouteStore routes_;
    std::string pendingCallsign_;
    std::string pendingOrigin_;
};

TaxiRoutePlugin* g_plugin = nullptr;
}  // namespace

// SDK header declares these functions with C++ linkage. Do not use extern "C".
__declspec(dllexport)
void EuroScopePlugInInit(EuroScopePlugIn::CPlugIn** instance) {
    *instance = g_plugin = new TaxiRoutePlugin();
}

__declspec(dllexport)
void EuroScopePlugInExit() {
    delete g_plugin;
    g_plugin = nullptr;
}
