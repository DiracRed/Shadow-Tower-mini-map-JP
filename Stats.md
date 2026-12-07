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
- Anchor selection prefers a matching current-revision surface slot over a legacy layer slot; legacy layer remains fallback only when no matching surface exists. STMM v7 decode rejects zero/mismatched mask revisions and non-boolean `used` flags transactionally. Caller-owned caches stage only the decoded record count, rather than allocating a full 160-slot temporary cache.
- Tests use synthetic records and cover cache identity, LRU, revision isolation and priority, v3-v7 migration, roundtrip, corruption, and transactional failure.

## CI
- Public and private Actions use a 12-minute per-job hard cap; short portable tests normally complete in seconds. Public portable CI with the new cap passed [run](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47746631426).
- Public portable workflow passed through run [24](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47719951475) and latest revision-priority regression [25](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47745081851) and strict v7 metadata validation [27](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47745297897) and bounded decode staging [28](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47745380559).
- Private runtime/harness results are tracked separately in the private workspace; no real-hardware acceptance is claimed.

## Boundaries / next
- Public scope is independently authored code, synthetic fixtures, and portable CI only. Exclude game images, BIOS, extracted FDAT/TMD/map tables, guidebook-derived assets, captures, RAM dumps, saves, disassembly, private logs/materials, and private history.
- No repository-wide license is asserted pending file-level ownership/third-party review.
- Next: finish runtime adapter validation, expand deterministic mutation/property tests, extract additional data-independent collector contracts, and review licensing.

- Revision-aware lookup and surface-over-legacy priority are covered by same-anchor synthetic regressions.
