# Shadow Tower JP Minimap

A standalone engineering project for a Japanese-version minimap and surface-aware cache.

This repository is being separated from a private reverse-engineering workspace. It is intentionally initialized with a fresh history: no private branches, commit history, workflow runs, logs, or artifacts are imported.

## Project status

- Surface model: R82, currently 31 areas, 9,680 tile records, and 256 connected surfaces.
- Cache format: STMM v7; v6 surface-mask migration uses revision `0x57008564`.
- Automated validation and real-hardware validation are tracked separately. See [Stats.md](Stats.md).
- Runtime/cache source extraction and portable test fixtures are still in progress. This initial commit does not claim that the implementation is already present here.

## Scope and data policy

This repository is intended for independently authored minimap/cache code, portable synthetic tests, and documentation of the algorithms.

It must not contain game disc or executable images, BIOS files, extracted FDAT/TMD tables, game-derived static map or marker headers, commercial guidebook scans or expressive derivatives, RAM dumps, save states, runtime captures, screenshots, disassembly, private task materials, or machine-local logs.

See [the release scope](docs/RELEASE_SCOPE.md) before contributing.

## Build and test

Build instructions will be added alongside the first portable source/test extraction. Until then, the authoritative engineering implementation remains in a separate private workspace; this public repository is not a mirror of that workspace.

## Licensing

No repository-wide license is asserted in this initial commit. A license will be added only after ownership and third-party notice requirements for the exact exported files have been reviewed.
