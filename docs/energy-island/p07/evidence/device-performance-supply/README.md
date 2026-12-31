# P07 当前候选同源真机证据

2027-01-01，源码9aabf56／原包265e648e／ELF0038e468，boot e1f9bada。全部20选定场、原档保护及交付审计独立通过；不是G07或正式性能品质通过。

- `matrix-plan.json`：1 Replay／16短场／3负载，selected_runs选择fix1 Ending，retired排除原墙行和原结尾。`matrix-plan-initial.json`保留原计划。
- `initial-readonly.json`与`normal-{current,previous}.save`：先只读保全的正式f75/e77两档及环境。`device-baseline*.json`为每次同boot／SHA复核。
- `device-candidate.json`、`device-seed-generation.json`、`transfer-*.json`、`install-validation.json`：同源包装、26种子、工具／包传输与正常安装回执。原ELF和原资源逐字节保持。
- `device-run-20270101-0038-<case>-*`：各场原始启动、实际PID／ELF、采样、输入、日志、图片、快照、CRC／FNV、实际Launcher offset0。原始`collision-device-calls.jsonl`包含首次启动采样，不能仅靠后来覆写的samples列表。
- `device-run-20270101-0038-fix1-ending-menu-*`：新标签修正结尾返回流程；原Ending及wall-walk的失败／保全数据retired，不移填成功。
- `device-*-wall-contact-geometry-check.json`：实际Native最终位置的CPU引用，只证明终点无穿入与静态前方hit，不冒充实机插桩或全部路径验收。
- `independent-analysis.json`与`initial-analysis.log`：[标准库分析器](../../../../../games/energy-island/scripts/analyze_device_performance_supply.py)最终20场／19578关系检查／59快照及交付审计，原采样选择误判单列保留。
- `install-formal.json`、`formal-installed-elf.json`、`cleanup-extra-files.json`、`final-audit.json`：正式265e原包安装0／实际payload ELF0038／无临时残留／原f75/e77不变，MCP实际命令补存用于来源核对。

新临时ID首场启动5.604秒、修复关联长帧1.42–1.47秒保留；3供能负载P99 33.5/33.5/33.6ms，不能将分位数替代全部卡顿或人类体验。实体输入与听感尚未确认。完整解释见[设备报告](../../device-performance-supply.md)。
