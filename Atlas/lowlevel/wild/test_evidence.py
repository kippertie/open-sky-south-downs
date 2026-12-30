"""Small source-level regression tests, independent of the survey archives."""
import unittest

import numpy as np

from evidence import lower


class LowReturns(unittest.TestCase):
    def setUp(self):
        self.terrain = np.full((17, 17), 100.0, 'f4')
        self.first = self.terrain.copy()
        self.first[8, 7:10] += (2.0, 1.1, 3.0)
        self.valid = np.ones(self.terrain.shape, dtype=bool)

    def samples(self):
        return lower(self.terrain, self.first, self.valid)

    def test_survey_band(self):
        for height, code in [(0.79, 0), (0.81, 1), (1.1, 4), (1.47, 7), (1.49, 0)]:
            self.first[8, 8] = 100.0 + height
            self.assertEqual(self.samples()[8, 8], code)
        # The flanking returns belong to the existing canopy layer.
        self.assertEqual(self.samples()[8, 7], 0)
        self.assertEqual(self.samples()[8, 9], 0)

    def test_missing_and_orphaned(self):
        self.valid[8, 8] = False
        self.assertFalse(self.samples().any())
        self.valid[8, 8] = True
        self.first[8, 7] = np.nan
        self.assertFalse(self.samples().any())
        self.first[8, 7] = 114.0
        self.assertFalse(self.samples().any())

    def test_dense_crop_is_rejected(self):
        self.first[6:11, 6:11] = 101.12
        self.first[8, 7] = 102.0
        self.first[8, 9] = 102.5
        self.assertEqual(self.samples()[8, 8], 0)

    def test_sloping_ground(self):
        before = self.samples()
        gradient = (np.arange(17, dtype='f4') * 0.4)[:, None]
        self.terrain += gradient
        self.first += gradient
        np.testing.assert_array_equal(self.samples(), before)


if __name__ == '__main__':
    unittest.main()
