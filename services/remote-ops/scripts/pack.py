#!/usr/bin/env python3
"""Builds the Gizlet OS service package dist/<id>-<version>-<target>-<tier>.gzl."""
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
    manifest = {
        "schema": 2,
        "kind": toml["kind"],
        "id": toml["id"],
        "name": toml["name"],
    }
    for key in ("names", "version", "description", "descriptions", "runtime", "color"):
        if key in toml:
            manifest[key] = toml[key]
    manifest["target"] = pkg["target"]
    manifest["tier"] = pkg["tier"]
    manifest["entry"] = pkg["entry"]
    if "settings" in pkg:
        manifest["settings"] = pkg["settings"]
    if "capabilities" in pkg:
        manifest["capabilities"] = pkg["capabilities"]
    if "icon" in toml:
        manifest["icon"] = toml["icon"]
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

    stage = BUILD / "stage"
    if stage.exists():
        shutil.rmtree(stage)
    (stage / "bin").mkdir(parents=True)
    (stage / "licenses").mkdir(parents=True)

    for name in ("remote-ops-service", "remote-ops-settings", "remote-ops-agent", "remote-ops-install"):
        src = BUILD / "bin" / name
        if not src.is_file():
            print(f"pack.py: missing {src}; run scripts/build.sh first", file=sys.stderr)
            return 1
        shutil.copyfile(src, stage / "bin" / name)
        os.chmod(stage / "bin" / name, 0o755)

    shutil.copyfile(ROOT / "packaging/licenses/RemoteOps-MIT.txt", stage / "licenses/RemoteOps-MIT.txt")
    shutil.copyfile(ROOT / "third_party/raylib/LICENSE", stage / "licenses/raylib-LICENSE.txt")
    shutil.copyfile(ROOT / "LICENSE", stage / "licenses/remote-ops-service-MIT.txt")
    for path in (stage / "licenses").iterdir():
        os.chmod(path, 0o644)

    manifest = manifest_from_toml(toml, pkg)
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
