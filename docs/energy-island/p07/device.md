# P07 首批表现同源真机工程验证

工作包P07-02.01／03.01／04，输入为`slice-v1`与主Agent冻结的P07新候选。只记录实际设备工程结果，不批准G07、玩家体验、实体手感或人的听感。P06旧候选结果没有用于验收新成本。

## 身份与只读基线

基础版本0.1.0，原生包SHA-256为 `8689a52165f4e9619723048b1a520aa5e9f8f1f71cfa55ffcba12a284db8e310`，同包ELF为 `2a28f0fd940a893764643049ae2cf729be60436b1c12a4dfedf6c1661660ada7`。验证者复制原包到`build/device-slice/frozen.gzl`，独立复算CHECKSUMS后生成三个同ELF临时包装；未修改生产源码、`dist/`、版本或已归档的P06证据。完整包装入口、源与各自哈希见[候选身份](evidence/device-candidate.json)。

设备 `192.168.43.201:8022` 为R36S／Gizlet OS v0.36.0、aarch64/lite、640×480，Launcher session PID498。先调用RemoteOps `set_remote`／`environment`，使用实际`/bin/sh`只读检查；普通游戏UID20018的两档均1737字节、SHA-256为 `18691263aabc6546c8ce241161b178e2fd1e297ab94af7b4613920f20c1d720f`。映射实际为swap_ab=false，A=east、B=south、方向=dpad、START=start、SELECT=back。见[基线](evidence/device-baseline.json)及[安装前记录](evidence/device-preinstall.json)。

三场均使用临时ID `io.github.jark006.energy-island-validation`，通过正常`gizlet install`安装，再由root SSH `gizlet start`交给Launcher；应用UID/GID20019。长场实际挂载ELF再次实算为2a28f0。所有包装启用音频和真实保存，ELF命令行不带`--replay`，避免公开回放模式禁用保存；临时awake遵循官方power socket契约，未调整系统频率或governor。

## 完整自动工程路线

同一应用PID467591／监督PID467585完成从新档到结尾、两营地升级与四记录的完整自动路线。配置为30 FPS、AUTOPLAY1、固定50ms模拟步长、20000帧上限、TEST_SAVE1、音频开启、无请求截图。

| 指标 | 本轮完整设备场 |
| --- | --- |
| 帧数／启动 | 8425／1749.724ms |
| P50／P95／P99 | 33.4／33.4／33.5ms |
| 最长帧 | 133.770ms，全部保留，未归因 |
| 最终报告最大RSS | 159496KiB |
| 归档运行循环RSS/HWM峰值 | 160020KiB |
| 运行中MemAvailable最小值 | 622724KiB |
| 峰值绘制调用／实际提交三角形 | 124／95208 |
| 最终静态几何 | 19944三角形，与动态实际提交分开 |
| 实际反馈总计 | repair_started6／warning3／ambient18／ending0 |
| 结尾／保存代号 | replay_complete=true／generation78 |
| 音频设备 | audio_ok=true，不代表听感 |

循环采样由159740增加至160020KiB，不能称零增长或量产无泄漏。GPU实际采样200／480MHz，属于系统动态调整；[机器报告](evidence/device-report.json)区分启动未有应用、运行中与退出后的系统余量。退出后612440KiB不作为运行预算。18次地方声景反馈的最小实际间隔2.549游戏秒，满足至少2.5秒；这是实际事件成本和限频证据，不是人类听感。

本机观察器在90.8秒样本后以143结束，原因未确认，没有最终应用失败JSON。只读检查确认原设备PID与同ELF继续运行，随后只恢复采样，没有重新安装、清档或重开该场；失败日志与原始检查见[观察器失败](evidence/device-observer-failures.json)、[原日志](evidence/device-replay-observer-143.log)、[同PID恢复检查](evidence/device-replay-resume-check.json)。全部样本、最长帧与完整日志保留，没有拼接不同场次。

current与最终State逐字节一致，generation78、1789字节，SHA-256为 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；previous为generation77、1775字节，SHA-256为 `1d2d1bec87889f4e127face8bb41829bbfc8122555a5e78912e54383355d86f7`。长度及schema/content/generation与正文的FNV均独立核算通过。六地点发现、三地方与中枢修复、两升级、四稳定记录ID和ending1齐全。

自动路线直接调用部分事务、关闭面板并完成结尾事实，实际ending事件总计0，不能写成结尾声音触发通过或玩家完整菜单通关。未请求截图时的默认`screenshot_ok=true`不作为截图成功证据。原始资料：[完整日志](evidence/device-replay.log)、[指标](evidence/device-replay-metrics.json)、[反馈总计](evidence/device-replay-feedback-totals.json)、[全部样本](evidence/device-replay-samples.json)、[最终State](evidence/device-replay-final.save)、[current](evidence/device-replay-current.save)、[previous](evidence/device-replay-previous.save)。

## 合法诊断种子与真实材料事务

两种短场都独立从同一未修诊断初档开始。这是工程合成输入，库存不是玩家采集成果。种子由本机实际`Game::encode_snapshot`生成，并由另一个Game进行restore/encode逐字节复核，未手写已修、记录或结尾事实。种子SHA-256为 `cbc6659d2ff69f1467295e7aa701904e1eb4372da9cf5f95f5a913a311b8b3a2`，完整[初档](evidence/device-seed.save)与[来源](evidence/device-seed.json)保留。

初始五物品库存各100，旧渡口与Sun已发现、last_safe=2、player为`safe_position(2)`，所有修复／供能／记录／升级／结尾均未完成。包装只在临时ID内通过`ENERGY_ISLAND_CAPTURE_SAVE`加载该合法种子；不读取或改写普通游戏档。

两场都用标准内核虚拟手柄经官方device-input，真实A进入苗圃设施，再A确认修复。真实费用为木4、石2、晶0、支架1、导线1；最终库存各为96／98／100／99／99，仅Sun修复并默认开启输出，generation1，记录／升级／结尾仍为0。所有成果都由真实菜单事务产生，未在运行后伪造或填入成果。

## 独立修复反馈与SIGTERM场

成功后保持设施面板3.2秒，日志没有`repair_started`；B回到世界时仅发一次place2／repair_flash1.2秒。随后立即向真实应用发SIGTERM，50ms轮询应用与监督进程，783ms内均退出，低于3秒。音频、真实保存及退出截图保持开启。

本場182帧，P99=132.9ms、max269.583ms，含信号终止与截图，不作为纯性能场。current与最终State逐字节一致，generation1；按最终游戏时钟与开始事件估算，退出时仍剩约0.5335秒修复反馈。实际640×480截图已下载并查看：人物、砾、苗圃与琥珀环／粒子可见，修复期间没有砾窄栏遮住主体。这是实际游戏渲染输出，不是实体屏幕拍摄，也不是完整人类修复观看验收。

本场只验证系统终止、反馈时序与保存，不声称菜单退出。见[结果](evidence/device-feedback-results.json)、[等待面板日志](evidence/device-feedback-panel-wait.log)、[完整日志](evidence/device-feedback.log)、[真实世界截图](evidence/device-feedback-final.png)、[SIGTERM原始检查](evidence/device-feedback-sigterm.json)、[最终State](evidence/device-feedback-final.save)、[current](evidence/device-feedback-current.save)。

## 独立菜单、FN与砾页面场

重新从同一未修种子开始，真实修复后仍保持面板3.2秒、B后一次开始；反馈期间START暂停，再用系统FN菜单进行失焦／恢复，修复开始总计始终为1。实际focus off/on相差0.034游戏秒，未将离焦壁钟累加成大步长；FN没有游戏动作，未发送任何退出组合。

通过SELECT进入笔记、R1切tab1、五次Down到selection5、A实际打开Companion13；停留阅读后B回笔记、B回世界，再通过暂停菜单“保存并退出”。原始输入日志确认真实3→13及返回路径，最终current与State逐字节一致；这一场没有重新扣料或再次开始修复。

本場683帧、P95=33.4ms／P99=34.3ms／max317.938ms，含暂停、FN、阅读、保存与退出截图，不混入长场预算。实际640×480退出截图显示中文“保存并退出”选中及完整A/B提示。current与previous均为合法generation1，previous可能保留更早游戏时钟，不宣称三档逐字节一致。

首次菜单观察器以143结束且日志为空，原因未确认。只读确认没有菜单包或活跃测试应用，仅留此前已通过的SIGTERM场日志，随后只重做必要菜单场；没有重开长场或拼接短场。见[失败记录](evidence/device-menu-observer-143.log)、[只读确认](evidence/device-menu-observer-resume-check.json)。本轮成功结果见[菜单结果](evidence/device-menu-results.json)、[面板等待](evidence/device-menu-panel-wait.log)、[FN后检查](evidence/device-menu-after-fn.log)、[砾页检查](evidence/device-menu-companion.log)、[完整日志](evidence/device-menu.log)、[真实退出截图](evidence/device-menu-final.png)、[最终State](evidence/device-menu-final.save)、[current](evidence/device-menu-current.save)。

## Launcher、清理与本地试玩安装

三场各自结束后都从`/run/gizlet-session.log`保留真实start/finished，三场均status0。见[三场六行](evidence/device-launcher-session.log)及各自原始返回：[长场](evidence/device-launcher-replay.json)、[SIGTERM](evidence/device-launcher-feedback.json)、[菜单](evidence/device-launcher-menu.json)。空日志或工具命令退出0不作为Launcher成功依据。

输入和awake helper都退出0，系统event4清理前后held_keys=0、八项实际支持的轴／hat均0，测试event5/socket/ready已消失；临时ID卸载，临时两档、包、工具、日志、截图及本机askpass已清理。

随后正常`gizlet install`将冻结8689a5正式ID包更新到掌机，版本仍0.1.0；上传原包SHA再次核对，实际安装SquashFS只读临时挂载核对ELF仍2a28f0后卸载。没有启动正式游戏，普通两档最后仍为本轮基线18691263…，用户可在Launcher继续试玩。见[清理与安装原始记录](evidence/device-cleanup-install.json)。没有公开发布、审核或stable切换。

[机器可读报告](evidence/device-report.json)保留10份完整快照独立长度／FNV与48项证据产物身份。设备验证证明本轮工程时序、输入、保存及预算；实体手感／屏幕／扬声器耳机听感、完整玩家投入理解与其他切片品质仍待真实检查，G07保持未通过。
