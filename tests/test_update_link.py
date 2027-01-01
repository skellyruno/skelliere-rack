from pathlib import Path
import unittest


class UpdateLinkTest(unittest.TestCase):
    def test_rack_update_button(self):
        repo = Path(__file__).resolve().parents[1]
        source = repo / "Source"
        editor = (source / "PluginEditor.cpp").read_text(encoding="utf-8")
        url = "https://skellyr.uno/skelliere/updates"
        self.assertEqual(editor.count(url), 1)
        self.assertIn(f'const juce::URL rackUpdates("{url}");', editor)
        self.assertIn("updateBtn.setTooltip(\"Open Skelliere Rack updates on \" + rackUpdates.getDomain());", editor)
        self.assertIn("skellcore::openReleasePage(rackUpdates)", editor)
        scan_exts = {".cpp", ".h", ".hpp", ".md", ".txt", ".yml", ".yaml", ".json", ".py", ".sh", ".cmake"}
        skip_dirs = {".git", "baseline", "pv5", "pv8", "qa-package", "quick4", "snap", "windows-full", "build-crystal-input", "omission"}
        for path in repo.rglob("*"):
            if not path.is_file() or path.suffix.lower() not in scan_exts:
                continue
            rel = path.relative_to(repo)
            if rel.parts[0] in skip_dirs or path == Path(__file__).resolve():
                continue
            self.assertNotIn("skellr.uno", path.read_text(encoding="utf-8", errors="ignore").lower(), str(rel))
