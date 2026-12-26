# SPDX-License-Identifier: MPL-2.0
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


def check_licensing():
    # Keep the official Mozilla text intact, including its standard exhibits.
    # https://www.mozilla.org/media/MPL/2.0/index.815ca599c9df.txt
    expected = "fab3dd6bdab226f1c08630b1dd917e11fcb4ec5e1e020e2c16f83a0a13863e85"
    assert hashlib.sha256((ROOT / "LICENSE").read_bytes()).hexdigest() == expected
    names = (ROOT / "tools/source-files.txt").read_text(encoding="utf-8").splitlines()
    assert names == sorted(set(names))
    for name in ("LICENSE", "NOTICES.md", "CMakeLists.txt", "tools/source-files.txt",
                 "vendor/vise/LICENSE", "vendor/yyjson/LICENSE", "vendor/versions.json"):
        assert name in names
    for name in names:
        assert (ROOT / name).is_file()
    code = [ROOT / "CMakeLists.txt"]
    for folder in ("include", "src", "tests", "tools", "cmake", "studio"):
        for path in (ROOT / folder).rglob("*"):
            if path.suffix in {".h", ".hpp", ".cpp", ".py", ".cmake", ".js", ".css", ".html"}:
                code.append(path)
    for path in code:
        assert path.relative_to(ROOT).as_posix() in names, path.name
        assert b"SPDX-License-Identifier: MPL-2.0" in path.read_bytes()[:150], path.name
    for name in ("README.md", "NOTICES.md"):
        assert "MPL-2.0" in (ROOT / name).read_text(encoding="utf-8")


def original_garment():
    # A single artist mesh with no kit or material donor. Fill the three
    # levels only in a temporary directory, never in the distributed example.
    sample = ROOT / "examples" / "example.original"
    assert "missing" in run("inspect", sample, expected=1)
    with tempfile.TemporaryDirectory(prefix="vf-original-") as temp:
        pack = Path(temp) / sample.name
        models = pack / "models"
        models.mkdir(parents=True)
        manifest = (sample / "wardrobe.json").read_bytes()
        (pack / "wardrobe.json").write_bytes(manifest)
        stem = "vf_example_original_flight"
        contents = {"wardrobe.json": manifest}
        for level in ("", "+hi", "+lo"):
            name = stem + level + ".zdd"
            data = fixture(stem)
            (models / name).write_bytes(data)
            contents["models/" + name] = data
        assert "35F24BF1" in run("inspect", pack)
        archive = Path(temp) / "original.zip"
        run("pack", pack, archive)
        prefix = "plugins/ViceFramework/packs/example.original/"
        with zipfile.ZipFile(archive) as z:
            assert {k: z.read(k) for k in z.namelist()} == {prefix + k: v for k, v in contents.items()}


def main():
    check_licensing()
    original_garment()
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
    print("MPL coverage, dependency pins, sample manifests, file identities and deterministic ZIPs passed.")


if __name__ == "__main__":
    main()
