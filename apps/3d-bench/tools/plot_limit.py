#!/usr/bin/env python3
"""从真机 JSON 重绘性能曲线；可选制图工具，需要 matplotlib 与中文字体。"""

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib import font_manager

ROOT = Path(__file__).resolve().parent.parent
SERIES = (
    ("limit-coarse", "递增粗测", "#7b8798"),
    ("limit-fine1", "640×480 细测 1", "#1987c4"),
    ("limit-fine2", "640×480 细测 2", "#d67b17"),
    ("limit-half", "320×240 对照", "#258f61"),
)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--font",
        type=Path,
        default=Path("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"),
        help="中文字体 TTF/TTC 路径",
    )
    args = parser.parse_args()
    if not args.font.is_file():
        parser.error(f"中文字体不存在：{args.font}；请用 --font 指定")

    font_manager.fontManager.addfont(str(args.font))
    plt.rcParams["font.family"] = font_manager.FontProperties(fname=str(args.font)).get_name()
    plt.rcParams["axes.unicode_minus"] = False
    validation = ROOT / "validation"
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.8), constrained_layout=True)
    for name, label, color in SERIES:
        report = json.loads((validation / f"{name}.json").read_text(encoding="utf-8"))
        rows = sorted(report["results"], key=lambda row: row["triangles"])
        x = [row["triangles"] / 10000 for row in rows]
        axes[0].plot(x, [row["fps"] for row in rows], "o-", color=color, label=label, lw=1.4, ms=4)
        if name != "limit-coarse":
            axes[1].plot(x, [row["p95_ms"] for row in rows], "o-", color=color,
                         label=label, lw=1.4, ms=4)

    for axis in axes:
        axis.set_xlabel("每帧提交三角形（万）")
        axis.grid(alpha=0.22)
        axis.spines[["top", "right"]].set_visible(False)
    axes[0].set_ylabel("平均 FPS")
    axes[0].set_ylim(0, 65)
    axes[0].axhline(60, color="#747474", ls="--", lw=0.8)
    axes[0].axhline(30, color="#747474", ls="--", lw=0.8)
    axes[0].set_title("合批负载与平均帧率")
    axes[0].legend(frameon=False, fontsize=9)
    axes[1].set_ylabel("P95 帧耗时（ms）")
    axes[1].axhline(1000 / 60, color="#747474", ls="--", lw=0.8)
    axes[1].axhline(1000 / 30, color="#747474", ls="--", lw=0.8)
    axes[1].set_ylim(0, 55)
    axes[1].set_title("临界范围的慢帧")
    fig.suptitle("R36S / Mali-G31：固定场景，3 次绘制，GPU 采样 480 MHz", fontsize=13)
    fig.savefig(validation / "limit-curve.png", dpi=180)
    fig.savefig(validation / "limit-curve.svg", metadata={"Date": None})
    plt.close(fig)
    print(validation / "limit-curve.png")


if __name__ == "__main__":
    main()
