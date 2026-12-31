# P07 世界建树成本最终同源设备独立复核

2027-01-01，本轮16个选定工程场通过独立核算：6个91a基线场和10个最终e52场。主 Agent 负责全部设备操作；本作者只读本地原始证据，重复运行独立分析器，并新增本报告，没有连接设备或修改生产／测试源码。约0.4秒修复长操作、实体体验、完整玩家路线与G07仍未完成。

## 最终冻结与来源

最终 [独立结果](../p07/evidence/device-build-cost/independent-analysis.json) 为 `passed`、16场、11193项关系检查，全部计划完成。本作者在设备操作结束后重复执行 [分析器](../../../games/energy-island/scripts/analyze_build_cost.py)，同为11193／16，所有 `cases` 和 `comparisons` 逐字段相等；结果 `inputs` 中全部文件SHA再次实读相等。三份解析源码SHA也与登记值一致：适配器 `971d2e1b…`、通用分析器 `e64d28a2…`、原始快照／身份解析器 `358bc162…`。

初次完整结果11189在后续清理／安装时有两份调用与最新基线文件继续追加，不能作为最终冻结输入；最终11193已重新读取完整集合。检查数量是字段关系，不代表11193个独立玩家情境。

| 对象 | SHA-256 |
| --- | --- |
| 91a基线原生包 | `6d7e47e6e0fb782b982a0f6a1b525a6ff757a2f146797741c5c16b259e86468b` |
| 基线ELF | `91a26eefc5eb31a73d969c6a27ad4113c425d3799aaa0b6b2de28731fd4f9e7c` |
| 最终原生包 | `314e9b5ff85d28e63ebd331c4aae44abb295ecbdb40d272545adfd707e1f5fa6` |
| 最终受测／已安装ELF | `e52e730e44600864ea230fdb87d1b74f2bf2e6f711487f291984fb8de952cda4` |
| 最终Web包 | `c113d5fde674f9fb7724a53e53f8b02f995269f77d6db0549fb09fb1db7bffef` |
| 最终包内wasm | `64578a47882a3126430c1dbc16e9a5c103ce0e71159464a3d85ec1d24257f372` |

本作者直接读取当前构建ELF、两包及包内ELF／wasm，确认上表最终字节与受测候选一致。最终包装的103份原文件按原字节保留，临时ID只用于诊断入口和种子。中间C733及旧boot记录均独立保留，不被本次计划选中，不能移填最终性能。

所有选定场同boot `abfb9912-bd86-4d54-a102-efe933713029`；真实Launcher原日志为v0.41.6、DRM640×480。每场重新核对实际原生／监督PID、UID、NoNewPrivs1、TracerPid0和ELF，按本boot启动前字节偏移核唯一开始／退出0。原日志与汇总、下载长度／SHA及远端同SHA、快照独立FNV、current=final逐字节一致均通过；虚拟输入及诊断库存不当作玩家成果。

## 三设施修复与关闭插桩对照

三个设施每候选分别测一场开启和一场关闭插桩，均为实际A开面板／确认、等待并重复确认、B回世界一次反馈、常规暂停菜单退出。原材料费用从各自真实种子扣除，修复只推进一代、反馈仅一次，current与final相等。三个地方和中枢前置不被伪装成从零玩家进度。

| 修复短场 | 91a profile-off最大帧 | e52 profile-off最大帧 | 各独立场最大帧下降 | e52启动 |
| --- | ---: | ---: | ---: | ---: |
| 苗圃 | 810.466ms | 441.838ms | 45.48% | 2362.037ms |
| 风轮 | 820.971ms | 414.538ms | 49.51% | 2300.748ms |
| 中枢 | 847.222ms | 448.282ms | 47.09% | 2316.027ms |

每格属于一个独立短场，包含输入、菜单与退出截图，不声称严格统计显著性，也不把短场P99当作无截图长期玩法预算。开启插桩的分项用于定位，最终最大帧改善以独立关闭场为依据。

| e52开启场 | 一次事务世界 | 基础几何 | 最终四查询树 | Scene复用 | Camera建树 | 两网格提交 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 苗圃 | 312.441ms | 101.242ms | 168.140ms | 95.156ms | 58.134ms | 26.642ms |
| 风轮 | 313.002ms | 102.695ms | 166.937ms | 92.003ms | 57.808ms | 24.300ms |
| 中枢 | 332.604ms | 110.877ms | 174.168ms | 99.177ms | 62.472ms | 26.665ms |

三个新修复均实际记录 `query_trees_skipped` 与最终建树、组合入口；Scene明确 `candidate_reuse`，`cpu_world_and_models` 仅约0.0012–0.0015ms。新组合总量没有继续解释为旧基础／附加两段。缓存跳树约0.0029–0.0044ms不是完整建树耗时，最终四树仍有真实成本。网格字段仅表示主线程提交，不能当作GPU完成时间；子日志刷新包含在父阶段中。

开启场退出截图帧为357／335／360，总量299.834／420.603／411.139ms，其中截图264.012／249.644／256.992ms，保存及生命周期32.390／168.080／150.974ms。这些退出成本单列，没有混成修复分项，也没有推断关闭场的某一帧截图时间。

## 完整Replay与采样恢复

最终无截图、音频及真实保存启用的Replay为9368帧、generation70，六地点、四修复、两升级、四记录与结尾事实完整，0fallback。P95／P99为33.4／33.5ms、最长421.655ms、启动2361.541ms；报告最大RSS213884KiB，独立运行HWM214356KiB，最小MemAvailable582976KiB，峰值120次绘制／95320三角。current与final为相同1784字节、SHA `87fc5956…`，previous为有效69代。自动结束未触发首次结尾声音，反馈汇总ending0，不冒充完整玩家菜单结尾体验。

主机采样进程退出143，[原17条采样](../p07/evidence/device-build-cost/reuse/frame-cost-after-03-replay-profile-off-sampler-before-host-stop.json) 和 [主机退出记录](../p07/evidence/device-build-cost/reuse/frame-cost-after-03-replay-profile-off-sampler-host-stop.json) 保留；该记录当时将设备结果标为pending，没有把它写成Native失败或成功。随后 [只读恢复检查](../p07/evidence/device-build-cost/reuse/frame-cost-after-03-replay-profile-off-sampler-recovery-readonly.json) 确认原Native仍为PID22143、监督22131、ELF e52、TracerPid0，没有重开原场。

本作者逐字段确认原17条是 [最终20条采样](../p07/evidence/device-build-cost/reuse/frame-cost-after-03-replay-profile-off-samples.json) 的完整前缀，后3条为恢复只读、继续采样和完成采样。保留样本中最后可见反馈frame4474，恢复后frame7200，再后frame8403，顺序递增；原始调用中该label仅一次 `gizlet start`，实际Launcher同偏移后也只有一次开始和退出0。证据支持同一个Native继续执行至9368帧，而不是重新运行后拼接预算。

原最后定时样本19:26:45至恢复样本19:28:08之间约83秒没有定时采样，后续还有较长间隔。因此HWM与系统余量为已有采样峰值／最小值，不能声称连续捕捉了所有瞬时峰。这个采样间隙不改变原生完整帧聚合和最终快照的来源。

手动收集一度遗漏 `profiles.json` 汇总，首次缺失结果没有计入成功。补存只从同场原日志筛选 `operation_profile`：实际为0条，得到空数组，与profile-off配置及最终独立重算一致。补存没有修改原日志、ELF或快照，没有把缺失报告当作通过；本报告不声称未落盘的首次报告有完整原始文件。

## 生命周期、普通继续与18代原档

`life-core-lifecycle` 实际Pause与FN两次失焦／恢复成立，世界时间差33ms，没有补入系统菜单驻留；TERM至原生及监督退出871ms。普通标题继续的TERM为696ms，previous逐字节等于来源 `life-core-lifecycle` 的final，修复／结尾首次反馈均0。`life-core-menu-exit` 经常规Pause菜单与唯一Launcher0结束，没有退出组合键。短场截图和终止成本不用于长期帧预算。

本boot实际原正式两档均18代、各1747字节：current `e43e1a90231f2f8345050396851b28592c865da7f4ede33792825a43d7751caa`，previous `9d6c77143fbcf50739096a64fb1cb539f79c626315a907cd940524abeb55c1d8`。基线与最终series的原档字节／FNV／SHA完全相同，每次记录的前后基线也一致，不能沿用上轮14代f75／e77或早期只读结果作为本批原值。

## 正式本地安装与最后审计

设备操作完成后，本作者只读解析主 Agent 的 [正式安装回执](../p07/evidence/device-build-cost/reuse/frame-cost-formal-install.json) 和 [最终审计](../p07/evidence/device-build-cost/reuse/frame-cost-final-audit.json)，核对 `executed_command` 与原SSH参数一致，没有再次执行设备命令。

实际 `gizlet install` 返回0；同一命令直接从已安装 `payload.sqfs` 读出ELF核为e52，而非只核上传包。真实manifest为正式ID、0.1.0、app、runtime1、aarch64/lite及 `bin/energy-island`。原安装命令没有启动正式游戏，诊断场没有使用正式原档；本地安装不等于公开发布、审核通过或商店下载安装运行。

最后审计原命令包含 `set -eu`，检查临时profile既不存在也不是符号链接、frame-cost前缀/tmp为空、按实际执行参数匹配的Native与input／awake工具为空，再读取完整输入设备和应用列表，返回0。输出无测试 `energy-collision` 设备或临时ID，正式游戏仍在列表，同boot且原18代两档仍e43e／9d6。该结论来自实际负向条件和输出，不只凭退出0推断无残留。

最终冻结16场工程关系、原档保护及主 Agent 本地交付回执通过。最终主机／Web／双包验证由 [工程报告](../p07/build-cost.md) 及各独立CPU报告记录；本复核确认受测产物字节一致，不把工具或资料检查冒充物理手柄／屏幕／听感。约0.4秒修复长帧、冷启动品质、全部供能渲染、玩家自主完整按钮路线、实体体验及G07继续，未批准公开发布。
