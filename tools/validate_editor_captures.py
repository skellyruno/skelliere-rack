"""Validate the real Quick4 output without stale aggregate screenshot counts."""
import argparse
import csv
import json
import math
import struct
from pathlib import Path

INTERACTIONS = frozenset("""
fresh_empty.png empty_coffin_open.png main_preset_menu.png
library_no_results.png empty_slot_menu.png output_options.png
effect_preset_menu.png echo_sync_readout.png echo_slapback_readout.png library_drag_preview.png library_drop_target.png drag_Demon.png drag_Emerald.png
library_drop_complete.png rack_drag_swap.png rack_drag_insert_seam.png dream_strips_overflow.png
dream_strip_replace.png main_preset_menu_80.png main_preset_menu_125.png
effect_preset_menu_80.png effect_preset_menu_125.png
rack_twentyone_first.png rack_twentyone_last.png rack_empty_crypt_controls.png rack_navigation_70.png rack_clean_faceplates_70.png crypt_signal_levels.png crypt_balance_menu.png lookahead_70.png vocal_comp_rubyq_70.png crypt_signal_dynamics.png crypt_spectrum_loudness.png detail_dynamics_70.png
quad_flang_controls.png quad_flang_63.png theme_menu.png library_demon.png
switches_70.png switches_100.png library_audit_1.png library_audit_2.png library_audit_3.png library_audit_4.png
""".split())

def validate(folder, mode):
    folder = Path(folder)
    manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8-sig"))
    count = 6 if mode == "quick" else 47
    scenes = manifest["scenes"]
    if manifest["count"] != count or len(scenes) != count:
        raise ValueError(f"{mode}: expected {count} manifest scenes")
    names = set()
    for scene in scenes:
        name = scene["file"]
        if not isinstance(name, str) or Path(name).name != name or not name.endswith(".png") or name in names:
            raise ValueError(f"Invalid or duplicate scene filename: {name}")
        names.add(name)
    if not {"guard_on.png","approved_studio.png","rack_70.png"} <= names:
        raise ValueError("Missing required main scene")
    expected = names | INTERACTIONS
    if mode == "quick":
        expected.add("contact-sheet.png")
    actual = {p.name for p in folder.glob("*.png") if p.is_file()}
    if expected != actual:
        raise ValueError(f"Missing captures: {sorted(expected-actual)}; unexpected captures: {sorted(actual-expected)}")
    dimensions = {}
    for name in sorted(expected):
        with (folder / name).open("rb") as handle:
            header = handle.read(24)
            if len(header) != 24 or header[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR":
                raise ValueError(f"Invalid PNG header: {name}")
            width, height = struct.unpack(">II", header[16:24])
            if not width or not height:
                raise ValueError(f"Invalid PNG dimensions: {name}")
            handle.seek(-12, 2)
            if handle.read(12) != b"\x00\x00\x00\x00IEND\xaeB\x60\x82":
                raise ValueError(f"Missing PNG end marker: {name}")
            dimensions[name] = (width, height)
    for scene in scenes:
        if dimensions[scene["file"]] != (scene["width"], scene["height"]):
            raise ValueError(f"Manifest dimensions mismatch: {scene['file']}")
    if mode == "full":
        with (folder / "performance.csv").open(newline="", encoding="utf-8-sig") as handle:
            metrics = {row["metric"]: row["value"] for row in csv.DictReader(handle)}
        for key in ("snapshot_p95", "processblock_p95", "processblock_budget_percent_p95"):
            value = float(metrics[key])
            if not math.isfinite(value) or value < 0:
                raise ValueError(f"Invalid benchmark: {key}")
        if float(metrics["module_count"]) != 21:
            raise ValueError("Benchmark did not exercise all 21 crypts")
    print(f"{mode}: verified {count} manifest scenes, {len(INTERACTIONS)} interaction captures and {len(expected)} total PNG files")
    return len(expected)

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--mode", choices=("quick", "full"), required=True)
    args = parser.parse_args()
    validate(args.folder, args.mode)
