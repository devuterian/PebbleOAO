# SPDX-License-Identifier: Apache-2.0

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from tools import stm32_crc


@pytest.mark.parametrize("size", [0, 63, 64, 65, 66, 67, 65535, 65536, 65537, 65543])
def test_buffer_matches_word_order_and_padding(size):
    data = bytes(range(256)) * (size // 256) + bytes(range(size % 256))
    seed = 0x01234567
    expected = seed
    for i in range(0, size, 4):
        expected = stm32_crc.process_word(data[i : i + 4], expected)
    assert stm32_crc.process_buffer(data, seed) == expected
    assert stm32_crc.process_buffer(bytearray(data), seed) == expected
