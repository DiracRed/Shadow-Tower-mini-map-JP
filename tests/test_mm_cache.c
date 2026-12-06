#include "mm_cache.h"

#include <assert.h>
#include <stdio.h>

static void test_area_identity_and_vertical_reuse(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *a = mm_cache_acquire(&cache, 58, 64, 52, 15, 1,
                                      MM_CACHE_MASK_SURFACE,
                                      MM_CACHE_SURFACE_REVISION_R82);
    assert(a);
    const uint32_t key = a->key;
    assert(mm_cache_cell_set(a, 4, 9, UINT64_C(1) << 7));

    /* Confirmed Area identity deliberately ignores Y at the same X/Z. */
    MmCacheSlot *same = mm_cache_acquire(&cache, 58, 75, 52, 15, 1,
                                         MM_CACHE_MASK_SURFACE,
                                         MM_CACHE_SURFACE_REVISION_R82);
    assert(same == a && same->key == key);
    assert(mm_cache_cell_get(same, 4, 9) == (UINT64_C(1) << 7));

    /* The same local X/Z in another confirmed Area must not alias. */
    MmCacheSlot *other = mm_cache_acquire(&cache, 58, 64, 52, 28, 1,
                                          MM_CACHE_MASK_LAYER, 0);
    assert(other && other != a && other->key != key);
    mm_cache_destroy(&cache);
}

static void test_unknown_area_requires_y_match(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *slot = mm_cache_acquire(&cache, 10, 20, 30,
                                         MM_CACHE_AREA_UNKNOWN, 1,
                                         MM_CACHE_MASK_LAYER, 0);
    assert(slot);
    assert(mm_cache_find_anchor(&cache, 10, 21, 30,
                                MM_CACHE_AREA_UNKNOWN, 1) == slot);
    assert(mm_cache_find_anchor(&cache, 10, 22, 30,
                                MM_CACHE_AREA_UNKNOWN, 1) == NULL);
    assert(mm_cache_find_anchor(&cache, 10, 20, 30, 15, 1) == NULL);
    mm_cache_destroy(&cache);
}

static void test_surface_revision_and_bounds(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *slot = mm_cache_acquire(&cache, 1, 2, 3, 4, 1,
                                         MM_CACHE_MASK_SURFACE, 0x12345678u);
    assert(slot);
    assert(mm_cache_surface_revision_matches(slot, 0x12345678u));
    assert(!mm_cache_surface_revision_matches(slot, 0x87654321u));
    assert(mm_cache_cell_set(slot, 95, 95, UINT64_C(0x8000000000000000)));
    assert(!mm_cache_cell_set(slot, 96, 95, 1));
    assert(mm_cache_cell_get(slot, 95, 95) == UINT64_C(0x8000000000000000));
    mm_cache_destroy(&cache);
}

static void test_lru_eviction(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *first = NULL;
    for (uint32_t i = 0; i < MM_CACHE_SLOT_LIMIT; ++i) {
        MmCacheSlot *slot = mm_cache_acquire(&cache, (int32_t)i, 0, 1,
                                             MM_CACHE_AREA_UNKNOWN, 0,
                                             MM_CACHE_MASK_LAYER, 0);
        assert(slot);
        if (i == 0) first = slot;
    }
    const uint32_t first_key = first->key;
    MmCacheSlot *newest = mm_cache_acquire(&cache, 1000, 0, 1,
                                           MM_CACHE_AREA_UNKNOWN, 0,
                                           MM_CACHE_MASK_LAYER, 0);
    assert(newest);
    assert(mm_cache_find_key(&cache, first_key) == NULL);
    assert(cache.slot_count == MM_CACHE_SLOT_LIMIT);
    mm_cache_destroy(&cache);
}


static void test_topology_change_preserves_old_namespace(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *old = mm_cache_acquire(&cache, 7, 8, 9, 12, 1,
                                        MM_CACHE_MASK_SURFACE, 0x11111111u);
    assert(old);
    const uint32_t old_key = old->key;
    assert(mm_cache_cell_set(old, 2, 3, UINT64_C(1) << 4));

    MmCacheSlot *fresh = mm_cache_acquire(&cache, 7, 8, 9, 12, 1,
                                          MM_CACHE_MASK_SURFACE, 0x22222222u);
    assert(fresh && fresh != old && fresh->key != old_key);
    assert(mm_cache_find_key(&cache, old_key) == old);
    assert(mm_cache_cell_get(old, 2, 3) == (UINT64_C(1) << 4));
    assert(mm_cache_cell_get(fresh, 2, 3) == 0u);
    mm_cache_destroy(&cache);
}

int main(void) {
    test_area_identity_and_vertical_reuse();
    test_unknown_area_requires_y_match();
    test_surface_revision_and_bounds();
    test_lru_eviction();
    test_topology_change_preserves_old_namespace();
    puts("portable minimap cache tests: PASS");
    return 0;
}
