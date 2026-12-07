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


static uint8_t *make_legacy_fixture(uint32_t version, size_t *length) {
    assert(version == 4u || version == 5u);
    const size_t words = version == 4u ? 9u : 10u;
    *length = 16u + words * 4u + (size_t)MM_CACHE_CELL_COUNT * 8u;
    uint8_t *bytes = (uint8_t *)calloc(1, *length);
    assert(bytes);
    write32(bytes, MM_CACHE_MEMORY_MAGIC);
    write32(bytes + 4, version);
    write32(bytes + 8, 1u);
    uint8_t *p = bytes + 16;
    const uint32_t common[] = {444u, 12u, 34u, 56u, 1u};
    for (size_t i = 0; i < sizeof common / sizeof common[0]; ++i, p += 4)
        write32(p, common[i]);
    if (version == 5u) {
        write32(p, 27u); /* v5 introduced confirmed Area identity */
        p += 4;
    }
    const uint32_t tail[] = {7u, 8u, 1u, 9u};
    for (size_t i = 0; i < sizeof tail / sizeof tail[0]; ++i, p += 4)
        write32(p, tail[i]);
    /* Legacy layer mask is preserved without surface reinterpretation. */
    write32(p, UINT32_C(0x55667788));
    write32(p + 4, UINT32_C(0x11223344));
    return bytes;
}

static void assert_decode_failure_preserves_cache(const uint8_t *bytes,
                                                  size_t length);

static void test_v7_rejects_inconsistent_mask_revision(void) {
    MmCache source;
    assert(mm_cache_init(&source));
    assert(mm_cache_acquire(&source, 10, 64, 20, 15u, 0,
                            MM_CACHE_MASK_SURFACE, 0x22222222u));
    size_t size = mm_cache_encoded_size(&source);
    uint8_t *bytes = (uint8_t *)malloc(size);
    assert(bytes);
    size_t written = 0;
    assert(mm_cache_encode_v7(&source, bytes, size, &written));
    assert(written == size);

    /* v7 slot header: surface_revision is the eighth word after the file
     * header. A surface mask without a revision is an unusable namespace. */
    write32(bytes + 16u + 28u, 0u);
    assert_decode_failure_preserves_cache(bytes, size);

    assert(mm_cache_encode_v7(&source, bytes, size, &written));
    write32(bytes + 16u + 40u, 2u); /* used is a boolean */
    assert_decode_failure_preserves_cache(bytes, size);
    free(bytes);
    mm_cache_destroy(&source);

    MmCache layer_source;
    assert(mm_cache_init(&layer_source));
    assert(mm_cache_acquire(&layer_source, 1, 2, 3, 4u, 0,
                            MM_CACHE_MASK_LAYER, 0u));
    size = mm_cache_encoded_size(&layer_source);
    bytes = (uint8_t *)malloc(size);
    assert(bytes);
    assert(mm_cache_encode_v7(&layer_source, bytes, size, &written));
    write32(bytes + 16u + 28u, 0x12345678u);
    assert_decode_failure_preserves_cache(bytes, size);
    free(bytes);
    mm_cache_destroy(&layer_source);
}

static void test_v4_v5_legacy_migration(void) {
    for (uint32_t version = 4u; version <= 5u; ++version) {
        size_t length = 0;
        uint8_t *bytes = make_legacy_fixture(version, &length);
        MmCache cache;
        assert(mm_cache_init(&cache));
        assert(mm_cache_decode(&cache, bytes, length));
        assert(cache.slot_count == 1u);
        const MmCacheSlot *slot = &cache.slots[0];
        assert(slot->key == 444u);
        assert(slot->anchor_x == 12 && slot->anchor_y == 34 &&
               slot->anchor_z == 56);
        assert(slot->area_id == (version == 4u
                                     ? MM_CACHE_AREA_UNKNOWN : 27u));
        assert(slot->mask_kind == MM_CACHE_MASK_LAYER);
        assert(slot->surface_revision == 0u);
        assert(mm_cache_cell_get(slot, 0, 0) ==
               UINT64_C(0x1122334455667788));
        mm_cache_destroy(&cache);
        free(bytes);
    }
}

static void test_empty_cache_roundtrip(void) {
    MmCache empty, restored;
    assert(mm_cache_init(&empty) && mm_cache_init(&restored));
    MmCacheSlot *existing = mm_cache_acquire(&restored, 1, 2, 3, 4, 1,
                                              MM_CACHE_MASK_LAYER, 0);
    assert(existing);
    const size_t size = mm_cache_encoded_size(&empty);
    assert(size == 16u);
    uint8_t bytes[16];
    size_t written = 0;
    assert(mm_cache_encode_v7(&empty, bytes, sizeof bytes, &written));
    assert(written == sizeof bytes);
    assert(mm_cache_decode(&restored, bytes, written));
    assert(restored.slot_count == 0u);
    mm_cache_destroy(&empty);
    mm_cache_destroy(&restored);
}

static void assert_decode_failure_preserves_cache(const uint8_t *bytes,
                                                  size_t length) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *sentinel = mm_cache_acquire(&cache, 91, 92, 93, 15, 1,
                                              MM_CACHE_MASK_SURFACE,
                                              MM_CACHE_SURFACE_REVISION_R82);
    assert(sentinel);
    assert(mm_cache_cell_set(sentinel, 3, 4, UINT64_C(0x123456789abcdef0)));
    const uint32_t key = sentinel->key;
    MmCacheSlot *const slots = cache.slots;
    assert(!mm_cache_decode(&cache, bytes, length));
    assert(cache.slots == slots);
    assert(cache.slot_count == 1u);
    assert(mm_cache_find_key(&cache, key) == sentinel);
    assert(mm_cache_cell_get(sentinel, 3, 4) ==
           UINT64_C(0x123456789abcdef0));
    mm_cache_destroy(&cache);
}

static void test_valid_file_truncation_and_trailing_bytes(void) {
    MmCache source;
    assert(mm_cache_init(&source));
    assert(mm_cache_acquire(&source, 5, 6, 7, 8, 1,
                            MM_CACHE_MASK_LAYER, 0));
    const size_t size = mm_cache_encoded_size(&source);
    uint8_t *bytes = (uint8_t *)malloc(size + 1u);
    assert(bytes);
    size_t written = 0;
    assert(mm_cache_encode_v7(&source, bytes, size, &written));
    assert(written == size);
    assert_decode_failure_preserves_cache(bytes, size - 1u);
    bytes[size] = 0xa5u;
    assert_decode_failure_preserves_cache(bytes, size + 1u);
    free(bytes);
    mm_cache_destroy(&source);
}

static void test_duplicate_keys_rejected_transactionally(void) {
    MmCache source;
    assert(mm_cache_init(&source));
    assert(mm_cache_acquire(&source, 1, 2, 3, 4, 1,
                            MM_CACHE_MASK_LAYER, 0));
    assert(mm_cache_acquire(&source, 10, 20, 30, 40, 1,
                            MM_CACHE_MASK_LAYER, 0));
    const size_t size = mm_cache_encoded_size(&source);
    uint8_t *bytes = (uint8_t *)malloc(size);
    assert(bytes);
    size_t written = 0;
    assert(mm_cache_encode_v7(&source, bytes, size, &written));
    assert(written == size);
    const size_t second_slot = 16u + 48u +
                               (size_t)MM_CACHE_CELL_COUNT * 8u;
    write32(bytes + second_slot, source.slots[0].key);
    assert_decode_failure_preserves_cache(bytes, size);
    free(bytes);
    mm_cache_destroy(&source);
}


static void test_reacquire_newer_revision_without_duplicate_slots(void) {
    MmCache cache;
    assert(mm_cache_init(&cache));
    MmCacheSlot *old = mm_cache_acquire(&cache, 17, 18, 19, 22, 1,
                                        MM_CACHE_MASK_SURFACE, 0x11111111u);
    assert(old);
    const uint32_t old_key = old->key;
    MmCacheSlot *current = mm_cache_acquire(&cache, 17, 18, 19, 22, 1,
                                            MM_CACHE_MASK_SURFACE, 0x22222222u);
    assert(current && current != old);
    assert(cache.slot_count == 2u);
    MmCacheSlot *again = mm_cache_acquire(&cache, 17, 18, 19, 22, 1,
                                          MM_CACHE_MASK_SURFACE, 0x22222222u);
    assert(again == current);
    assert(cache.slot_count == 2u);
    assert(mm_cache_find_key(&cache, old_key) == old);
    mm_cache_destroy(&cache);
}


static void test_caller_owned_storage_and_decode(void) {
    MmCacheSlot storage[4];
    MmCache cache;
    assert(mm_cache_init_with_storage(&cache, storage, 4u));
    MmCacheSlot *slot = mm_cache_acquire(&cache, 4, 5, 6, 7, 1,
                                         MM_CACHE_MASK_LAYER, 0);
    assert(slot == &storage[0]);
    assert(mm_cache_cell_set(slot, 2, 3, UINT64_C(0x1234)));
    const size_t size = mm_cache_encoded_size(&cache);
    uint8_t *bytes = (uint8_t *)malloc(size);
    assert(bytes);
    size_t written = 0;
    assert(mm_cache_encode_v7(&cache, bytes, size, &written));
    MmCacheSlot *const original_storage = cache.slots;
    assert(mm_cache_decode(&cache, bytes, written));
    assert(cache.slots == original_storage);
    assert(cache.slot_capacity == 4u && cache.slot_count == 1u);
    assert(mm_cache_cell_get(&cache.slots[0], 2, 3) == UINT64_C(0x1234));
    free(bytes);
    mm_cache_destroy(&cache);
    /* Caller-owned storage remains valid and is never freed by destroy. */
    storage[0].key = 99u;
    assert(storage[0].key == 99u);
}


static void test_keyed_slot_lifecycle_and_capacity(void) {
    MmCacheSlot storage[2];
    MmCache cache;
    assert(mm_cache_init_with_storage(&cache, storage, 2u));
    MmCacheSlot *a = mm_cache_get_or_create_key(&cache, 0x1234u);
    MmCacheSlot *b = mm_cache_get_or_create_key(&cache, 0x5678u);
    assert(a == &storage[0] && b == &storage[1]);
    assert(mm_cache_get_or_create_key(&cache, 0x1234u) == a);
    MmCacheSlot *c = mm_cache_get_or_create_key(&cache, 0x9abcu);
    assert(c == b); /* b is the least recently used slot */
    assert(mm_cache_find_key(&cache, 0x5678u) == NULL);
    assert(cache.slot_count == 2u);
    assert(mm_cache_get_or_create_key(&cache, 0u) == NULL);
    mm_cache_destroy(&cache);
}


static void test_anchor_revision_filter(void) {
    MmCacheSlot storage[4];
    MmCache cache;
    assert(mm_cache_init_with_storage(&cache, storage, 4u));
    MmCacheSlot *layer = mm_cache_acquire(&cache, 10, 64, 20, 15u, 0,
                                          MM_CACHE_MASK_LAYER, 0u);
    MmCacheSlot *stale = mm_cache_acquire(&cache, 10, 64, 20, 15u, 0,
                                          MM_CACHE_MASK_SURFACE, 0x11111111u);
    MmCacheSlot *fresh = mm_cache_acquire(&cache, 10, 64, 20, 15u, 0,
                                          MM_CACHE_MASK_SURFACE, 0x22222222u);
    assert(layer && stale && fresh && layer != stale && stale != fresh);
    assert(mm_cache_find_anchor_revision(&cache, 10, 64, 20, 15u, 0,
                                          0x22222222u) == fresh);
    assert(mm_cache_find_anchor_revision(&cache, 10, 64, 20, 15u, 0,
                                          0x33333333u) == layer);
    /* The legacy wrapper keeps its original first-match semantics. */
    assert(mm_cache_find_anchor(&cache, 10, 64, 20, 15u, 0) == layer);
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
    test_v4_v5_legacy_migration();
    test_v7_rejects_inconsistent_mask_revision();
    test_empty_cache_roundtrip();
    test_valid_file_truncation_and_trailing_bytes();
    test_duplicate_keys_rejected_transactionally();
    test_reacquire_newer_revision_without_duplicate_slots();
    test_caller_owned_storage_and_decode();
    test_keyed_slot_lifecycle_and_capacity();
    test_anchor_revision_filter();
    puts("portable minimap cache tests: PASS");
    return 0;
}
