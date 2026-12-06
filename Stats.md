# Stats — Shadow Tower JP Minimap

> Updated: 2026-12-07  
> Repository: standalone public project; fresh-root history

## R82 / STMM v7 baseline

- R82 surface model: 31 areas, 9,680 tile records, 256 connected surfaces.
- Modes 0/1 use a 64-bit surface mask; mode 2 retains the exact 1/32-cell layer mask for continuous ramps and tower stairs.
- Cache slots are keyed by confirmed area plus landing X/Z. Entrance slots are stored separately and composed read-only only under the current area/surface context.
- STMM v7 stores a surface revision per slot. The v6 surface-mask migration revision is `0x57008564`; v3/v4/v5 retain their legacy layer-mask semantics.
- Mid-air fall samples invalidate the current surface sample so a takeoff surface is not reused after falling; landing triggers a fresh surface resolution.
- Floor-isolation regression fixtures select same-X/Z tiles on distinct layers dynamically rather than relying on fixed coordinates or surface IDs.
- The R82 generator accepts explicit `--image`, `--instances`, and `--audit-module` input paths. The public extraction must keep all game-derived input data outside this repository.

## Validation status

- Latest private-workspace snapshot: `6af3dd82450fbc796ceee159eb18794983d4a5d6`; generated surface-table fingerprint and v6 migration revision are synchronized to FNV-1a `0x57008564`.
- All four Actions runs for that exact snapshot completed successfully:
  - C harness JP + US: [47702488741](https://github.com/DiracRed/shadowtower-jp-recomp/actions/runs/47702488741)
  - JP runtime build regression: [47702489005](https://github.com/DiracRed/shadowtower-jp-recomp/actions/runs/47702489005)
  - Static overlay checks: [47702488967](https://github.com/DiracRed/shadowtower-jp-recomp/actions/runs/47702488967)
  - Collector and launcher model checks: [47702488724](https://github.com/DiracRed/shadowtower-jp-recomp/actions/runs/47702488724)
  - Launcher-cache analysis: [47702488792](https://github.com/DiracRed/shadowtower-jp-recomp/actions/runs/47702488792)
- These are private-workspace CI results, not CI runs of this fresh public repository.
- No real-hardware acceptance has been recorded. Required checks include same-area return via different entrances, same X/Z across surfaces, Area15 pit/ring behavior, and continuous Area40/41 tower stairs.

## Public repository progress

- Fresh public repository initialized with documentation-only commits; no private history, branches, tags, generated game tables, guidebook-derived assets, runtime captures, or private Actions artifacts imported.
- Added a standalone portable C cache core (`include/mm_cache.h`, `src/mm_cache.c`) with synthetic regression coverage for Area+X/Z identity, unknown-area Y matching, mask revision isolation, bounds, and LRU eviction.
- Public Actions workflow `portable-cache.yml` is active. Run [47705223027](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47705223027) passed strict C11 compilation and cache/codec regressions. Run [47705353926](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47705353926) also passed the added synthetic surface-topology tests.
- Added an explicit little-endian STMM codec: v7 encode, v3-v7 decode, v3 boolean-cell migration, and v6 surface-mask migration to revision `0x57008564`. Decode is transactional and rejects truncation/trailing bytes.
- Expanded codec regressions with synthetic v4/v5 legacy fixtures, empty-cache roundtrip, valid-file truncation, trailing-byte rejection, duplicate-key rejection, and destination-preservation checks for malformed input.
- Expanded-test CI: [47706321877](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47706321877) completed successfully; strict C11 compile, cache regressions, and synthetic surface topology tests all passed.
- Fixed a revision-revisit bug: acquisition now scans the full Area+X/Z (or unknown-area X/Y/Z) namespace for an already-compatible slot before allocating. Previously, an older revision earlier in the LRU array could mask a newer compatible slot and cause repeated duplicate allocations. Regression: [47706476070](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47706476070) passed.
- Latest public-core CI after the acquisition fix and cleanup: [47706519845](https://github.com/DiracRed/Shadow-Tower-mini-map-JP/actions/runs/47706519845) completed successfully.
- The portable core remains an independently testable extraction layer, not yet wired into the original 142 KB runtime adapter.
- Remaining: design and test a narrow runtime adapter without duplicating cache semantics; add property/fuzz-style codec coverage; extract public collector contracts where independent; complete file-by-file license/ownership review.

- Adapter preparation: cache core now supports caller-owned slot storage with explicit capacity and non-owning lifetime. Runtime adapters can bind the existing static slot array without a second 11+ MiB allocation; decode preserves the bound storage address and remains transactional. Regression covers caller-owned storage lifecycle and in-place decode. Runtime wiring remains pending.

- Keyed adapter hook: added `mm_cache_get_or_create_key()` so the runtime can retain its historical persistent region keys while delegating slot lookup, allocation, capacity enforcement, and LRU eviction to the portable core. Small-capacity regression verifies key reuse and eviction order.
