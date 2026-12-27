# SPDX-License-Identifier: MPL-2.0
"""Verify the ZIP layout and the actual Windows PE import/export tables."""
import hashlib
import io
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def interfaces(data):
    def u32(pos):
        return struct.unpack_from("<I", data, pos)[0]

    pe = u32(60)
    opt = pe + 24
    assert data[pe:pe + 6] == b"PE\0\0\x64\x86"
    count = struct.unpack_from("<H", data, pe + 6)[0]
    sections = opt + struct.unpack_from("<H", data, pe + 20)[0]

    def offset(rva):
        for index in range(count):
            at = sections + index * 40
            base, size, raw = u32(at + 12), u32(at + 16), u32(at + 20)
            if base <= rva < base + size:
                return raw + rva - base
        raise AssertionError(f"Unmapped RVA {rva}")

    def string(pos):
        return data[pos:data.index(b"\0", pos)].decode("ascii")

    exports = set()
    if u32(opt + 112):
        table = offset(u32(opt + 112))
        names = offset(u32(table + 32))
        for index in range(u32(table + 24)):
            exports.add(string(offset(u32(names + index * 4))))
    imports = set()
    descriptor = offset(u32(opt + 120))
    while u32(descriptor + 12):
        imports.add(string(offset(u32(descriptor + 12))).lower())
        descriptor += 20
    # A private copy of the CRT and the selected VISE services are linked in.
    assert "kernel32.dll" in imports and not any(
        name.startswith(("vise", "modmee", "msvcp", "vcruntime")) for name in imports
    ), imports
    assert not u32(opt + 112 + 8 * 13), "unexpected delay imports"
    return exports


def main():
    cli = Path(sys.argv[1]).resolve()
    build = cli.parent
    version = subprocess.check_output([cli, "--help"]).splitlines()[0].decode().split()[1]
    assert f"ViceFramework · {version} preview" in (ROOT / "studio/index.html").read_text(encoding="utf-8")
    assert f"**{version} technical preview**" in (ROOT / "README.md").read_text(encoding="utf-8")
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    assert changelog.split("## ", 1)[1].startswith(version + " ")
    with tempfile.TemporaryDirectory(prefix="vf-dist-") as directory:
        root = Path(directory)
        outputs = []
        for label in ("one", "two"):
            folder = root / label
            command = [sys.executable, "-B", ROOT / "tools/package.py", build, folder]
            subprocess.run(command, check=True, capture_output=True)
            data = {n.name: n.read_bytes() for n in folder.iterdir()}
            assert subprocess.run(command, capture_output=True).returncode != 0
            assert data == {n.name: n.read_bytes() for n in folder.iterdir()}
            outputs.append(data)
        assert outputs[0] == outputs[1]
        records = outputs[0]["SHA256SUMS.txt"].decode().splitlines()
        assert len(records) == 1 + sum((build / ("ViceFramework." + ext)).exists() for ext in ["dll", "asi"])
        source_hashes = set()
        source_names = (ROOT / "tools/source-files.txt").read_text(encoding="utf-8").splitlines()
        for record in records:
            checksum, archive = record.split("  ")
            assert archive.startswith(f"ViceFramework-{version}-")
            assert checksum == hashlib.sha256(outputs[0][archive]).hexdigest()
            with zipfile.ZipFile(root / "one" / archive) as package:
                assert not package.testzip()
                files = package.namelist()
                assert all(not x.startswith("/") and "\\" not in x and ".." not in x.split("/") for x in files)
                assert not any(n.endswith((".zdd", ".ini", ".log", ".pdb", ".rpf")) for n in files)
                assert not any("vise_item_preload" in n for n in files)
                binary = [n for n in files if n.endswith((".exe", ".dll", ".asi"))]
                assert len(binary) == 1
                entry = binary[0]
                exports = interfaces(package.read(entry))
                if "CreatorKit" in archive:
                    assert entry == "ViceFramework.exe" and not exports
                    for path in ("docs/layering.md", "include/viceframework_wardrobe.h", "include/viceframework_fit.hpp", "tests/fit_test.cpp"):
                        assert package.read(path) == (ROOT / path).read_bytes()
                    assert "studio/index.html" in files and "schema/wardrobe.v1.schema.json" in files
                    for asset in (ROOT / "studio").iterdir():
                        if asset.suffix in {".js", ".css", ".html"}:
                            assert package.read("studio/" + asset.name) == asset.read_bytes()
                    assert not any(n.startswith(("mods/", "plugins/")) for n in files)
                    assert {n for n in files if n.endswith("wardrobe.json")} == {
                        n for n in source_names if n.startswith("examples/") and n.endswith("/wardrobe.json")
                    }
                else:
                    layer_api = {"vf_layer_lookup_v1", "vf_layer_plan_v1", "vf_wardrobe_status_v1"}
                    if "Standalone" in archive:
                        assert entry == "mods/ViceFramework.dll" and exports == layer_api | {"bbc_mod_init"}
                    else:
                        assert entry == "plugins/ViceFramework.asi"
                        assert exports == layer_api | {"vise_plugin_init", "vise_plugin_shutdown"}
                    assert "plugins/ViceFramework/packs/" in files
                    assert not any(n.endswith("wardrobe.json") for n in files)
                prefix = "" if "CreatorKit" in archive else "plugins/ViceFramework/"
                instructions = "README.txt" if prefix else "START HERE.txt"
                note = package.read(prefix + instructions)
                assert b"MPL 2.0" in note and b"ViceFramework-source.zip" in note
                for path in ("CHANGELOG.md", "LICENSE", "NOTICES.md"):
                    assert package.read(prefix + path) == (ROOT / path).read_bytes()
                source = package.read(prefix + "ViceFramework-source.zip")
                source_hashes.add(hashlib.sha256(source).digest())
                with zipfile.ZipFile(io.BytesIO(source)) as inner:
                    assert not inner.testzip()
                    assert inner.namelist() == source_names
                    for name in inner.namelist():
                        assert not name.startswith((".git/", "build/", "out/", "dist/"))
                        assert not name.endswith((".dll", ".exe", ".asi", ".zdd", ".log", ".pdb", ".rpf", ".zip"))
                        assert inner.read(name) == (ROOT / name).read_bytes(), name
                for vendor in ("yyjson", "vise"):
                    suffix = "vendor/" + vendor + "/LICENSE"
                    names = [name for name in files if name.endswith(suffix)]
                    assert len(names) == 1 and package.read(names[0]) == (ROOT / suffix).read_bytes()
        assert len(source_hashes) == 1
    print("ZIP checksums, matching MPL source, dependency licenses and Windows interfaces passed.")


if __name__ == "__main__":
    main()
