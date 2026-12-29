# P07 镜头朝向粒子候选真机复验

独立QA发现旧24片修复三角使用固定XY平面，反向yaw≈π镜头会把它们背面剔除。Scene改为使用真实镜头right/up构造每片，数量、轨迹、声音及权威State保持。本文只使用新候选，旧8689a5／2a28f0的[首批设备记录](device.md)原样保留，不拼接为新结果；G07和实体体验仍未通过。

## 冻结身份与方法

版本0.1.0。新原生包SHA-256为 `95c86b4b39526d57ec1de9d099a908832539f06df10efef736244e3d4a457573`，包内ELF为 `368953a76f828010e0548610a08fb11d91edfa5380ccc4eae1b56da9aa4d768e`。复制到`build/device-particles/frozen.gzl`后独立核对CHECKSUMS，再生成三个同ELF临时ID包装，详见[候选记录](evidence/particles-device-candidate.json)。未修改生产源码、`dist/`、版本或旧证据。

设备仍为192.168.43.201:8022、R36S、Gizlet OS v0.36.0、aarch64/lite、640×480。RemoteOps先set_remote／environment，只读基线确认普通游戏两档均为SHA-256 `18691263aabc6546c8ce241161b178e2fd1e297ab94af7b4613920f20c1d720f`，swap_ab=false、A=east、B=south。见[本轮基线](evidence/particles-device-baseline.json)。

三个包装均正常`gizlet install`后，经root SSH `gizlet start`交给Launcher。长场实际应用PID481066／监督PID481060、UID/GID20019，挂载SquashFS为ro,nosuid,nodev；挂载ELF再实算3689一致，见[运行身份](evidence/particles-device-replay-identity.json)。音频与真实保存开启，ELF命令行不带`--replay`，临时awake遵守官方电源socket契约，不改频率或governor。

## 新候选完整30 FPS路线

长场为AUTOPLAY1、固定50ms模拟、20000帧上限、TEST_SAVE1、无请求截图。采样采用有限前台只读调用后退出，未使用本机长程观察器，本场没有143观察器失败或设备重开。

| 指标 | 本轮实际结果 |
| --- | --- |
| 帧数／启动 | 8425／1766.644ms |
| P50／P95／P99 | 33.4／33.4／33.5ms |
| 最长帧 | 133.759ms，完整保留、未归因 |
| 最终报告最大RSS | 159656KiB |
| 归档运行采样RSS/HWM峰值 | 160012KiB |
| 归档运行采样MemAvailable最小值 | 623272KiB |
| 峰值绘制调用／实际提交三角形 | 124／95208 |
| 最终静态几何 | 19944三角形，与动态负载分开 |
| 反馈总计 | repair_started6／warning3／ambient18／ending0 |
| 音频／最终状态 | audio_ok=true／generation78／replay_complete=true |

运行采样由159728增加至160012KiB，不称零增长或量产无泄漏；GPU实际200／300MHz，未人为调整。启动未有应用的798916KiB和退出后617632KiB余量不作为运行预算，完整样本见[采样](evidence/particles-device-replay-samples.json)。

current与最终State逐字节相同，generation78、1789字节，SHA-256 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；previous为generation77、1775字节，SHA-256 `1d2d1bec87889f4e127face8bb41829bbfc8122555a5e78912e54383355d86f7`。长度和FNV独立通过；六地点、三地方及中枢修复、两升级、四记录和ending1齐全。

自动路线直接执行部分事务并关闭面板，ending总计0不证明结尾音触发，也不代表玩家完整菜单通关。无请求截图的默认`screenshot_ok=true`不作为截图成功依据。见[完整日志](evidence/particles-device-replay.log)、[指标](evidence/particles-device-replay-metrics.json)、[反馈总计](evidence/particles-device-replay-feedback-totals.json)、[最终State](evidence/particles-device-replay-final.save)、[current](evidence/particles-device-replay-current.save)、[previous](evidence/particles-device-replay-previous.save)。

## 真实反向镜头修复与SIGTERM

独立短场继续使用合法未修诊断seed `cbc6659d2ff69f1467295e7aa701904e1eb4372da9cf5f95f5a913a311b8b3a2`：五物品各100、Sun已发现／last_safe2，全部修复、记录、升级和结尾为0。它是工程合成材料，不是玩家采集成果，来源和完整初档见[种子说明](evidence/particles-device-seed.json)、[种子](evidence/particles-device-seed.save)。Game/Main未改，种子字节保持；没有手改已修或结尾事实。

加载该种子后，通过真实右摇杆横轴旋转镜头，再A进入苗圃、A确认修复。保持面板3.2秒时没有repair_started，B回到世界才开始一次place2／repair_flash1.2。最后快照实际yaw为3.12020445，距π约0.0214弧度，直接覆盖发现的反向视角。

随后立即向真实应用发SIGTERM，50ms轮询应用和监督进程，842ms内均结束。退出State与current逐字节相同，generation1，真实成本只扣木4／石2／支架1／导线1，库存96／98／100／99／99，仅Sun修复。按开始事件和最终游戏时钟估算，退出仍余约0.8334秒修复反馈。

实际640×480截图已下载并查看：反向镜头下苗圃上方多片琥珀三角清楚可见，修复窄栏隐藏。图中同时有环形反馈，但粒子可见结论来自三角片本体，不用环代替验证。这是实际渲染输出，未代替实体屏幕或玩家观看完整反馈。

本场256帧、P99=76.2ms／max284.660ms，含SIGTERM与截图，不作为纯性能场，也不声称菜单退出。见[结果](evidence/particles-device-feedback-results.json)、[面板等待日志](evidence/particles-device-feedback-panel-wait.log)、[完整日志](evidence/particles-device-feedback.log)、[反向镜头真实截图](evidence/particles-device-feedback-final.png)、[SIGTERM原始检查](evidence/particles-device-feedback-sigterm.json)、[最终State](evidence/particles-device-feedback-final.save)、[current](evidence/particles-device-feedback-current.save)。

## 同PID恢复后的菜单／FN／砾页场

另一短场独立从相同未修种子开始，用实际A/A修复、面板3.2秒、B回世界，Pause和系统FN后repair_started总计仍1；真实focus off/on差0.033游戏秒。SELECT→R1切tab1→五次Down→A实际打开Companion13，B返回笔记及世界，再START进入暂停菜单。

本机观察器此时以143中断，原因未确认。只读日志确认真实应用483669／监督483663仍活跃，修复、FN和砾路径已经完成，停在暂停第1项。保留原场，只释放方向键并继续剩余三次Down/A完成“保存并退出”，没有重装、清档或重开。恢复后本机元数据脚本漏初始化`signal_ms`而报NameError；设备已正常退出且日志／保存／截图收齐，只从已有同场文件重建元数据并读取Launcher，无新输入或新场。两项失败及处置见[失败记录](evidence/particles-device-observer-failures.json)、[143原日志](evidence/particles-device-menu-observer-143.log)、[同PID检查](evidence/particles-device-menu-observer-check.json)、[元数据错误](evidence/particles-device-menu-metadata-error.log)。

本场完整3622帧全部保留，P99=33.5ms／max310.239ms；包含观察器中断后的暂停停留、FN、保存与截图，不与短256帧或长8425帧拼接作预算。current=最终State，generation1；真实材料只扣一次，仍仅Sun修复，无记录／升级／结尾。退出截图显示中文“保存并退出”选中，源自实际渲染，不是实体屏幕拍摄。

见[完整结果](evidence/particles-device-menu-results.json)、[面板等待](evidence/particles-device-menu-panel-wait.log)、[FN后检查](evidence/particles-device-menu-after-fn.log)、[砾页检查](evidence/particles-device-menu-companion.log)、[完整日志](evidence/particles-device-menu.log)、[退出截图](evidence/particles-device-menu-final.png)、[最终State](evidence/particles-device-menu-final.save)、[current](evidence/particles-device-menu-current.save)。

## Launcher、清理与正式ID本地安装

三场各自真实Launcher start/finished均status0，源于`/run/gizlet-session.log`。见[本轮六行](evidence/particles-device-launcher-session.log)及各场原始返回：[完整路线](evidence/particles-device-launcher-replay.json)、[SIGTERM](evidence/particles-device-launcher-feedback.json)、[菜单](evidence/particles-device-launcher-menu.json)。工具命令退出0或空输出不作为Launcher成功依据。

输入／awake helper均退出0，系统event4清理前后held_keys=0、八轴／hat均0，测试event5/socket/ready消失；临时验证ID、两档、工具、包、日志、截图及本机askpass已清理。随后正常`gizlet install`更新正式ID为冻结95c8包，上传原包SHA再核对，实际安装SquashFS只读临时挂载核对ELF为3689后卸载。正式游戏未启动，普通两档最终仍为18691263…，详见[清理与安装](evidence/particles-device-cleanup-install.json)。没有公开发布、审核或stable切换。

[机器报告](evidence/particles-device-report.json)核对本轮10份完整快照的长度／FNV和47项证据产物身份。新粒子在反向镜头的工程缺陷已实际复验，三场生命周期／保存／预算成立；玩家投入理解、实体按键／屏幕／扬声器耳机听感及其他切片品质仍待实际确认，G07未通过。
