# P06 植被遮挡候选真机验收

工作包：P06-03／P06-06／P06-07。用户确认测试机已上线后，使用主 Agent 冻结的植被遮挡修复候选，验证 Bob 管线、较短视距、右摇杆反向、人物朝向与常规菜单退出。本报告仅记录设备工程验证；实体手感、实体屏幕和人的听感仍待实际确认，G06 的总体判定由独立门槛复核给出。

## 候选与环境

基础版本 `0.1.0`，原生包 SHA-256 为 `69d30d5a4e4c851d87b662f7c3923bb667bb70f5cd1041c1ec4fbd2e1341c51b`，同包 ELF 为 `860f9a9a5f8fac7c88d3b7ecbde5e14f53ce46784a9f2d919eb0c10da0ca0847`。验证者将原包复制到本机 `build/device-camera/frozen.gzl`，逐项核对原包 CHECKSUMS，再从同一字节内容生成三个临时包装，未修改版本、生产源码或 `dist/`。来源、包装入口与各自哈希见 [候选记录](evidence/camera-device-candidate.json)。

设备为 `192.168.43.201:8022`，R36S／Gizlet OS v0.36.0、aarch64/lite、640×480，内核 `7.1.2-gizlet-r36s`。先调用 RemoteOps `set_remote` 与 `environment`，之后使用 `/bin/sh` 做只读检查；Launcher session PID 为498。实际 Runtime1为 `/var/lib/gizlet/device/ota/v0.36.0.eMbOsG/root`，测试应用 UID/GID为20019，应用SquashFS实际挂载 `ro,nosuid,nodev`，保存目录为0700的当前profile私有目录。

普通游戏 UID20018 的 `island.save` 与 `island.previous` 在本轮开始时均为1737字节，SHA-256均为 `18691263aabc6546c8ce241161b178e2fd1e297ab94af7b4613920f20c1d720f`；这是用户后来更新的实际基线，未沿用旧设备报告的哈希。[只读基线](evidence/camera-device-baseline.json)与[安装前记录](evidence/camera-device-preinstall.json)保留真实映射、进程与内存。

三个包装仅使用 `io.github.jark006.energy-island-validation`。通过正常 `gizlet install` 安装，由root SSH `gizlet start`将屏幕交给Launcher；没有用RemoteOps直接启动DRM应用。长场用AUTOPLAY1、固定50ms、20000帧上限、音频及TEST_SAVE1，关闭截图；普通输入与SIGTERM场用AUTOPLAY0、自然步长、6000帧上限、音频及真实保存，并开启退出截图。ELF命令行都未附加 `--replay`，因此没有触发公开回放的禁保存路径。临时awake helper按官方电源socket契约请求唤醒，退出后释放，未修改频率或governor。

## 完整30 FPS与保存路线

同一真实应用PID448620／监督PID448614完成完整自动路线。14:36:27 UTC的Launcher启动请求后，每45秒只读采样；一次传输断开只中断了采样驱动，应用与awake继续运行。重连后实算同一挂载ELF为860f9a，保留原PID继续采样，没有重新安装、清档或重开路线。全部失败返回及恢复记录见[调用原始记录](evidence/camera-device-calls.jsonl)和[失败采样日志](evidence/camera-device-replay-sampler-failed.log)。

| 指标 | 本轮完整设备场 |
| --- | --- |
| 目标／实际帧数 | 30 FPS／8425帧 |
| 启动 | 1962.741ms |
| P50／P95／P99 | 33.4／33.4／33.5ms |
| 最长帧 | 131.491ms，完整保留，未归因 |
| 最终报告最大RSS | 157140KiB |
| /proc归档循环采样最高RSS/HWM | 157504KiB |
| 峰值绘制调用／实际提交三角形 | 124／95208 |
| 最终静态几何 | 19944三角形，与实际动态提交分开 |
| 结尾／代号 | replay_complete=true／generation78 |
| 音频设备 | audio_ok=true，未替代听感 |

归档循环采样RSS/HWM由157456增加至157504KiB，不能写成零增长；短场与本次小规模常驻场景的记录支持当前技术方案，不能据此扩大为量产无泄漏。GPU采样包含200／300／480MHz，属于系统实际动态频率，没有人为调整。最小运行中MemAvailable与启动前／退出后的样本在[机器可读报告](evidence/camera-device-report.json)分开记录；不拿退出后的系统余量代替运行预算。

真实current与退出State逐字节相同，均generation78、1789字节，SHA-256为 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；previous为generation77、1775字节，SHA-256为 `1d2d1bec87889f4e127face8bb41829bbfc8122555a5e78912e54383355d86f7`。三档头部长度及schema/content/generation与正文的FNV完整性独立复算通过。六地点均发现，三地方与中枢修复、两营地升级、四个稳定记忆ID和ending1齐全。

长场未请求截图，最终默认`screenshot_ok=true`不作为截图成功证据。自动路线直接执行部分事务、关闭面板、未请求共享增益；它是核心集成与设备预算证据，不是玩家完整菜单通关、所有供能组合或实体试玩。未删除最坏帧，也未与旧Bob主机10915帧或714d/dec1历史场拼接。

原始资料：[日志](evidence/camera-device-replay.log)、[最终State](evidence/camera-device-replay-final.save)、[current](evidence/camera-device-replay-current.save)、[previous](evidence/camera-device-replay-previous.save)、[指标](evidence/camera-device-replay-metrics.json)、[全部采样](evidence/camera-device-replay-samples.json)。

## 原生输入、系统FN与菜单退出

同ELF普通包装在清除临时验证两档后启动，使用现有 `tools/device_input_probe.cpp` 创建标准内核虚拟手柄。`gizlet input resolve`实际确认swap_ab=false，A=east、B=south、方向=dpad、START=start、SELECT=back；测试按该映射及Linux标准输入常量发送结构化LF参数，没有复制SDK键表。每次运动后通过真实暂停菜单显式保存，保留11份实际快照。

| 输入 | 实际状态变化 |
| --- | --- |
| 右横轴正／负 | yaw分别变化−0.660587251／+0.660013504，反向成立 |
| 右纵轴负／正 | pitch分别变化+0.440009713／−0.400025010，反向成立 |
| 左轴上／右／下／左 | 四向实际位移1.60～1.71米，人物正面与位移方向dot均大于0.999999999998 |
| 系统FN菜单 | focus off14.203／on14.236游戏秒，差0.033秒；恢复前后人物位移0 |
| 常规退出 | 暂停菜单依次导航到“保存并退出”并确认，实际退出并落盘 |

FN只用于打开系统功能菜单、方向导航与B关闭的失焦／恢复检查，游戏没有FN动作。未发送START＋SELECT或其他退出组合。组合键不退出的逻辑及浏览器回归由主Agent另行保留；本设备场只验证规定的常规菜单退出。

普通场1334帧，P95=33.4ms、P99=34.2ms、max292.721ms，包含系统FN、显式保存与退出截图，不用作纯性能场。current与最终State逐字节相同，SHA-256为 `2eab20d571c844e1f0bb466c0ae76b8b877b24bb9e30c34574830e90a6da0b77`；previous保留此前显式保存的完整有效快照，SHA-256为 `05b68e7c7fe49d8d78d63cae5a2a422db9880c90b78d90217ecb936993b30951`，三者均generation0；这一场没有生成材料事务，但真实镜头、位置、朝向、时钟及所有其他状态都包含在最新保存中。退出截图实际存在、下载并查看成功，640×480，中文“保存并退出”选中且底部按键提示可读；这是实际渲染输出，不是实体屏幕拍摄。

首次短场设置在Launcher启动前过早检查异步helper的ready文件，退出码1；未启动失败游戏场。失败日志见[预启动竞态](evidence/camera-device-input-prelaunch-failed.log)。随后复用已有helper，等待ready后才启动，未重跑已通过的长场。

原始资料：[输入结果](evidence/camera-device-input-results.json)、[11份快照索引](evidence/camera-device-input-snapshots.json)、[日志](evidence/camera-device-input.log)、[最终State](evidence/camera-device-input-final.save)、[current](evidence/camera-device-input-current.save)、[previous](evidence/camera-device-input-previous.save)、[真实截图](evidence/camera-device-input-final.png)、[FN事件](evidence/camera-device-fn-events.json)。

## 独立SIGTERM与Launcher退出

第三场同ELF从新临时档启动，真实应用PID451309／监督PID451303。读取实际UID、路径、只读挂载和同ELF哈希之后，将SIGTERM发到真实应用PID，以50ms周期检查应用与监督进程，实测852ms内均结束，低于3秒。音频、真实保存和退出截图保持启用，没有为缩短退出而禁用它们。

本场仅运行6帧，属于加载完成后的最小系统终止检查；P95/P99取样没有性能意义，完整数值在[指标](evidence/camera-device-sigterm-metrics.json)原样保留。current与退出State逐字节相同，generation0、SHA-256为 `f9e484977efd153eb49a48b219ad42780b3a6e83bfbc3e79c06005ebaca46352`，长度与FNV通过。它验证完整最新状态落盘及及时退出，未穷举所有材料事务在信号中断时的行为。

本轮连续三场的真实Launcher记录均为 `starting io.github.jark006.energy-island-validation` 后接 `finished with status 0`，来自 `/run/gizlet-session.log`，见[原始六行](evidence/camera-device-launcher-session.log)。先前 `journalctl` 的空输出不曾作为退出成功依据，各场JSON现保存对应真实两行与来源：[长场](evidence/camera-device-launcher-replay.json)、[普通场](evidence/camera-device-launcher-input.json)、[SIGTERM场](evidence/camera-device-launcher-sigterm.json)。

另见[终止原始检查](evidence/camera-device-sigterm-checks.json)、[日志](evidence/camera-device-sigterm.log)、[最终State](evidence/camera-device-sigterm-final.save)、[current](evidence/camera-device-sigterm-current.save)。

## 清理与本地试玩安装

测试helper和awake helper均收到SIGTERM并退出0，系统event4清理前后held_keys=0，全部8项实际支持的轴／hat为0；测试event5、socket和ready文件已消失。临时验证ID已卸载，临时两档、包、工具、日志、截图与本机askpass已清理。

全部检查完成后，按用户本轮开发授权通过正常 `gizlet install` 将冻结69d30d正式ID包更新到掌机，版本仍为0.1.0。上传后原包SHA-256再次实算匹配；正常安装成功，随后只读临时挂载实际安装的SquashFS核对ELF仍为860f9a，卸载该临时挂载并移除目录。没有启动正式ID或修改其两档，两档SHA-256最终仍为本轮基线18691263…；用户可在Launcher中继续试玩最新候选。

原始结果见[清理与安装记录](evidence/camera-device-cleanup-install.json)，全部19份快照长度／FNV、43项产物身份与本轮指标见[机器可读报告](evidence/camera-device-report.json)。公开商店发布、审核与stable切换没有执行。
