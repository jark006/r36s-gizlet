#!/bin/sh
# 固定工具版本的资产导出；源码文案变化时重建字体子集。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
python=${PYTHON:-python3}
font_python=${GIZLET_FONT_PYTHON:-/home/jark006/.cache/energy-island-tools/venv/bin/python}
[ -x "$font_python" ] || { echo "缺少 fonttools 环境；设置 GIZLET_FONT_PYTHON 指向装有 fonttools 的 uv venv" >&2; exit 1; }
if [ ! -f store/icon.png ] || [ ! -f store/cover.png ] ||
    [ store/gen_art.py -nt store/icon.png ] || [ store/gen_art.py -nt store/cover.png ]; then
    "$python" store/gen_art.py
fi
if [ ! -f assets/music-explore.wav ] || [ tools/gen_assets.py -nt assets/music-explore.wav ]; then
    "$python" tools/gen_assets.py
fi
if "$python" -c 'import pathlib,sys; root=pathlib.Path("."); font=root/"assets/fonts/fallback.otf"; sys.exit(0 if not font.exists() or any(p.stat().st_mtime>font.stat().st_mtime for p in list((root/"src").glob("*"))+[root/"tools/gen_fonts.py"] if p.is_file()) else 1)'; then
    "$font_python" tools/gen_fonts.py
fi
"$python" tools/convert_models.py
