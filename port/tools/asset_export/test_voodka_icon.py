import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import build_voodka_icon as icon_builder


class VoodkaIconTests(unittest.TestCase):
    def test_icon_contains_every_dpi_size_with_real_alpha(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "voodka.ico"
            icon_builder.build_icon(icon_builder.DEFAULT_SOURCE, output)

            with icon_builder.Image.open(output) as icon:
                self.assertEqual(
                    icon.ico.sizes(),
                    {(size, size) for size in icon_builder.ICON_SIZES},
                )
                for size in icon_builder.ICON_SIZES:
                    frame = icon.ico.getimage((size, size)).convert("RGBA")
                    alpha = frame.getchannel("A")
                    self.assertEqual(alpha.getextrema(), (0, 255))
                    self.assertGreater(
                        sum(0 < value < 255 for value in alpha.get_flattened_data()), 0
                    )
                    for point in ((0, 0), (size - 1, 0), (0, size - 1), (size - 1, size - 1)):
                        self.assertEqual(alpha.getpixel(point), 0)

    def test_large_icon_keeps_source_artwork_aspect_ratio(self):
        images = icon_builder.make_icon_images(icon_builder.DEFAULT_SOURCE)
        alpha = images[256].getchannel("A").point(
            lambda value: 255 if value >= 128 else 0
        )
        left, top, right, bottom = alpha.getbbox()
        width, height = right - left, bottom - top
        self.assertAlmostEqual(width / height, 44 / 33, delta=0.02)
        self.assertGreater(width, 256 * 0.70)

    def test_large_icon_interior_uses_original_palette_colors(self):
        with icon_builder.Image.open(icon_builder.DEFAULT_SOURCE) as source:
            source_colors = set(source.convert("RGBA").get_flattened_data())
        images = icon_builder.make_icon_images(icon_builder.DEFAULT_SOURCE)
        for size in (64, 128, 256):
            opaque_colors = {
                pixel
                for pixel in images[size].get_flattened_data()
                if pixel[3] == 255
            }
            self.assertLessEqual(opaque_colors, source_colors)


if __name__ == "__main__":
    unittest.main()
