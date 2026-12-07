// Archipelago pop-ups in the game's hint style (ap_popup.h).

#include "archipelago/ap_popup.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <memory>
#include <optional>
#include <string>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "archipelago/ap_bridge.h"
#include "portal_rex/menu_draw.h"

namespace giantsrecomp::ap {
namespace {

using namespace skylanders::menu_draw;
using Clock = std::chrono::steady_clock;

constexpr float kFadeSeconds = 0.25f;
constexpr float kHoldSeconds = 3.5f;
constexpr float kHoldSecondsBusy = 1.8f;  // while more are waiting

// The hint banner's colours: a see-through near-black box, the lead word in the game's yellow.
const ImU32 kBox = IM_COL32(12, 12, 18, 205);
const ImU32 kLead = IM_COL32(255, 214, 40, 255);
const ImU32 kPlayer = IM_COL32(150, 205, 255, 255);  // another player's name, as Archipelago's clients colour it
const ImU32 kProgression = IM_COL32(200, 170, 255, 255);  // an item that opens something

struct Part {
  std::string text;
  ImU32 colour;
};

std::vector<Part> PartsOf(const Popup& p) {
  const ImU32 item = p.progression ? kProgression : kWhite;
  switch (p.kind) {
    case Popup::Kind::kSent:
      if (p.player.empty()) return {{"Sent", kLead}, {" " + p.item, kWhite}};
      return {{"Sent", kLead}, {" " + p.item, item}, {" to ", kWhite}, {p.player, kPlayer}};
    case Popup::Kind::kFound:
      return {{"Found", kLead}, {" " + p.item, item}};
    case Popup::Kind::kReceived:
    default:
      if (p.player.empty()) return {{"Received", kLead}, {" " + p.item, kWhite}};
      return {{"Received", kLead}, {" " + p.item, item}, {" from ", kWhite}, {p.player, kPlayer}};
  }
}

class PopupDialog final : public rex::ui::ImGuiDialog {
 public:
  explicit PopupDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {
    // Registered only while there is something to show (as the achievement pop-up): a registered
    // dialog makes the presenter paint from the UI thread.
    drawer->RemoveDialog(this);
    registered_ = false;
  }

  void Take() {
    while (auto p = NextPopup()) queue_.push_back({std::move(*p), std::nullopt});
    if (!queue_.empty() && !registered_) {
      imgui_drawer()->AddDialog(this);
      registered_ = true;
    }
  }

  void Unregister() {
    if (registered_) imgui_drawer()->RemoveDialog(this);
    registered_ = false;
  }

 protected:
  void OnDraw(ImGuiIO& io) override {
    const auto now = Clock::now();
    float age = 0, total = 0;
    while (!queue_.empty()) {
      Pending& front = queue_.front();
      if (!front.since) front.since = now;
      total = 2 * kFadeSeconds + (queue_.size() > 1 ? kHoldSecondsBusy : kHoldSeconds);
      age = std::chrono::duration<float>(now - *front.since).count();
      if (age < total) break;
      queue_.pop_front();
    }
    if (queue_.empty()) {
      imgui_drawer()->RemoveDialog(this);
      registered_ = false;
      return;
    }
    const Popup& popup = queue_.front().popup;
    SetScale(io.DisplaySize.y / 1080.0f);
    const float alpha = std::clamp(std::min(age, total - age) / kFadeSeconds, 0.0f, 1.0f);

    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##archipelago_popup", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int first_vertex = dl->VtxBuffer.Size;

    const float size = S(30);
    const std::vector<Part> parts = PartsOf(popup);
    float text_w = 0, text_h = 0;
    for (const Part& part : parts) {
      const ImVec2 ts = TextSize(BoldFont(), size, part.text);
      text_w += ts.x;
      text_h = std::max(text_h, ts.y);
    }
    // Long names: the box keeps to 90 % of the width, the text is cut at its edge.
    const float pad_x = S(30), pad_y = S(14);
    const float w = std::min(text_w + 2 * pad_x, io.DisplaySize.x * 0.9f);
    const float h = text_h + 2 * pad_y;
    // A little slide down as it comes in.
    const float slide = (1 - std::clamp(age / kFadeSeconds, 0.0f, 1.0f)) * S(12);
    const float cx = io.DisplaySize.x / 2, top = io.DisplaySize.y * 0.11f - slide;
    const ImVec2 p0{cx - w / 2, top}, p1{cx + w / 2, top + h};
    dl->AddRectFilled({p0.x, p0.y + S(4)}, {p1.x, p1.y + S(4)}, IM_COL32(0, 0, 0, 90), S(14));
    dl->AddRectFilled(p0, p1, kBox, S(14));
    dl->AddRect(p0, p1, IM_COL32(255, 255, 255, 40), S(14), 0, S(1.5f));
    dl->PushClipRect({p0.x + S(8), p0.y}, {p1.x - S(8), p1.y}, true);
    float x = std::max(p0.x + pad_x, cx - text_w / 2);
    for (const Part& part : parts) {
      OutlinedLabel(dl, BoldFont(), size, {x, CapCentredY((p0.y + p1.y) / 2, size)}, part.colour, part.text, S(2));
      x += TextSize(BoldFont(), size, part.text).x;
    }
    dl->PopClipRect();
    FadeVertices(dl, first_vertex, alpha);
    ImGui::End();
  }

 private:
  struct Pending {
    Popup popup;
    std::optional<Clock::time_point> since;
  };
  std::deque<Pending> queue_;
  bool registered_ = false;
};

std::unique_ptr<PopupDialog> g_dialog;

}  // namespace

void RegisterPopups(rex::ui::ImGuiDrawer* drawer) {
  if (!g_dialog && drawer) {
    g_dialog = std::make_unique<PopupDialog>(drawer);
  }
}

void ShowPopups() {
  if (g_dialog) g_dialog->Take();
}

void ShutdownPopups() {
  if (g_dialog) g_dialog->Unregister();
  g_dialog.reset();
}

}  // namespace giantsrecomp::ap
