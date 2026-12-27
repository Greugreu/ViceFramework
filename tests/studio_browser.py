# SPDX-License-Identifier: MPL-2.0
"""Optional offline browser tests. Requires Python Playwright and a browser."""
import argparse
import io
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile

from playwright.sync_api import expect, sync_playwright


ROOT = Path(__file__).resolve().parents[1]
STEM = "vf_example_original_flight"
PREFIX = "plugins/ViceFramework/packs/example.original/"


def model(index, internal_id=0x3AFBBB5A):
    # Synthetic sections are suitable only for file checks. Leave no test ZIP behind.
    header = struct.pack("<4sIIII", b"RSC8", 0x1FB1, 139, 17, internal_id)
    return header + bytes(139) + bytes([index])


def exercise(page, kit, work, cli=None):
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

    def check_widths(*regions):
        for width in (320, 390, 768, 1280):
            page.set_viewport_size({"width": width, "height": 720})
            overflowing = page.evaluate("""regions => regions.filter(selector => {
                const e = document.querySelector(selector);
                return e.scrollWidth > e.clientWidth;
            })""", ["body", "header", *regions])
            assert not overflowing, (width, overflowing)

    expect(field("#layer")).to_have_value("auto")
    expect(field("#layerName")).to_contain_text("Bottom")
    expect(field("#items .layerTag")).to_have_text("Bottom")
    field("#layer").select_option("under_bottom")
    expect(field("#buildZip")).to_be_disabled()
    expect(field("#template")).to_have_value("DF709AA2")
    expect(field("#matchLayer")).to_contain_text("Bikini Bottoms")
    expect(field("#items .layerTag")).to_have_text("Check layer")
    check_widths(".placement", "#matchLayer")
    page.set_viewport_size({"width": 1280, "height": 900})
    field("#matchLayer").click()
    expect(field("#template")).to_have_value("6C1C0671")
    expect(field("#items .layerTag")).to_have_text("Inner bottom")
    expect(field("#sku")).to_have_text("F0BBEACE")
    assert json.loads(download("#download", "wardrobe.json"))["items"][0]["layer"] == "under_bottom"
    field("#layer").select_option("auto")
    assert "layer" not in json.loads(download("#download", "wardrobe.json"))["items"][0]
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

    field("#layer").select_option("outerwear")
    field("#price").fill("555")
    field("#duplicate").click()
    field("#finish").fill("Ocean")
    field("#material").fill("51D612F9")
    field("#buildZip").click()
    expect(field("#dependencies")).to_contain_text("51D612F9")
    expect(field("#adapterNote")).to_contain_text("Version 0.2.0")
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
        assert first["layer"] == second["layer"] == "outerwear"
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
    check_widths("#builder", ".buildBody", ".buildFoot", "#levels")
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

    # Native providers keep their existing product IDs. The browser packages
    # only a manifest, never the external plugin or a previously chosen model.
    load("original")
    field("#actor").select_option("lucia")
    field("#preset").select_option(label="De’Luge Swimwear / Crop Tops")
    field("#type").select_option("provider")
    expect(field("#module")).to_be_visible()
    expect(field("#kit")).to_be_visible()
    expect(field("#model")).to_be_hidden()
    expect(field("#modmee")).to_be_hidden()
    expect(field("#buildZip")).to_be_disabled()
    field("#module").fill("atelier.asi")
    field("#kit").fill("bb11cc22")
    expect(field("#download")).to_be_disabled()
    field("#module").fill("atelier")
    field("#kit").fill("2EE664F4")
    expect(field("#buildZip")).to_be_disabled()  # collides with the stock template
    field("#kit").fill("bb11cc22")
    expect(field("#sku")).to_have_text("BB11CC22")
    expect(field("#previewType")).to_have_text("Native provider")
    # The ticket tear marks intentionally extend six pixels beyond the edges.
    check_widths(".edit", "#providerLabel", "#kitLabel", ".result", "#ticket .tags", "#ticket .serial")
    exported = download("#download", "wardrobe.json")
    item = json.loads(exported)["items"][0]
    assert item["source"] == {"type": "provider", "module": "atelier", "kit": "BB11CC22"}
    assert item["actor"] == "lucia" and item["template"] == "2EE664F4"
    assert item["shop"] == {"supplier": "0059FB7F", "rack": "6B1C6491", "anchor": "2EE664F4"}
    field("#buildZip").click()
    expect(field("#upload")).to_be_hidden()
    expect(field("#dependencies")).to_contain_text("atelier.asi")
    expect(field("#dependencies")).to_contain_text("BB11CC22")
    check_widths("#builder", ".buildBody", ".buildFoot", "#requires")
    expect(field("#adapterNote")).to_contain_text("VISE adapter")
    expect(field("#adapterNote")).to_contain_text("native provider")
    with zipfile.ZipFile(io.BytesIO(download("#saveZip", "example.original.zip"))) as archive:
        assert archive.testzip() is None
        assert archive.namelist() == [PREFIX + "wardrobe.json"]
        assert archive.read(PREFIX + "wardrobe.json") == exported
    saved = work / "wardrobe.json"
    saved.write_bytes(exported)
    load("resident")
    choose("#load", saved)
    expect(field("#type")).to_have_value("provider")
    expect(field("#module")).to_have_value("atelier")
    expect(field("#kit")).to_have_value("BB11CC22")
    expect(field("#sku")).to_have_text("BB11CC22")
    assert download("#download", "wardrobe.json") == exported
    field("#duplicate").click()
    expect(field("#buildZip")).to_be_disabled()
    field("#kit").fill("BB11CC23")
    expect(field("#buildZip")).to_be_enabled()
    field("#type").select_option("modmee")
    field("#entry").fill("harbor-cafef00d")
    field("#buildZip").click()
    expect(field("#adapterNote")).to_contain_text("Modmee")
    expect(field("#adapterNote")).to_contain_text("native provider")
    expect(field("#dependencies")).to_contain_text("atelier.asi")
    expect(field("#dependencies")).to_contain_text("harbor-cafef00d")
    with zipfile.ZipFile(io.BytesIO(download("#saveZip", "example.original.zip"))) as archive:
        first, second = json.loads(archive.read(PREFIX + "wardrobe.json"))["items"]
        assert first == item
        assert second["source"] == {"type": "modmee", "entry": "harbor-cafef00d", "appearance": "plain"}
    # A pack describes alternatives as individual items. Editing one layer
    # must leave all other roles, fittings and product IDs alone.
    outfit = load("layers")
    tags = ["Inner top", "Top", "Inner bottom", "Bottom"]
    products = ["1C939CE9", "42FE4350", "F5F5EF4F", "494ADBFD"]
    expect(field("#items .layerTag")).to_have_text(tags)
    field("#showOutfit").click()
    option = lambda i: field(f'#tryPieces [data-item="{i}"]')
    chosen = field('#tryPieces [aria-pressed="true"]')
    expect(chosen).to_have_count(0)
    for i in [3, 0, 1, 2]:
        option(i).click()
        expect(option(i)).to_be_focused()
        expect(option(i)).to_have_attribute("aria-pressed", "true")
    expect(field("#planTitle")).to_contain_text("4 pieces")
    option(0).press("Space")
    expect(option(0)).to_have_attribute("aria-pressed", "false")
    expect(chosen).to_have_count(3)
    expect(option(1)).to_have_attribute("aria-pressed", "true")
    option(0).press("Enter")
    check_widths(".tabs", "#outfit", "#tryPieces")
    page.set_viewport_size({"width": 1280, "height": 900})
    assert json.loads(download("#download", "wardrobe.json")) == outfit
    expect(field("#coverage")).to_be_disabled()
    field("#items button").nth(1).click()
    expect(field("#coverage")).to_be_enabled()
    field("#coverage").select_option("preserve_torso")
    expect(field("#coverageHint")).to_contain_text("visible")
    expect(field("#sku")).to_have_text(products[1])
    sheer = json.loads(json.dumps(outfit))
    sheer["items"][1]["coverage"] = "preserve_torso"
    assert json.loads(download("#download", "wardrobe.json")) == sheer
    field("#items button").nth(3).click()
    expect(field("#coverage")).to_be_disabled()
    field("#items button").nth(1).click()
    expect(field("#coverage")).to_have_value("preserve_torso")
    field("#type").select_option("kit")
    field("#kit").fill("33333333")
    expect(field("#coverage")).to_have_attribute("aria-invalid", "true")
    expect(field("#buildZip")).to_be_disabled()
    field("#coverage").select_option("template")
    expect(field("#coverage")).to_be_disabled()
    expect(field("#buildZip")).to_be_enabled()
    field("#type").select_option("model")
    expect(field("#coverage")).to_be_enabled()
    assert json.loads(download("#download", "wardrobe.json")) == outfit
    for index, item in enumerate(outfit["items"]):
        field("#items button").nth(index).click()
        expect(field("#layer")).to_have_value(item["layer"])
        expect(field("#sku")).to_have_text(products[index])
    field("#duplicate").click()
    expect(field("#items .layerTag")).to_have_text(tags + ["Bottom"])
    field("#layer").select_option("one_piece")
    expect(field("#items .layerTag")).to_have_text(tags + ["Check layer"])
    field("#items button").nth(1).click()
    expect(field("#layer")).to_have_value("top")
    expect(field("#buildZip")).to_be_disabled()
    field("#items button").nth(4).click()
    field("#matchLayer").click()
    expect(field("#items .layerTag")).to_have_text(tags + ["One-piece"])
    expect(chosen).to_have_count(4)
    option(4).click()
    expect(chosen).to_have_count(3)
    expect(field("#planResult")).to_contain_text("replaces")
    for i in [0, 2, 4]:
        expect(option(i)).to_have_attribute("aria-pressed", "true")
    expect(field("#download")).to_be_enabled()
    check_widths(".edit", ".placement", "#items", "#layer")
    field("#remove").click()
    field('#question button[value="ok"]').click()
    expect(field("#items .layerTag")).to_have_text(tags)
    expect(chosen).to_have_count(2)
    field("#clearOutfit").click()
    expect(chosen).to_have_count(0)
    field("#showFiles").click()
    expect(field("#outfit")).to_be_hidden()
    assert json.loads(download("#download", "wardrobe.json")) == outfit

    malformed = work / "bad-layer.json"
    # A single physical slot takes the latest piece. A possible group
    # conflict must be visible without silently rewriting the manifest.
    probe = json.loads(json.dumps(outfit))
    for entry, key in zip(probe["items"], ("03473C39", "0FC8E536", "2847A5FB", "1E38A1BE")):
        entry["template"] = entry["shop"]["anchor"] = key
    probe_file = malformed.with_name("pair-check.json")
    probe_file.write_text(json.dumps(probe), encoding="utf-8")
    choose("#load", probe_file)
    expect(field("#template")).to_have_value("03473C39")
    field("#showOutfit").click()
    option(1).click()
    option(0).click()
    expect(chosen).to_have_count(1)
    expect(field("#planResult")).to_contain_text("same physical slot")
    option(1).click()
    expect(chosen).to_have_count(1)
    expect(option(1)).to_have_attribute("aria-pressed", "true")
    option(3).click()
    option(2).click()
    expect(chosen).to_have_count(3)
    expect(field("#planResult")).to_contain_text("share a group")
    check_widths("#outfit", "#tryPieces", "#planResult")
    assert json.loads(download("#download", "wardrobe.json")) == probe
    option(3).click()
    expect(field("#planResult")).not_to_contain_text("share a group")
    load("layers")
    expect(field("#template")).to_have_value("2F87AADA")
    field("#showFiles").click()

    changed = json.loads(json.dumps(outfit))
    changed["items"][0]["layer"] = "top"
    malformed.write_text(json.dumps(changed), encoding="utf-8")
    choose("#load", malformed)
    expect(field("#toast")).to_contain_text("Inner top")
    assert json.loads(download("#download", "wardrobe.json")) == outfit
    field("#buildZip").click()
    expect(field("#adapterNote")).to_contain_text("layer")
    expect(field("#levels .level")).to_have_count(12)
    levels = {"cove": 0x1C52C4C0, "jetty": 0xB4F41FED, "reef": 0x1AC5F6A7, "tide": 0x17694C23}
    selected = []
    for key, internal_id in levels.items():
        for suffix in ("", "+hi", "+lo"):
            f = models / ("vf_example_layers_" + key + suffix + ".zdd")
            f.write_bytes(model(len(selected), internal_id))
            selected.append(f)
    choose("#pickModels", list(reversed(selected)))
    expect(field("#levels .checked")).to_have_count(12)
    prefix = "plugins/ViceFramework/packs/example.layers/"
    with zipfile.ZipFile(io.BytesIO(download("#saveZip", "example.layers.zip"))) as archive:
        assert archive.testzip() is None
        assert archive.namelist() == [prefix + "wardrobe.json"] + [prefix + "models/" + f.name for f in selected]
        assert json.loads(archive.read(prefix + "wardrobe.json")) == outfit
        for f in selected:
            assert archive.read(prefix + "models/" + f.name) == f.read_bytes()
        if cli:
            archive.extractall(work / "install")
            folder = work / "install" / prefix
            result = subprocess.run([cli, "inspect", folder], capture_output=True, check=True, timeout=15)
            lines = result.stdout.decode("utf-8").splitlines()
            for item, sku in zip(outfit["items"], products):
                assert any(f"[{sku}]" in line and line.endswith(" / layer " + item["layer"]) for line in lines), lines
            assert "4 product(s), 0 error(s)" in lines[-1]
            # Headless pack and Studio must agree on every file.
            packed = work / "from-cli.zip"
            subprocess.run([cli, "pack", folder, packed], check=True, capture_output=True, timeout=15)
            with zipfile.ZipFile(packed) as cli_pack:
                assert sorted(cli_pack.namelist()) == sorted(archive.namelist())
                assert all(cli_pack.read(name) == archive.read(name) for name in archive.namelist())
    page.keyboard.press("Escape")
    field("#items button").nth(1).click()
    field("#coverage").select_option("preserve_torso")
    field("#buildZip").click()
    expect(field("#adapterNote")).to_contain_text("0.4.0")
    with zipfile.ZipFile(io.BytesIO(download("#saveZip", "example.layers.zip"))) as archive:
        assert json.loads(archive.read(prefix + "wardrobe.json")) == sheer
    assert not errors, errors


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit", type=Path, default=ROOT, help="Checkout or extracted Creator Kit")
    parser.add_argument("--channel", help="Installed Chromium browser channel, e.g. msedge")
    parser.add_argument("--cli", type=Path, help="Also inspect and repack the Studio ZIP with this local executable")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="vf-browser-") as directory, sync_playwright() as pw:
        browser = pw.chromium.launch(channel=args.channel)
        try:
            exercise(browser.new_page(offline=True), args.kit.resolve(), Path(directory), args.cli.resolve() if args.cli else None)
        finally:
            browser.close()
    print("Offline Pack Studio checks, retries, downloads and ZIP contents passed.")
