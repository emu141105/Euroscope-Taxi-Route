# TaxiRoute — EuroScope departure-list taxi clearance plugin

A C++17 EuroScope 3.2 plugin for entering and displaying **assigned taxi routes** alongside departing aircraft. **Version 1.1.1** resolves the callsign automatically from the ASEL-selected aircraft when using `.t`.

The taxi route is independent of the flight plan's *airborne* route, remarks, ground state and scratchpad. The plugin never sends or changes a clearance to a pilot: it is a controller-side reference field.

## Features

- Custom departure-list **TaxiRoute / Taxi route** column.
- **Select an aircraft (ASEL) and type `.t A B3 HOLD SHORT A1`**. The plugin automatically uses that aircraft's callsign to assign or replace its taxi route; you do **not** type the callsign.
- With an aircraft selected: `.t ?` shows its full route, `.t -` clears it, and `.t` also shows it.
- Manually specify a callsign when needed: `.t EZY123 A B3 HOLD SHORT A1`, `.t EZY123 ?`, `.t EZY123 -`. This form works even if a different aircraft is selected (or nothing is selected).
- `.t @ ROUTE` always uses the ASEL-selected aircraft, even if the first taxiway name happens to match an existing callsign.
- Optional **TaxiRoute / Edit taxi route** left-button action for editing the ASEL-selected aircraft in an inline popup. IMPORTANT: ensure that the aircraft is ASEL-selected before you click to edit; the EuroScope SDK exposes the selected flight plan to plugin tag-item functions, not an explicit row-flightplan argument. If in doubt, use the callsign-qualified `.t` command instead.
- Automatic local persistence across EuroScope restarts (up to **24 hours** per assignment) and reconnects.
- Entries keyed by **callsign + origin airport**, avoiding same-callsign confusion between airports.

## Build on Windows

You need Visual Studio 2022 or later, CMake, and the **matching EuroScope plugin SDK** (`EuroScopePlugIn.h` and `EuroScopePlugInDll.lib`) from your EuroScope installation. SDK interfaces change between EuroScope versions; use the header and import library shipped with the version you will run.

Create a folder, for example `C:\\EuroScopeSDK`, containing:

```text
C:\\EuroScopeSDK\\
    EuroScopePlugIn.h
    EuroScopePlugInDll.lib
```

From a Developer PowerShell (or Visual Studio terminal):

```powershell
cmake -S . -B build-win32 -G "Visual Studio 18 2026" -A Win32 -DEUROSCOPE_SDK_DIR="C:/EuroScopeSDK"
cmake --build build-win32 --config Release --target TaxiRoute
```

The resulting DLL is `build-win32/Release/TaxiRoute.dll`. **Build Win32/x86**, not x64: EuroScope loads 32-bit plugins. For Visual Studio 2022, use the generator `Visual Studio 17 2022` instead. Visual Studio 2026 requires a recent CMake version.

### Install in EuroScope

1. Place `TaxiRoute.dll` in your usual EuroScope plugin directory.
2. EuroScope → **Other SET → Plug-ins → Load** → select `TaxiRoute.dll`.
3. In the **Departure List**, click the small **S** (column setup).
4. **Add Item**, then set its **Tag Item Type** to **TaxiRoute / Taxi route**.
5. Set its header to **TAXI** and its width to ~15 characters (the API imposes a 15-character tag limit).
6. Optionally assign **TaxiRoute / Edit taxi route** as the **Left button** action for the column. If using it, ASEL-select the aircraft first.
7. Enable the column via the departure list's small **F** menu if it isn't visible.

Other EuroScope lists that accept custom tag items may also show this item.

### Usage example — selected aircraft (callsign automatic)

1. ASEL-select **BAW123** in EuroScope (for example, select its aircraft tag/list row).
2. Type only the route after `.t` — the callsign **BAW123** is resolved automatically from your selection.

```text
.t A B3 C HOLD SHORT A1
.t ?
.t B3 D HOLD SHORT A1
.t -
```

To override the selected aircraft, include an explicit callsign:

```text
.t EZY456 A1 B2 HOLD SHORT B3
.t EZY456 ?
.t EZY456 -
```

**Note:** "automatic callsign" means the plugin **uses the currently ASEL-selected callsign when you submit `.t`**. It doesn't physically insert text into EuroScope's command-entry box as soon as an aircraft is clicked. EuroScope already displays the selected callsign at the left side of the command line. If no aircraft is selected, include an explicit callsign. A missing/mistyped callsign with a typical flight-number format is rejected, rather than unintentionally saving it as a route for the selected aircraft.

A route longer than 15 characters displays only its first 15 characters in the list; **nothing is lost from storage**. Query via `.t BAW123 ?` or reopen the editor to see the full route. Empty cells show `SET` as an editable placeholder.

## Where routes are saved

`%APPDATA%\\EuroScope\\TaxiRoute\\taxi_routes.tsv` (usually `C:\\Users\\<user>\\AppData\\Roaming\\EuroScope\\TaxiRoute\\taxi_routes.tsv`).

- Each edit is saved immediately in a simple tab-separated text file. Messages include a warning if saving failed.
- Assignments last for **24 hours**, including while the pilot is disconnected, then are ignored/pruned.
- Routes **do not sync** to other controllers, EuroScope instances or across PCs, and are not a formal flight-strip annotation. Controllers using different PCs will not see each other's entries.
- You can remove the file to clear all saved routes when EuroScope is not running.
- This software displays a *manually entered* taxi route. It **does not draw taxi routes on the airport map**, validate taxiways, infer routing, detect runway incursions, update ground state automatically or transmit ATC instructions.

## Portable tests

Route persistence and selected-aircraft command parsing can be tested on Windows or Linux without EuroScope SDK:

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Development notes

- Relevant SDK callbacks: `RegisterTagItemType`, `RegisterTagItemFunction`, `OnGetTagItem`, `OnFunctionCall`, `OpenPopupEdit`, `OnCompileCommand`, and `FlightPlanSelectASEL` for the selected callsign.
- EuroScope's `OnGetTagItem` output buffer is limited to 15 characters plus a terminator.
- Build / API integration must be verified with a EuroScope installation. This archive contains source, not a precompiled DLL.
- For VATSIM simulation use only; not for actual air traffic control.

## Version 1.1.1: MSVC C2732 correction

Removed `extern "C"` from the `EuroScopePlugInInit` and `EuroScopePlugInExit` definitions in `TaxiRoutePlugin.cpp`. The SDK header declares them with C++ linkage, so overriding their linkage caused MSVC error C2732. Both functions still use `__declspec(dllexport)`.

Rebuild the existing configured project with `cmake --build build-win32 --config Release --target TaxiRoute`. The Windows-only plugin DLL requires the EuroScope SDK, and cannot be compiled in a Linux environment without it.
