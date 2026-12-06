#include "taxi_command.h"

#include "route_store.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>

namespace taxi {
namespace {

std::string Trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \r\n\t");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \r\n\t");
    return value.substr(first, last - first + 1);
}

// Guard against accidentally saving a mistyped explicit callsign as a taxi
// route for an otherwise ASEL-selected aircraft.
bool LooksLikeCallsign(const std::string& word) {
    if (word.size() < 3 || word.size() > 10) return false;
    const auto upper = Upper(word);
    if (!std::all_of(upper.begin(), upper.end(), [](unsigned char c) {
            return std::isalnum(c) != 0;
        })) return false;

    // Typical ICAO callsigns (BAW123, EZY4A), and US N-registrations.
    std::size_t prefixLetters = 0;
    while (prefixLetters < upper.size() &&
           std::isalpha(static_cast<unsigned char>(upper[prefixLetters]))) {
        ++prefixLetters;
    }
    const bool hasNumberAfterPrefix =
        prefixLetters < upper.size() &&
        std::isdigit(static_cast<unsigned char>(upper[prefixLetters])) != 0;
    if (hasNumberAfterPrefix &&
        (prefixLetters >= 2 || (prefixLetters == 1 && upper[0] == 'N'))) {
        return true;
    }
    // Common European aircraft registrations without digits (GABCD).
    return upper.size() == 5 && upper[0] == 'G' && prefixLetters == 5;
}

TaxiCommand Error(const std::string& message) {
    return {TaxiCommandAction::Error, {}, {}, message};
}

}  // namespace

TaxiCommand ParseTaxiCommand(
    const std::string& commandLine,
    const std::string& selectedCallsign,
    const std::function<bool(const std::string&)>& lookupFlightPlan) {
    std::istringstream stream(commandLine);
    std::string verb;
    stream >> verb;
    if (Upper(verb) != ".T") return {};

    std::string tail;
    std::getline(stream, tail);
    tail = Trim(tail);
    const auto selected = Upper(selectedCallsign);

    if (tail.empty()) {
        if (selected.empty()) {
            return Error("Select an aircraft (ASEL) first, or use .t CALLSIGN ROUTE");
        }
        return {TaxiCommandAction::Show, selected};
    }

    std::istringstream arguments(tail);
    std::string first;
    arguments >> first;
    const std::string firstUpper = Upper(first);
    std::string remainder;
    std::getline(arguments, remainder);
    remainder = Trim(remainder);

    std::string callsign;
    std::string payload;

    if (first == "?" || first == "-") {
        if (selected.empty()) {
            return Error("Select an aircraft (ASEL) first, or use .t CALLSIGN ?/-");
        }
        if (!remainder.empty()) return Error("Unexpected text after ? or -");
        callsign = selected;
        payload = first;
    } else if (first == "@") {
        // Force use of ASEL if a taxiway happens to match an online callsign.
        if (selected.empty()) return Error("Select an aircraft (ASEL) first.");
        callsign = selected;
        payload = remainder;
    } else if (lookupFlightPlan(firstUpper)) {
        // Backwards-compatible, explicit callsign form.
        callsign = firstUpper;
        payload = remainder;
    } else if (LooksLikeCallsign(firstUpper)) {
        return Error("Flight plan not found: " + firstUpper);
    } else if (!selected.empty()) {
        callsign = selected;
        payload = tail;
    } else {
        return Error("Select an aircraft (ASEL) first, or use .t CALLSIGN ROUTE");
    }

    if (payload.empty() || payload == "?") {
        return {TaxiCommandAction::Show, callsign};
    }
    if (payload == "-") {
        return {TaxiCommandAction::Clear, callsign};
    }
    return {TaxiCommandAction::Set, callsign, payload};
}

}  // namespace taxi
