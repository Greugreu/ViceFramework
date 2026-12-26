# SPDX-License-Identifier: MPL-2.0
"""Optional offline browser tests. Requires Python Playwright and a browser."""
import argparse
import io
import json
from pathlib import Path
import struct
import tempfile
import zipfile

from playwright.sync_api import expect, sync_playwright


ROOT = Path(__file__).resolve().parents[1]
STEM = "vf_example_original_flight"
PREFIX = "plugins/ViceFramework/packs/example.original/"


def model(index):
    # Synthetic sections are suitable only for file checks. Leave no test ZIP behind.
    header = struct.pack("<4sIIII", b"RSC8", 0x1FB1, 139, 17, 0x3AFBBB5A)
    return header + bytes(139) + bytes([index])


def exercise(page, kit, work):
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.on("request", lambda r: errors.append(r.url) if r.url.startswith(("http:", "https:")) else None)
    page.goto((kit / "studio/index.html").as_uri())
    page.set_default_timeout(5000)
    field = page.locator
    expect(field("#sku")).to_have_text("F0BBEACE")

    def choose(button, files):
        with page.expect_file_chooser() as picker:
            field(button).click()
        picker.value.set_files(files)

    def download(button, name):
        with page.expect_download() as save:
            field(button).click()
        assert save.value.suggested_filename == name
        return save.value.path().read_bytes()

    def load(name):
        manifest = kit / "examples" / ("example." + name) / "wardrobe.json"
        choose("#load", manifest)
        expect(field("#namespace")).to_have_value("example." + name)
        return json.loads(manifest.read_bytes())

    original = load("original")
    expect(field("#sku")).to_have_text("35F24BF1")
    assert json.loads(download("#download", "wardrobe.json")) == original
    field("#checkModels").click()
    expect(field("#saveZip")).to_be_disabled()
    expect(field("#levels")).to_contain_text("3AFBBB5A")
    expect(field("#levels")).to_contain_text("Flight Jacket")
    expect(field("#buildState")).to_contain_text("3 files missing")

    models = work / "models"
    models.mkdir()
    files = [models / (STEM + suffix + ".zdd") for suffix in ("", "+hi", "+lo")]
    for index, file in enumerate(files):
        file.write_bytes(model(index))
    (models / "unrelated.zdd").write_bytes(b"private")
    (models / "backup").mkdir()
    (models / "backup" / files[0].name).write_bytes(b"obsolete")
    bad = work / files[0].name
    bad.write_bytes(model(0).replace(struct.pack("<I", 0x3AFBBB5A), b"oops"))

    choose("#pickModels", [bad, files[1]])
    expect(field("#levels .failed")).to_contain_text("Missing internal ID")
    expect(field("#saveZip")).to_be_disabled()
    choose("#pickModels", [files[0], files[2]])
    expect(field("#saveZip")).to_be_enabled()
    field("#clearModels").click()
    expect(field("#saveZip")).to_be_disabled()
    if field("#pickFolder").is_visible():
        choose("#pickFolder", models)
        expect(field("#selectionNote")).to_contain_text("Skipped 2")
    else:
        choose("#pickModels", files)
    expect(field("#saveZip")).to_be_enabled()
    page.keyboard.press("Escape")
    expect(field("#builder")).to_be_hidden()
    expect(field("#status")).to_contain_text("All 3 model files checked")

    field("#price").fill("555")
    field("#duplicate").click()
    field("#finish").fill("Ocean")
    field("#material").fill("51D612F9")
    field("#buildZip").click()
    expect(field("#dependencies")).to_contain_text("51D612F9")
    field("#levels summary").click()
    expect(field("#levels")).to_contain_text("Ocean")
    expect(field("#levels .checked")).to_have_count(3)
    data = download("#saveZip", "example.original.zip")
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        assert archive.testzip() is None
        assert archive.namelist() == [PREFIX + "wardrobe.json"] + [PREFIX + "models/" + f.name for f in files]
        for file in files:
            assert archive.read(PREFIX + "models/" + file.name) == file.read_bytes()
        manifest = json.loads(archive.read(PREFIX + "wardrobe.json"))
        first, second = manifest["items"]
        assert first["price"] == 555 and first["id"] != second["id"]
        assert second["finish"] == "Ocean" and second["source"]["material"] == "51D612F9"
    field("#buildZip").click()
    assert download("#saveZip", "example.original.zip") == data

    # Opening another manifest with the same namespace must forget the files.
    load("original")
    expect(field("#items button")).to_have_count(1)
    field("#buildZip").click()
    expect(field("#saveZip")).to_be_disabled()
    dropped = page.evaluate_handle("""files => {
        const dt = new DataTransfer();
        for (const [name,bytes] of files)
            dt.items.add(new File([new Uint8Array(bytes)], name));
        return dt;
    }""", [[f.name, list(f.read_bytes())] for f in files])
    field("#drop").dispatch_event("drop", {"dataTransfer": dropped})
    expect(field("#saveZip")).to_be_enabled()
    field("#back").click()
    field("#new").click()
    field("#buildZip").click()
    expect(field("#levels .level:visible")).to_have_count(6)
    field("#showRemaining").click()
    expect(field("#levels .level:visible")).to_have_count(3)
    expect(field("#levels .checked:visible")).to_have_count(0)
    field("#showRemaining").click()
    expect(field("#levels .level:visible")).to_have_count(6)
    field("#back").click()
    field("#remove").click()
    field('#question button[value="ok"]').click()
    expect(field("#items button")).to_have_count(1)
    field("#stem").fill("changed")
    field("#buildZip").click()
    expect(field("#saveZip")).to_be_disabled()
    expect(field("#levels")).to_contain_text("vf_example_original_changed+hi.zdd")
    for width in (320, 390, 768, 1280):
        page.set_viewport_size({"width": width, "height": 720})
        assert page.evaluate("""() => ['body','header','#builder','.buildBody','.buildFoot','#levels']
            .every(s => {const e=document.querySelector(s); return e.scrollWidth <= e.clientWidth;})""")
    field("#back").click()
    field("#mode").select_option("per")
    field("#addFit").click()
    page.get_by_label("Fit ID 2").fill("44E21C90")
    page.get_by_label("Model key 2").fill("other")
    for control in ("#download", "#checkModels", "#buildZip"):
        expect(field(control)).to_be_disabled()
    page.get_by_label("Fit ID 2").fill("44E21C91")
    field("#buildZip").click()
    expect(field("#levels .level")).to_have_count(6)
    expect(field("#levels")).to_contain_text("Fit 44E21C91")
    field("#back").click()
    download("#download", "wardrobe.json")

    for name in ("imports", "resident", "finishes"):
        ref = load(name)
        field("#buildZip").click()
        expect(field("#upload")).to_be_hidden()
        expect(field("#requires")).to_be_visible()
        if name == "imports":
            expect(field("#adapterNote")).to_contain_text("VISE")
            expect(field("#dependencies")).to_contain_text("harbor-cafef00d")
        data = download("#saveZip", ref["namespace"] + ".zip")
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            path = "plugins/ViceFramework/packs/" + ref["namespace"] + "/wardrobe.json"
            assert archive.namelist() == [path]
            assert json.loads(archive.read(path)) == ref
    assert not errors, errors


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit", type=Path, default=ROOT, help="Checkout or extracted Creator Kit")
    parser.add_argument("--channel", help="Installed Chromium browser channel, e.g. msedge")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="vf-browser-") as directory, sync_playwright() as pw:
        browser = pw.chromium.launch(channel=args.channel)
        try:
            exercise(browser.new_page(offline=True), args.kit.resolve(), Path(directory))
        finally:
            browser.close()
    print("Offline Pack Studio checks, retries, downloads and ZIP contents passed.")
