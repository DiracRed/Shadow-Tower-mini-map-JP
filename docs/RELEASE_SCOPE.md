# Public Release Scope

## Allowed direction

The standalone project may contain independently authored minimap/cache implementation, a narrow public API, portable synthetic regression tests, algorithm documentation, and CI that operates only on those public sources and fixtures.

## Explicit exclusions

Do not add any of the following without independently established redistribution rights:

- Game executable/disc images, BIOS material, or extracted FDAT/TMD content.
- Generated Japanese static map, surface, or marker headers and tables derived from game data.
- Commercial guidebook scans, crops, traced page artwork, page-specific coordinate datasets, or expressive derivatives.
- RAM dumps, save states, runtime captures, screenshots, disassembly, debug logs, or machine-local output.
- Private task/context packets or material from the private recompilation workspace.
- The private workspace's Git history, branches, tags, Actions runs, logs, artifacts, or secrets.

## Source extraction gates

1. Identify authorship and upstream provenance for every source file.
2. Separate portable cache logic from emulator, GPU/SDL, guest-memory, and game-specific adapters.
3. Replace generated game tables and emulator stubs in tests with synthetic fixtures.
4. Review generator parsers and inputs to ensure no extracted data is embedded in source or fixtures.
5. Scan the exact export and its fresh history for secrets, personal data, local paths, and operational details.
6. Add license and third-party notices only after rights and obligations are established for the included files.

## Relationship to the private engineering workspace

The private recompilation repository remains the engineering workspace and remains private. This repository is a separately curated publication target, not a mirror. Changes should be exported only after passing the gates above.
