#!/usr/bin/env python3
"""Assemble The Dock's live firmware set for GitHub Pages from CI single BINs.

The Pages workflow (.github/workflows/pages.yml) downloads the `single-*`
artifacts of a green master Build run into one folder and runs:

    python3 tools/build_flash_site.py --bins <dir> --site _site --sha <sha>

It copies each known merged image into <site>/flash/bin/latest/, then writes:

  * <site>/flash/firmware.json        what The Dock reads at load (targets,
                                      offsets, SHA-256, size, commit, date)
  * <site>/flash/manifest-<key>.json  one ESP Web Tools manifest per board
  * <site>/flash/bin/latest/SHA256SUMS.txt
  * <site>/manifest.json              install.html's Cardputer button, re-pointed
                                      at the fresh image

Nothing here is committed: binaries live only in the Pages deployment, built
from the commit named in firmware.json. Standard library only.

Self-test (no CI needed):  python3 tools/build_flash_site.py --selftest
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import re
import shutil
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

# key -> how to recognise the CI file, and how The Dock should flash it.
# Flash geometry is the bench-proven set from docs/flash/index.html; keep it in
# step with that page. `verified` = bench-verified (README / hw-result notes).
TARGETS = {
    "s3": dict(
        pattern=r"poseidon-cardputer-[0-9a-f]{7}-merged-0x0\.bin",
        name="S3 Cardputer", board="M5Stack Cardputer-Adv", chip="ESP32-S3",
        flashSize="8MB", flashMode="keep", flashFreq="keep", baud=None, verified=True,
    ),
    "c5": dict(
        pattern=r"poseidon-trident-c5-[0-9a-f]{7}-merged-0x0\.bin",
        name="C5 Trident", board="TRIDENT node (ESP32-C5-DevKitC-1)", chip="ESP32-C5",
        flashSize="4MB", flashMode="dio", flashFreq="80m", baud="115200", verified=True,
    ),
    "gz28": dict(
        pattern=r"poseidon-godzilla-es3c28p-[0-9a-f]{7}-merged-0x0\.bin",
        name="Godzilla ES3C28P", board="GODZILLA node, 2.8\" ES3C28P", chip="ESP32-S3",
        flashSize="16MB", flashMode="keep", flashFreq="keep", baud=None, verified=True,
    ),
    "gz185": dict(
        pattern=r"poseidon-godzilla-[0-9a-f]{7}-merged-0x0\.bin",
        name="Godzilla 1.85B", board="GODZILLA node, Waveshare ESP32-S3-Touch-LCD-1.85B",
        chip="ESP32-S3",
        flashSize="16MB", flashMode="keep", flashFreq="keep", baud=None, verified=False,
    ),
    "gz206": dict(
        pattern=r"poseidon-godzilla-amoled206-[0-9a-f]{7}-merged-0x0\.bin",
        name="Godzilla AMOLED 2.06", board="GODZILLA node, AMOLED 2.06\"", chip="ESP32-S3",
        flashSize="16MB", flashMode="keep", flashFreq="keep", baud=None, verified=False,
    ),
}
# Download-only extras (not flashed at 0x0 by The Dock).
EXTRAS = {
    "s3-launcher": dict(
        pattern=r"poseidon-cardputer-launcher-[0-9a-f]{7}-app-0x170000\.bin",
        name="S3 Cardputer, Launcher app",
        note="App-only image for bmorcelli's Launcher (install from SD or its WebUI). "
             "Not for flashing at 0x0.",
    ),
}


def firmware_version():
    m = re.search(r"POSEIDON_VERSION=\D*([0-9]+(?:\.[0-9]+)+)",
                  (ROOT / "platformio.ini").read_text(encoding="utf-8"))
    return m.group(1) if m else "unknown"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def find(bins, pattern):
    hits = sorted(p for p in bins.rglob("*.bin") if re.fullmatch(pattern, p.name))
    if len(hits) > 1:
        sys.exit(f"ambiguous: {len(hits)} files match {pattern}: {[h.name for h in hits]}")
    return hits[0] if hits else None


def build(bins, site, sha, version, built_at, require_all=True):
    flash = site / "flash"
    out = flash / "bin" / "latest"
    out.mkdir(parents=True, exist_ok=True)
    doc = {"version": version, "commit": sha, "built": built_at,
           "source": f"https://github.com/wilcox101-maker/poseidon_adv/commit/{sha}",
           "targets": {}, "extras": {}}
    sums, missing = [], []

    def place(key, src):
        dst = out / f"poseidon-{key}-{sha[:7]}.bin"
        shutil.copyfile(src, dst)
        digest = sha256(dst)
        sums.append(f"{digest}  {dst.name}")
        return dst, digest

    for key, t in TARGETS.items():
        src = find(bins, t["pattern"])
        if not src:
            missing.append(key)
            continue
        dst, digest = place(key, src)
        url = f"bin/latest/{dst.name}"
        doc["targets"][key] = {
            "name": t["name"], "board": t["board"], "chip": t["chip"],
            "flashSize": t["flashSize"], "flashMode": t["flashMode"],
            "flashFreq": t["flashFreq"], "baud": t["baud"], "verified": t["verified"],
            "parts": [{"url": url, "offset": 0, "sha256": digest, "size": dst.stat().st_size,
                       "source": src.name}],
        }
        # ESP Web Tools manifest (paths are relative to the manifest file).
        manifest = {"name": f"POSEIDON {t['name']}", "version": f"{version}+{sha[:7]}",
                    "new_install_prompt_erase": True,
                    "builds": [{"chipFamily": t["chip"],
                                "parts": [{"path": url, "offset": 0}]}]}
        (flash / f"manifest-{key}.json").write_text(json.dumps(manifest, indent=2) + "\n")
        if key == "s3":
            # install.html's esp-web-tools button reads <site>/manifest.json.
            root_manifest = dict(manifest, name="POSEIDON")
            root_manifest["builds"] = [{"chipFamily": "ESP32-S3",
                                        "parts": [{"path": f"flash/{url}", "offset": 0}]}]
            (site / "manifest.json").write_text(json.dumps(root_manifest, indent=2) + "\n")

    for key, e in EXTRAS.items():
        src = find(bins, e["pattern"])
        if not src:
            missing.append(key)
            continue
        dst, digest = place(key, src)
        doc["extras"][key] = {"name": e["name"], "note": e["note"],
                              "url": f"bin/latest/{dst.name}", "sha256": digest,
                              "size": dst.stat().st_size, "source": src.name}

    if missing and require_all:
        sys.exit(f"missing CI images for: {', '.join(missing)} (looked in {bins})")
    (out / "SHA256SUMS.txt").write_text("\n".join(sums) + "\n")
    (flash / "firmware.json").write_text(json.dumps(doc, indent=2) + "\n")
    return doc, missing


def selftest():
    with tempfile.TemporaryDirectory() as td:
        td = pathlib.Path(td)
        bins, site = td / "bins", td / "site"
        names = ["poseidon-cardputer-abc1234-merged-0x0.bin",
                 "poseidon-cardputer-launcher-abc1234-app-0x170000.bin",
                 "poseidon-trident-c5-abc1234-merged-0x0.bin",
                 "poseidon-trident-c5-nodehost-webui-abc1234-merged-0x0.bin",  # bench: ignored
                 "poseidon-godzilla-abc1234-merged-0x0.bin",
                 "poseidon-godzilla-es3c28p-abc1234-merged-0x0.bin",
                 "poseidon-godzilla-amoled206-abc1234-merged-0x0.bin",
                 "poseidon-godzilla-es3c28p-launcher-abc1234-launcher-app.bin"]  # ignored
        for i, n in enumerate(names):
            d = bins / f"single-{i}"
            d.mkdir(parents=True)
            (d / n).write_bytes(bytes([i]) * (100 + i))
        doc, missing = build(bins, site, "abc1234" + "0" * 33, "9.9.9", "2026-01-01T00:00:00Z")
        assert not missing, missing
        assert set(doc["targets"]) == set(TARGETS), doc["targets"].keys()
        assert doc["targets"]["gz185"]["parts"][0]["source"] == names[4]
        assert doc["targets"]["c5"]["parts"][0]["source"] == names[2]
        p = doc["targets"]["gz28"]["parts"][0]
        assert p["sha256"] == hashlib.sha256(bytes([5]) * 105).hexdigest()
        assert (site / "flash" / p["url"]).is_file()
        assert (site / "flash" / "manifest-c5.json").is_file()
        m = json.loads((site / "manifest.json").read_text())
        assert (site / m["builds"][0]["parts"][0]["path"]).is_file()
        assert len((site / "flash/bin/latest/SHA256SUMS.txt").read_text().split("\n")) == 7
    print("build_flash_site selftest OK")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bins", type=pathlib.Path, help="folder holding the CI single-* artifacts")
    ap.add_argument("--site", type=pathlib.Path, help="site root (a copy of docs/)")
    ap.add_argument("--sha", help="full commit SHA the BINs were built from")
    ap.add_argument("--allow-missing", action="store_true", help="publish what is there")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if not (a.bins and a.site and a.sha):
        ap.error("--bins, --site and --sha are required")
    built = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    doc, missing = build(a.bins, a.site, a.sha, firmware_version(), built,
                         require_all=not a.allow_missing)
    for k, t in doc["targets"].items():
        p = t["parts"][0]
        print(f"{k:6} {p['sha256'][:16]}  {p['size']:>9}  {p['source']}")
    if missing:
        print("missing:", ", ".join(missing))


if __name__ == "__main__":
    main()
