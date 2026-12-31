from pathlib import Path
import unittest


class UpdateLinkTest(unittest.TestCase):
    def test_rack_update_button(self):
        source = Path(__file__).resolve().parents[1] / "Source"
        editor = (source / "PluginEditor.cpp").read_text(encoding="utf-8")
        url = "https://skellyr.uno/skelliere/updates"
        self.assertEqual(editor.count(url), 1)
        self.assertIn(f'const juce::URL rackUpdates("{url}");', editor)
        self.assertIn("updateBtn.setTooltip(\"Open Skelliere Rack updates on \" + rackUpdates.getDomain());", editor)
        self.assertIn("skellcore::openReleasePage(rackUpdates)", editor)
        for path in source.rglob("*"):
            if path.suffix in {".cpp", ".h", ".hpp"}:
                self.assertNotIn("skellr.uno", path.read_text(encoding="utf-8").lower(), str(path))
