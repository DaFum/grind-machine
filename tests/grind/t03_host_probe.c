/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone entry point for the T03 cue and project save regressions. */
#ifndef GRIND_NATIVE
#define GRIND_NATIVE 1
#endif
#define main original_cue_test_main
#include "cue_test.c"
#undef main

int main(void)
{
    vptrs();
    cue_requeue_preserves_outgoing();
    var_two_torn_saves_keep_triple();
    return fails ? 1 : 0;
}
