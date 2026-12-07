// Archipelago pop-ups (ap_bridge.h Popup) drawn like the game's own hint banners: a dark rounded
// box at the top middle with the lead word in yellow and the rest in white, in the game's font.
// Queued, one at a time.

#pragma once

namespace rex::ui {
class ImGuiDrawer;
}  // namespace rex::ui

namespace giantsrecomp::ap {

// Once the drawer exists (ReXApp::OnCreateDialogs).
void RegisterPopups(rex::ui::ImGuiDrawer* drawer);

// Takes what ap_bridge.h NextPopup has and shows it. UI thread (ap_bridge's popup_ready goes
// through WindowedAppContext::CallInUIThread).
void ShowPopups();

// Before the drawer goes (ReXApp::OnShutdown).
void ShutdownPopups();

}  // namespace giantsrecomp::ap
