#ifndef STMM_CACHE_H
#define STMM_CACHE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Portable spatial cache primitives extracted from the runtime adapter.
 * This module has no game, emulator, SDL, GPU, filesystem, or guest-RAM calls. */
#define MM_CACHE_GRID 96u
#define MM_CACHE_SLOT_LIMIT 160u
#define MM_CACHE_CELL_COUNT (MM_CACHE_GRID * MM_CACHE_GRID)
#define MM_CACHE_AREA_UNKNOWN UINT32_C(0xffffffff)
#define MM_CACHE_SURFACE_REVISION_R82 UINT32_C(0x57008564)
#define MM_CACHE_MEMORY_MAGIC UINT32_C(0x4d4d5453)
#define MM_CACHE_MEMORY_VERSION 7u
#define MM_CACHE_LEGACY_UNKNOWN_BIT (UINT64_C(1) << 63)

typedef enum MmCacheMaskKind {
    MM_CACHE_MASK_LAYER = 0,
    MM_CACHE_MASK_SURFACE = 1
} MmCacheMaskKind;

typedef struct MmCacheSlot {
    uint32_t key;
    int32_t anchor_x, anchor_y, anchor_z;
    uint32_t anchor_valid;
    union { uint32_t area_id; uint32_t static_area_id; };
    uint32_t mask_kind;
    uint32_t surface_revision;
    int32_t origin_x, origin_z;
    uint32_t used, stamp;
    uint64_t cells[MM_CACHE_CELL_COUNT];
} MmCacheSlot;

typedef struct MmCache {
    MmCacheSlot *slots;
    uint32_t slot_count;
    uint32_t slot_capacity;
    uint32_t stamp;
    uint32_t owns_slots;
} MmCache;

int mm_cache_init(MmCache *cache);
/* Bind caller-owned storage (e.g. a static runtime slot array). The cache
 * never frees this storage; capacity may not exceed MM_CACHE_SLOT_LIMIT. */
int mm_cache_init_with_storage(MmCache *cache, MmCacheSlot *storage,
                               uint32_t capacity);
void mm_cache_destroy(MmCache *cache);
MmCacheSlot *mm_cache_find_key(MmCache *cache, uint32_t key);
/* Preserve an adapter's established persistent key while centralizing slot
 * allocation, capacity handling, and LRU eviction. */
MmCacheSlot *mm_cache_get_or_create_key(MmCache *cache, uint32_t key);
const MmCacheSlot *mm_cache_find_key_const(const MmCache *cache, uint32_t key);

/* Find a matching landing anchor. A confirmed area ignores Y; unknown areas
 * retain a caller-selected Y tolerance and can never borrow a known-area slot. */
MmCacheSlot *mm_cache_find_anchor(MmCache *cache, int32_t x, int32_t y,
                                  int32_t z, uint32_t area_id,
                                  int32_t unknown_y_tolerance);
MmCacheSlot *mm_cache_find_anchor_revision(MmCache *cache, int32_t x,
                                           int32_t y, int32_t z,
                                           uint32_t area_id,
                                           int32_t unknown_y_tolerance,
                                           uint32_t surface_revision);

/* Reuse an exact anchor or allocate a new one. Known-area identity is Area+X/Z;
 * unknown-area identity is X/Y/Z. LRU eviction is deterministic. */
MmCacheSlot *mm_cache_acquire(MmCache *cache, int32_t x, int32_t y,
                              int32_t z, uint32_t area_id,
                              int32_t unknown_y_tolerance,
                              MmCacheMaskKind mask_kind,
                              uint32_t surface_revision);

void mm_cache_touch(MmCache *cache, MmCacheSlot *slot);
int mm_cache_surface_revision_matches(const MmCacheSlot *slot,
                                      uint32_t current_revision);
int mm_cache_cell_set(MmCacheSlot *slot, uint32_t x, uint32_t z,
                      uint64_t mask);
uint64_t mm_cache_cell_get(const MmCacheSlot *slot, uint32_t x, uint32_t z);

/* STMM v3-v7 codec. Encoding always writes v7; decoding migrates older
 * layouts in memory and leaves the destination unchanged on malformed input. */
size_t mm_cache_encoded_size(const MmCache *cache);
int mm_cache_encode_v7(const MmCache *cache, uint8_t *output,
                       size_t capacity, size_t *written);
int mm_cache_decode(MmCache *cache, const uint8_t *input, size_t length);

#ifdef __cplusplus
}
#endif
#endif
