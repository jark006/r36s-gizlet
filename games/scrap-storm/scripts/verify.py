#!/usr/bin/env python3
"""无需掌机即可校验 .gzl 包结构、manifest、可执行权限、aarch64 ELF 与依赖。"""
import hashlib
import json
import re
import subprocess
import sys
import tomllib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def fail(message: str) -> None:
    raise SystemExit(f"verify: {message}")


def check_elf(data: bytes, name: str, temp: Path) -> None:
    if data[:4] != b"\x7fELF" or int.from_bytes(data[18:20], "little") != 183:
        fail(f"{name} is not an aarch64 ELF")
    binary = temp / "entry"
    binary.write_bytes(data)
    info = subprocess.run(
        ["readelf", "-h", "-l", "-d", str(binary)],
        check=True,
        text=True,
        env={"LC_ALL": "C", "PATH": "/usr/bin:/bin"},
        stdout=subprocess.PIPE,
    ).stdout
    if "Class:                             ELF64" not in info and not re.search(r"Class:\s+ELF64", info):
        fail(f"{name} is not ELF64")
    if not re.search(r"Machine:\s+AArch64", info):
        fail(f"{name} is not AArch64")
    dependencies = set(re.findall(r"\(NEEDED\).*?\[(.+?)\]", info))
    allowed = {"libraylib.so.600", "libc.so.6", "libm.so.6", "libpthread.so.0",
               "libdl.so.2", "libgcc_s.so.1", "ld-linux-aarch64.so.1"}
    if "libraylib.so.600" not in dependencies:
        fail(f"{name} does not link Runtime 1 raylib: {sorted(dependencies)}")
    if dependencies - allowed:
        fail(f"{name} has unexpected dependencies: {sorted(dependencies - allowed)}")
    if re.search(r"\((?:RPATH|RUNPATH)\)", info):
        fail(f"{name} must not embed RPATH/RUNPATH")


def check_package(package: Path) -> None:
    toml = tomllib.loads((ROOT / "gizlet.toml").read_text(encoding="utf-8"))
    pkg = toml["packages"][0]
    with zipfile.ZipFile(package) as zf:
        infos = zf.infolist()
        names = [i.filename for i in infos]
        if len(names) != len(set(names)):
            fail("duplicate entries")
        for info in infos:
            name = info.filename
            if name.startswith("/") or ".." in name.split("/") or name.endswith("/"):
                fail(f"bad entry name {name}")
            if (info.external_attr >> 16) & 0o170000 not in (0o100000, 0):
                fail(f"{name} is not a regular file")
        if "manifest.json" not in names or "CHECKSUMS" not in names:
            fail("missing manifest.json or CHECKSUMS")
        manifest = json.loads(zf.read("manifest.json"))
        expected = {
            "schema": 1,
            "id": toml["id"],
            "name": toml["name"],
            "version": toml["version"],
            "runtime": toml["runtime"],
            "target": pkg["target"],
            "tier": pkg["tier"],
            "entry": pkg["entry"],
        }
        for key, value in expected.items():
            if manifest.get(key) != value:
                fail(f"manifest {key}={manifest.get(key)!r}, expected {value!r}")
        entry = manifest["entry"]
        if entry not in names:
            fail(f"missing entry {entry}")
        mode = (zf.getinfo(entry).external_attr >> 16) & 0o777
        if not mode & 0o111:
            fail(f"{entry} is not executable ({mode:o})")
        required_assets = {
            "assets/music.wav", "assets/boss.wav",
            "assets/sfx_pulse.wav", "assets/sfx_kill.wav", "assets/sfx_pickup.wav",
            "assets/sfx_upgrade.wav", "assets/sfx_supply.wav", "assets/sfx_blocked.wav",
            "assets/sfx_hit.wav", "assets/sfx_round.wav", "assets/sfx_over.wav",
            "assets/sfx_sentry_fire.wav", "assets/sfx_ram_rush.wav",
            "assets/sfx_boss_fan.wav", "assets/sfx_boss_ring.wav",
        }
        missing = sorted(required_assets - set(names))
        if missing:
            fail(f"missing assets: {missing}")
        for asset in sorted(required_assets):
            data = zf.read(asset)
            if len(data) < 44 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
                fail(f"{asset} is not a RIFF/WAVE file")
        if toml.get("icon"):
            if "icon.png" not in names:
                fail("missing icon.png")
            if manifest.get("icon") != "icon.png":
                fail(f"manifest icon={manifest.get('icon')!r}, expected 'icon.png'")
            data = zf.read("icon.png")
            if data[:8] != b"\x89PNG\r\n\x1a\n":
                fail("icon.png is not a PNG")
            width, height = int.from_bytes(data[16:20], "big"), int.from_bytes(data[20:24], "big")
            if width != height or width < 512:
                fail(f"icon.png is {width}x{height}; expected square at least 512x512")
        import tempfile
        with tempfile.TemporaryDirectory() as directory:
            check_elf(zf.read(entry), entry, Path(directory))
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
