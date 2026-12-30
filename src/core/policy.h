// The Anarchy Checker policy. It is compiled into the program on purpose: there is no policy file, no settings page and no
// environment variable that weakens it. Changing a value means building a new release.
#pragma once
#include <string_view>
namespace anarchy::policy {
inline constexpr const char* kName = "Anarchy Checker v3";
inline constexpr const char* kVersion = "3.2.0";
inline constexpr int  kRevision = 3;
inline constexpr unsigned kGameAppId = 1533390, kSteamVrAppId = 250820;
inline constexpr const wchar_t* kGameExe = L"Gorilla Tag.exe";

// ---- enforcement ----
inline constexpr bool kEndSessionOnConfirmed = true;      // confirmed cheating closes the game
inline constexpr bool kBlockLaunchOnFailure  = true;      // a failed pre-launch check keeps the game closed
inline constexpr bool kBlockTestSigning = true, kBlockKernelDebugger = true;
inline constexpr int  kFullLockDelaySeconds = 20;         // SteamVR start-up needs handle duplication; everything else is refused from second 0

/// Measured behaviour (movement, tags, reach, predictions, game values) is undone and flagged for a person, however often it
/// happens. Only tampering that has no honest explanation may close the game.
inline bool onlyFlag(std::string_view subject) { for (std::string_view s : { "game:values", "game:movement", "game:tags", "game:reach", "game:prediction", "game:network", "vr:prediction", "vr:reach", "vr:speed", "vr:integrity", "vr:playspace", "vr:devices" }) if (subject == s) return true; return false; }

// ---- SteamVR rules (league list) ----
inline constexpr double kRefreshRates[] = { 72, 80, 90, 144 };
inline constexpr double kSecondLookSeconds = 2;         // unknown code in memory must still be there, unchanged, before it counts
/// Additional predictions that are normal at the rate the game is shown at: one tick at 72, none otherwise.
inline int allowedPredictions(double shownHz) { return shownHz >= 70.5 && shownHz <= 73.5 ? 1 : 0; }
inline constexpr double kSupersampleMin = 100, kSupersampleMax = 150, kAppResolution = 100;
inline constexpr int    kFovMax = 100, kMinBaseStations = 2;
inline constexpr double kGpuWattLine = 170;

// ---- movement (metres, metres per second) ----
inline constexpr double kMaxArmReach = 1.35, kMaxHandSpeed = 25.0;
inline constexpr double kPlayspaceLeashRadius = 0.55;     // free leaning / stepping room around the body anchor
inline constexpr double kPlayspaceAnchorSpeed = 0.20;     // how fast the anchor follows a player who really walked
inline constexpr double kUnexplainedStep = 0.12;          // per-second movement budget error tolerated before it is undone
}
