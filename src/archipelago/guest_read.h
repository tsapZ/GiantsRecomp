// Reading guest memory the scripts' objects point at, beside the game's own code: a pointer field of
// an object that isn't what it seems can hold any value, and reading an unmapped page crashed the
// game at its title (2026-12-07, a guest read of 0x480003BE in strnlen). So each page is asked of
// the guest's page table first, one page at a time: the region query used before scanned the whole
// region under the heap's lock on every script assignment, which made the game stutter for seconds
// (playtest 2026-12-07: 45-50 FPS, the game thread stuck 2-6 s inside script calls).

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

#include <rex/memory.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

namespace giantsrecomp::ap {

// Whether the page holding `address` is mapped and readable.
inline bool GuestPageReadable(uint32_t address) {
  if (address < 0x40000000u || address >= 0xC0000000u) return false;
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  uint32_t protect = 0;
  return heap && heap->QueryProtect(address, &protect) && (protect & rex::memory::kMemoryProtectRead);
}

// The NUL-terminated text at `address`, at most `max` bytes, read only from readable pages; empty
// when the first page isn't.
inline std::string_view GuestText(const uint8_t* base, uint32_t address, size_t max = 120) {
  if (!GuestPageReadable(address)) return {};
  auto* heap = rex::system::kernel_memory()->LookupHeap(address);
  const uint32_t page = heap ? heap->page_size() : 4096;
  const auto* text = reinterpret_cast<const char*>(base + address);
  size_t length = 0;
  uint32_t at = address;
  while (length < max) {
    const uint32_t page_end = (at / page + 1) * page;
    const size_t room = std::min<size_t>(max - length, page_end - at);
    const size_t n = strnlen(text + length, room);
    length += n;
    if (n < room || length >= max) break;  // the end, or the most asked for
    at = page_end;
    if (!GuestPageReadable(at)) break;  // the text runs into a page that isn't there
  }
  return std::string_view(text, length);
}

}  // namespace giantsrecomp::ap
