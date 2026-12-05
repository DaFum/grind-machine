/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* MIDI event budget (seq.c midi_block): one block handles the events queued when it starts. A producer thread
 * stands for the USB ISR and keeps writing while the block drains; the later events wait for the next block. */
#include "drum_host.h"
#include <pthread.h>
#include <stdatomic.h>

static atomic_int phase;                             /* 0 idle, 1 producing, 2 told to stop, 3 quit */
static atomic_int running;                           /* the producer is inside its loop */

static void *producer(void *arg)
{
    (void)arg;
    for (;;) {
        int p = atomic_load(&phase);
        if (p == 3)
            return 0;
        if (p != 1)
            continue;
        atomic_store(&running, 1);
        while (atomic_load(&phase) == 1)
            if (mi_w - mi_r < MQ - 1u)
                midi_enqueue(0x0Fu | 0xF8u << 8, 1u);    /* a realtime byte: skipped cheaply (no clock source chosen) */
        atomic_store(&running, 0);
        while (atomic_load(&phase) == 2)
            ;
    }
}

int main(void)
{
    pthread_t th;
    uint32_t backlog = MQ / 2u, start, consumed, left;
    int ok = 1, i;
    host_init();
    song.g[G_CLOCK] = 0;
    for (i = 0; i < (int)NTRK; i++)
        trk[i].p[P_NOTE] = 60;                       /* every note-on hits all tracks: a block's drain takes a while */
    pthread_create(&th, 0, producer, 0);
    for (i = 0; i < 20; i++) {
        uint32_t k;
        midi_drop();
        for (k = 0; k < backlog; k++)                /* the backlog: note-ons that hit every track (slow) */
            midi_enqueue(0x09u | (0x90u | drum_ch()) << 8 | 60u << 16 | 100u << 24, 1u);
        atomic_store(&phase, 1);
        while (!atomic_load(&running) || mi_w - mi_r < MQ - 1u)
            ;                                        /* the ISR is writing, the ring full, before the block starts */
        start = mi_r;
        midi_block();
        atomic_store(&phase, 2);
        while (atomic_load(&running))
            ;
        consumed = mi_r - start;
        left = mi_w - mi_r;
        if (consumed > MQ || left == 0)             /* at most the ring's contents at the start; the rest waits */
            ok = 0;
        atomic_store(&phase, 0);
    }
    atomic_store(&phase, 3);
    pthread_join(th, 0);
    printf("%s  MIDI block: only the events queued at its start are handled; later ones wait for the next block\n",
           ok ? "ok  " : "FAIL");
    printf("midi_budget_test: %s\n", ok ? "all passed" : "FAILED");
    return !ok;
}
