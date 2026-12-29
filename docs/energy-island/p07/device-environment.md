# P07 环境候选同源真机验收

2026-12-30，P07-02.03／P07-03.03；生产实现 `f234405`，正式版本0.1.0。设备为R36S／Gizlet OS v0.36.0、aarch64/lite、640×480。沿用已完成[本机／Web验收](environment.md)的同一候选，没有修改生产代码或重建包。G07完整品质与实体体验仍未通过。

## 身份与运行方法

原生包SHA-256 `c4eb05b5c6efaced703c5b1c7b9330e5aec089bd27c2da0848b2822cfeb99358`，ELF `c8974f5109063ac130b5652e4a4da3611efa473222666cdaefa06502e45bbfe1`。临时合集包 `7da43d3a36b3fd40f6b85f7c72ace00623508be3462ac1383a54f32421fa6992` 只改变临时manifest／入口／CHECKSUMS，添加诊断脚本和合法种子，原始payload逐字节相同。所有场由正常 `gizlet install`、root SSH `gizlet start` 交给Launcher。

长场实际PID537677／监督537671、UID/GID20019，运行中ELF再次实算为c897；包位于ro,nosuid,nodev的SquashFS，NoNewPrivs=1，原档不参与临时ID测试。身份见[运行记录](evidence/environment-device-replay-identity.json)、[合集记录](evidence/environment-device-bundle-candidate.json)与[远端合集哈希](evidence/environment-device-bundle-remote-identity.json)。

全部场启用音频、真实保存与30 FPS。自动路线固定50ms模拟，无请求截图；自然输入／菜单与显示场AUTOPLAY=0。七份种子的材料100、前置地方修复／营地／供能属于诊断输入，不能算作玩家取得。普通继续使用实际上一场保存，清除DEBUG_STATE／CAPTURE_SAVE，真实走原生Saves.load和标题菜单；与显式capture种子分开。

## 完整自动路线

| 指标 | 实际结果 |
| --- | --- |
| 帧数／启动 | 8425／1749.139ms |
| P50／P95／P99 | 33.4／33.4／33.5ms |
| 最长帧 | 136.055ms，完整保留，未归因 |
| 报告最大RSS／运行采样HWM峰 | 159628／160060KiB |
| 运行样本MemAvailable最小值 | 624848KiB，约610MiB |
| 峰值调用／实际提交三角 | 124／95472 |
| 最终静态几何 | 20208三角，与实际动态提交分开 |
| 最终成果 | current=final generation78，previous77；三地方／中枢、两营地升级、四记录、结尾 |
| 反馈总计 | 6次修复／3次先兆／18次地方声；结尾音事件0 |

current与final逐字节相同，SHA-256 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；previous为 `1d2d1bec87889f4e127face8bb41829bbfc8122555a5e78912e54383355d86f7`。长度与FNV独立通过，地方声最小间隔2.549游戏秒。两条有应用进程的运行采样用于HWM／余量；第三条已退出样本615256KiB不计运行余量。GPU样本为480／300MHz，未调整频率或governor，不称零增长或长期无泄漏。

长场boost请求为空，不能代表所有供能组合或玩家完整菜单；AUTOPLAY会绕过失焦冻结，本场没有FN验收。未请求截图时screenshot_ok默认true，不计截图成功。见[日志](evidence/environment-device-replay.log)、[指标](evidence/environment-device-replay-metrics.json)、[采样](evidence/environment-device-replay-samples.json)与[完整机器报告](evidence/environment-device-report.json)。

## 实际菜单、回访与画面

| 场景 | 实际操作与证据 |
| --- | --- |
| 苗圃修复／停供／FN | 未修种子上A检查、A确认，面板等待3.2秒不播放反馈；B返回后一次1.2秒反馈。真实菜单关闭Sun共享余量，移动至渠旁、Pause恢复、系统FN、Companion阅读后SIGTERM。库存100→96/98/100/99/99，仅Sun修复／export0，generation2；current=final，SIGTERM应用与监督728ms结束，Launcher0 |
| 苗圃普通继续 | 使用上一场真实档，通过正常标题A继续，130帧无修复重播；材料、修复、停供与水纹保留，previous恰等于上一场final。截图为世界近景，非标题远景 |
| 中枢修复／回应／菜单退出 | 三地方已修来自合法种子，实际菜单只提交Core费用100→100/94/100/98/97；真实接听与两页确认触发一次结尾事件。generation2，菜单“保存并退出”、current=final和Launcher0成立 |
| 中枢普通继续 | 恢复上场实际current／previous原始字节，正常Saves.load与标题A继续，97帧无修复／结尾重播；斜侧世界图缓冲节点和塔顶琥珀灯可辨，结尾事实保留 |
| 修前／归家显示 | 未修苗圃沿实际左轴移到渠旁，无外渠水纹／修后苗床；归家路标两侧各独立Launcher场，立体箭头与蓝绳可见。均为合成状态的实际设备渲染，不是玩家采集或实体屏幕照片 |

苗圃FN日志focus off为6.384、on为6.417，世界时钟只差0.033秒；修复反馈总计仍1，Companion实际进入13。自然苗圃完整3890帧（含菜单／系统等待）、中枢458帧及其他显示短场的254～329ms长帧包含截图／系统／保存，不混入纯性能长场。

见[苗圃实际操作](evidence/environment-device-garden.log)、[FN后记录](evidence/environment-device-garden-after-fn.log)、[苗圃继续](evidence/environment-device-garden-continue.png)、[未修苗渠](evidence/environment-device-garden-before.png)、[中枢继续](evidence/environment-device-core-continue.png)、[归家正面](evidence/environment-device-home.png)与[背面](evidence/environment-device-home-back.png)。前景树仍挡住部分苗床／渠，默认正向目标栏仍可能遮塔顶，未批准完整镜头品质。

## 四请求争三供能的差异负载

| 场景 | 帧／P99／最长 | 调用／提交三角 | 已验证范围 |
| --- | --- | --- | --- |
| combined | 1800／33.5／37.951ms | 87／73544 | 四请求，Workshop／Garden／Wind激活；距Sun／Core各23.43米 |
| coast | 1800／33.5／42.934ms | 88／71340 | 四请求，Tide／Workshop／Garden激活；潮闸地方声24次与勘测相关区域 |
| wind | 1800／33.6／59.351ms | 112／92140 | 四请求，Wind／Tide／Workshop激活；风轮地方声24次与已修安全桥 |

三个场各自current=final、Launcher0、音频初始化成功，无请求截图。combined依据实际State距离与冻结Scene条件推导水24＋灯60共84活动三角／1提交；设备测得的是总73544提交，未测GPU单层计数。另17帧combined-view实际HUD显示87 calls／73544 tris，含截图成本，不算负载长场。诊断前置与静止场不代替玩家供能操作、全部顺序或量产最大内容规模。

## 初期失败、清理与正式安装

初次RemoteOps整包上传发生frame I/O deadline，outcome=unknown；后续install／clear／start在environment阶段被manager_busy拒绝，没有执行。恢复后只读确认文件未落盘／临时ID未安装，改SSH限速512Kbit/s传输，合集123.37秒完成、远端7da哈希匹配。第一次合集启动因诊断模式文件600、应用用户无法读取而Launcher1；改644后才启动上述成功长场，失败不混入预算。归家初次收集脚本误要求首档必须有previous，修为可选后重新／补收显示场；没有游戏崩溃。原始失败保留于[调用记录](evidence/environment-device-live-calls.jsonl)和[first-launch-failure](evidence/environment-device-first-launch-failure.json)。

临时input、awake新旧三个helper均退出0；event4清理前后held_keys=0、轴为0，QA设备／socket／ready消失，临时ID与其两档／测试文件已删除。正式原包SSH125.48秒完成、远端SHA为c4eb05，经正常gizlet install更新正式ID；只读临时挂载再次实算安装ELF=c897，已卸载临时挂载。普通游戏两档前后仍为18691263…，正式游戏未启动。见[清理与安装](evidence/environment-device-cleanup-install.json)、[正式原包远端哈希](evidence/environment-device-original-remote-sha.json)与[独立复核](../reviews/p07-environment-device.md)。

本轮12个成功场、32份运行快照／7份诊断种子、8张实际渲染图及原始调用／候选／清理身份已归档。当前候选工程真机验收完成；实体按键／屏幕／扬声器耳机、玩家完整闭环、全部供能顺序、机械归位／动作混合、镜头／建筑遮挡继续后续P07。G07、量产、完整第一版和公开发布未通过。
