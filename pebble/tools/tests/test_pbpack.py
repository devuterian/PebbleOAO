# SPDX-FileCopyrightText: 2024 Google LLC
# SPDX-License-Identifier: Apache-2.0

import io
import sys
import unittest
from pathlib import Path

# Also support invoking this test directly, without pytest's conftest.
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools"))

from pbpack import ResourcePack


class TestResourcePack(unittest.TestCase):
    def test_deserialize_serialize_v2(self):
        fixture = Path(__file__).with_name("app_resources_v2.pbpack")
        self._round_trip(fixture.read_bytes(), is_system=False)

    def test_deserialize_serialize_duplicate_resources(self):
        is_system = False

        pack = ResourcePack(is_system)
        pack.add_resource(b"asdf")
        pack.add_resource(b"xyz")
        pack.add_resource(b"asdf")

        after_pack = self._test_deserialize_serialize_pack(pack, is_system)

        # Only one because we deduped it
        self.assertEqual(len(after_pack.contents), 2)

        # But we have three entries
        self.assertEqual(len(after_pack.table_entries), 3)

    def test_deserialize_serialize_all_duplicate_resources(self):
        is_system = False

        pack = ResourcePack(is_system)
        pack.add_resource(b"asdf")
        pack.add_resource(b"asdf")
        pack.add_resource(b"asdf")

        after_pack = self._test_deserialize_serialize_pack(pack, is_system)

        # Only one because we deduped it
        self.assertEqual(len(after_pack.contents), 1)

        # But we have three entries
        self.assertEqual(len(after_pack.table_entries), 3)

    def test_deserialize_serialize_last_resource_is_a_dupe(self):
        is_system = False

        pack = ResourcePack(is_system)
        pack.add_resource(b"1")
        pack.add_resource(b"22")
        pack.add_resource(b"333")
        pack.add_resource(b"22")

        after_pack = self._test_deserialize_serialize_pack(pack, is_system)

        # Verify the content of the table
        self.assertEqual(len(after_pack.contents), 3)
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[0].content_index], b"1"
        )
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[1].content_index], b"22"
        )
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[2].content_index], b"333"
        )
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[3].content_index], b"22"
        )
        self.assertEqual(len(after_pack.table_entries), 4)

    def test_empty_pack_has_full_zero_filled_table(self):
        for is_system in (False, True):
            with self.subTest(is_system=is_system):
                pack = ResourcePack(is_system)
                table_size = pack.content_start - pack.MANIFEST_SIZE_BYTES
                self.assertEqual(pack.serialize_table(), bytes(table_size))

    def test_add_empty_resources(self):
        is_system = False

        pack = ResourcePack(is_system)
        pack.add_resource(b"")
        pack.add_resource(b"asdf")
        pack.add_resource(b"")

        after_pack = self._test_deserialize_serialize_pack(pack, is_system)

        # Make sure we deduped an empty resource
        self.assertEqual(len(after_pack.contents), 2)
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[0].content_index], b""
        )
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[1].content_index], b"asdf"
        )
        self.assertEqual(
            after_pack.contents[after_pack.table_entries[2].content_index], b""
        )
        self.assertEqual(len(after_pack.table_entries), 3)

    def _test_deserialize_serialize_pack(self, pack, is_system):
        original = io.BytesIO()
        pack.serialize(original)
        return self._round_trip(original.getvalue(), is_system)

    def _round_trip(self, data, is_system):
        resource_pack = ResourcePack.deserialize(io.BytesIO(data), is_system)
        output = io.BytesIO()
        resource_pack.serialize(output)
        self.assertEqual(output.getvalue(), data)
        return resource_pack


if __name__ == "__main__":
    unittest.main()
