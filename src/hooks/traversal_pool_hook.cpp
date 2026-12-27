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

#include <atomic>
#include <cstdint>

#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

namespace {

constexpr uint32_t kPoolPointer = 0x8267F078;  // igTraversal::_heap
constexpr uint32_t kPoolBytes = 16;            // in the pool: its size, and what is taken right now
constexpr uint32_t kPoolUsed = 24;
constexpr uint32_t kPassList = 144 + 8;  // a pass's list of states (its state manager at +144); 0: it got no memory

// 8 MB. The block size is the engine's own default and Trap Team's; the count is the most the pool can have: its twelve
// levels (block size, twice that, ...) and the 3840 bytes for its bits both end at 2048 blocks. The game's own heap has no
// 8 MB in one piece at that point (its answer is 0, and the game then runs with a pool at address 0: a crash at every
// start, tried 2026-12-27), so this memory comes from the console's physical memory, where that heap lies as well. Taken
// from the bottom: the game takes its own from the top, so nothing of it moves.
constexpr uint32_t kBlockSize = 4096;
constexpr uint32_t kBlockCount = 2048;

std::atomic<uint32_t> g_games_own{1024 * 1024};  // what the disc's settings ask for

uint8_t* Base() { return rex::system::kernel_state()->memory()->virtual_membase(); }
uint32_t Load(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }

}  // namespace

// sub_822E5B70 at 0x822E5C90, the call that takes the pool's memory from the game's heap: r29 its size, r1+80 the block
// size. True: the memory is ours, its address in r3 as from the call, which is left out. False (no 8 MB to be had, or the
// disc asks for as much): nothing was changed.
bool TraversalPoolMemoryHook(PPCRegister& r1, PPCRegister& r3, PPCRegister& r29) {
  g_games_own = r29.u32;
  if (r29.u32 >= kBlockSize * kBlockCount) return false;
  static uint32_t memory = 0;  // the game makes the pool once and never gives its memory back
  constexpr uint32_t kPage = 64 * 1024;
  auto* heap = rex::system::kernel_state()->memory()->LookupHeapByType(true, kPage);
  if (!memory && !heap->Alloc(kBlockSize * kBlockCount, kPage,
                              rex::memory::kMemoryAllocationReserve | rex::memory::kMemoryAllocationCommit,
                              rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite, false, &memory)) {
    memory = 0;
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
