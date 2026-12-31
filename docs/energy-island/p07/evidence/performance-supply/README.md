# P07 分帧寻路与供能证据

本目录属于2027-01-01 `af58c01` 后的分帧寻路／几何成本／供能批，均为本机CPU与Chromium结果。没有本轮掌机连接、安装或运行证据。

- `geometry-comparison.json`、`geometry-before.jsonl`、`geometry-after.jsonl`：固定其余HEAD输入和旧同步寻路，只有三个几何文件改变，前后各五次冷查询；`geometry-benchmark.cpp` 为相同探针。
- `geometry-frozen-inputs.json`：两套隔离输入SHA；before可从 `af58c01` 恢复，after为本批三几何文件的末次格式／显式include前副本。
- `geometry-equivalence.cpp` 与两结果：36世界155520布尔查询前后一致；`geometry-{dynamic,access,transactions}.log` 为最终几何源码独立回归。
- `navigation-independent.cpp`、`navigation-independent-final.log`、`navigation-independent-sources.json`：未参与实现的审查者4203检查；`navigation-independent-initial.log` 保留零检查时限溢出失败。
- `navigation-local.{json,log,save}`、`navigation-budget-local.{json,log}`：正式回归前的冻结本机实际Game路线／分帧探针，均通过。完整最终入口另归档，不把峰值移填。
- `supply-independent.{json,log}`：独立作者供能穷举与真实几何事务，含源码／5模型及侧车SHA；断言数量不代表相同数量的情境。
- `navigation-initial-terminated.log`、`navigation-budget-initial-{compile,timeout}.log`、`host-initial-resource-race.log`：分别为快照函数名错误、duration溢出和双构建共享资源冲突，修正后重验，旧失败保留。

最终完整主机／Web／双包与官方同提交e837a6e校验0 error／0 warning已通过：`host-final.log`、`web-final.log`、`official-check.log`和`provenance.json`为最终验收与122项来源；`web-{functional,controls,slice,camera,audio}.json`五类结果同wasm。`navigation-final.{json,log,save}`和`navigation-budget-final.{json,log}`为最后仅格式调整后的专用重编译结果；`supply-final.{json,log}`为完整入口的供能重验。它们与独立作者场／早期本机场分别保留，不移填峰值。所有结论和未测边界见 [本批报告](../../performance-supply.md)。
