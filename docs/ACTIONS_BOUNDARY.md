# Actions migration boundary

The public repository is the default home for CI that can run from independently
authored source and synthetic fixtures alone.

## Public Actions

- Portable C cache core: strict C11 build, cache-slot regressions, and STMM v3-v7
  codec/migration tests.
- Portable surface topology: synthetic tests for same-cell clustering,
  8-neighbour connectivity, layer/band assignment, seam guards, and revision
  fingerprints.

## Remains private until further extraction

- JP runtime build: requires the private recompilation workspace and its
  integration environment.
- Original minimap C harness: currently includes the runtime adapter and
  generated JP static surface/marker tables. A synthetic-only replacement is
  being developed in the public repository.
- Static overlay validation: currently invokes game-specific FDAT/TMD parsers,
  per-area instance packages, and generated map headers. Only its generic
  surface algorithms are public at this stage.
- Collector/launcher workflow: currently compiles private launcher/runtime
  components and applies a private runtime source patch.
- Sampling, screenshots, forensic analysis, guidebook graph extraction, and
  runtime evidence workflows: these depend on game-derived or session-derived
  inputs and remain private.

## Migration rule

When a private workflow is decomposed, move the independent contract tests and
synthetic fixtures first, then enable the public workflow. Keep game images,
extracted tables, private patches, runtime captures, logs, and credentials out
of public CI. The private repository remains the integration and real-hardware
validation environment; it is not a CI dependency of the public repository.
