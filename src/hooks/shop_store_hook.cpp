// The run's shop in the game's own shop menu: a press on the seller (seller_hook.cpp) opens what a press on the real Auric opens,
// with the run's Skylanders on the cards, their price, and the run's coins as the purse. Read in the recompiled code and in a
// memory picture with the shop open (2026-12-25).
//
// The shop is all script. A script is one flat list of ops (the list at 0x82671B1C, the position of the next op at 0x82671E24);
// adding to the position jumps forward, and the blocks that end before it are dropped by the game itself (sub_821ADA70).
//
// - Auric's script, on a press: ask the question (a cutscene with its "yes" and "no"), then `find variable StoreStrings` on himself
//   and `use macro System - Store UI - Show Menu` with it. The seller runs the same script. After the press his position goes from
//   the first macro (the cutscene's) to the find op, so the menu opens at once and nothing of Auric's story is written.
// - The list of items, `StoreStrings`, was given to the real Auric by the level, in the list of variables at +0x18 of an actor.
//   The seller has none: for the find op alone he shows the real one's.
// - `Store UI - Define Store UI` goes through the items the menu has loaded: `check reference store item scr.item check macro`, that
//   macro, `check unavailable > 0`, the card. At the first of them the items that fit become the run's (name, text, price, picture,
//   and no macro on purchase) and go on to their card, all others go on as unavailable ones do.
// - The purse is the toy's: `Save - Get/Set Minion Save Val` with the parameter "pp_Money". A get answers the run's coins. The only
//   set while the menu is open is `Store Menu UI Internal - Buy Confirm Reduce Money`, with the money less the price: that is the
//   purchase (run::Buy), and the macro is left before it writes anything to the toy. The game then makes the menu again from the same
//   items, and what was sold is unavailable.
// - The menu is over when `Store UI - Clear Store UI` is used. The items get their own things back then.
//
// A card's picture is a sprite with a DXT5 texture of its own, loaded with the menu: the Skylander's portrait from the disc goes into
// its memory, in its size.

#include "hooks/shop_store_hook.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstring>
#include <future>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/system/kernel_state.h>

#include "alchemy/xenos_dxt.h"
#include "game/toy_portraits.h"
#include "hooks/script_objects.h"
#include "portal/figure_info.h"
#include "portal/run_logic.h"
#include "portal_rex/menu_draw.h"
#include "portal_rex/menu_parts.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"
#include "portal_rex/run_seller.h"
#include "portal_rex/run_shop.h"

extern "C" void __imp__sub_821D68E0(PPCContext& __restrict ctx, uint8_t* base);  // the op `find variable`
extern "C" void __imp__sub_821D7948(PPCContext& __restrict ctx, uint8_t* base);  // the op `check reference`
extern "C" void sub_821C3DF0(PPCContext& __restrict ctx, uint8_t* base);         // a macro parameter's op r3 -> its variable

namespace giantsrecomp {
namespace {

namespace run = skylanders::run;
using script::NameIs;
using script::Readable;
using script::StackItem;
using Clock = std::chrono::steady_clock;

constexpr uint32_t kList = 0x82671B1C, kPosition = 0x82671E24;  // of the running script
constexpr uint32_t kFrame = 0x826718EC;                         // the running macro's own variables, their list at +0x14
constexpr uint32_t kPathAt = 0x82671AAC;                        // the step of the path that is being followed, 0: none
constexpr uint32_t kSkip = 0x1A;                                // of an op: how many ops it leaves out
constexpr uint32_t kFindOp = 0x820DFB68, kUseOp = 0x820E0028, kParameterOp = 0x820DFFB0, kLocalOp = 0x820DFA78,
                   kCheckOp = 0x820E1448;                       // vtables
constexpr uint32_t kFromParameters = 20;                        // from the save macro's first parameter to its last check, in ops
constexpr uint32_t kOpName = 0x1C, kOpSlot = 0x28;              // of a parameter's and a local variable's op
constexpr uint32_t kName = 0x08, kType = 0x1C, kNumber = 0x20, kTarget = 0x1C;  // of a variable
constexpr uint32_t kActor = 0x820D83B0, kActorVariables = 0x18;
constexpr uint32_t kText = 0x820DD548, kTextSize = 0x28, kTextChars = 0x18;     // a text object, its characters in UTF-16
constexpr uint32_t kTexture = 0x820EBD28, kTextureSize = 0x30, kTextureData = 0x48;
constexpr size_t kLine = 200;  // characters of a text of ours

uint32_t Load(const uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }
void Store(uint8_t* base, uint32_t at, uint32_t v) { rex::memory::store_and_swap<uint32_t>(base + at, v); }

using Picture = std::vector<uint8_t>;  // as the GPU reads it

// One of the shop's items, ours while the menu is up. What it had is kept as {where, was, ours}.
struct Offer {
  uint32_t item = 0;
  std::string skylander;
  bool sold = false;
  std::vector<std::array<uint32_t, 3>> changed;
  uint32_t pixels = 0;
  Picture own, portrait;
};

uint32_t g_auric = 0;  // the actor with the list of the items
enum class Step { kClosed, kPressed, kFinding, kOpen };
Step g_step = Step::kClosed;
uint32_t g_seller = 0, g_player = 0, g_visit = 0;
Clock::time_point g_since, g_used;
std::vector<Offer> g_offers;
std::vector<std::string> g_wares;
std::vector<std::future<std::array<Picture, 2>>> g_pictures;  // of g_wares, 256 and 512 wide

// A future of std::async waits for its work when it goes; the game's thread doesn't: what isn't ready yet is kept until it is.
void DropPictures() {
  static decltype(g_pictures) working;
  for (auto& picture : g_pictures) {
    if (picture.valid()) working.push_back(std::move(picture));
  }
  g_pictures.clear();
  std::erase_if(working,
                [](const auto& picture) { return picture.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
}

uint32_t g_chosen = 0;  // the item a script of the menu looked at last
uint32_t g_texts = 0;   // our text objects and their characters

struct Ops {
  uint32_t items = 0, count = 0;
};

Ops Running(uint8_t* base) {
  const uint32_t list = Load(base, kList);
  if (!Readable(base, list, 0x18)) return {};
  const uint32_t group = Load(base, list + 0x14);
  if (!Readable(base, group, 0x18)) return {};
  const Ops ops{Load(base, group + 0x14), Load(base, group + 8)};
  return ops.count < 65536 && Readable(base, ops.items, 4 * ops.count) ? ops : Ops{};
}

uint32_t OpAt(uint8_t* base, const Ops& ops, uint32_t index) { return index < ops.count ? Load(base, ops.items + 4 * index) : 0; }

// The variable behind a parameter's op.
uint32_t Parameter(PPCContext& ctx, uint8_t* base, uint32_t op) {
  const PPCContext saved = ctx;
  const uint32_t path = Load(base, kPathAt);
  Store(base, kPathAt, 0);  // else the call puts its answer into that path
  ctx.r1.u64 = saved.r1.u64 - 512;
  ctx.r3.u64 = op;
  sub_821C3DF0(ctx, base);
  const uint32_t variable = ctx.r3.u32;
  ctx = saved;
  ctx.fpscr.restoreGuestBits(saved.fpscr.csr);
  Store(base, kPathAt, path);
  return Readable(base, variable, 0x24) ? variable : 0;
}

// The variable of the parameter `name` whose op stands in [from, to) of the running script, the last one first.
uint32_t ParameterNamed(PPCContext& ctx, uint8_t* base, const Ops& ops, uint32_t from, uint32_t to, const char* name) {
  for (uint32_t k = std::min(to, ops.count); k > from; --k) {
    const uint32_t op = OpAt(base, ops, k - 1);
    if (Readable(base, op, 0x2C) && Load(base, op) == kParameterOp && NameIs(base, op + kOpName, name)) return Parameter(ctx, base, op);
  }
  return 0;
}

// What an op's path is, when it is a single step with one of these names. Kept per op, with its path to tell another level's op at
// the same address from it.
enum class Asks : uint8_t { kOther, kHasCheck, kSet, kVal, kItem };
Asks PathOf(uint8_t* base, uint32_t op) {
  struct Seen {
    uint32_t path;
    Asks asks;
  };
  static std::unordered_map<uint32_t, Seen> seen;
  const uint32_t path = Load(base, op + 0x1C);
  if (const auto it = seen.find(op); it != seen.end() && it->second.path == path) return it->second.asks;
  Asks asks = Asks::kOther;
  const uint32_t steps = Readable(base, path, 0x18) ? Load(base, path + 8) : 0;
  if (steps == 2) {
    const uint32_t first = StackItem(base, op + 0x1C, 0), second = StackItem(base, op + 0x1C, 1);
    if (Readable(base, first, 0x2C) && Load(base, first) == kLocalOp && NameIs(base, first + kOpName, "store item scr") &&
        Readable(base, second, 0x2C) && NameIs(base, second + kOpName, "item check macro")) {
      asks = Asks::kHasCheck;
    }
  } else if (steps == 1) {
    if (const uint32_t step = StackItem(base, op + 0x1C, 0); step && Readable(base, step, 0x2C)) {
      if (NameIs(base, step + kOpName, "set")) asks = Asks::kSet;
      if (NameIs(base, step + kOpName, "val")) asks = Asks::kVal;
      if (NameIs(base, step + kOpName, "store item def") && Load(base, step) == kLocalOp) asks = Asks::kItem;
    }
  }
  if (seen.size() > 16384) seen.clear();
  seen[op] = {path, asks};
  return asks;
}

bool UsesMacro(uint8_t* base, uint32_t op, const char* name) {
  const uint32_t macro = script::LastItem(base, op + 0x1C);
  return macro && NameIs(base, macro + kName, name);
}

// What the running macro's own variable stands for, the first step of `op`'s path.
uint32_t LocalTarget(uint8_t* base, uint32_t op) {
  const uint32_t step = StackItem(base, op + 0x1C, 0), frame = Load(base, kFrame);
  if (!Readable(base, step, 0x2C) || !Readable(base, frame, 0x18)) return 0;
  const uint32_t slot = Load(base, step + kOpSlot), variables = Load(base, frame + 0x14);
  if (slot > 255 || !Readable(base, variables + 4 * slot, 4)) return 0;
  const uint32_t variable = Load(base, variables + 4 * slot);
  return Readable(base, variable, 0x20) ? Load(base, variable + kTarget) : 0;
}

// The list of variables of the actor who has the shop's items, 0 for none.
uint32_t ItemsOf(uint8_t* base, uint32_t actor) {
  if (!Readable(base, actor, 0xA0) || Load(base, actor) != kActor) return 0;
  const uint32_t list = Load(base, actor + kActorVariables);
  if (!Readable(base, list, 0x18)) return 0;
  const uint32_t count = Load(base, list + 8), items = Load(base, list + 0x14);
  if (count > 64 || !Readable(base, items, 4 * count)) return 0;
  for (uint32_t k = 0; k < count; ++k) {
    const uint32_t variable = Load(base, items + 4 * k);
    if (Readable(base, variable, 0x20) && NameIs(base, variable + kName, "StoreStrings")) return Load(base, variable + kTarget) ? list : 0;
  }
  return 0;
}

// The Skylander's portrait in both sizes. The game's sprites are stored bottom row first (toy_portraits.cpp).
std::array<Picture, 2> Portraits(const skylanders::portal::SkylanderInfo* sky) {
  std::array<Picture, 2> out;
  const auto image = sky ? PortraitOf(sky->id, sky->variant) : nullptr;
  if (!image || image->width < 2 || image->height < 2) return out;
  for (size_t k = 0; k < out.size(); ++k) {
    const int size = k ? 512 : 256;
    skylanders::alchemy::RgbaImage big{size, size, std::vector<uint8_t>(size_t(size) * size * 4)};
    for (int y = 0; y < size; ++y) {
      const float fy = std::max(0.0f, (y + 0.5f) * image->height / size - 0.5f);
      const int y0 = int(fy), y1 = std::min(y0 + 1, image->height - 1);
      for (int x = 0; x < size; ++x) {
        const float fx = std::max(0.0f, (x + 0.5f) * image->width / size - 0.5f);
        const int x0 = int(fx), x1 = std::min(x0 + 1, image->width - 1);
        for (int c = 0; c < 4; ++c) {
          const auto at = [&](int px, int py) { return float(image->rgba[(size_t(py) * image->width + px) * 4 + c]); };
          const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * (fx - x0);
          const float bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * (fx - x0);
          big.pixels[(size_t(y) * size + x) * 4 + c] = uint8_t(top + (bottom - top) * (fy - y0) + 0.5f);
        }
      }
    }
    skylanders::alchemy::FlipVertically(big);
    out[k] = skylanders::alchemy::EncodeXenosDxt5(big, true);
  }
  return out;
}

// The members of an item (a script structure: its list at +0x18), 0 for one it doesn't have.
uint32_t Member(uint8_t* base, uint32_t item, const char* name) {
  if (!Readable(base, item, 0x1C)) return 0;
  const uint32_t list = Load(base, item + 0x18);
  if (!Readable(base, list, 0x18)) return 0;
  const uint32_t count = Load(base, list + 8), items = Load(base, list + 0x14);
  if (count > 64 || !Readable(base, items, 4 * count)) return 0;
  for (uint32_t k = 0; k < count; ++k) {
    const uint32_t member = Load(base, items + 4 * k);
    if (Readable(base, member, 0x24) && NameIs(base, member + kName, name)) return member;
  }
  return 0;
}

// The texture of an item's icon: it stands right behind the sprite. {address of the data, width}, {} when a portrait doesn't fit.
std::pair<uint32_t, uint32_t> IconPixels(uint8_t* base, uint32_t icon) {
  const uint32_t sprite = icon ? Load(base, icon + kTarget) : 0;
  if (!Readable(base, sprite, 0x300)) return {};
  for (uint32_t at = sprite + 0xC0; at < sprite + 0x300 - 0x50; at += 4) {
    if (Load(base, at) != kTexture) continue;
    const uint32_t size = Load(base, at + kTextureSize), width = size >> 16, height = size & 0xFFFF;
    const uint32_t data = Load(base, at + kTextureData);
    if (width != height || (width != 256 && width != 512) || !Readable(base, data, 8)) return {};
    const uint32_t pixels = Load(base, data + 4);
    // One byte per pixel and no smaller copies: DXT5, as all of the shop's are.
    if ((Load(base, data) & 0xFFFFFF) != width * height || !Readable(base, pixels, width * height)) return {};
    return {pixels, width};
  }
  return {};
}

std::string With(std::string text, std::string_view mark, std::string_view value) {
  if (const size_t at = text.find(mark); at != std::string::npos) text.replace(at, mark.size(), value);
  return text;
}

// A text object like `model` with our line; the game counts who uses it, and it is never let go. `which`: its place in our memory.
uint32_t Text(uint8_t* base, uint32_t model, size_t which, std::string_view text) {
  const uint32_t at = g_texts + uint32_t(which * (kTextSize + 8 + (kLine + 1) * 2)), chars = at + kTextSize + 8;
  std::memcpy(base + at, base + model, kTextSize);
  Store(base, at + 4, (Load(base, model + 4) & 0xFFFF0000u) | 0x1000);
  Store(base, at + kTextChars, chars);
  size_t out = 0;
  for (size_t k = 0; k < text.size() && out < kLine; ++out) {
    const uint8_t c = uint8_t(text[k]);
    uint32_t code = c;
    size_t more = 0;
    if (c >= 0xE0) {
      code = c & 0x0F, more = 2;
    } else if (c >= 0xC0) {
      code = c & 0x1F, more = 1;
    }
    for (++k; more > 0 && k < text.size(); --more, ++k) code = code << 6 | (uint8_t(text[k]) & 0x3F);
    rex::memory::store_and_swap<uint16_t>(base + chars + 2 * out, uint16_t(code));
  }
  rex::memory::store_and_swap<uint16_t>(base + chars + 2 * out, 0);
  return at;
}

// Makes `item` a card of the run's ware, true when it fits.
bool Dress(uint8_t* base, uint32_t item, size_t ware) {
  const uint32_t name = Member(base, item, "name"), text = Member(base, item, "description"), cost = Member(base, item, "cost"),
                 icon = Member(base, item, "icon"), image = Member(base, item, "image"),
                 bought = Member(base, item, "item purchase macro"), check = Member(base, item, "item check macro");
  if (!name || !text || !cost || !icon || !bought || !check || (image && Load(base, image + kTarget))) return false;
  const uint32_t name_text = Load(base, name + kTarget), more_text = Load(base, text + kTarget);
  if (!Readable(base, name_text, kTextSize) || Load(base, name_text) != kText || !Readable(base, more_text, kTextSize) ||
      Load(base, more_text) != kText) {
    return false;
  }
  const auto [pixels, width] = IconPixels(base, icon);
  if (!pixels) return false;
  if (!g_texts) {
    g_texts = rex::system::kernel_state()->memory()->SystemHeapAlloc(
        uint32_t(2 * skylanders::portal::run::kShopSize * (kTextSize + 8 + (kLine + 1) * 2)));
    if (!g_texts) return false;
  }
  Offer offer;
  offer.item = item;
  offer.skylander = g_wares[ware];
  const auto* sky = skylanders::menu_draw::FigureOfCharacter(offer.skylander);
  std::string line = skylanders::menu_draw::GermanText()
                         ? "Element %e. Schlie\xC3\x9Ft sich f\xC3\xBCr %c M\xC3\xBCnzen deinem Durchlauf an."
                         : "%e Skylander. Joins your run for %c coins.";
  line = With(line, "%e", sky ? skylanders::menu_draw::ElementWord(skylanders::portal::FigureElement(*sky)) : "?");
  line = With(line, "%c", std::to_string(skylanders::portal::run::kShopPrice));
  const auto change = [&](uint32_t at, uint32_t to) {
    offer.changed.push_back({at, Load(base, at), to});
    Store(base, at, to);
  };
  change(name + kTarget, Text(base, name_text, 2 * ware, offer.skylander));
  change(text + kTarget, Text(base, more_text, 2 * ware + 1, line));
  change(cost + kNumber, skylanders::portal::run::kShopPrice);
  change(bought + kTarget, 0);
  change(check + kTarget, 0);
  if (g_pictures.size() > ware && g_pictures[ware].valid()) {
    static std::array<Picture, 2> pictures;
    pictures = g_pictures[ware].get();
    offer.portrait = std::move(pictures[width == 512 ? 1 : 0]);
  }
  if (offer.portrait.size() == size_t(width) * width) {
    offer.pixels = pixels;
    offer.own.assign(base + pixels, base + pixels + offer.portrait.size());
    std::memcpy(base + pixels, offer.portrait.data(), offer.portrait.size());
  } else {
    REXLOG_WARN("Shop: no portrait of {} in {} pixels", offer.skylander, width);
  }
  REXLOG_INFO("Shop: {} on a card of the game's shop (item {:08X}, picture {:08X}, {} wide)", offer.skylander, item, pixels, width);
  g_offers.push_back(std::move(offer));
  return true;
}

// Whether the menu shows this item.
bool Shown(uint8_t* base, uint32_t item) {
  for (const Offer& offer : g_offers) {
    if (offer.item == item) return !offer.sold;
  }
  return g_offers.size() < g_wares.size() && Dress(base, item, g_offers.size());
}

// The items as the game had them, where nobody else has changed them since: their memory may be gone with the menu.
void Undress(uint8_t* base) {
  for (const Offer& offer : g_offers) {
    for (const auto& [at, was, ours] : offer.changed) {
      if (Readable(base, at, 4) && Load(base, at) == ours) Store(base, at, was);
    }
    if (offer.pixels && Readable(base, offer.pixels, uint32_t(offer.own.size())) &&
        std::memcmp(base + offer.pixels, offer.portrait.data(), offer.portrait.size()) == 0) {
      std::memcpy(base + offer.pixels, offer.own.data(), offer.own.size());
    }
  }
  g_offers.clear();
}

void Close(uint8_t* base, const char* why) {
  if (g_step == Step::kClosed) return;
  REXLOG_INFO("Shop: the game's shop is closed ({})", why);
  Undress(base);
  g_step = Step::kClosed;
  g_chosen = 0;
  DropPictures();
  run::SellerClosed(g_player, g_visit);
}

// The page of our own instead.
void OpenOwnPage() {
  g_step = Step::kClosed;
  DropPictures();
  run::OpenShopPage(g_player, g_visit);
}

void Buy() {
  for (Offer& offer : g_offers) {
    if (offer.item != g_chosen || offer.sold) continue;
    offer.sold = run::Buy(offer.skylander);
    REXLOG_INFO("Shop: {} {}, {} coins left", offer.skylander, offer.sold ? "bought" : "not bought", run::CurrentChoices().coins);
    return;
  }
  REXLOG_WARN("Shop: a purchase of an item that isn't the run's ({:08X})", g_chosen);
}

}  // namespace

void StoreActor(uint8_t* base, uint32_t actor) {
  if (g_auric || !Load(base, actor + kActorVariables)) return;
  const uint32_t name = Load(base, actor + kName);
  if (!name || Load(base, name & ~1u) != 0x41757269u) return;  // "Auri"
  if (!ItemsOf(base, actor)) return;
  g_auric = actor;
  REXLOG_INFO("Shop: the real Auric has the shop's items ({:08X})", actor);
}

bool StoreOpens(uint8_t* base, uint32_t actor, uint32_t player, uint32_t visit) {
  if (g_step != Step::kClosed) Close(base, "a new visit");
  if (!g_auric || !ItemsOf(base, g_auric)) {
    REXLOG_INFO("Shop: nobody here has the items of the game's shop, the page of our own opens");
    g_auric = 0;
    return false;
  }
  g_wares.clear();
  DropPictures();
  for (const run::SellerWare& ware : run::SellerWares()) {
    if (g_wares.size() == skylanders::portal::run::kShopSize) break;
    g_wares.push_back(ware.skylander);
    g_pictures.push_back(std::async(std::launch::async, Portraits, skylanders::menu_draw::FigureOfCharacter(ware.skylander)));
  }
  if (g_wares.empty()) return false;
  g_seller = actor;
  g_player = player;
  g_visit = visit;
  g_step = Step::kPressed;
  g_since = g_used = Clock::now();
  return true;
}

void StoreFrame(uint8_t* base, bool hub) {
  if (!hub) {
    Close(base, "the hub is left");
    g_auric = 0;
    return;
  }
  if (g_step == Step::kClosed) return;
  const auto now = Clock::now();
  if (now - g_used > std::chrono::seconds(5)) {
    g_used = now;
    run::SellerUsed(g_player, g_visit);
  }
  if (g_offers.empty() && now - g_since > std::chrono::seconds(20)) Close(base, "it did not open");
}

uint32_t StoreVisitor() { return g_step == Step::kClosed ? 0 : 1u << g_player; }

bool StoreUses(uint8_t* base, uint32_t op) {
  if (g_step == Step::kClosed) return false;
  if (g_step == Step::kOpen) {
    if (!g_offers.empty() && UsesMacro(base, op, "Store UI - Clear Store UI")) Close(base, "by the player");
    return false;
  }
  if (g_step != Step::kPressed) return false;
  // The seller's script, right after the press: on to where the menu is opened.
  const Ops ops = Running(base);
  const uint32_t position = Load(base, kPosition);
  for (uint32_t k = position; k + 1 < ops.count; ++k) {
    const uint32_t find = OpAt(base, ops, k), use = OpAt(base, ops, k + 1);
    if (!Readable(base, find, 0x40) || Load(base, find) != kFindOp || !Readable(base, use, 0x40) || Load(base, use) != kUseOp ||
        !UsesMacro(base, use, "System - Store UI - Show Menu")) {
      continue;
    }
    REXLOG_INFO("Shop: the seller's script goes on at {} instead of {}", k, position);
    g_step = Step::kFinding;
    Store(base, kPosition, k);
    return true;
  }
  REXLOG_WARN("Shop: the seller's script opens no menu, the page of our own opens");
  Store(base, kPosition, position + rex::memory::load_and_swap<uint16_t>(base + op + kSkip));
  OpenOwnPage();
  return true;
}

void StoreChecked(PPCContext& ctx, uint8_t* base, uint32_t op, uint32_t before) {
  if (g_step != Step::kOpen) return;
  const Asks asks = PathOf(base, op);
  if (asks != Asks::kSet && asks != Asks::kVal) return;
  const Ops ops = Running(base);
  if (!before || OpAt(base, ops, before - 1) != op) return;
  // The menu looks at `val` too, against the price, right after it asked for the money. Only the save macro has its look at `set`
  // three ops before.
  if (asks == Asks::kVal) {
    const uint32_t set = before > 4 ? OpAt(base, ops, before - 4) : 0;
    if (!Readable(base, set, 0x24) || PathOf(base, set) != Asks::kSet) return;
  }
  const uint32_t yes = before;
  // The macro's own parameters stand right before: all macros of a level share one long list.
  const uint32_t about = ParameterNamed(ctx, base, ops, before > kFromParameters ? before - kFromParameters : 0, before, "save param info");
  if (!about || !Readable(base, Load(base, about + kTarget), 0xC) || !NameIs(base, Load(base, about + kTarget) + kName, "pp_Money")) return;
  if (asks == Asks::kSet) {
    if (Load(base, kPosition) != yes) return;  // it is to be written
    const uint32_t money = ParameterNamed(ctx, base, ops, 0, before, "return value");
    if (!money) return;
    const uint32_t coins = run::CurrentChoices().coins;
    static bool told = false;
    if (!told) REXLOG_INFO("Shop: the purse has {} coins (the toy's {:08X})", coins, Load(base, money + kNumber));
    told = true;
    Store(base, money + kNumber, coins);
    return;
  }
  // The menu writes the coins less the price. Anything else is another player's gold meanwhile, reckoned from the coins the
  // get above answered: not a purchase, and not to be written either.
  const uint32_t val = ParameterNamed(ctx, base, ops, before > kFromParameters ? before - kFromParameters : 0, before, "val");
  const uint32_t number = val ? Load(base, val + kNumber) : 0;
  const int32_t left = int32_t(run::CurrentChoices().coins) - int32_t(skylanders::portal::run::kShopPrice);
  if (val && int32_t(number) != left && std::bit_cast<float>(number) != float(left)) {
    REXLOG_INFO("Shop: {:08X} to be saved as gold is no purchase ({} would be), left out", number, left);
  } else {
    if (!val) REXLOG_WARN("Shop: the value to be saved was not found, taken for the purchase");
    Buy();
  }
  Store(base, kPosition, yes);  // "the value is there already": nothing is written
}

}  // namespace giantsrecomp

REX_HOOK_RAW(sub_821D68E0) {
  using namespace giantsrecomp;
  if (g_step != Step::kFinding) return __imp__sub_821D68E0(ctx, base);
  const uint32_t items = ItemsOf(base, g_auric), own = Load(base, g_seller + kActorVariables), before = Load(base, kPosition);
  if (items) Store(base, g_seller + kActorVariables, items);
  __imp__sub_821D68E0(ctx, base);
  Store(base, g_seller + kActorVariables, own);
  if (!items || Load(base, kPosition) != before) {
    REXLOG_WARN("Shop: the items were not found, the page of our own opens");
    OpenOwnPage();
    return;
  }
  g_step = Step::kOpen;
  REXLOG_INFO("Shop: the game's shop opens for player {}, {} ware(s), {} coins", g_player + 1, g_wares.size(),
              skylanders::run::CurrentChoices().coins);
}

// The scripts' check of a reference. The menu's scripts look at an item before they work with it (`store item def`): the last one
// before the money goes is the one that is bought. And where the menu's cards are made it is decided here who gets one.
// Called by the hook of sub_821D7948 (extra_players_hook.cpp) in place of the game's function.
void giantsrecomp::StoreChecksReference(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t op = ctx.r3.u32;
  const Asks asks = g_step == Step::kOpen ? PathOf(base, op) : Asks::kOther;
  if (asks == Asks::kItem) {
    // A card of the menu; the item it was made of is what the question gets along (`additional data to add to confirm page`).
    const uint32_t card = LocalTarget(base, op), extra = card ? Member(base, card, "confirm prompt extra") : 0;
    if (const uint32_t item = extra ? Load(base, extra + kTarget) : 0) g_chosen = item;
  }
  if (asks != Asks::kHasCheck) return __imp__sub_821D7948(ctx, base);
  const uint32_t item = LocalTarget(base, op), before = Load(base, kPosition);
  const bool shown = item && Shown(base, item);
  __imp__sub_821D7948(ctx, base);
  const Ops ops = Running(base);
  if (!before || OpAt(base, ops, before - 1) != op) return;
  const uint32_t card = before + rex::memory::load_and_swap<uint16_t>(base + op + kSkip);  // as for an item without a check macro
  if (shown) {
    Store(base, kPosition, card);
    return;
  }
  // As after a check macro that says so: the op behind `check unavailable > 0`.
  for (uint32_t k = before; k < card; ++k) {
    const uint32_t check = OpAt(base, ops, k), step = Readable(base, check, 0x24) ? StackItem(base, check + 0x1C, 0) : 0;
    if (step && Load(base, check) == kCheckOp && Readable(base, step, 0x2C) && NameIs(base, step + kOpName, "unavailable")) {
      Store(base, kPosition, k + 1);
      return;
    }
  }
  REXLOG_WARN("Shop: an item that isn't the run's stays in the menu ({:08X})", item);
}
