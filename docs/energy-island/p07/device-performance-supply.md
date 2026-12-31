# P07 分帧寻路／碰撞／供能同源实机验证

2027-01-01，用户确认掌机上线，接续源码 `9aabf56`。本批20个选定场景通过Launcher同源工程验收及独立19578项关系核算，当前原版候选已本地安装，正式两档保持原值。首次启动与修复长帧、实体体验及G07仍待后续，不把自动工程结果当作正式品质完成。

## 来源、恢复与隔离

先配置RemoteOps `192.168.43.201:8022`并读取实际环境：Gizlet OS v0.36.0／Debian13／aarch64／640×480，boot `e1f9bada-5062-46ee-9a49-96c7eb8e9e01`。没有旧能源岛测试进程；旧preflight-awake只有未运行残留文件。Launcher日志开始4399字节，各场按本boot启动前字节偏移核对唯一starting／finished0，原生TracerPid0，没有附着调试器。

原正式两档先下载并核对SHA、长度及FNV：current `f75ff4b65951abc2d1715bd7d5308e13b390db535d27810e2837a482018f212e`（1780字节），previous `e77f923e9787382f15924ec54371ee9d72c3487c8f7daffdc03a315453045ce5`（1782字节），均14代。每次启动／结束比较本boot和两SHA，正式档不参与诊断。

| 对象 | SHA-256 |
| --- | --- |
| 正式原生包 | `265e648eb91f6c8665876509afa159b856d28bab3ac252a2a4788da85fecdcc0` |
| 受测／正式已安装ELF | `0038e4682bc1b60717b1d2ef4c34a586f7edb5dc3a47118d97f615b51b925663` |
| 临时包装包 | `3a9edbad791f484b12b8c08d9385c0d7bebed5fc93b6421346364fe1e8b26b7f` |

临时ID `io.github.jark006.energy-island-performance-validation` 使用新目录与 `/tmp/energy-island-performance` 前缀。临时包装只新增入口和26同源诊断种子，原ELF与原资源逐字节保留；种子前置／库存不算玩家成果。正常 `gizlet install` 返回0后，由root SSH `gizlet start` 交给Launcher。实际受测UID20021、NoNewPrivs1、TracerPid0和挂载ELF0038均从运行采样取得；虚拟输入及1800秒有界唤醒工具另行编译、上传并核SHA。实际输入映射swap_ab=false，east=A／south=B，FN只走系统。

[完整计划与选择](evidence/device-performance-supply/matrix-plan.json)包含1完整分帧Replay、16短场、3供能负载。20场current=final逐字节相等，12份选定场previous完整，全部59份本批快照（含原档与retired）独立核对长度和FNV通过，16张选定短场PNG为真实640×480设备渲染。所有原始调用、输入、运行采样、截图、快照和Launcher回执在[本批证据](evidence/device-performance-supply/README.md)。

## 完整实际Game路线与无截图负载

| 场景 | 帧数 | P95／P99 | 最长帧 | 报告maxRSS | 独立HWM峰 | 运行MemAvailable最小 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 分帧Replay | 9424 | 33.4／33.5ms | 1442.332ms | 214964KiB | 215340KiB | 576320KiB |
| combined | 1800 | 33.4／33.5ms | 64.930ms | 180484KiB | 180884KiB | 620584KiB |
| coast | 1800 | 33.4／33.5ms | 65.928ms | 180504KiB | 180836KiB | 626744KiB |
| wind-load | 1800 | 33.4／33.6ms | 48.977ms | 180448KiB | 180876KiB | 625068KiB |

Replay启用音频与真实保存，固定50ms模拟、无截图，以实际complete退出，不沿用8425帧旧断言。9424帧／generation70完成六地点发现、四修复、两营地升级、四记录和首次结尾，0fallback；峰值120绘制提交／95400实际三角。角色聚合查询峰5.120ms，镜头查询峰2.823ms；终点镜头blocked=false，角色eye／target有限。较慢设备会改变分帧等待及可再生节点选择，不要求本机8520帧或旧78代。自动事务仍不代替玩家逐次按钮闭环。

三负载均1800自然帧、固定步长0且无截图，三个请求顺序的前三项实际供能，第四项等待；不把三个代表性渲染组合写成全部排列的帧成本穷举。常态分位数满足P06参考，最长帧逐场保留；5分钟级样本不声明长期无泄漏。

## 实际输入、几何与生命周期

棚屋斜视／环绕、棚下小跳、免费返回、四设施真实菜单修复、Pause／系统FN／SIGTERM、普通标题继续／菜单退出、空中暂停、双向双右轴与结尾回看均收齐。四修复实际A打开／确认，面板等待并重复确认，B回世界一次反馈；各场只有一次费用和一次修复反馈。最终库存：苗圃96/98/100/99/99、风轮97/96/100/99/98、潮闸98/95/100/99/98、中枢91/83/100/95/92。中枢种子已消耗三地方前置成本，按真实种子扣料，不误按100起始量。

FN前后世界时间1.208→1.242，差34ms，没有补入1.8秒系统菜单驻留。原生及监督进程SIGTERM结束分别1040ms／普通继续930ms，均低于3秒；继续场previous等于来源场final，修复与结尾首次反馈不重播。常规退出通过菜单，无退出组合键。

开放位置X小跳后暂停，实际脚点升高0.5792207米，快照与Pause对应；右轴正／负输入产生yaw -1.20034099/+1.20012403、pitch -0.064999997/+0.579999984，两个轴均反向。结尾修复／两页确认及重复回看，首次ending仅一次，材料与历史不重复提交。这些为虚拟手柄经过真实系统和原生游戏的结果，实体手感／听感仍待实际反馈。

新wall-contact从中枢默认站位持续向北3秒，实际仅前进3.4139023米（无阻挡应约9.6米），0fallback；同一Native最终位置的[CPU几何引用](evidence/device-performance-supply/device-run-20270101-0038-wall-contact-geometry-check.json)证明胶囊无穿入、前方0.16米静态扫掠hit且converged。实际输入／位移与离线引用分别记录，动态contacts=0不代表没有静态阻挡；不据一场证明全部连续路径品质。

真实图复核可见中枢灯、人物、砾和完整中文信息；[中枢恢复图](evidence/device-performance-supply/device-run-20270101-0038-core-lifecycle.png)与[腾空暂停图](evidence/device-performance-supply/device-run-20270101-0038-hop-freeze.png)保留。图片观察不代替实体屏幕可读性和操作体验。

## 已确认成本与未决品质

新临时ID首场启动5603.831ms，后续约2.7–2.8秒。四修复确认场最长帧1421.253／1443.021／1433.156／1464.435ms，含修复的结尾场1469.118ms。短场含输入、菜单和退出截图，不混入无截图长场；修复关联的1.4秒量级长操作重复出现，不能声称所有卡顿已解决。聚合数据不分开CPU候选构建、Scene重建／GPU上传和保存等待，下一批先分项定位，再决定候选复用或其他优化。当前不能宣称真机导航每帧≤2ms。

20场表示工程行为／数据关系通过，G07、正式性能品质、玩家从零自主按钮闭环、所有供能排列的高负载、实体摇杆／按钮、扬声器／耳机听感仍未验收。

## 原失败保全与独立复核

原wall-walk路径实际自由前进9.592米，没有碰到目标实体；原断言还误要求只在pressed时输出的日志回显纯轴输入。该场保全并retired，新增正确静态实体路线独立验证，没有重开原标签。原ending-menu确认后回Facility，脚本遗漏B回世界使START没有打开Pause；原场到6000帧上限结束，保全全部日志／快照／Launcher0并retired。修正输入后另用 `run-20270101-0038-fix1-ending-menu`，一次修复／结尾／回看／普通退出成立。

[独立标准库分析器](../../../games/energy-island/scripts/analyze_device_performance_supply.py)与[复核报告](../reviews/p07-device-performance-supply.md)通过20选定场、19578项关系检查、59快照及交付审计。短场samples列表被等待函数覆写后，从原始同label调用恢复已有首次采样，未补造；短场独立HWM只说明启动期，4长场运行期HWM与原生rusage分列。两个retired不混入成功数，初次分析器误判记录保留。

## 本地安装与清理

正式原包再次通过正常ROOT CLI安装，返回0，正式ID／0.1.0／aarch64/lite／bin/energy-island正确。对已安装 `payload.sqfs` 直接只读提取ELF核SHA0038，见[实际安装](evidence/device-performance-supply/install-formal.json)及[已安装ELF](evidence/device-performance-supply/formal-installed-elf.json)。Agent没有启动正式游戏，交付时两档仍f75/e77；临时验证不能冒充正式ID实际游玩。

临时ID正常卸载、input／awake及测试文件清除，额外按nofollow语义删除该临时profile（含Pulse symlink）、原包副本与旧preflight文件。最终[只读审计](evidence/device-performance-supply/final-audit.json)为0：无临时profile、socket、测试/tmp、临时／正式Native进程或energy-collision虚拟设备，boot与原两档不变。没有绑定、上传或切换Store渠道；本地安装不是公开发布。
