#!/usr/bin/env python3
"""Verifies the structure of built .gzl packages without a handheld."""
import hashlib
import json
import sys
import tomllib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def fail(message: str) -> None:
    raise SystemExit(f"verify: {message}")


def check_package(package: Path) -> None:
    toml = tomllib.loads((ROOT / "gizlet.toml").read_text(encoding="utf-8"))
    pkg = toml["packages"][0]
    with zipfile.ZipFile(package) as zf:
        infos = zf.infolist()
        names = [i.filename for i in infos]
        if len(names) != len(set(names)):
            fail("duplicate entries")
        for info in infos:
            n = info.filename
            if n.startswith("/") or ".." in n.split("/") or n.endswith("/"):
                fail(f"bad entry name {n}")
            if (info.external_attr >> 16) & 0o170000 not in (0o100000, 0):
                fail(f"{n} is not a regular file")
        if "manifest.json" not in names or "CHECKSUMS" not in names:
            fail("missing manifest.json or CHECKSUMS")
        manifest = json.loads(zf.read("manifest.json"))
        expected_keys = {
            "schema": 2,
            "kind": "service",
            "id": toml["id"],
            "name": toml["name"],
            "version": toml["version"],
            "target": pkg["target"],
            "tier": pkg["tier"],
            "entry": pkg["entry"],
            "settings": pkg["settings"],
        }
        for key, value in expected_keys.items():
            if manifest.get(key) != value:
                fail(f"manifest {key}={manifest.get(key)!r}, expected {value!r}")
        for key in ("entry", "settings"):
            path = manifest[key]
            if path not in names:
                fail(f"missing {key} {path}")
            info = zf.getinfo(path)
            mode = (info.external_attr >> 16) & 0o777
            if not mode & 0o111:
                fail(f"{path} is not executable ({mode:o})")
        if manifest["entry"] not in names:
            fail("missing entry")
        for name in ("bin/remote-ops-service", "bin/remote-ops-settings", "bin/remote-ops-agent", "bin/remote-ops-install"):
            data = zf.read(name)
            if data[:4] != b"\x7fELF" or int.from_bytes(data[18:20], "little") != 183:
                fail(f"{name} is not an aarch64 ELF")
        checksums = {}
        for line in zf.read("CHECKSUMS").decode("utf-8").splitlines():
            digest, rel = line.split("  ", 1)
            checksums[rel] = digest
        expected_files = sorted(n for n in names if n != "CHECKSUMS")
        if sorted(checksums) != expected_files:
            fail("CHECKSUMS file list does not match package contents")
        for rel, digest in checksums.items():
            if hashlib.sha256(zf.read(rel)).hexdigest() != digest:
                fail(f"CHECKSUMS mismatch for {rel}")
    print(f"verify ok: {package}")


def main() -> int:
    args = sys.argv[1:]
    if not args:
        args = [str(p) for p in sorted((ROOT / "dist").glob("*.gzl"))]
    if not args:
        print("verify: no packages found", file=sys.stderr)
        return 1
    for arg in args:
        check_package(Path(arg))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
