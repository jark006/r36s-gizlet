# Agent rules for RemoteOps Gizlet service

Read [README.md](README.md) first. This repository's `services/remote-ops/` is a Gizlet OS `kind = "service"` project (`io.github.jark006.remote-ops`).

## Commands

- `./scripts/dev.sh test`: host config tests, cross build, package and package verification.
- `./scripts/dev.sh package`: build `dist/*.gzl` for `aarch64-unknown-linux-gnu` / `lite`.
- `./scripts/dev.sh build`: cross-compile `build/bin/`.
- `./scripts/dev.sh run`: intentionally fails; a service has no screen.

## Rules

- Stack: C11 + raylib from Gizlet Runtime 1 for the settings program; static C wrapper for the service entry; the upstream RemoteOps agent binary lives in `vendor/`.
- Keep compiler flags strict (`-Wall -Wextra -Wpedantic -Werror`).
- Keep `gizlet.toml`, `scripts/pack.py` manifest output and `scripts/verify.py` in sync. Keep `gizlet.toml`'s `version` aligned with the upstream RemoteOps release (currently `2.0.1`); `scripts/build.sh` passes it to the settings program as `RO_VERSION`.
- Keep all service state under `$GIZLET_STATE_DIR`; treat `$GIZLET_SERVICE_DIR` as read-only.
- The service runs as a dedicated non-root UID without capabilities or `GIZLET_BROKER`; do not add root-only operations.
- Settings screenshots use `LoadImageFromScreen` + `ExportImage` with an absolute path (`TakeScreenshot` writes relative to the read-only package folder). Do not add raylib `CloseWindow` back: runtime 1's raylib 6.0 raises SIGBUS (exit 135) in its DRM teardown; returning from `main` releases the DRM master.
- Do not commit or push unless the user asks.
