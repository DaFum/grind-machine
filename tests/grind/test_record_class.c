/* SPDX-License-Identifier: GPL-3.0-only */
/* S20-F01: ONE classifier for the 16 project record formats (project.c: proj_rec_fmt, proj_rec_ver, PROJ_REC_SIZE), read by
 * the boot's proj_fetch and by the device backup (editor_backup.c). The matrix runs against a literal oracle (the formats'
 * sizes and magics written out here, not read from the code under test) and through the real boot path against a simulated
 * flash: the same record bytes must classify the same way in both. */
#define GRIND_NATIVE 1
#define FELUCCA_FLASH 1
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
static uint8_t hflash[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)hflash + 0xA0000u + (k) * 0x14000u)
#include "../ui_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

/* the oracle: format v = 1..16 is "FDR" + '1'..'9','A'..'G'; its size is its project_vN_t (v16: project_t) */
static const uint32_t ORACLE_SIZE[17] = {0, sizeof proj_old.v1, sizeof proj_old.v2, sizeof proj_old.v3, sizeof proj_old.v4,
                                         sizeof proj_old.v5, sizeof proj_old.v6, sizeof proj_old.v7, sizeof proj_old.v8,
                                         sizeof proj_old.v9, sizeof proj_old.va, sizeof proj_old.vb, sizeof proj_old.vc,
                                         sizeof proj_old.vd, sizeof proj_old.ve, sizeof proj_old.vf, sizeof(project_t)};
static uint32_t oracle_magic(uint32_t v) { return 0x524446u | ((uint32_t)(v < 10u ? '0' + v : 'A' + v - 10u) << 24); }

static uint32_t fnv(const uint8_t *b, uint32_t n)
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
/* a whole, zeroed record of format v (every field 0 converts safely): magic, size field, FNV-1a sum */
static uint32_t make_rec(uint8_t *buf, uint32_t v)
{
    uint32_t n = ORACLE_SIZE[v], m = oracle_magic(v), sum;
    memset(buf, 0, 4096);
    memcpy(buf, &m, 4);
    memcpy(buf + 4, &n, 4);
    sum = fnv(buf, n - 4u);
    memcpy(buf + n - 4u, &sum, 4);
    return n;
}
static void fresh_flash(void)
{
    memset(hflash, 0xFF, sizeof hflash);
    ui_host_init();
    persist_boot();
}
/* the boot path on these bytes: record saved as slot 0's object, proj_fetch(0) as a power cycle would */
static int boot_result(const uint8_t *rec, uint32_t n, uint32_t *magic_after)
{
    int r;
    fresh_flash();
    assert(st_save(OBJ_PROJECT0, rec, n) == 0);
    r = proj_fetch(0);
    *magic_after = proj_slot[0].magic;
    return r;
}

static void matrix_of_valid_formats(void)
{
    static uint8_t rec[4096];
    uint32_t v, ok = 1, sizes_differ = 0;
    for (v = 1; v <= 16u; v++) {
        uint32_t n = make_rec(rec, v);
        ok &= proj_rec_fmt(oracle_magic(v)) == v;
        ok &= proj_rec_ver(rec, n) == v;
        ok &= PROJ_REC_SIZE[v] == n;
        sizes_differ |= v > 1u && ORACLE_SIZE[v] != ORACLE_SIZE[v - 1u];
    }
    ok &= sizes_differ != 0;                           /* (the formats really differ in size: the matrix is not one case) */
    check("record class: FDR1..FDRG each classify as their own format (magic, size field, sum, table size)", ok);
}

static void refusals(void)
{
    static uint8_t rec[4096];
    uint32_t v, ok = 1, m;
    for (v = 1; v <= 16u; v++) {
        uint32_t n = make_rec(rec, v), bad;
        ok &= proj_rec_ver(rec, n - 1u) == 0 && proj_rec_ver(rec, n + 1u) == 0;     /* truncated / oversize */
        memcpy(&bad, rec, 4);
        m = bad;
        bad = 0x484446u | (0x41524446u & 0xFF000000u);                                 /* FDRA's byte with a wrong body */
        memcpy(rec, &bad, 4);
        ok &= proj_rec_ver(rec, n) == 0;                                               /* wrong magic */
        memcpy(rec, &m, 4);
        rec[10] ^= 1u;                                                                  /* a byte under the sum */
        ok &= proj_rec_ver(rec, n) == 0;
        rec[10] ^= 1u;
        ok &= proj_rec_ver(rec, n) == v;                                                /* (restored: valid again) */
        {
            uint32_t sz = n + 4u, sum;                                                  /* a size field that is not n, the sum re-made: only that is wrong */
            memcpy(rec + 4, &sz, 4);
            sum = fnv(rec, n - 4u);
            memcpy(rec + n - 4u, &sum, 4);
            ok &= proj_rec_ver(rec, n) == 0;
        }
    }
    ok &= proj_rec_ver(rec, 0) == 0 && proj_rec_ver(rec, 11u) == 0;                     /* too short to hold a header and a sum */
    ok &= proj_rec_fmt(0x48524446u) == 0 && proj_rec_fmt(0x30524446u) == 0 && proj_rec_fmt(0x47524447u) == 0 &&
          proj_rec_fmt(0x47524400u) == 0;                                               /* FDRH (a future format), FDR0, FDS?, "\0" */
    {
        uint32_t n = make_rec(rec, 16), fut = 0x48524446u, sum;                         /* a future marker with a valid size and sum */
        memcpy(rec, &fut, 4);
        sum = fnv(rec, n - 4u);
        memcpy(rec + n - 4u, &sum, 4);
        ok &= proj_rec_ver(rec, n) == 0;
    }
    check("record class: truncated, oversize, wrong magic, flipped byte, wrong size field, future marker and header-less input are none", ok);
}

static void boot_and_backup_agree(void)
{
    static uint8_t rec[4096];
    uint32_t v, ok = 1, magic;
    for (v = 1; v <= 16u; v++) {
        uint32_t n = make_rec(rec, v);
        int r = boot_result(rec, n, &magic);
        ok &= r >= 0 && magic == 0x47524446u;                                         /* (every valid format loads; an old one is converted to FDRG) */
        ok &= proj_rec_ver(rec, n) == v;                                              /* the same bytes: the backup's verdict */
        rec[12] ^= 1u;                                                                /* damaged: neither takes it */
        r = boot_result(rec, n, &magic);
        ok &= r == -2 && magic == 0 && proj_rec_ver(rec, n) == 0;
    }
    check("record class: boot (proj_fetch) loads exactly the records the backup classifier accepts, for all 16 formats, and refuses the damaged ones", ok);
}

int main(void)
{
    matrix_of_valid_formats();
    refusals();
    boot_and_backup_agree();
    printf("test_record_class: %s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
