#pragma once

#include <functional>
#include <string>

namespace taxi {

enum class TaxiCommandAction {
    NotHandled,
    Error,
    Show,
    Clear,
    Set,
};

struct TaxiCommand {
    TaxiCommandAction action = TaxiCommandAction::NotHandled;
    std::string callsign;
    std::string route;
    std::string error;
};

// The selected ASEL aircraft is the implicit target for .t <taxi route>.
// A known flight plan at the beginning of the input overrides that selection:
// .t BAW123 A B3, .t BAW123 ?, .t BAW123 -.
// lookupFlightPlan MUST be a pure lookup (no change to ASEL selection).
TaxiCommand ParseTaxiCommand(
    const std::string& commandLine,
    const std::string& selectedCallsign,
    const std::function<bool(const std::string&)>& lookupFlightPlan);

}  // namespace taxi
