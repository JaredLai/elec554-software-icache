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
/* Block IDs are dense; this reverse map avoids scanning resident slots on hits. */
static uint32_t block_slot[BLOCK_COUNT];
static uint32_t fifo_next;
/* Diagnostic counters reflect operations actually executed by this manager. */
volatile uint32_t runtime_dispatches, runtime_hits, runtime_loads, runtime_evictions;
volatile uint32_t runtime_failure;

#if CHAIN_ENABLED
/* One node per physical source exit, threaded into its target's incoming
 * list. Index = 8 * source slot + word; all lists are bounded by capacity*8.
 * Doubly linked nodes allow O(1) removal of each outgoing victim link. */
extern void runtime_chain_write(volatile uint32_t *address, uint32_t word);
static uint32_t incoming_head[CACHE_CAPACITY];
static uint32_t outgoing_mask[CACHE_CAPACITY];
static uint32_t link_target[CACHE_CAPACITY * 8];
static uint32_t link_next[CACHE_CAPACITY * 8], link_prev[CACHE_CAPACITY * 8];
volatile uint32_t runtime_links_installed, runtime_links_removed;

static void remove_link(uint32_t node) {
  uint32_t target = link_target[node];
  uint32_t next = link_next[node], prev = link_prev[node];
  if (prev == EMPTY) incoming_head[target] = next;
  else link_next[prev] = next;
  if (next != EMPTY) link_prev[next] = prev;
  link_target[node] = EMPTY;
  outgoing_mask[node / 8] &= ~(1u << (node % 8));
  ++runtime_links_removed;
}

static void add_link(uint32_t node, uint32_t target) {
  uint32_t first = incoming_head[target];
  link_target[node] = target;
  outgoing_mask[node / 8] |= 1u << (node % 8);
  link_prev[node] = EMPTY;
  link_next[node] = first;
  if (first != EMPTY) link_prev[first] = node;
  incoming_head[target] = node;
  ++runtime_links_installed;
}

/* Discard outgoing links first (including self-links). Then the remaining
 * incoming nodes all have surviving sources and require exactly one restore. */
static void unlink_slot(uint32_t victim) {
  if (outgoing_mask[victim]) {
    for (uint32_t w = 0; w < 8; ++w) {
      uint32_t node = victim * 8 + w;
      if (outgoing_mask[victim] & (1u << w)) remove_link(node);
    }
  }
  while (incoming_head[victim] != EMPTY) {
    uint32_t node = incoming_head[victim];
    runtime_chain_write(&cache_slots[node], 0x00100073u);
    remove_link(node);
  }
}
#endif

static void fail(uint32_t code) {
  runtime_failure = code;
  tohost = (code << 1) | 1;
#ifdef RUNTIME_HOST_TEST
  __builtin_trap();
#else
  for (;;) __asm__ volatile("j .");
#endif
}

static uint32_t install(uint32_t id) {
  if (id >= BLOCK_COUNT) fail(10);
  uint32_t found = block_slot[id];
  if (found != EMPTY) {
    ++runtime_hits;
    return (uint32_t)&cache_slots[8 * found];
  }
  uint32_t slot = fifo_next;
  fifo_next = (fifo_next + 1) % CACHE_CAPACITY;
  if (resident[slot] != EMPTY) {
    ++runtime_evictions;
#if CHAIN_ENABLED
    unlink_slot(slot);
#endif
    block_slot[resident[slot]] = EMPTY;
  }
  /* Trap code, its stack, source images and tables are resident elsewhere.
   * Therefore even the block that trapped can safely be overwritten here. No
   * old physical return address survives: links contain original virtual PCs. */
  for (uint32_t w = 0; w < 8; ++w)
    ((volatile uint32_t *)cache_slots)[slot * 8 + w] = block_images[id][w];
  resident[slot] = id;
  block_slot[id] = slot;
  ++runtime_loads;
  /* Publish all copied words before execution; MPACT also drops cached decodes
   * at retirement of this fence. A compiler barrier prevents reordering. */
#ifndef RUNTIME_HOST_TEST
  __asm__ volatile("fence.i" ::: "memory");
#endif
  return (uint32_t)&cache_slots[slot * 8];
}

uint32_t runtime_init(void) {
  fifo_next = 0;
  for (uint32_t b = 0; b < BLOCK_COUNT; ++b) block_slot[b] = EMPTY;
  for (uint32_t s = 0; s < CACHE_CAPACITY; ++s) {
    resident[s] = EMPTY;
#if CHAIN_ENABLED
    incoming_head[s] = EMPTY;
    outgoing_mask[s] = 0;
    for (uint32_t w = 0; w < 8; ++w) link_target[8 * s + w] = EMPTY;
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
    /* Generated, sorted exact-entry index; no containing-block fallback. */
    uint32_t lo = 0, hi = BLOCK_COUNT;
    while (lo < hi) {
      uint32_t mid = lo + (hi - lo) / 2;
      if (virtual_entry_index[mid].pc < virtual_pc) lo = mid + 1;
      else hi = mid;
    }
    if (lo == BLOCK_COUNT || virtual_entry_index[lo].pc != virtual_pc) fail(14);
    target = virtual_entry_index[lo].block;  /* Never enter the middle of a block. */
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
    add_link(8 * slot + word, (physical_target - base) / 32);
  }
#endif
  return physical_target;
}
