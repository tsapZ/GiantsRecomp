// The photo mode's pictures without the symbols that float over characters and things: the exclamation mark and the arrow over
// whom to talk to, the button to press, the arrows at doors, the icons of a shop or a hint. (Trap Team has the same with
// other addresses.)
//
// They are no part of the display the photo mode puts away, but actors in the level like a barrel or a sheep (tfbActorInfo:
// "Dialog_ExPoint_NoScript"), and only their model tells: the game has its symbols' models in a folder of their own,
// Content/Models/UI/, and the arrow over a talker is Content/Models/Test/arrow_orient_down.mdl. (Found 2026-12-26 in pictures of
// the game's memory: the exclamation mark over whom to talk to, the giant's and
// the bomb's icon, the arrow at a door.)
//
// What is drawn of an actor: its node in the scene (tfbCorpus) is met by the traversals that gather the frame, the picture's and
// the shadows', and for this kind of node they call sub_82199260 and sub_8223E030 (r4 = where the node's address stands; seen in
// the tables of the traversals in memory, at the kind the actors' nodes have). Both answer 0 at once for a node with nothing
// under it (+0x20). So while the mode is open these hooks do the same for a symbol, and nothing in the game is changed. The node
// has its actor at +0x50 (_placement), the actor its model at +0xDC.

#include "hooks/photo_marks_hook.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <string_view>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "hooks/script_objects.h"
#include "portal_rex/photo_mode.h"

extern "C" void __imp__sub_82199260(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8223E030(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr uint32_t kPlacement = 0x50;                       // in a node
constexpr uint32_t kActorClass = 0x820D83B0, kModel = 0xDC;  // an actor's first word, its model
constexpr uint32_t kModelClass = 0x820F0FF8, kName = 8;      // a model's first word, its name

// What was found out about a model, by its address: the lowest bit says symbol. Models lie at even addresses. Several threads
// may draw; two that look the same model up at once find the same.
std::array<std::atomic<uint32_t>, 1024> g_models;
std::atomic<bool> g_left_out{false};  // logged once

bool ContainsNoCase(std::string_view text, std::string_view lower) {
  for (size_t at = 0; at + lower.size() <= text.size(); ++at) {
    size_t i = 0;
    while (i < lower.size() && (text[at + i] >= 'A' && text[at + i] <= 'Z' ? text[at + i] + 32 : text[at + i]) == lower[i]) ++i;
    if (i == lower.size()) return true;
  }
  return false;
}

// By the model's name, the path of its file: "C:/tfb/Content/Models/UI/Exclamation_Point3.mdl".
bool NamedLikeASymbol(uint8_t* base, uint32_t model) {
  uint32_t kind = 0, name = 0;
  if (!giantsrecomp::script::ReadU32(base, model, kind) || kind != kModelClass ||
      !giantsrecomp::script::ReadU32(base, model + kName, name)) {
    return false;
  }
  char text[96];
  size_t length = 0;
  for (name &= ~1u; length < sizeof(text); ++length) {  // the lowest bit is a mark
    const uint8_t* c = giantsrecomp::script::Readable(base, name + uint32_t(length), 1);
    if (!c || !*c) break;
    text[length] = char(*c);
  }
  const std::string_view path(text, length);
  if (ContainsNoCase(path, "models/test/arrow_orient")) return true;
  // The rings under two players' feet tell who is who and lie on the ground, and the experience on its way to the player is no
  // symbol: they stay.
  return ContainsNoCase(path, "models/ui/") && !ContainsNoCase(path, "/playermarker") && !ContainsNoCase(path, "/xpflight");
}

bool IsSymbol(uint8_t* base, uint32_t model) {
  if (!model || (model & 1)) return false;
  const uint32_t first = (model >> 2) * 0x9E3779B1u >> 22;
  for (uint32_t i = 0; i < 8; ++i) {
    std::atomic<uint32_t>& slot = g_models[(first + i) % g_models.size()];
    const uint32_t known = slot.load(std::memory_order_relaxed);
    if ((known & ~1u) == model) return known & 1;
    if (known) continue;
    const bool symbol = NamedLikeASymbol(base, model);
    slot.store(model | uint32_t(symbol), std::memory_order_relaxed);
    if (symbol && !g_left_out.exchange(true)) REXLOG_INFO("Photo mode: the symbols in the level are left out");
    return symbol;
  }
  return NamedLikeASymbol(base, model);  // no place left near by
}

}  // namespace

namespace giantsrecomp {

void BeginPhotoMarks() {
  for (std::atomic<uint32_t>& slot : g_models) slot.store(0, std::memory_order_relaxed);
}

}  // namespace giantsrecomp

namespace {

// The node is being drawn, so what it names is there: only the kind has to be checked.
bool LeftOut(uint8_t* base, uint32_t where) {
  if (!skylanders::PhotoModeOpen()) return false;
  const auto word = [&](uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); };
  const uint32_t node = word(where), actor = node ? word(node + kPlacement) : 0;
  return actor && word(actor) == kActorClass && IsSymbol(base, word(actor + kModel));
}

}  // namespace

// An actor's node on the way to the picture and to the shadows.
REX_HOOK_RAW(sub_82199260) {
  if (LeftOut(base, ctx.r4.u32)) {
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_82199260(ctx, base);
}
REX_HOOK_RAW(sub_8223E030) {
  if (LeftOut(base, ctx.r4.u32)) {
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8223E030(ctx, base);
}
