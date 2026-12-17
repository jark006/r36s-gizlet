# raylib 6.0 (third_party)

- `raylib.h` and `LICENSE`: from <https://github.com/raysan5/raylib> tag `6.0` (`src/raylib.h`, `LICENSE`).
- `lib/libraylib.so.600`: official prebuilt `raylib-6.0_Linux_arm64.tar.gz` from the raylib 6.0 GitHub release, copied to `libraylib.so.600` (SONAME `libraylib.so.600`). It is used **only at link time**; on Gizlet OS the settings program loads Gizlet Runtime 1's `libraylib.so.600` through `gizlet-run`.
