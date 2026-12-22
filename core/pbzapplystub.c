/* pbzapplystub.c - the upscaler blob for PBZ's direct call (ng_game.direct).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdint.h>

#include "../common/ng_apply.h"

typedef uint64_t (*apply_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef void (*after_fn)(struct ng_apply *, uint64_t);

#define THREAD_CONTEXT 0x28u

static inline __attribute__((always_inline)) struct ng_apply *block(void)
{
    uint64_t p;
    __asm__ volatile("movabsq $0x5a5a474e3341505a, %0" : "=r"(p));
    return (struct ng_apply *)(uintptr_t)p;
}

__attribute__((section(".text.entry"), used))
uint64_t ng_pbzapplystub(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    struct ng_apply *p = block();
    p->words_at[NG_APPLY_MOTION] = 0;
    p->words_at[NG_APPLY_DEPTH] = 0;
    p->pbz_hits[0] = 0;
    p->pbz_hits[1] = 0;
    const uint64_t result = ((apply_fn)p->fn_original)(a, b, c, d, e, f);
    if (p->pbz_hits[0] && p->pbz_hits[1]) {
        p->cut = 0;
        p->fov = 0;
    }
    p->calls++;
    p->busy++;
    __asm__ volatile("mfence" : : : "memory");
    const uint64_t after = p->fn_after;
    if (after) {
        uint64_t self = 0;
        __asm__ volatile("movq %%fs:0, %0" : "=r"(self));
        const uint64_t ctx = self ? *(const volatile uint64_t *)(uintptr_t)(self - THREAD_CONTEXT) : 0;
        ((after_fn)after)(p, ctx);
    }
    p->busy--;
    return result;
}
