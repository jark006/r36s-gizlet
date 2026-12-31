# P07 修复长帧定位与候选复用

2027-01-01，接续 `37557e2`，工作包 P07-02／03。先以只增加可关闭计时的候选建立真机基线，再复用安全事务已经验证的 CPU 世界。G07 保持未通过。

## 真机基线与归因

官方 `gizlet/skill` 默认分支重新解析为 `e837a6ecd390a3723321183cec99298850c0bf34`，从同一提交读取 `SKILL.md`、性能指南和检查脚本。测试设备保持 boot `e1f9bada-5062-46ee-9a49-96c7eb8e9e01`；正式两档仍为 `f75ff4b65951abc2d1715bd7d5308e13b390db535d27810e2837a482018f212e`／`e77f923e9787382f15924ec54371ee9d72c3487c8f7daffdc03a315453045ce5`，两份均已下载并核长度、SHA 与 FNV。

分项基线原包 `81d447a25d9b993f946634420754f23a7ce3be18311beb9abef44871ac6756e4`／ELF `27226a5ffc91198218b11d4f557d7b7c3ccc8f948c866fb38a960514b0305f55`。临时 ID `io.github.jark006.energy-island-frame-cost-validation`，每个候选使用独立 series 与 `/tmp/energy-island-frame-cost-*` 路径；通过 Launcher 启动，独立输入工具只注入虚拟手柄。库存和修复前置为诊断种子，不当作玩家成果。

基线与复用原包逐项比较：所有模型、音源、图像及其他资源完全相同；生成器扫描新增中文注释，多出一个字体字形，字体增加212字节，未改变玩家文案。该差异与字体报告已保留，未将两候选描述为资源逐字节完全相同。

同包、同三场菜单输入分别开启／关闭 `ENERGY_ISLAND_PROFILE`。每场 A 打开、A 确认，等待并重复确认，B 回世界，最后通过暂停菜单退出；一次扣料、一次反馈、current=final 和 FNV 成立。原始日志、截图、样本及回执在 [baseline 证据](evidence/device-frame-cost/baseline)。

| 场景 | 事务 CPU 候选 | Scene 再建 | 落点检查 | 关闭计时最长帧 |
| --- | ---: | ---: | ---: | ---: |
| 苗圃 | 657.35ms | 802.78ms | 0.10ms | 1483.156ms |
| 风轮 | 638.68ms | 774.48ms | 0.15ms | 1447.238ms |
| 中枢 | 663.69ms | 790.91ms | 1.22ms | 1436.684ms |

苗圃修复帧实际为1501.94ms：Game update 661.67ms、Scene draw 822.63ms，保存与生命周期0.265ms。CPU重复构建占据主要成本；GPU网格提交约23～27ms、Camera重建约102～115ms，不把提交时间当作独立 GPU 完成时间。基线各场启动约2.70～2.78秒；上轮首次5.604秒属于另一冷启动条件，尚未重现或解决。

## 实现与安全边界

Game在扣料和提交前照旧构建完整候选、检查真实支撑与完整身体安全。成功提交后保留该 CPU 世界；Scene 只转换顶点、上传两张网格和构建 Camera，全部成功后移动候选到当前世界，避免重复执行 build／attach_models。几何、材料、存档格式、供能、画质和输入规则保持原契约。

候选必须匹配来源世界地址、当前绑定、永久 revision、呈现代及五个模型来源。新游戏／成功读档／返回与呈现代变化取消或拒绝旧候选。Game复制只复制规则与呈现字段，候选包装复制为空；后台保存和独立规则副本不会持有或抢走大对象。上传失败保留旧 Scene 世界与原候选，同代重试后才消费。候选不进入任何快照。

计时默认关闭，关闭时不读时钟、不写日志、不分配堆内存；仍有固定栈对象初始化。开启时只输出有限操作阶段，完整 frame 仅在超过50ms时记录。嵌套日志写入计入父阶段，失败路径未完成日志不可当作成功；最终性能必须关闭计时另测。见 [独立复核](../reviews/p07-frame-cost-profile.md)。

## 优化后实际修复对照

复用原包 `6d7e47e6e0fb782b982a0f6a1b525a6ff757a2f146797741c5c16b259e86468b`／ELF `91a26eefc5eb31a73d969c6a27ad4113c425d3799aaa0b6b2de28731fd4f9e7c`。同三场各跑一次开启和关闭计时，当前6场均通过实际输入、一次费用／反馈及完整快照校验。开启计时显示Scene实际采用candidate_reuse，CPU build／attach阶段均约0.001～0.002ms；必要的顶点转换、两mesh提交和Camera重建继续执行。

| 场景 | 基线关闭计时max | 复用关闭计时max | 减少 | Scene复用耗时 |
| --- | ---: | ---: | ---: | ---: |
| 苗圃 | 1483.156ms | 798.719ms | 46.1% | 138.00ms |
| 风轮 | 1447.238ms | 825.188ms | 43.0% | 136.60ms |
| 中枢 | 1436.684ms | 847.174ms | 41.0% | 145.38ms |

各场世界digest与基线一致。三短场包含退出截图和保存，不能用其P99作为纯玩法长期预算；本表使用最长帧且由对应on场证明修复CPU为最大操作。每候选／场景一次off样本，只说明这些同输入场次的改善，不宣称统计置信区间或全部长帧解决。剩余CPU候选仍为约636～668ms，风轮on一次705.5ms；需要后续降低单次构建成本或有界分帧，G07没有通过。

## 验证与剩余事项

新增独立复用探针888项通过：6真实修复顺序、38次原缓冲移交、12次指定GPU上传失败保留／重试，以及5类候选失效。全部世界顶点与独立CPU参考逐float一致，Game复制的快照及UI完整且没有候选；见[独立报告](../reviews/p07-geometry-reuse.md)。真实Web四套13功能／3手柄／3切片／26镜头检查与两隔离音频场已通过，wasm均9456b850；正式音频基线没有被覆盖。实际FN／SIGTERM、标题继续和普通菜单退出3场通过：FN世界时间只增加33ms，读取原完整代且反馈不重播。最终[独立分析器](../../../games/energy-island/scripts/analyze_frame_cost.py)及[冻结结果](evidence/device-frame-cost/independent-analysis.json)通过16场／11188项检查：6基线短场和10新候选工程场，所有输入证据SHA在清理／交付结束后刷新；固定入口完整 `dev.sh test` 已退出0，所有规则／几何／导航／供能／保存／切片／动作／HUD／镜头／资源及双目标包通过；包与受测冻结原包SHA完全相同。官方同提交检查0 error／0 warning。无截图实际Game Replay完成9427帧／generation70，六地点、四修复、两升级、四记录及结尾，0fallback；current=final70、previous69。P95/P99=33.4/33.5ms，max798.122ms，startup2710.638ms，报告RSS212972KiB、独立HWM213432KiB、运行MemAvailable最小584004KiB；120次提交／95400实际三角。

原完整测试入口运行期间加入新探针导致脚本末尾解析失败；其完整检查与两包虽通过，该场不计入口成功，保留日志后使用固定入口重新完整执行。Web四套检查完成后，音频输出重定向包装缺少__file__，未开始音频测试；已保留失败包装并只重新运行最后音频项。基线卸载成功后的profile清理因设备无Python失败；已改用不跟随符号链接的固定临时路径rm并完成残余清理，不重新卸载或重开场。

公开发布、完整玩家按钮路线、全供能渲染排列、实体手感／屏幕／声音和G07均未完成。

## 本地交付与最终审计

正式6d7e原包通过正常gizlet install安装，返回0；直接从已安装payload.sqfs提取ELF，SHA91a26eef与所有新候选场、最后格式重建完全相同，ID／0.1.0／aarch64／lite及入口正确。见[安装及实际ELF核验](evidence/device-frame-cost/reuse/frame-cost-formal-install.json)。Agent没有启动正式游戏；正式两档仍f75/e77，临时ID、输入／唤醒工具、profile及全部本批/tmp文件已清理。最后[只读审计](evidence/device-frame-cost/reuse/frame-cost-final-audit.json)退出0，无任何能源岛Native或本批工具进程，无虚拟输入残留。

首版全量ps审计把自身检查命令中的临时ID文本误判为残留，原只读命令实际退出0；保留[原始审计](evidence/device-frame-cost/reuse/frame-cost-final-audit-initial-full-ps.json)，改为匹配真实可执行路径后单独核验通过，没有重新安装或重开任何场。

最终[136项来源](evidence/frame-cost-host/provenance.json)、[完整主机](evidence/frame-cost-host/host-final.log)、Web五类JSON与[官方校验](evidence/frame-cost-host/official-check.log)均归档。收尾只将空复制构造大括号换行，888探针重新编译通过；两个完整包、原生ELF及wasm重建后逐字节相同，未拼接不同受测产物。下一批继续降低单次CPU候选／Camera成本和启动长操作，并补全供能渲染／玩家按钮闭环／实体体验；G07未通过。没有注册、绑定或上传Store，也没有切换stable。
