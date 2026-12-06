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

- Earlier private-workspace JP/US C harness snapshots passed their recorded checks; these are historical results, not a claim that this fresh public repository has been built.
- The latest private snapshot synchronized the generated surface-table fingerprint and v6 migration revision to FNV-1a `0x57008564`.
- Latest recorded workflow runs for that snapshot were pending at the last audit: C harness `47702488741`, JP runtime `47702489005`, static overlay `47702488967`, collector `47702488724`. Their final states have not yet been verified here.
- No real-hardware acceptance has been recorded. Required checks include same-area return via different entrances, same X/Z across surfaces, Area15 pit/ring behavior, and continuous Area40/41 tower stairs.

## Public repository progress

- Fresh public repository created and verified empty before initialization.
- Initial documentation only; no private history, generated game tables, guidebook-derived assets, runtime captures, or private Actions artifacts imported.
- Portable runtime/cache source extraction, synthetic fixtures, CI recreation, and license/ownership review remain pending.
