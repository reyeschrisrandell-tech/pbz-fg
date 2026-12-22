/* pbz.c - Phantom Blade Zero's direct TSR hook: read T# descriptors from captured FRDGTexture objects at the flip.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "core.h"

#define PBZ_MAX_SCAN 96u

static int valid_ptr(uint64_t p)
{
    return p >= 0x100000000ull && p < 0x10000000000ull && (p & 7ull) == 0;
}

static int pbz_fmt_ok(uint32_t fmt, uint32_t want_fmt)
{
    if (want_fmt == 29u)
        return fmt == 29u || fmt == 13u;
    return fmt == want_fmt;
}

static int extract(uint64_t obj, uint32_t want_fmt, uint32_t out[8])
{
    if (!valid_ptr(obj))
        return 0;
    const uint64_t rhi = *(const volatile uint64_t *)(uintptr_t)(obj + 0x10u);
    if (!valid_ptr(rhi))
        return 0;
    const uint32_t refc = *(const volatile uint32_t *)(uintptr_t)(rhi + 8u);
    if (!refc || refc > 0x10000u)
        return 0;
    const uint32_t *const w = (const uint32_t *)(uintptr_t)rhi;
    for (uint32_t off = 0; off + 8u <= PBZ_MAX_SCAN; off++) {
        uint32_t d[8];
        for (uint32_t i = 0; i < 8u; i++)
            d[i] = *(const volatile uint32_t *)(w + off + i);
        if ((d[0] & 0xffu) != 8u)
            continue;
        if (((d[3] >> 12) & 0xfu) != 14u)
            continue;
        if ((d[4] & 0xfffu) != 0 || ((d[4] >> 12) & 0x1fffu) != 0)
            continue;
        if (((d[5] >> 16) & 0x3fffu) != 0)
            continue;
        const uint64_t base_a = ((uint64_t)(d[0] >> 8) | ((uint64_t)(d[1] & 0xfffffu) << 24)) << 8;
        const uint32_t width = (((d[2] & 0x3fffu) << 2) | (d[1] >> 30)) + 1u;
        const uint32_t height = ((d[2] >> 14) & 0xffffu) + 1u;
        const uint32_t fmt = (d[1] >> 20) & 0x1ffu;
        if ((base_a & 0xfffull) || base_a < 0x1000000000ull || base_a >= 0x20000000000ull || width < 640u ||
            width > 2816u || height < 360u || height > 1584u || !pbz_fmt_ok(fmt, want_fmt))
            continue;
        for (uint32_t i = 0; i < 8u; i++)
            out[i] = d[i];
        return 1;
    }
    return 0;
}

static void release_captured(struct ng_apply *a)
{
    for (uint32_t k = 0; k < 2u; k++) {
        const uint64_t rhi = a->pbz_rhi[k];
        a->pbz_rhi[k] = 0;
        if (valid_ptr(rhi))
            __atomic_sub_fetch((volatile uint32_t *)(uintptr_t)(rhi + 8u), 1u, __ATOMIC_ACQ_REL);
    }
}

void pbz_apply_extract(struct ng_apply *a)
{
    if (!a || !a->pbz_hits[0] || !a->pbz_hits[1])
        return;
    if (!extract(a->object[NG_APPLY_DEPTH], 29u, a->words[NG_APPLY_DEPTH]) ||
        !extract(a->object[NG_APPLY_MOTION], 36u, a->words[NG_APPLY_MOTION])) {
        release_captured(a);
        a->pbz_hits[0] = 0;
        a->pbz_hits[1] = 0;
        return;
    }
    a->words_at[NG_APPLY_DEPTH] = a->object[NG_APPLY_DEPTH];
    a->words_at[NG_APPLY_MOTION] = a->object[NG_APPLY_MOTION];
    release_captured(a);
    a->pbz_hits[0] = 0;
    a->pbz_hits[1] = 0;
}

int pbz_direct_mode(void)
{
    const struct ng_apply *const a = (const struct ng_apply *)((const uint8_t *)g + NG_APPLY_OFFSET);
    return a->direct != 0;
}
