"""Build the pinned Crystal header from the public Skell-Snap source overlay."""
import base64
import hashlib
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile


def prepare(root, output):
    overlay = root / "source-overlay"
    chunks = []
    for number in range(1, 9):
        name = f"part-{number:02d}"
        if number in (6, 8):
            chunks.append(base64.b64decode((overlay / "parts-b64" / (name + ".b64")).read_bytes()))
        else:
            chunks.append((overlay / "parts" / (name + ".bin")).read_bytes())
    data = b"".join(chunks)
    if hashlib.sha256(data).hexdigest() != "ce1f4c42e89d82d10241a97f0ccb002abc8cd6e88a9907fd8f6012c67a9d5a9f":
        raise ValueError("Unexpected Skell-Snap overlay")
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as archive:
        member = next(m for m in archive if m.isfile() and m.name.lstrip("./") == "Source/dsp/SnapCore.h")
        header = archive.extractfile(member).read()
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "Source/dsp/SnapCore.h"
        path.parent.mkdir(parents=True)
        path.write_bytes(header)
        patch = (root / "audition/skell-snap-dsp-only.patch").read_bytes().replace(b"\r\n", b"\n")
        subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "-"], cwd=temp, input=patch, check=True)
        source = path.read_text(encoding="utf-8")
    # Use the rack's stereo detector for pitch analysis only.
    changes = {
        "#include <vector>": '#include <vector>\n#include "RealtimeTuner.hpp" // Playground detector-only stereo rescue',
        "        det_.prepare(sr_);": "        stereoRouter_.prepare(sr_);\n        det_.prepare(sr_);",
        "        det_.reset(); detB_.reset();\n        std::fill(fmono_": "        stereoRouter_.reset();\n        det_.reset(); detB_.reset();\n        std::fill(fmono_",
        "            mono_[wi] = m * invN;": "            // Keep stereo output untouched; rescue only the shared analysis/splice reference.\n            mono_[wi] = nch == 2 ? stereoRouter_.push(ring_[0][wi], ring_[1][wi]) : m * invN;",
        "    std::vector<float> ring_[2], mono_;": "    skelly::StereoPitchRouter stereoRouter_;\n    std::vector<float> ring_[2], mono_;",
    }
    for before, after in changes.items():
        if source.count(before) != 1:
            raise ValueError("Unexpected stereo detector anchor")
        source = source.replace(before, after)
    result = source.encode("utf-8")
    if hashlib.sha256(result).hexdigest() != "ca46212c500efe397968a2ef9869050f26b0ea015b5f462fd8ac99ffb6b3672b":
        raise ValueError("Crystal header differs from the tested build")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(result)


if __name__ == "__main__":
    prepare(Path(sys.argv[1]), Path(sys.argv[2]))
