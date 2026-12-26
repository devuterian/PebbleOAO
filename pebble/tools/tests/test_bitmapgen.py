# SPDX-License-Identifier: Apache-2.0

import png
import pytest
from bitmapgen import PebbleBitmap


@pytest.mark.parametrize("x, y", [(4, 1), (1, 2)])
def test_crop_asymmetric_transparent_margins(tmp_path, x, y):
    path = tmp_path / "asymmetric.png"
    rows = [bytearray(6 * 4) for _ in range(4)]
    rows[y][x * 4 + 3] = 255
    with path.open("wb") as image:
        png.Writer(6, 4, greyscale=False, alpha=True).write(image, rows)

    bitmap = PebbleBitmap(str(path))
    assert (bitmap.x, bitmap.y, bitmap.w, bitmap.h) == (x, y, 1, 1)
