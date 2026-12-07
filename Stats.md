# Stats — Shadow Tower JP Minimap

> Updated: 2026-12-07 ｜ Public fresh-root repository

## R82 / STMM v7
- R82 model reference: 31 areas, 9,680 tile records, 256 connected surfaces. Modes 0/1 use 64-bit surface masks; mode 2 retains exact 1/32-cell layer masks.
- Runtime slot identity: confirmed Area + landing X/Z; unknown Area retains XYZ/Y-tolerance matching. Entrance slots remain independent and are composed read-only.
- STMM v7 stores per-slot surface revisions. v6 surface masks migrate to R82 revision `0x57008564`; v3-v5 retain legacy layer semantics.
- Fall samples invalidate the departure surface; landing resolves again. Floor-isolation fixtures choose distinct same-X/Z layers dynamically.

## Portable core
- `include/mm_cache.h` / `src/mm_cache.c`: fixed-capacity slot lifecycle, stable adapter keys, caller-owned storage, deterministic LRU, revision-aware Area/anchor matching, cell access, little-endian STMM v3-v7 codec.
- Caller-owned storage avoids a duplicate runtime-sized allocation; decode preserves the caller's storage address and rejects malformed/truncated/trailing/duplicate-key data transactionally.
- `tools/minimap_surface.py`: data-source-independent connected components, layer/band assignment, footprint/seam checks, vertical-stack classification, FNV-1a revision.
- Tests use synthetic records and cover cache identity, LRU, revision isolation, v3-v7 migration, roundtrip, corruption, and transactional failure.

## CI
- Public portable workflow passed through runs [16](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47707595909), [17](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47707599281), [19](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47707745619), [20](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47707749355), and [24](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47719951475).
- Private runtime/harness results are tracked separately in the private workspace; no real-hardware acceptance is claimed.

## Boundaries / next
- Public scope is independently authored code, synthetic fixtures, and portable CI only. Exclude game images, BIOS, extracted FDAT/TMD/map tables, guidebook-derived assets, captures, RAM dumps, saves, disassembly, private logs/materials, and private history.
- No repository-wide license is asserted pending file-level ownership/third-party review.
- Next: finish runtime adapter validation, expand deterministic mutation/property tests, extract additional data-independent collector contracts, and review licensing.

- Added revision-aware anchor lookup so adapters can delegate spatial slot matching while excluding stale surface namespaces; regression covers same Area/XZ with two topology revisions.
