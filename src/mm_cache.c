#include "mm_cache.h"

#include <stdlib.h>
#include <string.h>

static uint32_t make_key(int32_t x, int32_t y, int32_t z, uint32_t area_id) {
    uint32_t key = ((uint32_t)x * UINT32_C(73856093)) ^
                   ((uint32_t)z * UINT32_C(19349663));
    if (area_id != MM_CACHE_AREA_UNKNOWN)
        key ^= (area_id + 1u) * UINT32_C(83492791);
    else
        key ^= (uint32_t)y * UINT32_C(83492791);
    return key ? key : 1u;
}

int mm_cache_init(MmCache *cache) {
    if (!cache) return 0;
    memset(cache, 0, sizeof *cache);
    cache->slots = (MmCacheSlot *)calloc(MM_CACHE_SLOT_LIMIT,
                                         sizeof *cache->slots);
    return cache->slots != NULL;
}

void mm_cache_destroy(MmCache *cache) {
    if (!cache) return;
    free(cache->slots);
    memset(cache, 0, sizeof *cache);
}

MmCacheSlot *mm_cache_find_key(MmCache *cache, uint32_t key) {
    if (!cache || !cache->slots || !key) return NULL;
    for (uint32_t i = 0; i < cache->slot_count; ++i)
        if (cache->slots[i].key == key) return &cache->slots[i];
    return NULL;
}

const MmCacheSlot *mm_cache_find_key_const(const MmCache *cache,
                                            uint32_t key) {
    if (!cache || !cache->slots || !key) return NULL;
    for (uint32_t i = 0; i < cache->slot_count; ++i)
        if (cache->slots[i].key == key) return &cache->slots[i];
    return NULL;
}

void mm_cache_touch(MmCache *cache, MmCacheSlot *slot) {
    if (!cache || !slot) return;
    slot->stamp = ++cache->stamp;
}

MmCacheSlot *mm_cache_find_anchor(MmCache *cache, int32_t x, int32_t y,
                                  int32_t z, uint32_t area_id,
                                  int32_t unknown_y_tolerance) {
    if (!cache || !cache->slots || unknown_y_tolerance < 0) return NULL;
    MmCacheSlot *best = NULL;
    int64_t best_distance = INT64_MAX;
    for (uint32_t i = 0; i < cache->slot_count; ++i) {
        MmCacheSlot *slot = &cache->slots[i];
        if (!slot->key || !slot->anchor_valid ||
            slot->anchor_x != x || slot->anchor_z != z)
            continue;
        if (area_id != MM_CACHE_AREA_UNKNOWN) {
            if (slot->area_id != area_id) continue;
            if (slot->mask_kind == MM_CACHE_MASK_SURFACE &&
                slot->surface_revision == 0u)
                continue;
            best_distance = 0;
            best = slot;
            break;
        }
        /* An unresolved area cannot borrow a slot already tied to an Area. */
        if (slot->area_id != MM_CACHE_AREA_UNKNOWN) continue;
        const int64_t dy = (int64_t)y - slot->anchor_y;
        if (dy < -(int64_t)unknown_y_tolerance ||
            dy > (int64_t)unknown_y_tolerance)
            continue;
        const int64_t distance = dy < 0 ? -dy : dy;
        if (distance < best_distance) {
            best_distance = distance;
            best = slot;
        }
    }
    return best;
}

static MmCacheSlot *allocate_slot(MmCache *cache) {
    MmCacheSlot *slot;
    if (cache->slot_count < MM_CACHE_SLOT_LIMIT) {
        slot = &cache->slots[cache->slot_count++];
    } else {
        uint32_t oldest = 0;
        for (uint32_t i = 1; i < MM_CACHE_SLOT_LIMIT; ++i)
            if (cache->slots[i].stamp < cache->slots[oldest].stamp)
                oldest = i;
        slot = &cache->slots[oldest];
    }
    memset(slot, 0, sizeof *slot);
    return slot;
}

MmCacheSlot *mm_cache_acquire(MmCache *cache, int32_t x, int32_t y,
                              int32_t z, uint32_t area_id,
                              int32_t unknown_y_tolerance,
                              MmCacheMaskKind mask_kind,
                              uint32_t surface_revision) {
    if (!cache || !cache->slots ||
        (mask_kind != MM_CACHE_MASK_LAYER &&
         mask_kind != MM_CACHE_MASK_SURFACE) ||
        (mask_kind == MM_CACHE_MASK_SURFACE && !surface_revision))
        return NULL;

    MmCacheSlot *slot = mm_cache_find_anchor(cache, x, y, z, area_id,
                                             unknown_y_tolerance);
    if (slot) {
        /* A topology change or a legacy mask-kind mismatch must never cause
         * old bits to be reinterpreted. Preserve the old slot and allocate a
         * fresh namespace instead. */
        const int compatible = slot->mask_kind == (uint32_t)mask_kind &&
            (mask_kind != MM_CACHE_MASK_SURFACE ||
             slot->surface_revision == surface_revision);
        if (compatible) {
            mm_cache_touch(cache, slot);
            return slot;
        }
    }

    uint32_t key = make_key(x, y, z, area_id);
    for (uint32_t attempt = 0; attempt <= MM_CACHE_SLOT_LIMIT &&
                                mm_cache_find_key(cache, key); ++attempt) {
        key += UINT32_C(0x9e3779b9);
        if (!key) key = 1u;
    }
    if (mm_cache_find_key(cache, key)) return NULL;

    slot = allocate_slot(cache);
    slot->key = key;
    slot->anchor_x = x;
    slot->anchor_y = y;
    slot->anchor_z = z;
    slot->anchor_valid = 1u;
    slot->area_id = area_id;
    slot->mask_kind = (uint32_t)mask_kind;
    slot->surface_revision = mask_kind == MM_CACHE_MASK_SURFACE
                                 ? surface_revision : 0u;
    mm_cache_touch(cache, slot);
    return slot;
}

int mm_cache_surface_revision_matches(const MmCacheSlot *slot,
                                      uint32_t current_revision) {
    if (!slot) return 0;
    if (slot->mask_kind != MM_CACHE_MASK_SURFACE) return 1;
    return current_revision != 0u &&
           slot->surface_revision == current_revision;
}

int mm_cache_cell_set(MmCacheSlot *slot, uint32_t x, uint32_t z,
                      uint64_t mask) {
    if (!slot || x >= MM_CACHE_GRID || z >= MM_CACHE_GRID) return 0;
    slot->cells[(size_t)z * MM_CACHE_GRID + x] = mask;
    slot->used = 1u;
    return 1;
}

uint64_t mm_cache_cell_get(const MmCacheSlot *slot, uint32_t x, uint32_t z) {
    if (!slot || x >= MM_CACHE_GRID || z >= MM_CACHE_GRID) return 0u;
    return slot->cells[(size_t)z * MM_CACHE_GRID + x];
}
