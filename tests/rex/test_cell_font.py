"""Pixel checks for the same DOS grid used in Rex PNGs and unkernel."""
from pathlib import Path
import unittest

try:
    from PIL import ImageFont
except ImportError:
    ImageFont = None


@unittest.skipUnless(ImageFont, "requires Pillow")
class CellFont(unittest.TestCase):
    def test_cells(self):
        path = Path(__file__).resolve().parents[2] / "unkernel/web/cell.ttf"
        font = ImageFont.truetype(str(path), 16)
        for ch in "M│─▒█◕⚆✓✗‖":
            self.assertEqual(font.getlength(ch), 8, ch)
            self.assertTrue(font.getmask(ch).getbbox(), ch)
        self.assertEqual(font.getlength("つ"), 16)
        self.assertEqual(bytes(font.getmask("█")), b"\xff" * (8 * 16))
        self.assertEqual(font.getmask("│").getbbox()[3], 16)
        self.assertEqual(font.getmask("─").getbbox()[2], 8)
