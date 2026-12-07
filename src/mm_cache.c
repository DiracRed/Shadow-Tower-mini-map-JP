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
    if (!cache->slots) return 0;
    cache->slot_capacity = MM_CACHE_SLOT_LIMIT;
    cache->owns_slots = 1u;
    return 1;
}

int mm_cache_init_with_storage(MmCache *cache, MmCacheSlot *storage,
                               uint32_t capacity) {
    if (!cache || !storage || !capacity || capacity > MM_CACHE_SLOT_LIMIT)
        return 0;
    memset(cache, 0, sizeof *cache);
    memset(storage, 0, (size_t)capacity * sizeof *storage);
    cache->slots = storage;
    cache->slot_capacity = capacity;
    cache->owns_slots = 0u;
    return 1;
}

void mm_cache_destroy(MmCache *cache) {
    if (!cache) return;
    if (cache->owns_slots) free(cache->slots);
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

/* Allocate by an adapter-owned stable key. This is intentionally separate
 * from spatial acquisition so existing save-file keys remain unchanged. */
MmCacheSlot *mm_cache_get_or_create_key(MmCache *cache, uint32_t key) {
    if (!cache || !cache->slots || !cache->slot_capacity || !key)
        return NULL;
    MmCacheSlot *slot = mm_cache_find_key(cache, key);
    if (slot) {
        mm_cache_touch(cache, slot);
        return slot;
    }
    if (cache->slot_count < cache->slot_capacity) {
        slot = &cache->slots[cache->slot_count++];
    } else {
        uint32_t oldest = 0;
        for (uint32_t i = 1; i < cache->slot_capacity; ++i)
            if (cache->slots[i].stamp < cache->slots[oldest].stamp)
                oldest = i;
        slot = &cache->slots[oldest];
    }
    memset(slot, 0, sizeof *slot);
    slot->key = key;
    slot->area_id = MM_CACHE_AREA_UNKNOWN;
    slot->mask_kind = MM_CACHE_MASK_LAYER;
    mm_cache_touch(cache, slot);
    return slot;
}

void mm_cache_touch(MmCache *cache, MmCacheSlot *slot) {
    if (!cache || !slot) return;
    slot->stamp = ++cache->stamp;
}

MmCacheSlot *mm_cache_find_anchor_revision(MmCache *cache, int32_t x,
                                           int32_t y, int32_t z,
                                           uint32_t area_id,
                                           int32_t unknown_y_tolerance,
                                           uint32_t surface_revision) {
    if (!cache || !cache->slots || unknown_y_tolerance < 0) return NULL;
    MmCacheSlot *best = NULL;
    MmCacheSlot *best_surface = NULL;
    int64_t best_distance = INT64_MAX;
    int64_t best_surface_distance = INT64_MAX;
    for (uint32_t i = 0; i < cache->slot_count; ++i) {
        MmCacheSlot *slot = &cache->slots[i];
        if (!slot->key || !slot->anchor_valid ||
            slot->anchor_x != x || slot->anchor_z != z)
            continue;
        if (slot->mask_kind == MM_CACHE_MASK_SURFACE) {
            if (!slot->surface_revision ||
                (surface_revision && slot->surface_revision != surface_revision))
                continue;
        }
        if (area_id != MM_CACHE_AREA_UNKNOWN) {
            if (slot->area_id != area_id) continue;
            /* When a topology revision is supplied, prefer its exact surface
             * namespace over a legacy layer-mask slot at the same anchor.
             * Keep the layer slot as a compatibility fallback if no matching
             * surface slot exists (e.g. an older Area/mode). */
            if (surface_revision &&
                slot->mask_kind == MM_CACHE_MASK_SURFACE)
                return slot;
            if (!best) best = slot;
            continue;
        }
        /* An unresolved area cannot borrow a slot already tied to an Area. */
        if (slot->area_id != MM_CACHE_AREA_UNKNOWN) continue;
        const int64_t dy = (int64_t)y - slot->anchor_y;
        if (dy < -(int64_t)unknown_y_tolerance ||
            dy > (int64_t)unknown_y_tolerance)
            continue;
        const int64_t distance = dy < 0 ? -dy : dy;
        if (surface_revision &&
            slot->mask_kind == MM_CACHE_MASK_SURFACE) {
            if (distance < best_surface_distance) {
                best_surface_distance = distance;
                best_surface = slot;
            }
        } else if (distance < best_distance) {
            best_distance = distance;
            best = slot;
        }
    }
    return best_surface ? best_surface : best;
}

MmCacheSlot *mm_cache_find_anchor(MmCache *cache, int32_t x, int32_t y,
                                  int32_t z, uint32_t area_id,
                                  int32_t unknown_y_tolerance) {
    return mm_cache_find_anchor_revision(cache, x, y, z, area_id,
                                         unknown_y_tolerance, 0u);
}

static MmCacheSlot *allocate_slot(MmCache *cache) {
    MmCacheSlot *slot;
    if (cache->slot_count < cache->slot_capacity) {
        slot = &cache->slots[cache->slot_count++];
    } else {
        uint32_t oldest = 0;
        for (uint32_t i = 1; i < cache->slot_capacity; ++i)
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
    if (!cache || !cache->slots || !cache->slot_capacity ||
        unknown_y_tolerance < 0 ||
        (mask_kind != MM_CACHE_MASK_LAYER &&
         mask_kind != MM_CACHE_MASK_SURFACE) ||
        (mask_kind == MM_CACHE_MASK_SURFACE && !surface_revision))
        return NULL;

    /* Search the full anchor namespace for a compatible slot before
     * allocating. An older revision may precede a newer one in the LRU
     * array; stopping at the first anchor would otherwise allocate a fresh
     * duplicate on every revisit and eventually evict useful history. */
    for (uint32_t i = 0; i < cache->slot_count; ++i) {
        MmCacheSlot *candidate = &cache->slots[i];
        if (!candidate->key || !candidate->anchor_valid ||
            candidate->anchor_x != x || candidate->anchor_z != z)
            continue;
        if (area_id != MM_CACHE_AREA_UNKNOWN) {
            if (candidate->area_id != area_id) continue;
        } else {
            if (candidate->area_id != MM_CACHE_AREA_UNKNOWN) continue;
            const int64_t dy = (int64_t)y - candidate->anchor_y;
            if (dy < -(int64_t)unknown_y_tolerance ||
                dy > (int64_t)unknown_y_tolerance)
                continue;
        }
        const int compatible = candidate->mask_kind == (uint32_t)mask_kind &&
            (mask_kind != MM_CACHE_MASK_SURFACE ||
             candidate->surface_revision == surface_revision);
        if (compatible) {
            mm_cache_touch(cache, candidate);
            return candidate;
        }
    }
    /* If only incompatible matches exist, allocate a distinct namespace. */
    MmCacheSlot *slot = NULL;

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


/* ---- STMM v3-v7 portable little-endian codec --------------------------- */

static void put_u32_le(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint32_t get_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_word(uint8_t **cursor, uint32_t value) {
    put_u32_le(*cursor, value);
    *cursor += 4;
}

static int read_word(const uint8_t **cursor, size_t *remaining,
                     uint32_t *value) {
    if (*remaining < 4u) return 0;
    *value = get_u32_le(*cursor);
    *cursor += 4;
    *remaining -= 4u;
    return 1;
}

size_t mm_cache_encoded_size(const MmCache *cache) {
    if (!cache || !cache->slots || !cache->slot_capacity ||
        cache->slot_capacity > MM_CACHE_SLOT_LIMIT ||
        cache->slot_count > cache->slot_capacity)
        return 0;
    const size_t per_slot = 48u + (size_t)MM_CACHE_CELL_COUNT * 8u;
    if (cache->slot_count > (SIZE_MAX - 16u) / per_slot) return 0;
    return 16u + (size_t)cache->slot_count * per_slot;
}

int mm_cache_encode_v7(const MmCache *cache, uint8_t *output,
                       size_t capacity, size_t *written) {
    if (written) *written = 0;
    const size_t required = mm_cache_encoded_size(cache);
    if (!required || !output || capacity < required) return 0;
    uint8_t *cursor = output;
    write_word(&cursor, MM_CACHE_MEMORY_MAGIC);
    write_word(&cursor, MM_CACHE_MEMORY_VERSION);
    write_word(&cursor, cache->slot_count);
    write_word(&cursor, 0u);
    for (uint32_t i = 0; i < cache->slot_count; ++i) {
        const MmCacheSlot *slot = &cache->slots[i];
        const uint32_t words[] = {
            slot->key, (uint32_t)slot->anchor_x, (uint32_t)slot->anchor_y,
            (uint32_t)slot->anchor_z, slot->anchor_valid, slot->area_id,
            slot->mask_kind, slot->surface_revision,
            (uint32_t)slot->origin_x, (uint32_t)slot->origin_z,
            slot->used, slot->stamp
        };
        for (size_t w = 0; w < sizeof words / sizeof words[0]; ++w)
            write_word(&cursor, words[w]);
        for (size_t cell = 0; cell < MM_CACHE_CELL_COUNT; ++cell) {
            const uint64_t value = slot->cells[cell];
            write_word(&cursor, (uint32_t)value);
            write_word(&cursor, (uint32_t)(value >> 32));
        }
    }
    if (written) *written = required;
    return 1;
}

int mm_cache_decode(MmCache *cache, const uint8_t *input, size_t length) {
    if (!cache || !cache->slots || !input || length < 16u) return 0;
    const uint8_t *cursor = input;
    size_t remaining = length;
    uint32_t magic, version, count, reserved;
    if (!read_word(&cursor, &remaining, &magic) ||
        !read_word(&cursor, &remaining, &version) ||
        !read_word(&cursor, &remaining, &count) ||
        !read_word(&cursor, &remaining, &reserved) ||
        magic != MM_CACHE_MEMORY_MAGIC || reserved != 0u ||
        version < 3u || version > MM_CACHE_MEMORY_VERSION ||
        count > MM_CACHE_SLOT_LIMIT)
        return 0;

    if (!cache->slot_capacity ||
        (!cache->owns_slots && count > cache->slot_capacity))
        return 0;
    /* Decode transactionally, but size the staging allocation to the actual
     * record count for caller-owned runtime caches. The owning API retains
     * its configured capacity after a successful replacement. */
    const uint32_t parsed_capacity = cache->owns_slots
        ? cache->slot_capacity : (count ? count : 1u);
    if (!parsed_capacity || parsed_capacity > MM_CACHE_SLOT_LIMIT)
        return 0;
    MmCache parsed;
    memset(&parsed, 0, sizeof parsed);
    parsed.slots = (MmCacheSlot *)calloc(parsed_capacity,
                                         sizeof *parsed.slots);
    if (!parsed.slots) return 0;
    parsed.slot_capacity = parsed_capacity;
    parsed.owns_slots = 1u;
    for (uint32_t i = 0; i < count; ++i) {
        MmCacheSlot slot;
        memset(&slot, 0, sizeof slot);
        uint32_t *fields[] = {
            &slot.key, (uint32_t *)&slot.anchor_x,
            (uint32_t *)&slot.anchor_y, (uint32_t *)&slot.anchor_z,
            &slot.anchor_valid
        };
        int ok = 1;
        for (size_t f = 0; f < 5u; ++f)
            if (!read_word(&cursor, &remaining, fields[f])) { ok = 0; break; }
        if (!ok) { mm_cache_destroy(&parsed); return 0; }

        slot.area_id = MM_CACHE_AREA_UNKNOWN;
        slot.mask_kind = MM_CACHE_MASK_LAYER;
        if (version >= 5u &&
            !read_word(&cursor, &remaining, &slot.area_id)) {
            mm_cache_destroy(&parsed); return 0;
        }
        if (version >= 6u &&
            !read_word(&cursor, &remaining, &slot.mask_kind)) {
            mm_cache_destroy(&parsed); return 0;
        }
        if (slot.mask_kind > MM_CACHE_MASK_SURFACE) {
            mm_cache_destroy(&parsed); return 0;
        }
        if (version >= 7u) {
            if (!read_word(&cursor, &remaining, &slot.surface_revision)) {
                mm_cache_destroy(&parsed); return 0;
            }
        } else if (version == 6u &&
                   slot.mask_kind == MM_CACHE_MASK_SURFACE) {
            slot.surface_revision = MM_CACHE_SURFACE_REVISION_R82;
        }
        if ((slot.mask_kind == MM_CACHE_MASK_SURFACE) !=
            (slot.surface_revision != 0u)) {
            mm_cache_destroy(&parsed); return 0;
        }

        uint32_t origin_x, origin_z;
        if (!read_word(&cursor, &remaining, &origin_x) ||
            !read_word(&cursor, &remaining, &origin_z) ||
            !read_word(&cursor, &remaining, &slot.used) ||
            !read_word(&cursor, &remaining, &slot.stamp) ||
            slot.anchor_valid > 1u || slot.used > 1u) {
            mm_cache_destroy(&parsed); return 0;
        }
        slot.origin_x = (int32_t)origin_x;
        slot.origin_z = (int32_t)origin_z;

        if (version == 3u) {
            if (remaining < MM_CACHE_CELL_COUNT) {
                mm_cache_destroy(&parsed); return 0;
            }
            for (size_t cell = 0; cell < MM_CACHE_CELL_COUNT; ++cell) {
                if (cursor[cell])
                    slot.cells[cell] = MM_CACHE_LEGACY_UNKNOWN_BIT;
            }
            cursor += MM_CACHE_CELL_COUNT;
            remaining -= MM_CACHE_CELL_COUNT;
        } else {
            const size_t bytes = (size_t)MM_CACHE_CELL_COUNT * 8u;
            if (remaining < bytes) { mm_cache_destroy(&parsed); return 0; }
            for (size_t cell = 0; cell < MM_CACHE_CELL_COUNT; ++cell) {
                const uint32_t lo = get_u32_le(cursor);
                const uint32_t hi = get_u32_le(cursor + 4);
                slot.cells[cell] = (uint64_t)lo | ((uint64_t)hi << 32);
                cursor += 8;
            }
            remaining -= bytes;
        }
        if (!slot.key) continue;
        if (mm_cache_find_key(&parsed, slot.key)) {
            mm_cache_destroy(&parsed); return 0;
        }
        parsed.slots[parsed.slot_count++] = slot;
        if (slot.stamp > parsed.stamp) parsed.stamp = slot.stamp;
    }

    /* Trailing bytes are rejected: silently accepting a partial/concatenated
     * file makes cache corruption difficult to diagnose. */
    if (remaining != 0u) {
        mm_cache_destroy(&parsed);
        return 0;
    }
    if (cache->owns_slots) {
        free(cache->slots);
        *cache = parsed;
    } else {
        if (parsed.slot_count > cache->slot_capacity) {
            mm_cache_destroy(&parsed);
            return 0;
        }
        memcpy(cache->slots, parsed.slots,
               (size_t)parsed.slot_count * sizeof *cache->slots);
        cache->slot_count = parsed.slot_count;
        cache->stamp = parsed.stamp;
        mm_cache_destroy(&parsed);
    }
    return 1;
}
