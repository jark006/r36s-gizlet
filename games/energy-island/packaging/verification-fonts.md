# P06 字体导出可重复性修复

独立审查发现相同字符集导出的字体哈希会变化。原因是 `TTFont` 默认 `recalcTimestamp=True`，保存时按当前时钟重写 OpenType `head.modified`，连带改变校验和。

`tools/gen_fonts.py` 已设置 `recalcTimestamp=False`，并将修改版 `head.created`、`head.modified` 固定为 OpenType 1904纪元的 `3850070400`，对应 `2026-01-01T00:00:00Z`。这是可重复构建的元数据基准，不替换源字体的 Adobe 版权、OFL许可与实际来源。原始字体名称／CFF名称的更名规则保持不变。

在同一组实际637字符源码输入上，连续执行两次独立的 `gen_fonts.py` 进程，逐字节哈希比较字体、字符清单与报告；同时确认前后全部源码散列相同，实际结果全部一致。两次导出后的 `head.created` 与 `head.modified` 均实际读回为3850070400。

原始比较结果与输入散列记录在 `assets/fonts/reproducibility.json`。它关联本次源码输入，不把后续变化后的字符集或游戏构建计为本次验证。

实际输出：

```text
assets/fonts/fallback.otf
3298f30f520fba4e30c869cfa815b9f87ded9bd27151206196a98877b89347da
assets/fonts/characters.txt
eb420d28ea893624adb4d28d22735596f74e1966324056dd1277cae1707e516a
assets/fonts/font-report.json
3c72a7055854f307160f69ea3423f82ac2d1b5c601476c98cd158460469f62c6
```

`python3 scripts/validate_assets.py` 再次通过，`git diff --check` 通过。本轮只修改字体工具、字体输出及资源报告，没有重建游戏、Web、aarch64或SDK；之前已测二进制不包含这次字体修复，后续完整候选需统一构建。
