# P07 启动与修复分项插桩独立复核

2027-01-01，接续 `37557e2`。本复核作者只读源码与主 Agent 已采集的本地证据，仅新增本报告；没有操作设备或修改受测工程。结论为插桩边界成立，未发现改变游戏规则、几何事务或保存语义的改动。性能优化、完整真机矩阵与 G07 仍需分别验收。

## 输入与来源

受审查插桩基线原包为 `81d447a25d9b993f946634420754f23a7ce3be18311beb9abef44871ac6756e4`，ELF 为 `27226a5ffc91198218b11d4f557d7b7c3ccc8f948c866fb38a960514b0305f55`。包装及源码映射见 [冻结来源](../p07/evidence/device-frame-cost/baseline/frame-cost-candidate.json)。审查开始时五个文件的 SHA 与其中 `source_code` 一致；报告写入期间主 Agent 已继续候选移交实现，以下仅表示冻结插桩基线，后续源码另验：

| 文件 | SHA-256 |
| --- | --- |
| `performance.hpp` | `64a49b321a20deebee2bd771a5849d2caeeafe44776b8cd48df2261556e55df0` |
| `main.cpp` | `63286b1662564479795c49973ef5927ca0bc346249e754a6a56da9ce278b0506` |
| `game.cpp` | `3a96a5e72c4ad07af27a9fa57b86b88b9003e6709101437256755a5f35fb23ab` |
| `scene.cpp` | `2743ad0b51b68de7ac13d1a42f0e346ac20ed21b21d3d51e4ac4f8438e1fed7d` |
| `world_geometry.cpp` | `d62b396ad6eedc450bf5e6f1246c3abb14ebf57bc1e0e5b66f43d24eb7cdcf6d` |

## 关闭、成功和失败行为

`OperationProfile` 只在进程首次查询时读取 `ENERGY_ISLAND_PROFILE`，精确等于 `1` 才启用。关闭时构造、`step`、`finish` 和析构不会读时钟或输出，也没有堆分配；固定16项数组仍有栈初始化，不能把关闭时的成本描述为绝对零。进程内更改环境变量不会改变已缓存的开关。当前所有名称为固定 ASCII 字面量，无需处理动态字符串的 JSON 转义；每处阶段数均不超过16。

成功的 `finish` 只记录一次，析构不会再次输出。失败的返回路径由析构记录总耗时和此前完成的阶段，`frame`／`revision` 为 `-1`；日志没有显式成功标志。因此分析器必须以调用上下文、实际状态、错误日志和退出结果区别成功与失败，不能把一条 `operation_profile` 当作操作成功证明。拆开原有 `||` 检查保持相同短路次序；失败事务仍不提交候选、不扣料、不改原世界，Scene 上传失败仍保留旧世界。

插桩位于主线程；原生后台保存只执行保存后端，未新增共享统计状态。诊断不写入 State 或快照，不绑定额外输入。

## 计时边界与解释

`startup` 从 `App::init` 开始，分别覆盖保存加载、显示打开、字体、Scene 初始化、世界准备、文字预热、音频初始化、首次绘制和呈现。它不覆盖 `App` 构造之前的 Launcher／runner 启动及 `Game` 成员构造，不能作为端到端启动等待时间。原 `startup_ms` 的边界基本一致，但不包含最终 profile 输出。

`frame` 从帧入口到 `display.end_frame` 后，额外包括直方图更新；50ms 阈值只限制输出，不限制时钟查询。输入阶段也包含 `begin_frame` 和 delta 读取。`replay` 同时覆盖 `Replay::next` 与之后的几何同步。`save_and_lifecycle` 汇集退出／返回标题／保存处理，不能等同纯保存写盘。`scene_draw` 可包含因本帧修复触发的 Scene 世界重建。`present` 包含 raylib 的帧率等待，因此常态33ms不表示绘制或 GPU 运算用了33ms。

`transaction_world` 将 CPU 基础世界、模型附加和候选移交分开；`transaction_geometry` 将完整候选和落点检查分开。`scene_world` 分开 CPU 基础世界、模型附加、顶点转换、网格提交、镜头几何和最终发布。`mesh_upload_submit` 仅为主线程提交耗时，没有 GPU fence 或异步完成查询，不能写为 GPU 完成时间。

每个 `finish` 先取总耗时再打印／刷新 stdout，自己的日志输出不包含在该总量中；嵌套子操作的输出则包含在父阶段中。诊断可能引入日志 I/O 扰动，最终优化须另测同候选 profile 关闭场。当前 `transaction_geometry` 的成功 `finish` 在局部候选销毁之前，故其总量不含候选析构；外层 `game_update` 包含这项成本。

## 已采集单场的独立核对

截至本报告写入，已核对 [garden profile-on 分项](../p07/evidence/device-frame-cost/baseline/frame-cost-before-01-garden-profile-on-profiles.json) 与 [聚合指标](../p07/evidence/device-frame-cost/baseline/frame-cost-before-01-garden-profile-on-metrics.json)。这是一场真实输入、修复与退出截图的诊断短场，不是无截图长期负载。

修复帧115总量1501.941ms，`game_update` 661.667ms、`scene_draw` 822.625ms、保存及生命周期0.265ms。事务世界657.352ms，其中基础构建264.410ms、模型附加392.932ms；落点验证仅0.101ms。同帧 Scene 再构建802.782ms，其中基础231.282ms、模型附加417.955ms、镜头114.620ms、网格提交26.668ms。源码确认候选被成功检查后销毁，再由 Scene 重建相同永久 revision；该场支持 CPU 重复构建为修复长帧的主要来源。不能把一场推广为所有设施、所有长帧或 GPU 无风险。

嵌套事务总量与父 `candidate_build` 差约0.106ms，远小于该场1.5秒长操作；这只限制本场日志扰动的相关上界，不证明所有运行环境日志成本相同。退出帧283有保存及生命周期155.977ms、截图256.637ms，必须从修复帧分开。

本场启动2780.882ms：世界准备767.198ms、显示658.999ms、音频416.853ms、Scene 初始化364.222ms、文字预热305.185ms。不能用该场替换历史首场5.604秒结果，也没有证据将历史差额全部归给世界构建。

## 隐藏成本与后续优先级

`WorldGeometry::build` 为每个地形 quad 重算四个角点。相邻 quad 的角点重复，而 `base_height` 每次对六地点计算距离并重算各地点的固定 `natural_height`，即使权重为零也保留这次指数／三角函数计算。这是固定六地点的常数热点，不是随动态模型数增长的无界 `O(n*m)`。缓存固定地点自然高度、缓存当前永久地形的格点，有明确的复用机会；需验证不同修复地形及摘要逐位一致，不能未经测量认定它占全部基础世界时间。

`CharacterGeometry::build` 遍历各闭合体的三角计算包围盒。真实世界体范围互不重叠，合计为线性；公共接口允许重叠的人工体，所以任意外部故障输入不具备相同复杂度保证。BVH 每层重新扫描该子树的三角包围盒，并用 `nth_element` 划分，通常为 `O(n log n)`，未发现真实输入按每个闭合体扫描全部三角的隐藏乘积。`ModelGeometry::load` 的拓扑校验按 primitive 建边映射与并查集，主要为 `O(n log n)`，发生在模型加载期，修复候选不重新加载模型。

已确认的更直接重复为：Game 事务完整 `build + attach_models` 后 Scene 再执行一次；同时 `build` 为基础角色／肩／互动／射线建树，`attach_models` 合并模型后又为四类对象建树。优先保留成功且来源匹配的候选供 Scene 使用，再考虑把基础／附加建树合并，能维持几何质量而减少重复计算。候选移交需另验复制隔离、呈现代／模型来源失效、上传失败重试、失败原子性和同代保存；本报告没有批准尚未实施的候选移交。

下一步须完成其余设施的分项与 profile-off 对照，关联原生身份、同源 ELF、实际一次扣料／反馈／退出，再对实现后的主机、Web、双包和同源真机重新验收。实体体验、玩家自主完整闭环、全部供能渲染及 G07 均保持未完成。

## 后续候选复用源码独立审查

主 Agent 已继续实现候选复用，本节独立审查新实现，与前述插桩基线分别记录。当前源码审查通过，未发现可达的事务原子性、所有权或 Scene 失败重试缺陷；专用回归、完整候选构建和优化后的真机数据仍由后续验收闭合。

| 新实现受审查文件 | SHA-256 |
| --- | --- |
| `game.cpp` | `8cfc9fc42bbcbba0cc7b6d3e7ebd90a987f9d3904c207d72f4fd9a8c2aab57e1` |
| `game.hpp` | `0e8b1aed7843264bade604afc1a96ba984ba7b943e0479845f519c1b3a2a32d0` |
| `scene.cpp` | `a95df98080b3cf8613111348b1e8e62288dbe08b4f8790e3487a4908ba278439` |
| `scene.hpp` | `2b7c8a89a77f5f1424bf3f345edfcae1b96b52296f5ceaaa2c71a8ddc526ddde` |
| `world_geometry.hpp` | `d22f939d641e56aae025d3c3fdbe485c298270bf6f28c982fd1a0f0677bc5ecf` |

`Game::perform` 仍先在独立世界完成全部几何及安全落点检查，随后提交权威 State，最后才登记待交付候选。失败的候选、无落点或 State 提交失败均不会登记新对象。修复调位引起的 `clear_presentation` 发生在登记之前，避免误清成功候选；原 Scene 世界保留至同步，材料仍只扣一次。

`PreparedWorld` 用 `shared_ptr` 持有完整 CPU 世界，但自定义复制构造和复制赋值明确不复制候选，原 Game 的对象不会被保存或探针副本消费；移动则转移所有权。原生异步保存的 `Game snapshot = game` 获得相同快照及呈现字段而没有大几何副本。新游戏及成功恢复经 `clear_presentation` 清理；安全返回递增呈现代使旧对象不可取用。未变化的库存、游戏时间、面板停留和反馈开始不改变永久几何，允许继续复用。

`prepared_world` 检查当前绑定世界与来源地址、呈现代、当前永久 revision，以及五个模型源地址。按值相同的另一个世界或模型不被视为原来源。Scene 持有固定模型，候选只借用这些同源输入，不写入快照。模型内容原地修改而地址不变不在该身份检测覆盖范围；正式运行中 Bob 模型加载后保持不变，动态设施只改变刚体时相。

Scene 首先只读借用候选，使用原顶点上传全景和近景，然后成功构建镜头；任一上传或镜头失败不会移动候选或发布新世界，随后可以同代重试。最终 `take_prepared_world` 移动完整世界至原地址，CharacterGeometry 的成员地址保持稳定，旧 Game 指针继续指向同一 WorldGeometry 成员，不需要绑定候选临时地址。所有候选元数据读取均位于消费之前，没有消费后使用悬空引用。`prepare`／`rebuild_world` 改用明确的 `Game &`，没有 `const_cast`。

Scene 未使用 `take_prepared_world` 的布尔返回值；目前首次身份验证至消费之间没有 Game／source／models 的修改、外部回调或并发路径，所以相同检查必然仍成功。该不变性满足当前同步实现，不构成本轮可达缺陷；未来若加入异步提交或回调，必须在发布前处理再次验证失败，不能沿用这一推断。

## 三设施插桩开关基线对照

已独立读取 `baseline` 下三设施 profile-on／profile-off 的六份聚合指标及六份 profile 数组。profile-off 三场数组均为空，长操作仍重复出现，说明主要停顿不是开启插桩才产生。下表是短诊断场的实际最大帧，不是严格同帧相减的随机重复基准；输入时序和机器状态可能不同。

| 设施 | profile-on 最大帧 | profile-off 最大帧 | on 事务 CPU 世界 | on Scene 世界 | on 落点验证 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 苗圃 | 1501.940ms | 1483.156ms | 657.352ms | 802.782ms | 0.101ms |
| 风轮 | 1449.456ms | 1447.238ms | 638.676ms | 774.482ms | 0.152ms |
| 中枢 | 1502.789ms | 1436.684ms | 663.686ms | 790.907ms | 1.219ms |

三场事务 CPU 世界分别为基础264.410／255.831／277.804ms及附加392.932／382.835／385.872ms；Scene 再构建的基础231.282／266.882／263.803ms、附加417.955／371.030／386.117ms。镜头分别114.620／101.830／105.341ms，网格提交26.668／22.963／25.630ms。子 `transaction_world` 总量与父 `candidate_build` 差分别0.106／0.116／0.107ms。由源码重复路径和三设施数据共同支持 CPU 世界重复构建为这批修复停顿的主要来源；优化后应仍保留剩余一次CPU世界、镜头和提交等成本，不提前写为全部长帧已解决。

三场原始输入／回执、快照、原生身份及开关配置均在 [baseline 目录](../p07/evidence/device-frame-cost/baseline/)。本复核作者仅核对本地计时数据和源码，完整设备关系审计由相应设备验收负责，不能以这里的六场表代替全部生命周期与交付验证。

## 独立分析工具与首批优化后数据

本复核作者新增 [标准库分析器](../../../games/energy-island/scripts/analyze_frame_cost.py)。它只读取本地证据，复用旧独立分析器的快照、PNG及原生身份解析；两份分析代码的 SHA 均写入结果。默认计划为前后各三设施开启／关闭插桩共12场，加完整 Replay 和三生命周期场，共16场；`--labels` 子集明确输出 `passed_selection`，不冒称计划全完成。

工具核对原日志与全部汇总/profile、下载长度／SHA及原远端同SHA、唯一原生 PID／监督／UID／NoNewPrivs／TracerPid／ELF、同boot启动前偏移后的 Launcher 唯一0、快照独立 FNV／current=final、一次材料／反馈及关闭时无profile。优化后开启短场额外要求实际 `candidate_reuse` 且 Scene 基础／附加阶段各小于2ms；完整 Replay、FN、TERM、继续源和菜单退出按各自实际字段验证，不以短场P99作为无截图负载门槛。工具不自动审计正式安装与最后清理。

本机先运行 baseline 六场子集，独立通过4437项关系检查；after-01 三个开启场子集独立通过2448项。工具还在内存中破坏候选复用标记、CPU阶段、off日志、同长度存档材料和原生 ELF，五类均被拒绝；Python 编译与差异格式检查通过。检查数表示字段关系，不代表独立玩家情境数。默认16场完整结果待证据收齐后单独执行。

| 优化后开启场 | 实际最大帧 | 一次事务世界 | Scene 世界 | Scene 基础／附加阶段 |
| --- | ---: | ---: | ---: | ---: |
| 苗圃 | 812.564ms | 636.134ms | 137.997ms | 0.002042／0.000584ms |
| 风轮 | 888.419ms | 705.236ms | 136.602ms | 0.001167／0.001167ms |
| 中枢 | 840.268ms | 666.788ms | 145.380ms | 0.001166／0.000584ms |

三场均使用实际候选，Scene 额外一次 CPU 建树已消除，剩余一次事务、镜头与上传成本仍明显。优化后的关闭插桩、完整 Replay、生命周期与交付不能由此表代替。前后候选的字体生成器扫描了新增文字，字体多一个字形；这项资源差异已纳入限制，不把两候选写为除ELF外资源全部逐字节相同。

## 完整16场最终工程复核

完整 Replay 与三生命周期证据收齐后，主 Agent 运行默认分析器，初次 [完整独立结果](../p07/evidence/device-frame-cost/independent-analysis.json) 为16场全部通过、11178项关系检查。本复核作者再次只读执行默认分析，16场继续通过，全部 `cases` 与 `comparisons` 与初次归档逐字段相等，分析器和旧解析器 SHA 也一致；清理期间追加的两个调用／最新基线文件使此次检查数成为11184。检查数变化来自新增原档基线调用，不是增加或替换成功场。主 Agent 应在设备操作结束后刷新结果的输入 SHA；本次独立复核没有覆盖或重开任何场。

最终受测 ELF 为 `91a26eefc5eb31a73d969c6a27ad4113c425d3799aaa0b6b2de28731fd4f9e7c`，原生包 `6d7e47e6e0fb782b982a0f6a1b525a6ff757a2f146797741c5c16b259e86468b`。本复核直接读取当前构建 ELF 和原生包内 ELF，与实际受测候选一致；Web 包为 `0e69f367891e55441827b7628e5bcddaec7fb33afee1d5ba1c7ef9c7b3087d89`，包内 `game.wasm` 为 `9456b850f6de08430bfca4b58c323d43c116da53127e1cd9d8e100f0a1be1ae1`。不把这项字节核对当作 Web 功能测试或正式安装证明。

| profile-off 修复短场 | 基线实际最大帧 | 优化后实际最大帧 | 各独立场最大帧下降 |
| --- | ---: | ---: | ---: |
| 苗圃 | 1483.156ms | 798.719ms | 46.15% |
| 风轮 | 1447.238ms | 825.188ms | 42.98% |
| 中枢 | 1436.684ms | 847.174ms | 41.03% |

表中的下降是各次独立短场最大帧比较，仍含输入、菜单和退出截图，不声明严格统计显著性或纯渲染负载。优化后开启场退出帧分别为307／305／336，总量306.535／269.347／276.246ms，其中截图274.476／237.280／248.039ms；它们与812.564／888.419／840.268ms的修复最大帧分开记录。关闭插桩没有分项日志，不推断其某一帧的截图或 CPU 分项值。

优化后无截图、音频及真实保存启用的完整 Replay 为9427帧、generation70，六地点、四修复、两营地升级、四记录和结尾事实全部成立，0fallback。P95／P99为33.4／33.5ms、最长798.122ms、启动2710.638ms，报告最大 RSS212972KiB、独立运行 HWM213432KiB、最小 MemAvailable584004KiB；峰值120绘制提交／95400三角。`current` 与 `final` 原字节相等，previous有效。自动事务直接结束仍未触发首次结尾声音，反馈汇总 `ending=0`，不能写成完整玩家菜单结尾体验。新场帧数和代数不与旧9424帧或其他候选混用。

`life-core-lifecycle` 的两次 FN 失焦／恢复世界时间差33ms，实际 Pause 输入存在，TERM至原生及监督退出803ms；普通继续861ms。继续场 previous逐字节等于 `life-core-lifecycle` 的final，修复及结尾首次反馈均0，没有重播。`life-core-menu-exit` 经常规Pause菜单与唯一Launcher0结束，没有终止组合键。所有16场均重新核对同boot、原生ELF／PID、实际Launcher0、当前档／final及独立FNV，原正式两档在每次已记录基线保持原值。

以上通过表示候选复用源码、同源工程行为与数据关系成立。剩余约0.8秒修复长操作、第一次冷启动变动、全部供能渲染、玩家自主完整按钮闭环及实体屏幕／手柄／听感仍待继续；G07未通过。最终临时ID清理、正式原包安装和已安装payload／原档审计由主 Agent 另附实际证据，本分析器和本节不提前批准这些交付步骤。

## 格式收尾与最终源码

受测候选登记的 `game.hpp` SHA仍为上文 `0e8b1aed…`。收尾仅把 `PreparedWorld` 空复制构造的大括号另起行，当前 SHA为 `fea58cf35a8785199714497b502ed75c4587cabb67a842bb855180a9f6df1a50`。本复核在内存中将这一个格式片段还原，所得 SHA精确等于受测登记值；其余 `game.cpp`、`scene.cpp/hpp`、`world_geometry.cpp/hpp` 和 `performance.hpp` 六项当前 SHA均与受测登记值一致。源码审查表保留历史，不手改受测来源记录。

当前重新构建的原生 ELF、双包及包内 wasm仍是上述相同字节。专属 [候选复用独立探针报告](p07-geometry-reuse.md)已按最终 `game.hpp` 重新验证888项、38次移交及12注入上传失败；本复核读取其最终来源与范围，没有把 CPU／GPU观察器当作真实设备表现。

## 设备操作结束后的最终冻结与交付回执

主 Agent 完成全部设备操作后再次冻结 [完整独立结果](../p07/evidence/device-frame-cost/independent-analysis.json)，最终为 `passed`、16场、11188项检查、`all_planned_complete=true`。本复核逐一重读结果 `inputs` 中的所有文件并重算 SHA，全部与最终登记值相等，没有新增／变化的已读取文件。本节以最终11188为准，前文11178／11184保留为采证与清理阶段的历史记录，不将它们作为最终冻结输入。

本复核只读解析主 Agent 的 [正式上传SHA](../p07/evidence/device-frame-cost/reuse/frame-cost-formal-transfer-sha.json)、[正式安装与已安装payload](../p07/evidence/device-frame-cost/reuse/frame-cost-formal-install.json) 和 [最后只读审计](../p07/evidence/device-frame-cost/reuse/frame-cost-final-audit.json)，没有再次访问设备。上传文件远端SHA为原生包 `6d7e47e6…`；实际 `gizlet install` 返回0，命令从已安装的 `payload.sqfs` 提取ELF并核为 `91a26eef…`。实际manifest为正式ID、0.1.0、app、aarch64/lite、runtime1与 `bin/energy-island`。该命令没有启动正式游戏，本地安装不能写为公开发布或商店下载安装运行。

最后审计原命令包含 `set -eu`，检查临时profile既不存在也不是符号链接、`/tmp/energy-island-frame-cost-*` 为空、按真实Native执行参数匹配的进程为空、input／awake工具进程为空，并读取完整输入设备与应用列表；请求返回0。实际输出无 `energy-collision` 测试设备或临时ID，正式游戏仍在列表，同boot，原正式current／previous仍为 `f75ff4b6…`／`e77f923e…`。这些结论来自原命令中的负向条件与实际输出，并非仅凭“退出0”推断没有残留。

[初次全量ps观察](../p07/evidence/device-frame-cost/reuse/frame-cost-final-audit-initial-full-ps.json) 保留。该输出包含观察命令自身文本，不能按宽泛文本匹配判定仍有Native／测试工具；最终审计改按实际执行参数匹配，原场和原日志没有删除或改写。

最终源码复核、16场工程关系、原档保护与主 Agent 本地交付回执均通过。约0.8秒修复长操作、冷启动品质、全部供能渲染与实体／玩家体验仍继续，G07未通过；本报告未批准公开发布。
