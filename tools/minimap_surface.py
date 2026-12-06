"""Game-data-independent surface topology primitives.

Records use (x, z, y_raw, layer, is_horizontal_floor). This module knows
nothing about a disc image, parser, game area, emulator, or generated map table.
"""
from collections import defaultdict, deque


def build_layer_surfaces(records):
    """Assign one 1-based surface to every distinct declared layer."""
    layers = sorted({record[3] for record in records})
    ordinal = {layer: index + 1 for index, layer in enumerate(layers)}
    return [ordinal[record[3]] for record in records], len(layers)


def build_connected_surfaces(records, max_height_delta):
    """Cluster same-cell records, then flood their 8-neighbour components."""
    if max_height_delta < 0:
        raise ValueError("max_height_delta must be non-negative")
    buckets = defaultdict(list)
    for position, record in enumerate(records):
        if len(record) < 4:
            raise ValueError("each record must contain x, z, y_raw, and layer")
        buckets[(record[0], record[1])].append((record[2], position))

    node_cells, node_members = [], []
    for (x, z), items in buckets.items():
        items.sort()
        top = None
        for y_raw, position in items:
            if top is None or y_raw - top > max_height_delta:
                top = y_raw
                node_cells.append((x, z, y_raw))
                node_members.append([])
            node_members[-1].append(position)

    by_cell = defaultdict(list)
    for node_id, (x, z, _height) in enumerate(node_cells):
        by_cell[(x, z)].append(node_id)

    surface_ids = [0] * len(records)
    next_id = 0
    for start in range(len(node_cells)):
        if surface_ids[node_members[start][0]]:
            continue
        next_id += 1
        queue, seen, component = deque([start]), {start}, []
        while queue:
            node_id = queue.popleft()
            x, z, height = node_cells[node_id]
            component.append(node_id)
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    if dx == 0 and dz == 0:
                        continue
                    for other in by_cell.get((x + dx, z + dz), ()):
                        if other in seen:
                            continue
                        if abs(node_cells[other][2] - height) > max_height_delta:
                            continue
                        seen.add(other)
                        queue.append(other)
        for node_id in component:
            for position in node_members[node_id]:
                surface_ids[position] = next_id
    return surface_ids, next_id


def is_vertical_stack(records, min_layers, min_layer_to_cell_ratio):
    """Classify a compact, vertically repeated footprint."""
    layers = {record[3] for record in records}
    cells = {(record[0], record[1]) for record in records}
    return bool(cells) and len(layers) >= min_layers and (
        len(layers) >= min_layer_to_cell_ratio * len(cells)
    )


def repeated_floor_runs(records, min_run_layers=3, min_run_cells=10):
    """Yield repeated consecutive horizontal-floor footprints by layer."""
    floors = defaultdict(set)
    for x, z, _height, layer, is_floor in records:
        if is_floor:
            floors[layer].add((x, z))
    layers, run = sorted(floors), []
    for layer in layers:
        footprint = floors[layer]
        if (not run or (layer == run[-1] + 1 and
                        len(footprint) >= min_run_cells and
                        footprint == floors[run[-1]])):
            run.append(layer)
        else:
            if len(run) >= min_run_layers:
                yield run[0], run[-1]
            run = [layer]
    if len(run) >= min_run_layers:
        yield run[0], run[-1]


def validate_band_boundaries(records, upper_bounds,
                             min_run_layers=3, min_run_cells=10):
    """Reject a band seam that splits a repeated floor/extrusion run."""
    bounds = sorted(upper_bounds)
    runs = list(repeated_floor_runs(records, min_run_layers, min_run_cells))
    for upper in bounds[:-1]:
        for first, last in runs:
            if first <= upper < last:
                raise ValueError(
                    f"band seam at layer {upper} splits repeated run {first}..{last}"
                )
    return runs


def build_band_surfaces(records, upper_bounds):
    """Assign one surface per declared height band and return floor starts."""
    bounds = sorted(upper_bounds)
    if not records or not bounds:
        raise ValueError("records and upper_bounds must be non-empty")
    layers, lowest = [record[3] for record in records], min(
        record[3] for record in records
    )
    starts = []
    for index, upper in enumerate(bounds):
        lower = lowest if index == 0 else bounds[index - 1] + 1
        present = sorted({layer for layer in layers if lower <= layer <= upper})
        floors = sorted({record[3] for record in records
                         if record[4] and lower <= record[3] <= upper})
        starts.append(floors[0] if floors else (present[0] if present else lower))
    surface_ids = []
    for layer in layers:
        band_index = len(bounds) - 1
        for index, upper in enumerate(bounds):
            if layer <= upper:
                band_index = index
                break
        surface_ids.append(band_index + 1)
    return surface_ids, len(bounds), starts


def compute_surface_revision(areas):
    """FNV-1a fingerprint for an ordered generated topology description."""
    value = 0x811C9DC5

    def feed(number):
        nonlocal value
        number = int(number) & 0xFFFFFFFF
        for shift in (0, 8, 16, 24):
            value ^= (number >> shift) & 0xFF
            value = (value * 0x01000193) & 0xFFFFFFFF

    for area in areas:
        feed(area["id"])
        feed(area["mode"])
        feed(len(area["floors"]))
        for floor in area["floors"]:
            feed(floor)
        feed(len(area["entries"]))
        for entry in area["entries"]:
            for field in entry:
                feed(field)
    return value or 1
