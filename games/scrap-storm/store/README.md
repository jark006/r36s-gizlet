# 商店美术

- `icon.png`：512×512 全出血图标，由 `gen_icon.py` 生成（仅依赖 Python 标准库）：

  ```sh
  python3 store/gen_icon.py
  ```

  `gizlet.toml` 的 `icon` 字段指向本文件；`scripts/pack.py` 会把它打包到 `.gzl` 根目录的 `icon.png`，并在 `manifest.json` 中写入 `"icon": "icon.png"`。

封面、截图、`about` 与 `controls` 待上架 Store 前补充。
