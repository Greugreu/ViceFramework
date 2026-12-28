# SPDX-License-Identifier: MPL-2.0
"""Assemble self-contained Windows ZIPs from a tested build. No network or game access."""
import argparse
import hashlib
import io
from pathlib import Path
import re
import struct
import zipfile


ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(
    r"project\(ViceFramework VERSION ([0-9.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
).group(1)
PREFIX = f"ViceFramework-{VERSION}-"
EDITOR = ("index.html", "style.css", "app.js", "format.js", "racks.js", "archive.js", "builder.js")
SAMPLES = ("example.finishes", "example.imports", "example.layers", "example.original", "example.resident", "example.tailor")
GUIDES = ("layering.md", "pack-format.md", "compatibility.md", "testing.md", "assets/studio.png", "assets/build.png", "assets/kofi.svg")
PLUGINS = "plugins/ViceFramework/"
SOURCE_NAME = "ViceFramework-source.zip"
SOURCE_LIST = "tools/source-files.txt"


def checked_file(path):
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"Missing ordinary file: {path.name}")
    return path.read_bytes()


def binary(path, exports=()):
    data = checked_file(path)
    if data[:2] != b"MZ" or len(data) < 256:
        raise ValueError(f"Invalid PE file: {path.name}")
    base = struct.unpack_from("<I", data, 60)[0]
    if data[base:base + 6] != b"PE\0\0\x64\x86" or data[base + 24:base + 26] != b"\x0b\x02":
        raise ValueError(f"Expected a Windows x64 build: {path.name}")
    flags = struct.unpack_from("<H", data, base + 22)[0]
    if bool(flags & 0x2000) != bool(exports):
        raise ValueError(f"Unexpected DLL flag: {path.name}")
    for export in exports:
        if export.encode("ascii") + b"\0" not in data:
            raise ValueError(f"Missing {export} in {path.name}")
    return data


def project_source():
    """Only distribute files selected for this project, even in a local working tree."""
    names = checked_file(ROOT / SOURCE_LIST).decode("utf-8").splitlines()
    if names != sorted(set(names)) or SOURCE_LIST not in names or "LICENSE" not in names:
        raise ValueError(f"Check the source manifest in {SOURCE_LIST}")
    files = {}
    for name in names:
        parts = name.split("/")
        if not re.fullmatch(r"[a-zA-Z0-9._/-]+", name) or any(p in {"", ".", "..", ".git"} for p in parts):
            raise ValueError("Invalid source archive path")
        path = ROOT / name
        if path.resolve(strict=True) != path:
            raise ValueError(f"Redirected source file: {name}")
        files[name] = checked_file(path)
    return files


def notices(files, source, root=""):
    for name in ("CHANGELOG.md", "LICENSE", "NOTICES.md", "vendor/vise/LICENSE", "vendor/yyjson/LICENSE", "vendor/versions.json"):
        files[root + name] = checked_file(ROOT / name)
    files[root + SOURCE_NAME] = source


def creator(build, source):
    files = {}
    notices(files, source)
    for name in ["README.md", "schema/wardrobe.v1.schema.json", "include/viceframework_wardrobe.h", "include/viceframework_fit.hpp", "tests/fit_test.cpp"]:
        files[name] = checked_file(ROOT / name)
    for folder, entries in [("studio", EDITOR), ("docs", GUIDES)]:
        for name in entries:
            files[folder + "/" + name] = checked_file(ROOT / folder / name)
    for sample in SAMPLES:
        name = "examples/" + sample + "/wardrobe.json"
        files[name] = checked_file(ROOT / name)
    files["ViceFramework.exe"] = binary(build / "ViceFramework.exe")
    files["START HERE.txt"] = (
        "ViceFramework " + VERSION + " | Creator Kit\r\n\r\n"
        "See CHANGELOG.md for this update. ViceFramework uses MPL 2.0. See LICENSE and NOTICES.md.\r\n"
        f"The corresponding project source is in {SOURCE_NAME} beside this file.\r\n\r\n"
        "Open studio/index.html in your browser. The editor works offline.\r\n"
        "For a new mesh, open examples/example.original/wardrobe.json in Pack Studio.\r\n"
        "Choose Original model and supply your own rigged base, +hi and +lo ZDDs.\r\n"
        "Choose a clothing layer or leave Automatic selected. See docs/layering.md.\r\n"
        "Open examples/example.layers/wardrobe.json, then choose Outfit to try four pieces.\r\n"
        "Host developers can use include/viceframework_fit.hpp for selection-time fitting.\r\n"
        "Preview choices stay in Studio. Both adapters include live wardrobe layering.\r\n"
        "For compatible sheer models or restyles, choose Preserve torso before exporting.\r\n"
        "Use Build ZIP to check the files, then Download ZIP for an installable pack.\r\n"
        "Use Export JSON to save the manifest on its own.\r\n"
        "See docs/pack-format.md for the model requirements and naming rules.\r\n"
        "For command-line validation and packaging, run ViceFramework.exe --help.\r\n"
        "The examples are manifest templates. No garment models are included.\r\n"
        "Install one game adapter separately when you are ready for a live test.\r\n"
    ).encode()
    return files


def runtime(build, name, source):
    native = name == "Standalone"
    filename, folder, exports = (
        ("ViceFramework.dll", "mods/", ("bbc_mod_init",))
        if native
        else ("ViceFramework.asi", "plugins/", ("vise_plugin_init", "vise_plugin_shutdown"))
    )
    files = {}
    notices(files, source, PLUGINS)
    files[folder + filename] = binary(build / filename, (*exports, "vf_layer_plan_v1", "vf_layer_lookup_v1", "vf_wardrobe_status_v1"))
    files[PLUGINS + "packs/"] = b""
    note = (
        "VODKA loads mods/ViceFramework.dll. Use this build without VISE.\r\n"
        "See mods/ViceFramework.log for startup and item status."
        if native
        else "VISE loads plugins/ViceFramework.asi. Use VISE 1.0.0, 1.1.0 or 1.2.0 with Game UI text enabled.\r\n"
        "See vise.log for [ViceFramework] messages. Modmee links need Modmee as well."
    )
    files[PLUGINS + "README.txt"] = (
        f"ViceFramework {VERSION} | {name} preview | Windows x64, game 1.0.2.1\r\n\r\n"
        f"{note}\r\n\r\n"
        "See CHANGELOG.md for this update. ViceFramework uses MPL 2.0. See LICENSE and NOTICES.md.\r\n"
        f"The corresponding project source is in {SOURCE_NAME} beside this file.\r\n"
        "Extract the source outside the game folder to read the build guide.\r\n\r\n"
        "Use only one adapter. Extract the ZIP at the VODKA root with the game closed.\r\n"
        "Pack layout: plugins/ViceFramework/packs/creator.collection/wardrobe.json\r\n"
        "No packs are installed by this ZIP. Use trusted, game-ready packs only.\r\n"
        "For testing details, see docs/testing.md in the source ZIP. Back up your save and\r\n"
        "vise_item_preload.txt before testing. Do not remove packs while equipped.\r\n"
        "Before a switch, close the game and move the old adapter outside its loader folder.\r\n"
        "Keep packs and the shared preload file in place. See the compatibility guide.\r\n"
        "Live wardrobe layering is built in. Try compatible clothes in the home or trunk wardrobe.\r\n"
        "Character editors are optional. Modmee users can leave dress_gate=1 enabled.\r\n"
        "Changing glasses, masks or hats on the free-roam item wheel keeps compatible layers in place.\r\n"
        "Select a checked piece to remove it. Some cuts share slots or may clip in motion.\r\n"
        "To keep only pack registration, create plugins/ViceFramework/disable-wardrobe.txt and restart.\r\n"
        "The included source ZIP contains docs/compatibility.md and docs/layering.md.\r\n"
    ).encode()
    return files


def zip_bytes(files):
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w", compression=zipfile.ZIP_DEFLATED) as output:
        for name in sorted(files):
            entry = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            entry.create_system = 0
            entry.external_attr = 0x10 if name.endswith("/") else 0x20
            output.writestr(entry, files[name], compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(stream) as check:
        if check.testzip() or check.namelist() != sorted(files) or any(
            check.read(n) != data for n, data in files.items()
        ):
            raise ValueError("Archive verification failed")
    return stream.getvalue()


def archive(path, files):
    data = zip_bytes(files)
    with path.open("xb") as output:
        output.write(data)
    if path.read_bytes() != data:
        raise ValueError(f"Archive write failed: {path.name}")
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="directory containing the Windows Release binaries")
    parser.add_argument("output", type=Path, nargs="?", default=ROOT / "dist", help="new or empty folder")
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists() and (not output.is_dir() or any(output.iterdir())):
        parser.error("Choose a new or empty output folder. Existing packages are never overwritten.")
    source = zip_bytes(project_source())
    bundles = {"CreatorKit": creator(args.build, source)}
    for name, ext in (("Standalone", "dll"), ("VISE", "asi")):
        if (args.build / ("ViceFramework." + ext)).exists():
            bundles[name] = runtime(args.build, name, source)
    output.mkdir(parents=True, exist_ok=True)
    records = []
    for key, files in sorted(bundles.items()):
        path = output / (PREFIX + key + "-win64.zip")
        digest = archive(path, files)
        records.append(f"{digest}  {path.name}\n")
        print(f"{path.name}  {len(files)} entries verified")
    with (output / "SHA256SUMS.txt").open("x", encoding="ascii", newline="\n") as sums:
        sums.writelines(records)


if __name__ == "__main__":
    main()
