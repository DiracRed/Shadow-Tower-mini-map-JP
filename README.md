# Shadow Tower JP Minimap

A standalone engineering project for a Japanese-version minimap and surface-aware cache.

This repository is being separated from a private reverse-engineering workspace. It is intentionally initialized with a fresh history: no private branches, commit history, workflow runs, logs, or artifacts are imported.

## Project status

- Surface model: R82, currently 31 areas, 9,680 tile records, and 256 connected surfaces.
- Cache format: STMM v7; v6 surface-mask migration uses revision `0x57008564`.
- Automated validation and real-hardware validation are tracked separately. See [Stats.md](Stats.md).
- The portable cache and surface algorithms are independently testable. The original runtime adapter is being migrated separately and is not yet part of this public repository. The portable cache and surface-topology components are now present; runtime wiring remains in progress.

## Scope and data policy

This repository is intended for independently authored minimap/cache code, portable synthetic tests, and documentation of the algorithms.

It must not contain game disc or executable images, BIOS files, extracted FDAT/TMD tables, game-derived static map or marker headers, commercial guidebook scans or expressive derivatives, RAM dumps, save states, runtime captures, screenshots, disassembly, private task materials, or machine-local logs.

See [the release scope](docs/RELEASE_SCOPE.md) before contributing.

## Portable components

- C cache primitives and STMM v3-v7 codec: [include/mm_cache.h](include/mm_cache.h), [src/mm_cache.c](src/mm_cache.c)
- Data-source-independent R82 surface topology primitives: [tools/minimap_surface.py](tools/minimap_surface.py)
- Synthetic regression tests: [tests/test_mm_cache.c](tests/test_mm_cache.c) and [tests/test_minimap_surface.py](tests/test_minimap_surface.py)

## Build and test

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -Iinclude src/mm_cache.c tests/test_mm_cache.c -o test-mm-cache
./test-mm-cache
PYTHONPATH=. python3 tests/test_minimap_surface.py
```

The public [Portable minimap cache core workflow](.github/workflows/portable-cache.yml) runs these checks on pushes and pull requests. The portable C core is not yet wired into the original runtime adapter; see [Stats.md](Stats.md) for extraction status.

## Licensing

No repository-wide license is asserted in this initial commit. A license will be added only after ownership and third-party notice requirements for the exact exported files have been reviewed.
