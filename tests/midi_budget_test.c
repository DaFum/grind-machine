/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* MIDI event budget (seq.c midi_block): one block handles the events queued when it starts. The ISR is stood in
 * for by a host hook that queues one more event while the block drains (single thread: no data race); the later
 * event waits for the next block. */
#include "drum_host.h"

static int fails;
static void check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
}

static uint32_t injected;
static void isr_writes(void)                         /* the first event taken: the ISR queues another */
{
    host_midi_ev_hook = 0;
    injected = midi_enqueue(0x0Fu | 0xF8u << 8, 1u);   /* a realtime byte: skipped (no clock source chosen) */
}

int main(void)
{
    const uint32_t backlog = 5;
    uint32_t k, start;
    host_init();
    song.g[G_CLOCK] = 0;
    midi_drop();
    for (k = 0; k < backlog; k++)
        midi_enqueue(0x0Fu | 0xF8u << 8, 1u);
    start = mi_r;
    host_midi_ev_hook = isr_writes;
    midi_block();
    check("MIDI block: the ISR's event was queued during the block", injected == 1u);
    check("MIDI block: only the events queued at its start are taken", mi_r - start == backlog);
    check("MIDI block: the event queued meanwhile waits", mi_w - mi_r == 1u);
    midi_block();
    check("MIDI block: the next block takes it", mi_w == mi_r);
    printf(fails ? "midi_budget_test: %d FAILED\n" : "midi_budget_test: all passed\n", fails);
    return fails != 0;
}
