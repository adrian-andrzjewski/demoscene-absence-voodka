import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import export_assets as assets


class IndexedPngTests(unittest.TestCase):
    def test_preformatted_html_preserves_trailing_spaces_without_source_whitespace(self):
        source = "<x>  \r\n \tindent \r\nend &\n"
        encoded = assets.escape_preformatted_text(source)

        self.assertEqual(assets.html.unescape(encoded), source.replace("\r\n", "\n"))
        self.assertTrue(all(not line.endswith((" ", "\t")) for line in encoded.splitlines()))
        self.assertIsNone(assets.re.search(r"(?m)^[ ]+\t", encoded))

    def test_round_trip_preserves_indices_palette_and_transparency(self):
        pixels = bytes((0, 1, 2, 3, 2, 1))
        palette = [(0, 0, 0), (12, 34, 56), (78, 90, 123), (255, 0, 255)]
        encoded = assets.encode_indexed_png(3, 2, pixels, palette, transparent_index=2)
        width, height, decoded, plte, trns = assets.decode_our_indexed_png(encoded)

        self.assertEqual((width, height), (3, 2))
        self.assertEqual(decoded, pixels)
        self.assertEqual(plte, bytes(channel for color in palette for channel in color))
        self.assertEqual(trns, bytes((255, 255, 0)))

    def test_vga_six_bit_conversion_matches_runtime_rounding(self):
        self.assertEqual(
            [assets.normalize_rgb6(value) for value in (0, 1, 31, 32, 63, 255)],
            [0, 4, 125, 130, 255, 255],
        )

    def test_palette_rejects_non_rgb_and_out_of_range_values(self):
        with self.assertRaises(assets.ExportError):
            assets.rgb6_palette(b"1234", label="bad")
        with self.assertRaises(assets.ExportError):
            assets.rgb6_palette(bytes((0, 0, 64)), label="bad")

    def test_writer_rejects_invalid_dimensions_and_missing_palette_entries(self):
        with self.assertRaises(assets.ExportError):
            assets.encode_indexed_png(2, 2, b"123", [(0, 0, 0)])
        with self.assertRaises(assets.ExportError):
            assets.encode_indexed_png(1, 1, b"\x01", [(0, 0, 0)])

    def test_output_paths_cannot_escape_generated_tree(self):
        with self.assertRaises(assets.ExportError):
            assets.safe_output_path("../outside.png")
        with self.assertRaises(assets.ExportError):
            assets.safe_output_path("D:/outside.png")


class RuntimePaletteTests(unittest.TestCase):
    def test_scene_palette_tables_have_documented_sizes(self):
        palettes = assets.build_runtime_palettes()
        self.assertEqual(len(palettes["eye"].colors), 256)
        self.assertEqual(len(palettes["temple"].colors), 256)
        self.assertEqual(len(palettes["p3"].colors), 256)
        self.assertEqual(len(palettes["p4"].colors), 256)
        self.assertEqual(len(palettes["red_lamp"].colors), 256)


if __name__ == "__main__":
    unittest.main()
