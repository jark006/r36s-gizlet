# P06 30 FPS真机完整路线与生命周期验证

工作包：P06-07，输入为已冻结的P06原生候选与`engineering-v1`契约。2026-12-29在192.168.43.201的R36S／Gizlet0.36.0／Debian13、`aarch64-unknown-linux-gnu/lite`执行。本报告是同候选工程验证；G06由主Agent与独立审查汇总判定，实体按键手感、实体屏幕与听感仍未确认。

用户随后明确调整双轴镜头方向、左移朝向、精细模型、渲染距离及仅保留菜单退出；主Agent将重新构建候选。因此以下714d/dec1结果仅为历史技术基线，不能批准新候选的画面、镜头、输入或退出行为。已做的系统FN与START+SELECT场次原样保留，后续不再使用退出组合，也不把FN绑定到游戏。

## 候选与启动身份

- 原生`.gzl`：`714d12e5fbe57d8211ba2810d6fbbeb75e03e55b2d69673743c8a2bd4d82d57a`。
- 同ELF：`dec1d6b236074749cb2e8862e08190dffa7ca723f257c79ec131b8b2629e866c`。
- 长回放临时包：`6e8f7c07537a067d260445d6d8659939fc3c9e0e26c5ec12ef5d4cb9e21bc121`。
- 普通输入临时包：`95458d719dfc90e58cc77d90443b44a38e631f3983ad610754e6420822388e6a`。

两包装由`python3 scripts/package-device-test.py`从冻结包生成，仅调整验证ID、入口与环境变量，不重建或修改ELF、版本。经过RemoteOps上传与正常`gizlet install`，再通过root SSH执行`gizlet start io.github.jark006.energy-island-validation`交给Launcher。两次install与SSH start均退出0；实际运行挂载中的ELF逐字节哈希相同，测试用户为UID20019，保存目录是Launcher分配的私有目录。

初次上线只读检查成功，电池99%、Discharging；随后上传出现`outcome=unknown`并再次离线。恢复后只读确认目标文件不存在，才重新上传。为避免准备期间自动休眠，临时helper持有官方`/run/gizlet/power.sock`连接，请求awake／screen on；不修改持久电源或网络设置。测试期间实际helper哈希为`a87c45770ea0d7deac7a59a1f9de7996534d2a0c724db5d2509564a407c867e0`，结束发送release并退出0。不能据此推断前次掉线的具体原因。

## 完整长回放

命令：`python3 scripts/package-device-test.py --replay --frames 20000 --audio --no-screenshot`。实际环境为DEBUGplay、AUTOPLAY1、AUDIO1、TEST_SAVE1、固定50ms模拟步长；显示目标30 FPS。未请求截图，全部实际游戏帧及退出保存／State导出保留。期间只读采样/proc、GPU频率与最后日志，没有注入输入或进行大文件复制。

应用PID253967、Launcher运行监督PID253961均已结束。最终JSON为`replay_complete=true`、8425帧、generation78。真实current与退出State逐字节相同，SHA256为`7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；previous为generation77。三处地方设施与中枢已修、棚屋与压机均已建、四个稳定ID记录齐全、ending1。中途私有档实际持续写入，最终存档与State一致，证明本轮显式测试保存生效。

| 指标 | 完整8425帧原始结果 |
| --- | --- |
| 目标／固定模拟步长 | 30 FPS／50ms |
| 启动 | 1592.292ms |
| P50／P95／P99 | 33.4／33.4／33.7ms |
| 最长帧 | 184.944ms |
| report最大RSS | 152528KiB |
| /proc采样最大RSS/HWM | 152976KiB |
| 峰值draw calls／三角形 | 181／19944 |
| 采样GPU频率 | 200MHz，未修改频率或governor |
| 音频初始化 | audio_ok=true |

帧耗时含30 FPS等待，以0.1ms桶向上取整；保留最长帧，不删选片段。report与/proc的RSS口径数值存在差异，均原样记录。本报告没有单帧追踪，不能归因最长帧，不能把P99接近预算改写成所有帧均小于33.3ms。最终JSON中的`screenshot_ok=true`是未请求截图时的默认值，本场没有截图成功证据。

原始资料：[长场日志](evidence/device-30-replay.log)、[最终State](evidence/device-30-replay-final.save)、[current](evidence/device-30-replay-current.save)、[previous](evidence/device-30-replay-previous.save)、[完整指标](evidence/device-30-replay-metrics.json)、[采样与退出核对](evidence/device-30-samples.json)。

## 普通输入、保存、FN与退出

同ELF的普通包装使用AUTOPLAY0、FIXED_DELTA0、TEST_SAVE1、AUDIO1、6000帧上限与退出截图。先清除临时验证应用的两档，再从Launcher启动；未改普通游戏UID20018的档案。

复用`tools/device_input_probe.cpp`的虚拟手柄，通过RemoteOps.exec结构化args传真实LF事件串。`gizlet input resolve`实际确认swap_ab=false、A=east、B=south、方向=dpad、START=start、SELECT=back；没有复制SDK映射。Down500ms后抬起，再按A100ms并等待完成基础石料整拾；随后START、Down、A在暂停菜单显式保存。真实存档为stone1，人物停止于z39.6000671，A时move_y=0。

从Pause按B恢复，再用BTN_MODE打开系统FN菜单，期间方向导航、B关闭后恢复游戏；然后再次进入暂停菜单保存。focus日志为off50.939、on50.972，世界时间只增加0.033秒，约一个恢复帧，人物位置未延续菜单方向输入。最后同时按START与SELECT，真实输入buttons12288，应用PID256396和监督PID256390均结束。

短场最终2218帧、target_fps30、fixed_delta_ms0、generation1；退出State、current与previous逐字节相同，SHA256为`684228754347d0e25ff0361458d726629721ad7f4860399be5165b8be2c5a133`。截图实际存在、下载及查看成功，640×480，SHA256为`187918317c6fdf822d77fafddf5c9ccee243e96a8833c98c132c93ccbdb59dea`，能看到已保存、石料互动及完整基本HUD。它是游戏渲染输出，不是实体屏幕拍摄。

短场P50/P95/P99为33.4/33.4/33.7ms，max271.135ms，audio_ok=true；含系统FN切换、显式保存及退出截图，单独保留，不与长场拼接或当作纯性能场。Launcher系统日志最后两次对应会话均写明`finished with status 0`，补足两场实际退出码证据。

原始资料：[短场日志](evidence/device-30-input.log)、[最终State](evidence/device-30-input-final.save)、[current](evidence/device-30-input-current.save)、[previous](evidence/device-30-input-previous.save)、[指标](evidence/device-30-input-metrics.json)、[真实截图](evidence/device-30-input-final.png)、[Launcher退出状态](evidence/device-30-launcher-session.log)。

## 同旧ELF的SIGTERM与环境补证

用户新需求确认后，按主Agent安排，仅复用缓存的同ELF普通包装做第三场最小SIGTERM检查，没有发送FN或任何退出组合。应用PID259191／UID20019、监督PID259185；实际只读SquashFS挂载为`ro,nosuid,nodev`，GIZLET_APP_DIR、私有GIZLET_SAVE_DIR与Runtime1路径已从/proc环境原样取得，ELF再次实算dec1d6b2。MemAvailable在本场两次只读采样为644104和664016KiB；这是SIGTERM短场余量，不能代替长场全过程余量。

发送SIGTERM到真实应用PID后，以50ms周期检查应用和监督进程均结束，实测685ms，低于3秒。最后818帧JSON与真实current／退出State逐字节相同，generation0、SHA256 `6a62c21361a70627d83d8818a6005e7cf9a414187caaa4823772eae66e24c092`；Launcher同场明确写`finished with status 0`。本场包装启用退出截图，未通过关闭保存或截图缩短终止时间；没有另将该截图作为视觉验收证据。

实际Runtime1为`/var/lib/gizlet/device/ota/v0.36.0.eMbOsG/root`，系统MemTotal975636KiB。原始UID／/proc状态、挂载、路径、内存与终止时间见[补证原始返回](evidence/device-30-sigterm-checks.json)，另保留[日志](evidence/device-30-sigterm.log)、[最终State](evidence/device-30-sigterm-final.save)与[current](evidence/device-30-sigterm-current.save)。第三场后临时应用、测试文件与新版本awake helper也已清理，helper退出0，普通UID20018两档哈希仍不变。设备操作暂停，等待新候选。

## 字体与清理

短场进程实际`GIZLET_FONT_DIR`为`/var/lib/gizlet/device/ota/v0.36.0.eMbOsG/root/share/fonts`。长场结束后复制实际GizletSans到本机`games/energy-island/build/device-fonts/`，供主Agent按同字体检查费用与正文；没有在性能长回放期间复制字体。

| 字体 | 实际尺寸 | SHA256 |
| --- | --- | --- |
| GizletSans-Regular.ttf | 14028856字节 | `61c3c9943eda75d2fb8659a86d935a577cac39df9dc6fc540ad8a2a551b76771` |
| GizletSans-Bold.ttf | 14005452字节 | `2f182eb33467b60ebb9d7d3ee29a05648542556113162be036853f16fdbd9313` |

为准确验证清理状态，只扩充现有探针的`--state`：列出全部按下键及所有实际支持的ABS轴，未改注入或SDK逻辑。交叉-Werror构建通过，真机清理前后均held_keys0，8项系统轴／hat全部0。

输入helper和临时awake helper已停止并退出0；临时验证应用已卸载，测试两档、此次临时包／日志／截图／工具与本机askpass已清理。系统event5和测试socket已消失。普通UID20018的current SHA256 `29abf0c5d36cc013115d50007f45f8f6fecd0b6fd84fcde6dad9c129ecfe3022`、previous SHA256 `b755c212b279cd313737a4d1982847528f15924f05c5ade88e2f1811b1dcc2ec`与测试前一致。

汇总与完整产物哈希：[机器可读报告](evidence/device-30-report.json)、[清理与结构化输入返回](evidence/device-30-cleanup.json)。实体按键、屏幕和听感没有由自动回放／虚拟手柄代替；公开商店发布未执行。
