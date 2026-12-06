# Portable surface topology

The public Python surface module contains data-source-independent topology
algorithms. It accepts caller-supplied records and explicit thresholds; it does
not parse or embed game-disc data, guidebook artwork, runtime captures, or maps.

Record tuple shape: (x, z, y_raw, layer, is_horizontal_floor).

Included primitives:
- Same-cell height clustering followed by 8-neighbour connected-component flood.
- One-surface-per-layer and one-surface-per-band assignment.
- Repeated floor-footprint detection and band-seam validation.
- Compact vertical-stack classification.
- Stable FNV-1a topology revision calculation.

R82-specific input parsing, thresholds, area overrides, and extracted records
remain outside this public module. Tests use synthetic records only.
