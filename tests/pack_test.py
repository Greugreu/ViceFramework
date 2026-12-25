"""Black-box checks using only the Python standard library and the built CLI."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
CLI = Path(sys.argv[1]).resolve()


def run(*args, expected=0):
    proc = subprocess.run([CLI, *args], capture_output=True, encoding="utf-8", check=False)
    if proc.returncode != expected:
        raise AssertionError(f"{args} returned {proc.returncode}\n{proc.stdout}\n{proc.stderr}")
    return proc.stdout + proc.stderr


def fixture(stem):
    # Synthetic system and graphics blocks. Never launch them in a game.
    value = int(run("id", "sample.dunes", "cape").strip(), 16)
    assert value == 0xB91A826D
    mask = 0xFFFFFFFF
    n = 0
    for byte in stem.encode("ascii"):
        n = (n + byte) & mask
        n = (n + (n << 10)) & mask
        n ^= n >> 6
    n = (n + (n << 3)) & mask
    n ^= n >> 11
    key = (n + (n << 15)) & mask
    return struct.pack("<4sIIII", b"RSC8", 0x1FB1, 0x8B, 0x11, key) + bytes(140)


def main():
    vendor = ROOT / "vendor"
    pins = json.loads((vendor / "versions.json").read_text(encoding="utf-8"))
    for rel, expected in pins["sha256"].items():
        assert hashlib.sha256((vendor / rel).read_bytes()).hexdigest() == expected, rel
    examples = ROOT / "examples"
    for folder in ("example.resident", "example.imports", "example.finishes"):
        run("inspect", examples / folder)
    assert "missing" in run("inspect", examples / "example.tailor", expected=1)
    with tempfile.TemporaryDirectory(prefix="vf-zip-") as temp:
        base = Path(temp)
        pack = base / "packs" / "example.tailor"
        models = pack / "models"
        models.mkdir(parents=True)
        data = (examples / "example.tailor" / "wardrobe.json").read_bytes()
        (pack / "wardrobe.json").write_bytes(data)
        (pack / "work.txt").write_text("private", encoding="utf-8")
        (models / "unreferenced.zdd").write_bytes(b"unused")
        prefix = "plugins/ViceFramework/packs/example.tailor/"
        expected = {prefix + "wardrobe.json": data}
        for key in ("tide", "shell", "shell_mid", "shell_alt"):
            name = "vf_example_tailor_" + key
            content = fixture(name)
            for level in ("", "+hi", "+lo"):
                filename = name + level + ".zdd"
                (models / filename).write_bytes(content)
                expected[prefix + "models/" + filename] = content
        status = run("check", base / "packs")
        assert "3 product(s)" in status and "Material from kit 51D612F9" in status
        assert status.count("all -> vf_example_tailor_tide (3 files)") == 2
        archive = base / "delivery.zip"
        run("pack", pack, archive)
        with zipfile.ZipFile(archive) as z:
            assert len(z.infolist()) == 13
            assert not z.testzip()
            assert {k: z.read(k) for k in z.namelist()} == expected
        snapshot = archive.read_bytes()
        run("pack", pack, archive, expected=1)
        assert archive.read_bytes() == snapshot
        run("pack", pack, base / "second.zip")
        assert snapshot == (base / "second.zip").read_bytes()
        (models / filename).write_bytes(fixture("different_stem"))
        run("pack", pack, base / "bad.zip", expected=1)
        assert not (base / "bad.zip").exists()
    print("Dependency pins, sample manifests, file identities and deterministic ZIPs passed.")


if __name__ == "__main__":
    main()
