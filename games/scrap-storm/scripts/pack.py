#!/usr/bin/env python3
"""组装 Gizlet OS 应用包 dist/<id>-<version>-<target>-<tier>.gzl（schema 1 应用）。"""
import hashlib
import json
import os
import shutil
import sys
import tomllib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
DIST = ROOT / "dist"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def manifest_from_toml(toml: dict, pkg: dict) -> dict:
    manifest = {"schema": 1}
    for key in ("id", "name", "names", "version", "description", "descriptions", "runtime",
                "color", "category", "background", "permissions"):
        if key in toml:
            manifest[key] = toml[key]
    for key in ("target", "tier", "entry"):
        manifest[key] = pkg[key]
    return manifest


def main() -> int:
    toml = tomllib.loads((ROOT / "gizlet.toml").read_text(encoding="utf-8"))
    packages = toml.get("packages", [])
    if len(packages) != 1:
        print("pack.py: expected exactly one [[packages]] entry", file=sys.stderr)
        return 1
    pkg = packages[0]
    if pkg.get("target") != "aarch64-unknown-linux-gnu" or pkg.get("tier") != "lite":
        print("pack.py: only aarch64-unknown-linux-gnu/lite is supported", file=sys.stderr)
        return 1

    binary = BUILD / "aarch64" / "scrap-storm"
    if not binary.is_file():
        print(f"pack.py: missing {binary}; run scripts/build.sh aarch64 first", file=sys.stderr)
        return 1

    stage = BUILD / "stage"
    if stage.exists():
        shutil.rmtree(stage)
    (stage / "bin").mkdir(parents=True)
    (stage / "assets").mkdir(parents=True)
    (stage / "licenses").mkdir(parents=True)

    shutil.copyfile(binary, stage / "bin" / "scrap-storm")
    os.chmod(stage / "bin" / "scrap-storm", 0o755)

    music = ROOT / "assets" / "music.wav"
    if music.is_file():
        shutil.copyfile(music, stage / "assets" / "music.wav")
    for wav in sorted((ROOT / "assets").glob("*.wav")):
        if wav.name != "music.wav":
            shutil.copyfile(wav, stage / "assets" / wav.name)

    icon = toml.get("icon")
    if icon:
        icon_source = ROOT / icon
        if not icon_source.is_file():
            print(f"pack.py: missing icon {icon_source}", file=sys.stderr)
            return 1
        shutil.copyfile(icon_source, stage / "icon.png")

    shutil.copyfile(ROOT / "LICENSE", stage / "licenses/scrap-storm-MIT.txt")
    for name in ("raylib-LICENSE.txt", "device-input-LICENSE.txt"):
        source = ROOT / "packaging" / "licenses" / name
        if source.is_file():
            shutil.copyfile(source, stage / "licenses" / name)
    for path in (stage / "licenses").iterdir():
        os.chmod(path, 0o644)
    for path in stage.rglob("*"):
        if path.is_file() and path.parent.name != "bin":
            os.chmod(path, 0o644)

    manifest = manifest_from_toml(toml, pkg)
    if icon:
        manifest["icon"] = "icon.png"
    manifest_path = stage / "manifest.json"
    manifest_path.write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
        newline="\n",
    )
    os.chmod(manifest_path, 0o644)

    files = sorted(
        (p for p in stage.rglob("*") if p.is_file()),
        key=lambda p: p.relative_to(stage).as_posix(),
    )
    lines = []
    for path in files:
        rel = path.relative_to(stage).as_posix()
        lines.append(f"{sha256_file(path)}  {rel}\n")
    checksums = stage / "CHECKSUMS"
    checksums.write_text("".join(lines), encoding="utf-8", newline="\n")
    os.chmod(checksums, 0o644)

    DIST.mkdir(parents=True, exist_ok=True)
    filename = f"{toml['id']}-{toml['version']}-{pkg['target']}-{pkg['tier']}.gzl"
    out = DIST / filename
    entries = sorted(
        (p for p in stage.rglob("*") if p.is_file()),
        key=lambda p: p.relative_to(stage).as_posix(),
    )
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in entries:
            rel = path.relative_to(stage).as_posix()
            info = zipfile.ZipInfo(rel, date_time=(2024, 1, 1, 0, 0, 0))
            info.create_system = 3
            mode = 0o755 if path.parent.name == "bin" else 0o644
            info.external_attr = (0o100000 | mode) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            zf.writestr(info, path.read_bytes(), compresslevel=9)
    print(out)
    print(f"sha256 {sha256_file(out)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
