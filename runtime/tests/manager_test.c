/* Native, deterministic graph/index invariant test; compile with TEST_CAPACITY. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define RUNTIME_HOST_TEST 1
#define CHAIN_ENABLED 1
uint32_t cache_slots[TEST_CAPACITY * 8];
volatile uint32_t tohost;
static uint32_t writes;
static uint32_t outgoing_drops;
void runtime_chain_write(volatile uint32_t *address, uint32_t word) {
  ++writes;
  *address = word;
}
#include "../manager.c"

static uint32_t active(void) {
  uint32_t count = 0;
  for (uint32_t s = 0; s < CACHE_CAPACITY; ++s) {
    if (resident[s] != EMPTY) assert(block_slot[resident[s]] == s);
    for (uint32_t w = 0; w < 8; ++w) {
      uint32_t n = 8 * s + w;
      if (link_target[n] == EMPTY) {
        if (resident[s] != EMPTY) assert(cache_slots[n] == 0x00100073u);
        continue;
      }
      assert(resident[s] != EMPTY && resident[link_target[n]] != EMPTY);
      assert(cache_slots[n] != 0x00100073u);
      ++count;
    }
  }
  for (uint32_t b = 0; b < BLOCK_COUNT; ++b)
    if (block_slot[b] != EMPTY) assert(resident[block_slot[b]] == b);
  uint32_t listed = 0;
  for (uint32_t t = 0; t < CACHE_CAPACITY; ++t) {
    uint32_t prev = EMPTY, n = incoming_head[t], steps = 0, mask = 0;
    for (uint32_t w = 0; w < 8; ++w)
      if (link_target[t * 8 + w] != EMPTY) mask |= 1u << w;
    assert(mask == outgoing_mask[t]);
    while (n != EMPTY) {
      assert(++steps <= CACHE_CAPACITY * 8);
      assert(link_target[n] == t && link_prev[n] == prev);
      ++listed;
      prev = n;
      n = link_next[n];
    }
  }
  assert(listed == count);
  assert(runtime_links_installed - runtime_links_removed == count);
  assert(writes == runtime_links_installed + runtime_links_removed - outgoing_drops);
  return count;
}
/* Removed outgoing links have no restore store. */
static void check_dispatch(uint32_t *gpr, uint32_t pc) {
  uint32_t removed = runtime_links_removed, installed = runtime_links_installed;
  uint32_t old_writes = writes;
  uint32_t slot = (pc - (uint32_t)(uintptr_t)cache_slots) / 32;
  uint32_t victim = fifo_next;
  uint32_t outgoing = 0;
  /* If this dispatch misses and evicts, count outgoing links before reuse. */
  uint32_t id = resident[slot], word = ((pc - (uint32_t)(uintptr_t)cache_slots) / 4) % 8;
  uint32_t target = exits[id][word].target;
  if (exits[id][word].indirect) {
    target = EMPTY;
    for (uint32_t b = 0; b < BLOCK_COUNT; ++b)
      if (virtual_entry_index[b].pc == gpr[1]) target = virtual_entry_index[b].block;
  }
  if (block_slot[target] == EMPTY && resident[victim] != EMPTY)
    for (uint32_t w = 0; w < 8; ++w)
      outgoing += link_target[victim * 8 + w] != EMPTY;
  runtime_dispatch(gpr, pc, 3);
  outgoing_drops += outgoing;
  assert(writes - old_writes == runtime_links_installed - installed +
         runtime_links_removed - removed - outgoing);
  active();
}
static void check_install(uint32_t id) {
  uint32_t before = runtime_links_removed, restores = writes;
  uint32_t victim = resident[fifo_next];
  uint32_t expected = 0, dropped = 0;
  if (block_slot[id] == EMPTY && victim != EMPTY) {
    for (uint32_t n = 0; n < CACHE_CAPACITY * 8; ++n)
      if (link_target[n] != EMPTY && (n / 8 == fifo_next || link_target[n] == fifo_next)) {
        ++expected;
        if (n / 8 == fifo_next) ++dropped;
      }
  }
  install(id);
  assert(runtime_links_removed - before == expected);
  assert(writes - restores == expected - dropped);
  outgoing_drops += dropped;
  active();
}
int main(void) {
  runtime_init();
  active();
  uint32_t gpr[32] = {0};
  check_dispatch(gpr, (uint32_t)(uintptr_t)&cache_slots[7]);
  assert(link_target[7] == 0);  /* same-slot direct transfer */
  check_install(1);  /* removes self-link without restoring overwritten bytes */
  /* Exercise incoming fan-in, outgoing, self-links and replacement under churn.
   * Only dispatch unpatched exits, as real ebreak would do. */
  for (uint32_t i = 0; i < 5000; ++i) {
    uint32_t b = (i * 17 + i / 7) % BLOCK_COUNT;
    check_install(b);
    uint32_t s = block_slot[b], w = (i / 3) % 6;
    if (link_target[8 * s + w] == EMPTY) {
      uint32_t before = runtime_links_installed;
      uint32_t pc = (uint32_t)(uintptr_t)&cache_slots[8 * s + w];
      check_dispatch(gpr, pc);
      assert(runtime_links_installed - before <= 1);
    }
    if (i % 19 == 0) {
      /* Sorted index maps virtual PCs back to intentionally reversed IDs. */
      check_install(0);
      s = block_slot[0];
      gpr[1] = 0x80000000u + 32 * (BLOCK_COUNT - 1 - (i % BLOCK_COUNT));
      uint32_t before = runtime_links_installed;
      check_dispatch(gpr, (uint32_t)(uintptr_t)&cache_slots[8 * s + 6]);
      assert(runtime_links_installed == before);  /* indirect never chained */
    }
  }
  if (TEST_CAPACITY == 1) assert(active() == 0 || active() <= 8);
  assert(runtime_hits > 0 && runtime_evictions > 0);
  printf("PASS capacity=%d loads=%u hits=%u removed=%u restores=%u\n",
         TEST_CAPACITY, runtime_loads, runtime_hits, runtime_links_removed,
         runtime_links_removed - outgoing_drops);
  return 0;
}
