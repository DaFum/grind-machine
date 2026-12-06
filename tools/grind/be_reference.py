#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Independent vectors for the BRUTAL EVOLUTION layer tests (tests/grind/test_be_layers.c)."""

M = 0xFFFFFFFF
ENGINE = 1  # GM_ENGINE_VERSION: bump together with tests/grind/test_be_layers.c


def mix(v):
    v = ((v ^ (v >> 16)) * 0x7FEB352D) & M
    v = ((v ^ (v >> 15)) * 0x846CA68B) & M
    return v ^ (v >> 16)


def rnd(seed, mut, eng, alg, t, s, d):
    x = mix(seed ^ 0x9E3779B9)
    for k in (mut, eng * 65536 + alg, t * 256 + s, d):
        x = mix(x ^ k)
    return x


def micro(seed, key, alg, bpm, div, hum, swing, t, s):
    span = 600 * bpm * div // 240000
    span = min(span, 12)
    span = span * hum // 100
    span = span * (250 - swing) // 250
    r = rnd(seed, key, ENGINE, alg, t, s, 4)
    return r % (span + 1) if s == 0 else (r % (2 * span + 1)) - span


print("key_next", [hex(mix(k ^ 0x9E3779B9)) for k in (0, 1, M, 0x12345678)])
for (t, s) in [(2, 0), (2, 1), (2, 5), (2, 9), (5, 0), (5, 17)]:
    print(t, s, micro(0xC0FFEE, 0xA5A5A5A5, 5, 200, 16, 100, 0, t, s),
          micro(0xC0FFEE, 0xA5A5A5A5, 5, 200, 16, 100, 40, t, s))
for t in (0, 7):
    print("def", t, [hex(mix(0xC0FFEE ^ mix(((t + 1) << 8) | (15 + l)))) for l in range(3)])


# ---- BE02 T05: TIMBRE contours and the timbre-only mutation (tests/grind/test_be_timbre.c) ----
# Independent integer model of firmware/src/grind/be_math.c: raw offset in [-127, 127], phase i = step % span.
D_CURVE, D_TARGET, D_AMOUNT, D_CHAOS = 18, 19, 20, 21  # BE_DOMAIN_*; 8..14 stay the DNA engine's
ASCEND, DESCEND, ALTERNATE, CHAOTIC, MOTIF, PULSE = range(6)


def round_signed(n, d):
    s = -1 if n < 0 else 1
    return s * ((abs(n) + d // 2) // d)


def raw_offset(curve, key, track, span, step):
    i = step % span
    if curve == ASCEND:
        return 0 if span == 1 else -127 + round_signed(254 * i, span - 1)
    if curve == DESCEND:
        return 0 if span == 1 else 127 - round_signed(254 * i, span - 1)
    if curve == ALTERNATE:
        return -127 if i % 2 == 0 else 127
    if curve == MOTIF:
        return (-64, 32, -32, 96)[i % 4]
    if curve == PULSE:
        return 127 if i == 0 else 0
    return mix(key ^ (track << 8) ^ i ^ D_CHAOS) % 255 - 127


def contour(curve, amount, span, key, track, step):
    return round_signed(raw_offset(curve, key, track, span, step) * amount, 100)


def mutate(key, curve, target, amount, flags, retries=4):
    for _ in range(retries + 1):
        key = mix(key ^ 0x9E3779B9)
        c = mix(key ^ D_CURVE) % 6
        t = mix(key ^ D_TARGET) % 3
        a = 1 + mix(key ^ D_AMOUNT) % 100
        if (c, t, a) != (curve, target, amount) or not flags & 1:
            return key, c, t, a
    return None


if __name__ == "__main__":
    pass
