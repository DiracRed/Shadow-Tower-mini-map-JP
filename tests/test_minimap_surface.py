import unittest

from tools.minimap_surface import (
    build_band_surfaces, build_connected_surfaces, build_layer_surfaces,
    compute_surface_revision, is_vertical_stack, repeated_floor_runs,
    validate_band_boundaries,
)


class SurfaceTopologyTests(unittest.TestCase):
    def test_eight_neighbour_connectivity_and_height_gap(self):
        records = [(0, 0, 0, 0, True), (1, 1, 3000, 0, True),
                   (4, 4, 9000, 0, True)]
        ids, count = build_connected_surfaces(records, 3584)
        self.assertEqual(ids[0], ids[1])
        self.assertNotEqual(ids[0], ids[2])
        self.assertEqual(count, 2)

    def test_same_cell_clustering_and_ledge_separation(self):
        records = [(0, 0, 0, 1, True), (0, 0, 1000, 1, False),
                   (1, 0, 0, 1, True), (0, 0, 6000, 2, False)]
        ids, count = build_connected_surfaces(records, 3584)
        self.assertEqual(ids[0], ids[1])
        self.assertEqual(ids[0], ids[2])
        self.assertNotEqual(ids[0], ids[3])
        self.assertEqual(count, 2)

    def test_layer_and_band_modes(self):
        records = [(0, 0, 0, 1, True), (1, 0, 0, 4, True)]
        self.assertEqual(build_layer_surfaces(records), ([1, 2], 2))
        self.assertEqual(build_band_surfaces(records, [2, 4]),
                         ([1, 2], 2, [1, 4]))

    def test_repeated_run_and_seam_guard(self):
        records = [(x, 0, layer * 100, layer, True)
                   for layer in (1, 2, 3) for x in range(10)]
        self.assertEqual(list(repeated_floor_runs(records)), [(1, 3)])
        with self.assertRaisesRegex(ValueError, "splits repeated run"):
            validate_band_boundaries(records, [2, 3])

    def test_vertical_stack_classifier(self):
        records = [(0, 0, y, y, True) for y in range(5)]
        self.assertTrue(is_vertical_stack(records, 5, 0.25))
        self.assertFalse(is_vertical_stack(records[:2], 5, 0.25))

    def test_surface_revision_is_stable_and_sensitive(self):
        area = {"id": 15, "mode": 0, "floors": [63, 64],
                "entries": [(1, 2, 3, 4, 5)]}
        changed = dict(area, entries=[(1, 2, 3, 4, 6)])
        self.assertEqual(compute_surface_revision([area]),
                         compute_surface_revision([area]))
        self.assertNotEqual(compute_surface_revision([area]),
                            compute_surface_revision([changed]))


if __name__ == "__main__":
    unittest.main()
