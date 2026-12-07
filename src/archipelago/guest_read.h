// Whether guest memory is committed and readable, for following pointers the scripts' objects hold
// beside the game's own code (as where_hook.cpp: the region's commit state and protection, from the
// guest's page table).

#pragma once

#include <cstdint>

#include <rex/memory.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

namespace giantsrecomp::ap {

inline bool GuestReadable(uint32_t address, uint32_t length) {
  if (address < 0x40000000u || address >= 0xC0000000u) return false;
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  rex::memory::HeapAllocationInfo info{};
  if (!heap || !heap->QueryRegionInfo(address, &info)) return false;
  return (info.state & rex::memory::kMemoryAllocationCommit) && (info.protect & rex::memory::kMemoryProtectRead) &&
         uint64_t(address) + length <= uint64_t(info.base_address) + info.region_size;
}

}  // namespace giantsrecomp::ap
