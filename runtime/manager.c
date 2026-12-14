/* Resident RV32 machine-mode manager. Application registers live in the trap
 * frame, not in C locals: compiled manager code may freely use the normal ABI.
 * Each transformed exit traps into this manager to resolve its next block. */
#include <stdint.h>
#include "image.h"

extern uint32_t cache_slots[];
extern volatile uint32_t tohost;
#define EMPTY UINT32_MAX
#ifndef CHAIN_ENABLED
#define CHAIN_ENABLED 0
#endif
static uint32_t resident[CACHE_CAPACITY];
static uint32_t fifo_next;
/* Diagnostic counters reflect operations actually executed by this manager. */
volatile uint32_t runtime_dispatches, runtime_hits, runtime_loads, runtime_evictions;
volatile uint32_t runtime_failure;

#if CHAIN_ENABLED
/* Indexed by resident source slot and exit word; EMPTY means unpatched.
 * This simple prototype tracks all links, not the paper's one-backpointer FIFO. */
extern void runtime_chain_write(volatile uint32_t *address, uint32_t word);
static uint32_t link_target[CACHE_CAPACITY][8];
volatile uint32_t runtime_links_installed, runtime_links_removed;

/* Before overwriting a slot, restore every surviving incoming exit to EBREAK.
 * Outgoing metadata dies with its source; its bytes are overwritten below. */
static void unlink_slot(uint32_t victim) {
  for (uint32_t s = 0; s < CACHE_CAPACITY; ++s) {
    for (uint32_t w = 0; w < 8; ++w) {
      if (link_target[s][w] == EMPTY) continue;
      if (s == victim || link_target[s][w] == victim) {
        if (s != victim) {
          runtime_chain_write(&cache_slots[8 * s + w], 0x00100073u);
        }
        link_target[s][w] = EMPTY;
        ++runtime_links_removed;
      }
    }
  }
}
#endif

static void fail(uint32_t code) {
  runtime_failure = code;
  tohost = (code << 1) | 1;
  for (;;) __asm__ volatile("j .");
}

static uint32_t install(uint32_t id) {
  if (id >= BLOCK_COUNT) fail(10);
  for (uint32_t s = 0; s < CACHE_CAPACITY; ++s) {
    if (resident[s] == id) {
      ++runtime_hits;
      return (uint32_t)&cache_slots[8 * s];
    }
  }
  uint32_t slot = fifo_next;
  fifo_next = (fifo_next + 1) % CACHE_CAPACITY;
  if (resident[slot] != EMPTY) ++runtime_evictions;
#if CHAIN_ENABLED
  unlink_slot(slot);
#endif
  /* Trap code, its stack, source images and tables are resident elsewhere.
   * Therefore even the block that trapped can safely be overwritten here. No
   * old physical return address survives: links contain original virtual PCs. */
  for (uint32_t w = 0; w < 8; ++w)
    ((volatile uint32_t *)cache_slots)[slot * 8 + w] = block_images[id][w];
  resident[slot] = id;
  ++runtime_loads;
  /* Publish all copied words before execution; MPACT also drops cached decodes
   * at retirement of this fence. A compiler barrier prevents reordering. */
  __asm__ volatile("fence.i" ::: "memory");
  return (uint32_t)&cache_slots[slot * 8];
}

uint32_t runtime_init(void) {
  for (uint32_t s = 0; s < CACHE_CAPACITY; ++s) {
    resident[s] = EMPTY;
#if CHAIN_ENABLED
    for (uint32_t w = 0; w < 8; ++w) link_target[s][w] = EMPTY;
#endif
  }
  return install(ENTRY_BLOCK);
}

uint32_t runtime_dispatch(uint32_t *gpr, uint32_t pc, uint32_t cause) {
  ++runtime_dispatches;
  uint32_t base = (uint32_t)cache_slots;
  if (cause != 3 || pc < base || pc >= base + 32 * CACHE_CAPACITY || (pc & 3))
    fail(11);
  uint32_t slot = (pc - base) / 32, word = ((pc - base) % 32) / 4;
  uint32_t id = resident[slot];
  if (id == EMPTY) fail(12);
  const struct Exit *exit = &exits[id][word];
  if (!exit->valid) fail(13);
  uint32_t target = exit->target;
  if (exit->indirect) {
    /* uint32_t addition implements RV32 wrapping; JALR clears only bit zero.
     * x0 is explicitly stored as zero in the trap frame by entry.S. */
    uint32_t virtual_pc = (gpr[exit->rs1] + exit->imm) & ~1u;
    target = EMPTY;
    for (uint32_t b = 0; b < BLOCK_COUNT; ++b)
      if (virtual_entries[b] == virtual_pc) { target = b; break; }
    if (target == EMPTY) fail(14);  /* Never enter the middle of a block. */
  }
  uint32_t physical_target = install(target);
#if CHAIN_ENABLED
  /* install() may have overwritten the source, especially at capacity one. */
  if (!exit->indirect && resident[slot] == id) {
    int32_t delta = (int32_t)(physical_target - pc);
    if ((delta & 1) || delta < -1048576 || delta > 1048574) fail(15);
    uint32_t imm = (uint32_t)delta;
    uint32_t jal = 0x0000006fu | ((imm >> 20 & 1u) << 31)
        | ((imm >> 1 & 0x3ffu) << 21) | ((imm >> 11 & 1u) << 20)
        | ((imm >> 12 & 0xffu) << 12);
    runtime_chain_write(&cache_slots[8 * slot + word], jal);
    link_target[slot][word] = (physical_target - base) / 32;
    ++runtime_links_installed;
  }
#endif
  return physical_target;
}
