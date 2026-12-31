# P07 候选世界移交独立复核

2027-01-01，接续 `37557e2`。主 Agent 实现性能分项与候选移交；本审查者没有修改被测生产源码，只完成只读调用链审查及独立观察器探针。最终 **888 项检查、0 失败**，支持保留候选移交实现；本报告不批准 G07。

## 来源与证据

[独立探针](../../../games/energy-island/scripts/test_geometry_reuse.py)复用既有 `test_geometry_contract.py` 的渲染观察器，实际链接当前 `Game`、`WorldGeometry`、`Scene`、Bob 解析和公共数学代码。观察器记录真实 `upload_mesh` 输入及绘制句柄，并在指定上传处返回失败；不替换候选生成、事务规则或碰撞查询。

[最终结果及全部输入 SHA](../p07/evidence/frame-cost-host/reuse-format-final-results.json)、[最终执行日志](../p07/evidence/frame-cost-host/reuse-format-final.log)与[最终 stderr](../p07/evidence/frame-cost-host/reuse-format-final.stderr.log)已归档。编译前后全部被测源码、模型及探针 SHA 一致；归档前再次核对工作区仍完全一致。结果 JSON 的 SHA-256 为 `208e73565194216662a4e0a5d27d221c076a3ae26f7548472e3bd3436e30e740`。

收尾仅把 `game.hpp` 中 `PreparedWorld` 空复制构造函数的大括号按协作规范换行，没有语义变化。格式调整后重新编译并执行同一独立探针，仍为888项检查、六修复顺序、38次移交、12次上传故障与0失败；最终日志与结果 JSON 逐字段一致。此前[格式调整前的888项结果](../p07/evidence/frame-cost-host/reuse-results.json)及执行日志原样保留，核心输入表以此次格式重验为准。

| 核心输入 | 最终 SHA-256 |
| --- | --- |
| `src/game.cpp` | `8cfc9fc42bbcbba0cc7b6d3e7ebd90a987f9d3904c207d72f4fd9a8c2aab57e1` |
| `src/game.hpp` | `fea58cf35a8785199714497b502ed75c4587cabb67a842bb855180a9f6df1a50` |
| `src/scene.cpp` | `a95df98080b3cf8613111348b1e8e62288dbe08b4f8790e3487a4908ba278439` |
| `src/scene.hpp` | `2b7c8a89a77f5f1424bf3f345edfcae1b96b52296f5ceaaa2c71a8ddc526ddde` |
| `src/world_geometry.cpp` | `d62b396ad6eedc450bf5e6f1246c3abb14ebf57bc1e0e5b66f43d24eb7cdcf6d` |
| `src/world_geometry.hpp` | `d22f939d641e56aae025d3c3fdbe485c298270bf6f28c982fd1a0f0677bc5ecf` |
| `src/performance.hpp` | `64a49b321a20deebee2bd771a5849d2caeeafe44776b8cd48df2261556e55df0` |
| `scripts/test_geometry_reuse.py` | `4beb2ebce65d34693ff27b398551b43ae9648a55727abf4902d508162e71cec5` |

探针运行命令为 `python3 scripts/test_geometry_reuse.py`，使用 C++23／`-O2 -Wall -Wextra -Wpedantic -Werror`。执行时 `ENERGY_ISLAND_PROFILE=0`，没有连接设备、创建窗口或执行实际 GPU 操作。

## 审查结论

`Game::perform` 仍先用独立候选证明材料、永久事实和角色合法站位，成功提交后登记候选。`prepared_world` 同时核对当前绑定世界、原 source 地址、呈现代、永久 revision 和五模型源身份；不同对象即使具有相同顶点也不能代替注册来源。

`PreparedWorld` 成员自行处理复制：Game 的其他字段继续由编译器完整复制，副本清空候选；移动保留单一所有权。保存副本、合法落点副本与工具副本不会保留大世界或抢走原游戏的待移交对象。快照不编码此缓存。

Scene 从候选原顶点生成两份上传输入，先完成两 mesh 上传和镜头几何，再移动整个 CPU 世界并消费候选。单线程内这几步不改变 Game 的身份、revision 或呈现代，前后核验条件保持成立。任一次上传失败都保留旧 Scene 与候选，重试不会重新扣料。

活动设施的原件树保存本地三角，运动时相由查询读取；静态分件变换不随 `game_seconds` 或 `repair_flash` 改变。移交不会把转轮或闸板停在候选构建时的相位。未发现该实现的阻断缺陷。

## 独立探针范围

- 六种地方修复顺序，每种都实际完成两营地升级、三地方与中枢修复，共 36 次 Scene 移交；另有身份拒绝后重试与公开移交入口，共 38 次成功移交。
- 每次 Scene 移交检查全景及近景的原顶点缓冲地址，证明接收的是事务候选；与另行完整构建的世界比较 digest、revision 和全部顶点，逐 float 相等。实际上传顶点也与独立 CPU 参考相等。
- 首条完整顺序的六项事务分别注入第一次、第二次上传失败，共 12 次；旧世界 digest、revision、镜头数量、GPU 句柄与候选原缓冲均保留，成功重试后只消费一次。
- Game 拷贝构造与复制赋值保持完整快照、公开 UI／运动／反馈状态，副本不持有候选，原游戏候选保持可用。
- 同值异地址 source、同值异地址模型源及不同永久 revision 均拒绝移交；同 revision 读档、新游戏、赋值覆盖、绑定已证明 CPU 世界后的免费返回也使旧候选不可消费。`invalidations = 5` 是探针汇总分支计数，不表示仅检查五个身份条件。
- 失败上传、成功移交、重复消费及复制均不改变权威快照；实际事务只推进一次 generation，体力和稳定度没有额外恢复。

## 初次失败保全

首次编译时探针直接访问 `Mesh3d::mesh_` 私有成员，编译器拒绝；观察器改为经 `draw_mesh` 记录真实句柄，没有修改生产封装。[编译诊断摘录](../p07/evidence/frame-cost-host/reuse-compile-initial-failure.json)来自本会话工具输出；原始 stdout 未落盘、初次探针源码未冻结，因此该文件明确标注为摘录，不冒充完整原始编译日志或最终候选证据。

随后探针错误要求“旧 Scene 尚未绑定新 revision 时免费返回必成功”。原规则要求返回查询使用同代世界，这个前提不成立。保留[初次执行日志](../p07/evidence/frame-cost-host/reuse-return-initial-failure.log)与[原 stderr](../p07/evidence/frame-cost-host/reuse-return-initial-failure.stderr.log)，只把测试前提改为先绑定已经证明的 CPU 候选，再检验实际返回改变呈现代、旧候选失效。生产代码没有因该测试失败而改变。

最终 stderr 中 12 条“模型上传失败”来自有意注入的两类上传故障；最终结果 0 失败，初次失败没有混入成功计数。

## 尚未证明的边界

本探针验证 CPU 缓冲移交、规则数据和观察器中的失败重试，不提供新版掌机帧耗时、内存峰值、驱动错误或真实 GPU 上传耗时。它没有注入镜头构建失败或内存分配失败，没有测量 `ENERGY_ISLAND_PROFILE=1` 的输出与诊断开销，也没有验证实体手柄、屏幕、扬声器／耳机或玩家自主完整按钮闭环。

主 Agent 负责最终完整主机／Web／打包回归及同源实机分项测量；相应结果应关联其实际受测包和日志。修复长操作的剩余成本、启动首次加载、全部供能渲染负载、实体体验及 G07 继续各自验收，不能由本报告替代。
