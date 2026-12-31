# P07 分帧寻路与供能候选真机独立复核

2027-01-01，受测源码 `9aabf56`，正式原生包 `265e648e…`、包内 ELF `0038e468…`。主 Agent 负责全部设备操作；复核作者只读采证，新增标准库分析器和本报告，没有调用远程工具、SSH 或修改受测源码。

## 结论与证据范围

本轮选中的20场 Launcher 同源工程证据通过独立核算：1完整分帧 Replay、16短场、3供能负载。`run-20270101-0038-fix1-ending-menu` 通过 `matrix-plan.selected_runs` 单独选择，原 `wall-walk` 和原 `ending-menu` 两场保留为 retired，不计成功。全部场属于 boot `e1f9bada-5062-46ee-9a49-96c7eb8e9e01`，实际应用 UID 为20021，原生 PID／监督 PID、ELF、NoNewPrivs=1、TracerPid=0及本场 Launcher 实际开始／退出0均成立。

该结论表示采证关系与本批工程操作成立。1.4秒量级长帧、实体按键／听感、玩家完整操作与G07仍未通过；不能把20场数据一致写成全部性能和正式品质达标。最后清理、正式包安装和交付后原档审计已由主 Agent 提供实际命令与回执，并在本报告末尾独立核对。

## 可重复方法

在仓库根目录运行：

```sh
python3 games/energy-island/scripts/analyze_device_performance_supply.py
```

分析器默认读取 [实际计划与选择](../p07/evidence/device-performance-supply/matrix-plan.json)，支持 `--cases` 子集和 `--output` JSON路径；子集通过与全矩阵完成明确区分。输入为本轮 [采证目录](../p07/evidence/device-performance-supply/)，不连接设备。程序逐个核对原始日志与汇总JSON、下载字节数／SHA和原始 SSH 同SHA回执；快照独立重算长度与FNV，检查原生身份和同boot启动前日志偏移后的唯一开始／退出0，再核对各场实际行为。

本次20场及交付审计最终通过19578项字段关系检查，完整JSON见 [独立总结果](../p07/evidence/device-performance-supply/independent-analysis.json)。20对 current／final逐字节相等，12份选中场previous完整且代数不高于final；目录全部59个 `.save`，包括正式两档和retired保全文件，均通过长度与FNV。检查数量包含重复字段及PNG块关系，不表示相同数量的独立情境。原正式两档仍为 `f75ff4b6…`／`e77f923e…`，同14代，与最初MCP保全和每次基线相同。

短场的 `wait_finished` 曾覆写 samples 列表，只留下退出后采样。分析器初次只读samples误拒16短场，输出按本会话工具返回转存于 [初次分析日志](../p07/evidence/device-performance-supply/initial-analysis.log)，不是新开设备场。修正分析器从原始 `collision-device-calls.jsonl` 中恢复已有同label采样，并使用已记录的身份探测；没有补造样本。短场的独立 HWM大多只覆盖启动期，完整峰值另列原生 `getrusage`，不能冒称持续负载采样。四个无截图长场有真实运行期采样，单独汇总其HWM与MemAvailable。

## 完整分帧路线与供能负载

| 无截图场 | 帧数 | P95／P99 | 最长帧 | 报告maxRSS | 独立HWM峰 | 运行MemAvailable最小 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| replay | 9424 | 33.4／33.5ms | 1442.332ms | 214964KiB | 215340KiB | 576320KiB |
| combined | 1800 | 33.4／33.5ms | 64.930ms | 180484KiB | 180884KiB | 620584KiB |
| coast | 1800 | 33.4／33.5ms | 65.928ms | 180504KiB | 180836KiB | 626744KiB |
| wind-load | 1800 | 33.4／33.6ms | 48.977ms | 180448KiB | 180876KiB | 625068KiB |

Replay启动5603.831ms，9424帧／generation70，`replay_complete=true`，0fallback。六地点发现、四修复、两升级、四记录与结尾均从实际最终快照核对，不写死旧8425帧或78代。峰值120次绘制／95400实际提交三角。固定50ms模拟、真实保存与音频启用，不含退出截图；分帧搜索在较慢设备上可改变等待帧及采集路线，不能把本机帧数当作真机必须值。

三负载均为1800自然帧、固定步长0，请求列表与其种子相同，四项请求／三份供能成立。它们分别请求不同前三项，验证代表性供能渲染情境，未穷举所有排列的渲染帧成本。P95／P99满足P06参考分位数，但最长帧照实保留。聚合报告没有单项导航／候选构建／GPU耗时，不能据此把1442ms归因给其中某一项，也不能宣称所有规划帧≤2ms。

## 实际输入、修复与生命周期

四设施均通过实际A打开／确认、面板等待、重复确认、B回世界一次反馈和常规菜单退出。成本从本批种子库存独立扣除：苗圃96／98／100／99／99，风轮97／96／100／99／98，潮闸98／95／100／99／98，中枢91／83／100／95／92。中枢种子已经消耗三地方前置费用，不能误按100库存扣本次成本。每场只发生一次修复反馈、没有结尾事件，供能／修复事实及同代快照一致。

修复短场最长帧分别为1421.253／1443.021／1433.156／1464.435ms；fix1结尾短场1469.118ms。短场含菜单、输入和退出截图，不并入无截图长场预算；这些约1.4秒的峰值仍是需要后续定位的实际证据。

core-lifecycle 的真实Pause、系统FN失焦／恢复成立，日志世界时间差34ms，没有补入1.8秒驻留；实际 SIGTERM 到原生及监督结束1040ms。普通标题继续的930ms终止亦低于3秒，previous逐字节等于来源场final，修复／结尾首次反馈均没有重播。常规菜单退出不使用退出组合键。

hop-freeze 在真实X小跳后暂停，最终脚点比种子升高0.5792207米，Pause输入与快照相符；它验证了模拟腾空，不是实体按键手感。右轴正／负输入分别产生yaw -1.20034099／+1.20012403、pitch -0.064999997／+0.579999984，两个轴均按约定反向。fix1结尾有真实Ending面板、一次修复与一次首次结尾事件，重复阅读不再次扣料。

## 静态接触与retired边界

原wall-walk实际自由前进约9.592米、动态contacts=0，轨迹没有穿过目标实体，不能证明撞墙阻挡，已retired。新wall-contact从中枢默认种子持续向北3秒，实际位移3.4139023米，0fallback。 [离线引用](../p07/evidence/device-performance-supply/device-run-20270101-0038-wall-contact-geometry-check.json) 对该Native最终快照SHA及脚点建立同源CPU世界，证明当前胶囊清空、前方0.16米静态扫掠hit且converged；几何源码和5模型／侧车SHA与冻结Native输入一致。

实际Native输入／位移与离线终点查询分开记录。动态contacts=0不表示没有静态阻挡；本场可证明停在静态实体前且终点合法，没有独立逐帧重建整条连续路径，不能据一场推断全部碰撞情境。

原ending-menu确认后返回Facility，测试脚本误把START当作该面板的暂停入口，最终到6000帧上限才自然结束；原场保全并retired。修正测试输入先B回世界，再用常规菜单退出，在新的fix1 label独立复测；未热改原场、重开原标签或移填结果。

16个短场PNG逐个核对下载SHA、完整块CRC及实际640×480尺寸。尺寸与数据完整不表示可读性／角色可见性或人类体验通过；主 Agent 对真实图另做视觉复核，实体屏幕、扬声器与耳机仍需实际体验。

## 正式本地安装与最后清理

[正式原包上传](../p07/evidence/device-performance-supply/transfer-original.json) SHA为265e，与本批冻结原包一致；[正常ROOT CLI安装](../p07/evidence/device-performance-supply/install-formal.json) 返回0。 [已安装内容只读核对](../p07/evidence/device-performance-supply/formal-installed-elf.json) 保存实际MCP命令：对 `/media/tf1/apps/io.github.jark006.energy-island/payload.sqfs` 执行 `unsquashfs -cat ... bin/energy-island` 后直接计算SHA，确认为0038；实际manifest为正式ID／0.1.0／aarch64／lite／runtime1／bin/energy-island。普通两档未改，没有启动正式游戏。

临时ID正常uninstall，随后MCP删除临时profile、原包与旧保活文件的路径／数量回执成立。 [最后审计](../p07/evidence/device-performance-supply/final-audit.json) 保存实际执行命令及exit0，明确验证临时profile、输入socket、performance前缀/tmp残留、旧preflight-awake、测试虚拟设备以及临时／正式native进程均不存在；正式应用仍在本地列表，同boot、两档仍f75／e77。

原MCP结果JSON只含输出，复核作者未凭退出0推断未知检查；主 Agent 将与实际工具调用相同的命令补存后才闭合来源，没有重复远程操作、清空历史日志或重开场次。上述安装属于本地开发交付，不是Store发布／审核或商店下载安装证明。实体摇杆、实体按键、屏幕和扬声器／耳机体验保持未验证，G07未通过。
