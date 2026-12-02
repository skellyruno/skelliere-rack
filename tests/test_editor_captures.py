import json
import struct
import tempfile
import unittest
import zlib
from pathlib import Path
from tools.validate_editor_captures import INTERACTIONS, validate

def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind+data))
PNG = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,2,0,0,0))
       + chunk(b"IDAT",zlib.compress(b"\0\0\0\0")) + chunk(b"IEND",b""))

class CaptureValidationTest(unittest.TestCase):
    def fixture(self, root, mode):
        count = 6 if mode=="quick" else 47
        names = ["approved_studio.png","guard_on.png","rack_70.png"] + [f"scene{i}.png" for i in range(count-3)]
        (root/"manifest.json").write_text(json.dumps({"count":count,"scenes":[{"file":n,"width":1,"height":1} for n in names]}))
        expected = set(names)|INTERACTIONS
        if mode=="quick":
            expected.add("contact-sheet.png")
        else:
            (root/"performance.csv").write_text("metric,value,unit\nsnapshot_p95,1,ms\nprocessblock_p95,1,ms\nprocessblock_budget_percent_p95,10,percent\nmodule_count,21,count\n")
        for name in expected:
            (root/name).write_bytes(PNG)
        return expected

    def test_both_modes(self):
        for mode in ("quick","full"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp)
                expected=self.fixture(root,mode)
                self.assertEqual(validate(root,mode),len(expected))
                self.assertEqual(len(expected),51 if mode=="quick" else 91)

    def test_missing_last_bay_and_unexpected_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);self.fixture(root,"full")
            (root/"rack_twentyone_last.png").unlink()
            (root/"unrelated.png").write_bytes(PNG)
            with self.assertRaisesRegex(ValueError,"rack_twentyone_last"):
                validate(root,"full")

    def test_insertion_seam_is_required(self):
        for mode in ("quick", "full"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp);self.fixture(root,mode)
                self.assertIn("rack_drag_insert_seam.png", INTERACTIONS)
                (root/"rack_drag_insert_seam.png").unlink()
                with self.assertRaisesRegex(ValueError,"rack_drag_insert_seam"):
                    validate(root,mode)

    def test_truncated_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);self.fixture(root,"quick")
            (root/"main_preset_menu.png").write_bytes(PNG[:-12])
            with self.assertRaisesRegex(ValueError,"end marker"):
                validate(root,"quick")

    def test_incomplete_benchmark(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);self.fixture(root,"full")
            p=root/"performance.csv"
            p.write_text(p.read_text().replace("module_count,21","module_count,8"))
            with self.assertRaisesRegex(ValueError,"21"):
                validate(root,"full")
