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

typedef enum MmCacheMaskKind {
    MM_CACHE_MASK_LAYER = 0,
    MM_CACHE_MASK_SURFACE = 1
} MmCacheMaskKind;

typedef struct MmCacheSlot {
    uint32_t key;
    int32_t anchor_x, anchor_y, anchor_z;
    uint32_t anchor_valid;
    uint32_t area_id;
    uint32_t mask_kind;
    uint32_t surface_revision;
    int32_t origin_x, origin_z;
    uint32_t used, stamp;
    uint64_t cells[MM_CACHE_CELL_COUNT];
} MmCacheSlot;

typedef struct MmCache {
    MmCacheSlot *slots;
    uint32_t slot_count;
    uint32_t stamp;
} MmCache;

int mm_cache_init(MmCache *cache);
void mm_cache_destroy(MmCache *cache);
MmCacheSlot *mm_cache_find_key(MmCache *cache, uint32_t key);
const MmCacheSlot *mm_cache_find_key_const(const MmCache *cache, uint32_t key);

/* Find a matching landing anchor. A confirmed area ignores Y; unknown areas
 * retain a caller-selected Y tolerance and can never borrow a known-area slot. */
MmCacheSlot *mm_cache_find_anchor(MmCache *cache, int32_t x, int32_t y,
                                  int32_t z, uint32_t area_id,
                                  int32_t unknown_y_tolerance);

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

#ifdef __cplusplus
}
#endif
#endif
