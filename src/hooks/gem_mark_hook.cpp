// A question mark in the Soul Gems while they bring random Skylanders (skylanders-portal's run_gem_random), and the
// message at the pickup names the one who joins.
//
// The picture. Each story level's gem shows its Skylander's "<model>avatar.png", a 128 x 128 DXT5 texture of the
// level's own scene (kAvatars, read from the 16 level files on 2026-12-24; nothing else in a level has one of these
// names). Every texture the game loads is an igImage2 (vtable 820EBD28): its file name at +8, the size at +0x30 and
// +0x32, its GPU texture's handle at +0x50, -1 until the first draw makes it. That is done in sub_82324608 (r4 the visual
// context, r5 the igImage2; its only caller is sub_82324758, the texture attribute's apply). sub_822F74F0 (r3 the
// context, r4 the handle; a leaf that only walks the pool's blocks) gives the texture's record: a D3D texture object at
// +8, whose fetch constant is at record +0x24, where SetTexture (sub_823D9448) reads the six words at every draw. Those
// words are all that changes (skylanders-portal gem_mark.h). The record keeps the pixels' own pointer at +0x48, and that
// is what the game frees with the texture (sub_822F7678), so the changed words can't free ours.
//
// The question mark is the game's own: "questionmark.png" of the collection screen, 256 x 256, white and see-through
// around. It is only in the second hub's files, so it is read from the player's disc folder the first time random Soul
// Gems are on, on a thread of its own (only the blocks with this picture are unpacked).
//
// The message. The texts are the level's StringInfo objects (vtable 820DD548: key at +8, the text in UTF-16 at +0x18);
// sub_821DA218 (r3 the StringInfo) gives each one its text while the level loads. The script (ChampionUpgradeToken.ai)
// shows "CU_New_SoulGem" ("You found a Soul Gem! New power is available:") and "<toy id>_<model>_Upgrade" ("Shake it!
// for Pop Fizz"). While random Soul Gems are on, the first shows the game's own shorter "CU_New_YouFoundSoulGem_PreNari"
// ("You found a Soul Gem!") and the second the name of who joins, so the game's box stays and is right in every
// language. The box itself ("UI - Theatrical Report - Soul Gem - Create") takes that Skylander's own name, "108_Toy_Name",
// as its second line. That text is there once for the whole game (the HUD, the collection), so it is the joiner's only from
// the pickup until the box has gone (GemBoxComes, GemBoxShows).
// The box's own line is "UI TR Soul Gem Found", and the gem beside it leaves room for about 28 letters: the German one, "Du hast
// einen Seelenstein gefunden!" with 35, runs under the gem, in the original game too (a picture of 2026-12-27). CU_New_SoulGem
// begins with a shorter one there ("Seelenstein gefunden!"), so a line that is too long gets that sentence, random Soul Gems or
// not (FitLine). The loader only puts a pointer into the language's text block into the object, it frees nothing (read in
// sub_821DA218), so ours can stand there as the names do.
// The question after it ("Would you like to preview Pop Fizz?") stays as it is: its movie is that one's, and
// so is the power the save gets. With nobody left to join, or the switch off, the game's texts are back.
//
// The objects go with the level and their memory is used again: before a pointer is written, the object's vtable, its
// key's pointer and the text pointer must be what was seen here. Seen in a memory picture of Level_210_TheVillage
// (2026-12-24): the image objects with their names, the 16 pairs of texts. A guess until a run has shown it: that the
// box reads the text's pointer when it comes up. The portraits are see-through around the head as well (read from four
// of them), so the gem's surface is made for that.

#include "hooks/gem_mark_hook.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

#include "alchemy/iga8_archive.h"
#include "alchemy/igz6_file.h"
#include "hooks/script_objects.h"
#include "portal/figure_catalog.h"
#include "portal/figure_info.h"
#include "portal_rex/gem_mark.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"

extern "C" void __imp__sub_82324608(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821DA218(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_822F74F0(PPCContext& __restrict ctx, uint8_t* base);

namespace {

// The gems' portraits, by level: Level_200 to Level_215.
constexpr std::string_view kAvatars[] = {
    "titanlifeavatar.png",    "firedogavatar.png",    "eagleavatar.png",      "steampunkgirlavatar.png",
    "cyclopsgiantavatar.png", "giantairavatar.png",   "earthgiantavatar.png", "icevalkyrieavatar.png",
    "whaleavatar.png",        "robogiant2avatar.png", "alchemistavatar.png",  "earthdragonavatar.png",
    "undeadrideravatar.png",  "shroomyavatar.png",    "firegiantavatar.png",  "djiniavatar.png"};
constexpr uint32_t kSide = 128;

constexpr uint32_t kImageName = 0x08;  // in an igImage2
constexpr uint32_t kImageHandle = 0x50;
constexpr uint32_t kRecordFetch = 0x24;  // the fetch constant in a texture's record

constexpr uint32_t kStringInfo = 0x820DD548;  // vtable
constexpr uint32_t kStringKey = 0x08;
constexpr uint32_t kStringText = 0x18;

constexpr char kMarkArchive[] = "Level_Hub_2_Stage_3.bld";  // the smallest of the four that have it
constexpr char kScene[] = "level.bld";
constexpr std::string_view kMarkName = "/sprites/collections/questionmark.png";

std::filesystem::path g_rom;

uint32_t Word(const uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
bool GuestPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

// A name of the object the game works on right now (the pointer's lowest bit is a tag); at most 160 characters.
std::string_view NameAt(const uint8_t* base, uint32_t field) {
  const uint32_t name = Word(base, field) & ~1u;
  if (!GuestPointer(name)) return {};
  const char* text = reinterpret_cast<const char*>(base + name);
  return {text, strnlen(text, 160)};
}

void LoadQuestionMark(const std::filesystem::path& rom) {
  namespace alchemy = skylanders::alchemy;
  const auto archive = alchemy::Iga8Archive::Open(rom / "level" / kMarkArchive);
  if (const auto scene = archive ? archive->Find(kScene) : std::nullopt) {
    auto igz = alchemy::Igz6File::Parse(
        [&archive, index = *scene](uint64_t offset, size_t size, uint8_t* out) {
          return archive->Read(index, offset, size, out);
        },
        archive->length(*scene));
    if (igz) {
      for (const auto& image : igz->Images()) {
        if (!std::string_view(image.name).ends_with(kMarkName)) continue;
        auto rgba = igz->Decode(image);
        if (!rgba) break;
        // Stored upside down as all these sprites; SetGemQuestionMark takes the top row first.
        alchemy::FlipVertically(*rgba);
        // The collection screen draws it as a faint one (its cover goes up to 136 of 255); the portraits are solid.
        uint8_t most = 1;
        for (size_t p = 3; p < rgba->pixels.size(); p += 4) most = std::max(most, rgba->pixels[p]);
        for (size_t p = 3; p < rgba->pixels.size(); p += 4) rgba->pixels[p] = uint8_t(rgba->pixels[p] * 255 / most);
        REXLOG_INFO("Soul Gem mark: the game's question mark, {} x {}", rgba->width, rgba->height);
        skylanders::SetGemQuestionMark(rgba->width, rgba->height, std::move(rgba->pixels));
        return;
      }
    }
  }
  REXLOG_WARN("Soul Gem mark: no question mark in {}, the gems keep their portraits", kMarkArchive);
}

// The texts of the level loaded last. (The loader and the scripts may be on two threads.)
struct Text {
  uint32_t object = 0;  // the StringInfo, 0: none
  uint32_t key = 0;     // its key's pointer
  uint32_t was = 0;     // the text the game gave it
  uint32_t ours = 0;    // the text it has from us, 0: the game's
};
constexpr int kFirstToy = 100, kToys = 16;  // Jet-Vac to Fright Rider, the toy ids of Giants' own Skylanders
std::mutex g_mutex;
Text g_found;                       // CU_New_SoulGem
Text g_short;                       // CU_New_YouFoundSoulGem_PreNari
Text g_line;                        // UI TR Soul Gem Found, the box's first line
bool g_line_new = false;            // FitLine has to look at the texts
uint32_t g_sentence = 0;            // the shorter sentence in our memory, 0: the game's fits
std::array<Text, kToys> g_upgrade;  // <toy id>_<model>_Upgrade
std::array<Text, kToys> g_own_name;  // <toy id>_Toy_Name

// The box about a pickup: the toy whose name is the joiner's now (-1: none), and until when when nothing more is heard of it.
std::atomic<int> g_box{-1};
std::chrono::steady_clock::time_point g_box_until{};

// The level's text object has got its text.
void TextGiven(const uint8_t* base, uint32_t object) {
  if (!GuestPointer(object)) return;
  const std::string_view key = NameAt(base, object + kStringKey);
  if (key.size() < 12) return;
  Text* text = nullptr;
  if (key == "CU_New_SoulGem") {
    text = &g_found;
  } else if (key == "CU_New_YouFoundSoulGem_PreNari") {
    text = &g_short;
  } else if (key == "UI TR Soul Gem Found") {
    text = &g_line;
  } else if (const bool name = key.size() == 12 && key.ends_with("_Toy_Name");
             key[0] == '1' && key[3] == '_' && (name || key.ends_with("_Upgrade"))) {
    const int toy = 100 + (key[1] - '0') * 10 + (key[2] - '0') - kFirstToy;
    if (toy >= 0 && toy < kToys) text = &(name ? g_own_name : g_upgrade)[size_t(toy)];
  }
  if (!text) return;
  std::lock_guard lock(g_mutex);
  *text = {object, Word(base, object + kStringKey), Word(base, object + kStringText), 0};
  if (text == &g_line || text == &g_found) g_line_new = true;
}

// Whether the object still is what was seen; forgets it when it isn't.
bool Still(uint8_t* base, Text& text) {
  if (!text.object) return false;
  const uint8_t* object = giantsrecomp::script::Readable(base, text.object, kStringText + 4);
  if (object && Word(object, 0) == kStringInfo && Word(object, kStringKey) == text.key &&
      Word(object, kStringText) == (text.ours ? text.ours : text.was)) {
    return true;
  }
  text = {};
  return false;
}

// Gives the object `wanted` as its text (0: the game's own back). True when that changed something.
bool PutText(uint8_t* base, Text& text, uint32_t wanted) {
  if (!Still(base, text) || text.ours == wanted) return false;
  rex::memory::store_and_swap<uint32_t>(base + text.object + kStringText, wanted ? wanted : text.was);
  text.ours = wanted;
  return true;
}

// The names of who joins, one place per toy, in the game's memory (UTF-16, the high byte first).
constexpr uint32_t kNameBytes = 128;
uint32_t g_names = 0;
std::array<std::string, kToys> g_written;

// The guest address of `name` in place `toy`, 0 when it can't be shown there (the catalog's names are plain ASCII).
uint32_t NameText(uint8_t* base, size_t toy, const std::string& name) {
  if (name.empty() || name.size() * 2 + 2 > kNameBytes) return 0;
  for (const char c : name) {
    if (uint8_t(c) >= 0x80) return 0;
  }
  if (!g_names) g_names = rex::system::kernel_state()->memory()->SystemHeapAlloc(kNameBytes * kToys);
  if (!g_names) return 0;
  const uint32_t at = g_names + uint32_t(toy) * kNameBytes;
  if (g_written[toy] != name) {
    for (size_t i = 0; i <= name.size(); ++i) {
      base[at + 2 * i] = 0;
      base[at + 2 * i + 1] = i < name.size() ? uint8_t(name[i]) : 0;
    }
    g_written[toy] = name;
  }
  return at;
}

// A text of the game in UTF-16, empty when it can't be read or is longer than any of these.
std::u16string WideAt(uint8_t* base, uint32_t at) {
  std::u16string out;
  while (out.size() < 160) {
    const uint8_t* c = giantsrecomp::script::Readable(base, at + 2 * uint32_t(out.size()), 2);
    if (!c) return {};
    const char16_t letter = char16_t(c[0] << 8 | c[1]);
    if (!letter) return out;
    out += letter;
  }
  return {};
}

// The box's line runs under the gem when it is longer than kRoom: then the first sentence of CU_New_SoulGem, if that fits.
void FitLine(uint8_t* base) {
  constexpr size_t kRoom = 28;
  static uint32_t memory = 0;
  std::lock_guard lock(g_mutex);
  if (!g_line_new) return;
  g_line_new = false;
  g_sentence = 0;
  if (!Still(base, g_line) || !Still(base, g_found)) return;
  const std::u16string line = WideAt(base, g_line.was), found = WideAt(base, g_found.was);
  const size_t end = found.find(u'!');
  if (line.size() <= kRoom || end == found.npos || end >= kRoom) return;
  if (!memory) memory = rex::system::kernel_state()->memory()->SystemHeapAlloc(uint32_t(2 * (kRoom + 1)));
  if (!memory) return;
  for (size_t i = 0; i <= end + 1; ++i) {
    rex::memory::store_and_swap<uint16_t>(base + memory + 2 * i, i <= end ? uint16_t(found[i]) : uint16_t(0));
  }
  g_sentence = memory;
  PutText(base, g_line, memory);
  REXLOG_INFO("Soul Gem mark: the pickup's line has {} letters, the shorter one {}", line.size(), end + 1);
}

// Whose gem each toy's is.
const std::array<std::string, kToys>& Gems() {
  static const std::array<std::string, kToys> gems = [] {
    std::array<std::string, kToys> out;
    for (int i = 0; i < kToys; ++i) {
      if (const auto* sky = skylanders::portal::FindSkylander(uint16_t(kFirstToy + i), 0)) {
        out[size_t(i)] = std::string(skylanders::portal::CharacterName(*sky));
      }
    }
    return out;
  }();
  return gems;
}

// The message's texts for the switch as it is now.
void Texts(uint8_t* base, bool random) {
  const std::array<std::string, kToys>& gems = Gems();
  std::lock_guard lock(g_mutex);
  bool any = false;
  for (size_t i = 0; i < gems.size(); ++i) {
    const uint32_t name = random ? NameText(base, i, skylanders::GemJoiner(gems[i])) : 0;
    PutText(base, g_upgrade[i], name);
    any = any || g_upgrade[i].ours;
  }
  const uint32_t found = !any ? 0 : g_sentence ? g_sentence : Still(base, g_short) ? g_short.was : 0;
  if (PutText(base, g_found, found)) {
    REXLOG_INFO("Soul Gem mark: the pickup's message {}", found ? "names who joins" : "is the game's again");
  }
}

}  // namespace

namespace giantsrecomp {

void InstallGemMark(const std::filesystem::path& rom_dir) { g_rom = rom_dir; }

void GemBoxComes(uint8_t* base, const char* gem) {
  if (!gem) return;
  if (!skylanders::run::GemsAreRandom()) {
    skylanders::GemBoxNames(gem);  // the box says it already, no message of the menu over the one of the game
    return;
  }
  const auto& gems = Gems();
  const size_t toy = size_t(std::find(gems.begin(), gems.end(), gem) - gems.begin());
  if (toy >= gems.size()) return;
  std::lock_guard lock(g_mutex);
  if (const int last = g_box; last >= 0) PutText(base, g_own_name[size_t(last)], 0);
  g_box = -1;
  const std::string joins = skylanders::GemJoiner(gem);
  if (!PutText(base, g_own_name[toy], NameText(base, toy, joins))) return;
  skylanders::GemBoxNames(joins);
  g_box = int(toy);
  g_box_until = std::chrono::steady_clock::now() + std::chrono::seconds(15);  // it came 4 s after the pickup
  REXLOG_INFO("Soul Gem mark: the pickup's box names who joins");
}

void GemBoxShows() {
  if (g_box.load(std::memory_order_relaxed) < 0) return;
  std::lock_guard lock(g_mutex);
  g_box_until = std::chrono::steady_clock::now() + std::chrono::seconds(1);
}

void GemMarkFrame(uint8_t* base) {
  using Clock = std::chrono::steady_clock;
  if (g_box.load(std::memory_order_relaxed) >= 0) {
    std::lock_guard lock(g_mutex);
    if (const int toy = g_box; toy >= 0 && Clock::now() > g_box_until) {
      PutText(base, g_own_name[size_t(toy)], 0);
      g_box = -1;
      REXLOG_INFO("Soul Gem mark: the pickup's box has gone, the name is the game's again");
    }
  }
  static bool loading = false, last = false;
  static Clock::time_point next{};
  const bool random = skylanders::run::GemsAreRandom();
  if (random && !loading && !g_rom.empty()) {
    loading = true;
    std::thread(LoadQuestionMark, g_rom).detach();
  }
  skylanders::GemMarkFrame(base);
  const Clock::time_point now = Clock::now();
  static Clock::time_point fit{};
  if (now >= fit) {
    FitLine(base);
    fit = now + std::chrono::seconds(1);
  }
  if (random == last && (!random || now < next)) return;
  Texts(base, random);
  last = random;
  next = now + std::chrono::seconds(1);
}

}  // namespace giantsrecomp

// The game makes a picture's GPU texture (at its first draw).
REX_HOOK_RAW(sub_82324608) {
  const uint32_t context = ctx.r4.u32, image = ctx.r5.u32;
  const bool made_before = Word(base, image + kImageHandle) != 0xFFFFFFFF;
  __imp__sub_82324608(ctx, base);
  const uint32_t handle = Word(base, image + kImageHandle);
  if (made_before || handle == 0xFFFFFFFF) return;
  const std::string_view path = NameAt(base, image + kImageName);
  const std::string_view name = path.substr(path.find_last_of('/') + 1);
  bool gem = false;
  for (const std::string_view avatar : kAvatars) gem = gem || name == avatar;
  if (!gem) return;
  PPCContext call = ctx;  // its own registers: the game's code goes on with what sub_82324608 left
  call.r3.u64 = context;
  call.r4.u64 = handle;
  sub_822F74F0(call, base);
  if (const uint32_t record = call.r3.u32) {
    skylanders::GemTextureMade(base, record + kRecordFetch, kSide, kSide, std::string(name));
  }
}

// The level's loader gives a StringInfo its text.
REX_HOOK_RAW(sub_821DA218) {
  const uint32_t object = ctx.r3.u32;
  __imp__sub_821DA218(ctx, base);
  TextGiven(base, object);
}
