# P07 环境线索与局部活动

P07-02.03／P07-03.03，输入为 `307f0ef`、[代表性切片](slice.md)与P02–P05环境叙事／修复规格。主Agent负责Scene、集成与交付；独立Agent分别复核设计和画面、制作CPU回归、拆分Bob水面。实现 `f234405` 已提交推送。本批完成本机／Web及同源真机工程验证，G07未通过。

## 玩家可观察的变化

| 内容 | 最终行为与约束 |
| --- | --- |
| 归家路标／撤离蓝绳 | 路标由记录 `(-21,25)` 指向渡口 `(-12,36)`，本地+X立体箭头正反两面均可见；已读只改变色彩。蓝绳以六段下垂绳和七根木柱接往渡口，避开手动台与三个自举入口，不增加任务导航、碰撞或奖励 |
| 苗渠 | 干渠保留接地渠床和两岸；修复后浅水与12道水纹运行。已修本地灌溉不依赖共享供能，停供与有效读档保留。模型内原水面也拆为独立 `water` 组，未修时不提交 |
| 风铃载体 | 未修风轮时静止，修后围绕固定悬挂点低幅摆动；停供仍活动，沿用原地方声景，不增加声音事件。种子盒、值班板、归家路标仍各有轮廓，阅读／挂点不改变 |
| 中枢缓冲灯与通信灯 | 未修时低亮、不连续弱脉冲；已修后四节节点稳定接续，塔顶灯平缓变化。状态仅取永久修复事实，关闭所有共享余量及结尾前后不撤销，不用灯亮代替结尾事实 |

全部活动查询 `game_seconds`，重复绘制同一时刻一致，暂停时随世界时钟冻结。Scene不提交修复／扣料，不修改State、反馈、保存请求或声音，沿用30 FPS、FN系统专用和菜单退出。

## 生产与成本

原 `sun-garden` 的 `core__water` 改名为 `water__surface`，管道／成熟叶片保留。Bob实际eval的69部件全部封闭、单组件、0 warning，preview已查看；GLB几何BIN与原版本逐字节相同，总3920三角不变：core2876／rotor1016／water28。PIPE、GLB、EIM和报告同步，来源与许可仍为原创CC BY4.0／生成器MIT。

蓝绳144三角、柱84三角、渠岸24三角和渠床12三角进入已有静态合批。箭头20三角，一次提交替换原两次路标提交。水纹24三角、中枢灯60三角（含塔顶12）合批，最多252顶点／84三角／1次活动提交；在设施34米外停止活动提交。这些是源码／CPU测得的成本，不是新真机帧预算。

## 本批验证

官方指南、参考与校验脚本统一使用默认分支提交 `a70f1e5bad84ff2441872714bd0200be826d4692`。版本仍为0.1.0，未发布、未改通道。完整身份见[来源记录](evidence/environment-provenance.json)。

| 验证 | 实际结果 |
| --- | --- |
| `./scripts/dev.sh test` | 1316内置／1847独立规则，330坏EIM／13坏GLB／11模型，27装饰遮挡／两苗圃状态，15音源／字体／图像以及两目标包全部通过 |
| `scripts/test_environment.py` | 归家方向误差0、双面箭头、绳与自举点净距约1.058米；水纹／灯／模型水面修复、全部停供、读档、暂停／只读快照、六距离边界及合批计数通过；CPU mock |
| 环境画面 | 中英20情境在640×480、1024×768、720×720共120张实际Scene诊断图，56张关键图归档；每场三帧、快照不变。包含读档苗渠、默认／斜侧塔灯、箭头双面、修前后／时间推进／停供／结尾 |
| 独立画面复核 | 三视口关键情境通过：箭头／蓝绳可辨，渠床接地，读档保留水纹，斜侧塔顶灯与缓冲节点可辨。默认正向塔灯仍有HUD遮挡，见下述边界 |
| Web | 同wasm的13功能／3控制／3切片／2隔离音频场全部通过，0 pageerror；普通页与官方隔离宿主均覆盖。真实菜单只扣一次料、反馈一次、笔记只读及保存退出成立；诊断材料不当作玩家采集成果 |
| 字体 | 当前源码两轮导出，fallback／字符集／font-report三文件字节完全相同；不覆盖旧阶段的重复导出报告 |
| 包与官方校验 | 原生 `c4eb05b5…`／ELF `c8974f51…`，Web包 `e5592526…`／wasm `d6bc2fb0…`，两包CHECKSUMS与四份浏览器结果身份一致；官方0 error／0 warning |

命令入口（游戏目录）：

```sh
./scripts/dev.sh test
./scripts/dev.sh test-web
ENERGY_ISLAND_CAPTURE_ENVIRONMENT_ONLY=1 ./scripts/capture_ui.sh 640 480
ENERGY_ISLAND_CAPTURE_ENVIRONMENT_ONLY=1 ./scripts/capture_ui.sh 1024 768
ENERGY_ISLAND_CAPTURE_ENVIRONMENT_ONLY=1 ./scripts/capture_ui.sh 720 720
```

环境开关优先于P07／旧Scene开关。原 `P07_ONLY` 仍只捕获32～55的粒子／砾情境；全量入口包含新增20情境。读档情境显式回世界后取景，不能用标题远景替代苗渠显示验证。

证据包括[统一测试](evidence/environment-validation.log)、[环境回归](evidence/environment-rules.json)、[图像索引](evidence/environment-ui-index.json)、[Web功能](evidence/environment-web-functional-results.json)、[控制](evidence/environment-web-controls-results.json)、[切片](evidence/environment-web-slice-results.json)、[音频](evidence/environment-web-audio-results.json)与[独立复核](../reviews/p07-environment.md)。诊断图与Bob预览不进入商店截图。

## 同源真机与下一步

此前离线会话的[待验记录](device-environment-pending.md)保留历史。本轮同源c4eb05／c897候选经Launcher完成8425帧P95=33.4／P99=33.5／max136.055ms，current=final78／previous77；三组供能负载各1800帧、真实苗圃／中枢菜单、FN／普通继续、12成功场／32快照／8实际图通过独立核对。临时ID／helper已清理，正式原包已安装、ELF再核对c897，普通两档保持1869；正式游戏未启动。见[同源设备报告](device-environment.md)。

默认正向Core取景时左上目标栏覆盖塔顶灯；斜侧图证明灯几何和状态可辨，未修复默认HUD／镜头问题。完整机械归位、角色动作混合、镜头硬裁剪／建筑遮挡、全部供能高负载，以及实体按键／屏幕／扬声器耳机与玩家完整闭环继续后续工作。P07父任务继续进行，P07-04～06、G07、量产及完整第一版未完成。
