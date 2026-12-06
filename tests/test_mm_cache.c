#include "mm_cache.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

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


static void write32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8);
    p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}

static void test_v7_roundtrip(void) {
    MmCache source, restored;
    assert(mm_cache_init(&source) && mm_cache_init(&restored));
    MmCacheSlot *slot = mm_cache_acquire(&source, -12, 64, 33, 15, 1,
                                         MM_CACHE_MASK_SURFACE, 0x57008564u);
    assert(slot);
    slot->origin_x = -50; slot->origin_z = 20;
    assert(mm_cache_cell_set(slot, 9, 10, UINT64_C(0x8000000000000021)));
    const size_t size = mm_cache_encoded_size(&source);
    uint8_t *bytes = (uint8_t *)malloc(size);
    assert(bytes);
    size_t written = 0;
    assert(mm_cache_encode_v7(&source, bytes, size, &written));
    assert(written == size);
    assert(mm_cache_decode(&restored, bytes, written));
    assert(restored.slot_count == 1);
    assert(restored.slots[0].anchor_x == -12);
    assert(restored.slots[0].origin_x == -50);
    assert(restored.slots[0].surface_revision == 0x57008564u);
    assert(mm_cache_cell_get(&restored.slots[0], 9, 10) ==
           UINT64_C(0x8000000000000021));
    free(bytes);
    mm_cache_destroy(&source); mm_cache_destroy(&restored);
}

static void test_v6_surface_migration(void) {
    const size_t bytes_count = 16u + 44u +
                               (size_t)MM_CACHE_CELL_COUNT * 8u;
    uint8_t *bytes = (uint8_t *)calloc(1, bytes_count);
    assert(bytes);
    write32(bytes, MM_CACHE_MEMORY_MAGIC);
    write32(bytes+4, 6u); write32(bytes+8, 1u);
    uint8_t *p = bytes+16;
    const uint32_t fields[] = {123u, 5u, 64u, 8u, 1u, 15u,
                               MM_CACHE_MASK_SURFACE, 10u, 11u, 1u, 7u};
    for (size_t i=0;i<sizeof fields/sizeof fields[0];++i,p+=4)
        write32(p,fields[i]);
    /* first cell bit 3 */
    write32(p,8u);
    MmCache cache; assert(mm_cache_init(&cache));
    assert(mm_cache_decode(&cache,bytes,bytes_count));
    assert(cache.slot_count==1);
    assert(cache.slots[0].surface_revision==MM_CACHE_SURFACE_REVISION_R82);
    assert(mm_cache_cell_get(&cache.slots[0],0,0)==8u);
    mm_cache_destroy(&cache); free(bytes);
}

static void test_v3_boolean_migration(void) {
    const size_t bytes_count = 16u + 36u + MM_CACHE_CELL_COUNT;
    uint8_t *bytes = (uint8_t *)calloc(1,bytes_count);
    assert(bytes);
    write32(bytes,MM_CACHE_MEMORY_MAGIC);
    write32(bytes+4,3u); write32(bytes+8,1u);
    uint8_t *p=bytes+16;
    const uint32_t fields[] = {321u,1u,2u,3u,1u,4u,5u,1u,6u};
    for(size_t i=0;i<sizeof fields/sizeof fields[0];++i,p+=4)
        write32(p,fields[i]);
    p[0]=1u; p[7]=2u;
    MmCache cache; assert(mm_cache_init(&cache));
    assert(mm_cache_decode(&cache,bytes,bytes_count));
    assert(cache.slot_count==1);
    assert(cache.slots[0].area_id==MM_CACHE_AREA_UNKNOWN);
    assert(cache.slots[0].mask_kind==MM_CACHE_MASK_LAYER);
    assert(mm_cache_cell_get(&cache.slots[0],0,0)==MM_CACHE_LEGACY_UNKNOWN_BIT);
    assert(mm_cache_cell_get(&cache.slots[0],7,0)==MM_CACHE_LEGACY_UNKNOWN_BIT);
    mm_cache_destroy(&cache); free(bytes);
}

static void test_decode_rejects_truncation_without_mutation(void) {
    MmCache cache; assert(mm_cache_init(&cache));
    MmCacheSlot *slot=mm_cache_acquire(&cache,1,2,3,4,1,MM_CACHE_MASK_LAYER,0);
    assert(slot);
    const uint32_t key=slot->key;
    uint8_t bad[16]={0};
    assert(!mm_cache_decode(&cache,bad,sizeof bad));
    assert(mm_cache_find_key(&cache,key)==slot);
    mm_cache_destroy(&cache);
}

int main(void) {
    test_area_identity_and_vertical_reuse();
    test_unknown_area_requires_y_match();
    test_surface_revision_and_bounds();
    test_lru_eviction();
    test_topology_change_preserves_old_namespace();
    test_v7_roundtrip();
    test_v6_surface_migration();
    test_v3_boolean_migration();
    test_decode_rejects_truncation_without_mutation();
    puts("portable minimap cache tests: PASS");
    return 0;
}
