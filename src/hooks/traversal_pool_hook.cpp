// The memory of the game's drawing passes gets more room, and a pass that gets none is left out (Core of Light #350: a
// crash in the Chompy Mage fight in Wilikin Village, three sessions out of three, a write of guest 0xCA4 in sub_82198D00).
//
// Everything a pass over the scene collects (igTraversalInstance: its list of states, the attributes, the draws) lives in
// one pool, igTraversal's _heap at 0x8267F078, and stays there until the same pass starts anew. sub_822E5B70 makes it, at
// the size from the disc's alchemy.xml: traversalBlockSize 1024 times traversalBlockCount 1024, so 1 MB (Trap Team's disc
// gives the same engine 2 MB). The engine copes with a full pool: the pass's own list then stays away, the byte
// behind it says so, and sub_822E5600 leaves the pass out. The game's own code in between, six functions that start a
// pass, writes into the list without a look: address 0 plus 20 times a number plus 16, the report's crash.
//
// Proven 2026-12-28 by refusing the memory on purpose: the same crash. Not seen: the pool running full in that fight (the
// report crashed at 165 FPS and not at 60). So the log says how much was in use. The room is what helps: about twenty more
// functions of the game use this memory without a look (sub_8219BD38 was the next to crash), the hooks here only cover the
// report's place.
//
// Why the frame rate matters (read from the level's scripts, 2026-12-28): the boss's bullet spinners count their time in
// pictures, a sixtieth of a second each, while a bullet lives about four seconds of real time. So the bullets in the air, and
// the draws in this pool, grow with the frame rate: about 240 at 60 FPS, 670 at 165.
//
// Behind the pool there is a reserve for whatever it still refuses, so that the game doesn't get address 0. Every block
// comes from sub_822BDE68 and goes back through sub_822BE288, and which of the two memories a block belongs to is told by its
// address alone.

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

REX_EXTERN(__imp__sub_822BDE68);
REX_EXTERN(__imp__sub_822BE288);

namespace {

constexpr uint32_t kPoolPointer = 0x8267F078;  // igTraversal::_heap
constexpr uint32_t kPoolBytes = 16;            // in the pool: its size, and what is taken right now
constexpr uint32_t kPoolUsed = 24;
constexpr uint32_t kPassList = 144 + 8;  // a pass's list of states (its state manager at +144); 0: it got no memory

// 8 MB. The block size is the engine's own default and Trap Team's; the count is the most the pool can have: its twelve
// levels (block size, twice that, ...) and the 3840 bytes for its bits both end at 2048 blocks. The game's own heap has no
// 8 MB in one piece at that point (its answer is 0, and the game then runs with a pool at address 0: a crash at every
// start, tried 2026-12-27), so this memory comes from the console's physical memory, where that heap lies as well.
// That memory is given out from the top, so the 8 MB lie right under what the game has by then, and what it takes later
// lies 8 MB lower than without them. Nothing found that counts on such an address.
constexpr uint32_t kBlockSize = 4096;
constexpr uint32_t kBlockCount = 2048;

std::atomic<uint32_t> g_games_own{1024 * 1024};  // what the disc's settings ask for

uint8_t* Base() { return rex::system::kernel_state()->memory()->virtual_membase(); }
uint32_t Load(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }

// Console memory out of the physical heap, from the top (the SDK's physical heaps know no other way); 0: none to be had.
uint32_t TakeMemory(uint32_t bytes) {
  constexpr uint32_t kPage = 64 * 1024;
  uint32_t memory = 0;
  auto* heap = rex::system::kernel_state()->memory()->LookupHeapByType(true, kPage);
  if (!heap->Alloc(bytes, kPage, rex::memory::kMemoryAllocationReserve | rex::memory::kMemoryAllocationCommit,
                   rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite, true, &memory)) {
    return 0;
  }
  return memory;
}

// The reserve: 4 MB in pieces of 4 KB, taken from the console's memory the first time the pool refuses something and then
// kept. A request gets as many pieces in a row as it needs (the lists' blocks one, a pass's list of states a few).
constexpr uint32_t kPiece = 4096;
constexpr uint32_t kPieces = 1024;
constexpr uint16_t kInside = 0xFFFF;

std::mutex g_reserve_mutex;
std::atomic<uint32_t> g_reserve{0};  // its address, set once
bool g_reserve_failed = false;
std::array<uint16_t, kPieces> g_reserve_taken{};  // 0: free; at a block's first piece how many it has, at the others kInside
uint32_t g_reserve_used = 0;                      // pieces

// A block of the reserve, 0: none left. `used` and `size` are the pool's own, for the log.
uint32_t TakeFromReserve(uint32_t bytes, uint32_t used, uint32_t size) {
  const uint32_t want = bytes ? (bytes - 1) / kPiece + 1 : 1;
  std::lock_guard<std::mutex> lock(g_reserve_mutex);
  if (!g_reserve && !g_reserve_failed) {
    g_reserve = TakeMemory(kPiece * kPieces);
    g_reserve_failed = !g_reserve;
    REXLOG_WARN("Drawing passes: the pool has nothing left for {} bytes ({} of {} KB in use), {}", bytes, used >> 10,
                size >> 10, g_reserve_failed ? "and there is no memory for a reserve" : "a reserve of 4 MB takes over");
  }
  if (!g_reserve) return 0;
  for (uint32_t at = 0, free = 0; at < kPieces; ++at) {
    free = g_reserve_taken[at] ? 0 : free + 1;
    if (free < want) continue;
    const uint32_t first = at + 1 - want;
    g_reserve_taken[first] = static_cast<uint16_t>(want);
    for (uint32_t i = first + 1; i <= at; ++i) g_reserve_taken[i] = kInside;
    g_reserve_used += want;
    static uint32_t next_line = kPieces / 4;  // one line each at 1, 2, 3 and 4 MB
    if (g_reserve_used >= next_line) {
      REXLOG_WARN("Drawing passes: {} KB of the reserve in use as well", g_reserve_used * (kPiece >> 10));
      next_line += kPieces / 4;
    }
    return g_reserve + first * kPiece;
  }
  static bool said = false;
  if (!said) {
    said = true;
    REXLOG_WARN("Drawing passes: the reserve has nothing left for {} bytes either ({} of {} KB in use)", bytes,
                g_reserve_used * (kPiece >> 10), kPieces * (kPiece >> 10));
  }
  return 0;
}

// True: the block was one of the reserve and is free again.
bool GiveBackToReserve(uint32_t block) {
  const uint32_t reserve = g_reserve;
  if (!reserve || block < reserve || block - reserve >= kPiece * kPieces) return false;
  std::lock_guard<std::mutex> lock(g_reserve_mutex);
  const uint32_t first = (block - reserve) / kPiece;
  const uint32_t count = g_reserve_taken[first];
  if (count && count != kInside) {
    for (uint32_t i = first; i < first + count; ++i) g_reserve_taken[i] = 0;
    g_reserve_used -= count;
  }
  return true;
}

}  // namespace

// sub_822BDE68(pool, bytes): a block of a pool of this kind, 0 when it has none. All memory of the passes comes from here:
// sub_82269628 (what a draw needs of its own), sub_8225AA40 (the lists of commands and draws) and sub_822DE650 (a pass's list
// of states); the fourth caller, sub_822BF6B8, has another pool and is left alone. Found as what those three call. Safe: the
// game's function runs first and unchanged, and only its "none" for this one pool is answered from the reserve. The callers
// use nothing but the block itself, and the pool's own counters stay as they are.
REX_HOOK_RAW(sub_822BDE68) {
  const uint32_t pool = ctx.r3.u32;
  const uint32_t bytes = ctx.r4.u32;
  __imp__sub_822BDE68(ctx, base);
  if (ctx.r3.u32 || !pool || pool != Load(base, kPoolPointer)) return;
  ctx.r3.u64 = TakeFromReserve(bytes, Load(base, pool + kPoolUsed), Load(base, pool + kPoolBytes));
}

// sub_822BE288(pool, block): the way back for all of them (sub_82269518, sub_8225A980 and sub_822DE830; sub_822BF3B8 is the
// other pool's). It works out the block's bit from its distance to the pool's memory, so a block of the reserve must not get
// there. Safe: the reserve is memory of ours alone, so no pool's block can lie in it, and every other block goes on as always.
REX_HOOK_RAW(sub_822BE288) {
  if (!GiveBackToReserve(ctx.r4.u32)) __imp__sub_822BE288(ctx, base);
}

// sub_822E5B70 at 0x822E5C90, the call that takes the pool's memory from the game's heap: r29 its size, r1+80 the block
// size. True: the memory is ours, its address in r3 as from the call, which is left out. False (no 8 MB to be had, or the
// disc asks for as much): nothing was changed.
bool TraversalPoolMemoryHook(PPCRegister& r1, PPCRegister& r3, PPCRegister& r29) {
  g_games_own = r29.u32;
  if (r29.u32 >= kBlockSize * kBlockCount) return false;
  static uint32_t memory = 0;  // the game makes the pool once and never gives its memory back
  if (!memory) memory = TakeMemory(kBlockSize * kBlockCount);
  if (!memory) {
    REXLOG_WARN("Drawing passes: no memory for a bigger pool, the game's own {} KB stay", r29.u32 >> 10);
    return false;
  }
  rex::memory::store_and_swap<uint32_t>(Base() + r1.u32 + 80, kBlockSize);
  r29.u64 = kBlockSize * kBlockCount;
  r3.u64 = memory;
  return true;
}

// Right after a pass asked for its list (pass: the igTraversalInstance). True: it got none, and the caller goes to its end;
// sub_822E5600 then finds the pass out of memory and leaves it out. Also says when the pool held more than the disc's own
// would have, at most eight times.
bool TraversalNoListHook(PPCRegister& pass) {
  uint8_t* base = Base();
  const uint32_t pool = Load(base, kPoolPointer);
  if (pool) {
    static std::atomic<uint32_t> most{0};
    static std::atomic<int> logged{0};
    const uint32_t used = Load(base, pool + kPoolUsed);
    uint32_t before = most.load(std::memory_order_relaxed);
    const uint32_t games_own = g_games_own.load(std::memory_order_relaxed);
    if (used > games_own && used > before + before / 4 && most.compare_exchange_strong(before, used) &&
        logged.fetch_add(1) < 8) {
      REXLOG_INFO("Drawing passes: {} KB in use; the game's own pool held {} KB, ours {} KB", used >> 10, games_own >> 10,
                  Load(base, pool + kPoolBytes) >> 10);
    }
  }
  if (Load(base, pass.u32 + kPassList)) return false;
  static std::atomic<int> refused{0};
  if (refused.fetch_add(1) < 8) {
    REXLOG_WARN("Drawing passes: no memory left for one ({} of {} KB in use); it is left out this frame",
                pool ? Load(base, pool + kPoolUsed) >> 10 : 0, pool ? Load(base, pool + kPoolBytes) >> 10 : 0);
  }
  return true;
}
