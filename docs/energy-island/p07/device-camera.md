# P07 镜头候选同源真机验收

2026-12-30，P07-02.05／P07-03.05，生产源`8e3c77b`。新批22主验场、50份运行快照与18张真实设备图通过独立核算与复核；短probe另列。正式同源原包已本地安装，实际ELF再次核为5d42，原两档9b520／73c2未改，正式游戏未启动。本批工程验收完成，G07、完整玩家闭环与实体体验仍未通过。

## 候选、输入与日志来源

| 对象 | SHA-256 |
| --- | --- |
| 正式原生包 | `801da5049d9e4b8978ab898c148e8826aac8ea260931a78832a5002d877bd599` |
| 包内ELF | `5d42b6bdf6e16af2008ec30f17716050e0adc4e4c06b04b139e280d8b7d4fc2d` |
| 临时验证包 | `d6a7694368cdd5822eedb6687077b48fcd29e3963d8cb7afcdce6cf6cfa1b756` |

设备为R36S／Gizlet OS v0.36.0、Debian13／aarch64/lite、640×480，同boot e447b80f。临时ID为`io.github.jark006.energy-island-camera-validation`；[候选身份](evidence/camera-device-candidate.json)证明原payload逐字节一致，仅更换临时manifest／入口／CHECKSUMS并增加26份合法诊断种子。材料、前置修复与取景是诊断输入，不当作玩家取得；真正互动样本使用2.39米。

各场经正常gizlet install／start交给Launcher，UID20020、NoNewPrivs=1；音频与真实保存启用。长场AUTOPLAY=1、固定50ms模拟，无截图；三组负载各1800帧，无截图。其余为内核虚拟手柄的实际输入和设备渲染，不能替代实体按键／听感。右轴、Pause／FN、标题继续和退出均走实际输入，不改生产ELF。

本boot的`/run/gizlet-session.log`已经达到262144字节。boot-session只保留首256KiB，随后读取并丢弃，不是轮换补读可以解决。因此旧首场Launcher0仍unknown；新场使用[官方Debian arm64 strace6.13临时工具](evidence/camera-device-recovery-strace-source.json)，包SHA经官方Packages核对，仅提取/tmp，不安装或修改OS。

strace仅附加实际session父PID498的write／writev／wait4／waitid，不使用-f，不附加原生应用。每场配对实际App／监督PID、wait4 WEXITSTATUS0与真实stdout starting／finished0；结束时间来自finished写入，wait4前缀时间属于进入时刻。长场全部有效样本的native TracerPid=0。旧日志没有清空；probe验证后正常detach，父TracerPid回0，再建立新批trace。此诊断范围随结果保留，不称完全无仪器影响。

观察器于21:35:35 UTC独立启动，标签统一为`recovery-run-20261229-213535-`，不依赖模型等待。它加载的是当时的强断言collector；执行期间后来加入的“文件保全后最多30秒等待finished0”只存在于最终工具源码，用于后续调用，没有热更新本次运行。22场实际都已满足本场wait4／真实finished0，没有因收集过早重开或清档。

## 新完整路线与无截图负载

新完整路线实际PID607425／监督607417，29条从启动早期每10秒取得的同PID／ELF／HWM／系统余量样本。独立机器报告见[22场报告](evidence/camera-device-recovery-run-20261229-213535-report.json)；旧首场未移填到本批。

| 指标 | 新完整路线 |
| --- | --- |
| 帧数／生成代 | 8425／78，replay_complete=true |
| 启动 | 1977.805ms |
| P50／P95／P99 | 33.4／33.4／33.6ms |
| 最长帧 | 233.795ms，保留，未归因 |
| 报告maxRSS／独立HWM峰 | 164012／164320KiB |
| 运行MemAvailable最小值 | 600476KiB |
| 峰值绘制／实际提交三角 | 124／95472 |
| 单帧查询峰／节点／三角 | 18／1770／959 |
| 单帧查询耗时峰 | 3558.256µs；不能据此归因最长帧 |

current=final，generation78、SHA7cdceab3；previous77、SHA1d2d1bec，两代FNV通过。四记录、两营地升级、三地方／中枢与结尾事实成立；反馈为修复6／先兆3／地方声18／结尾音0。自动路线有直接事务，不代表玩家完整菜单或所有供能组合。

| 负载 | 帧数 | P99 | 最长帧 | HWM | 单帧查询峰 |
| --- | --- | --- | --- | --- | --- |
| combined | 1800 | 33.5ms | 131.999ms | 159604KiB | 1407.082µs |
| coast | 1800 | 33.5ms | 40.575ms | 159256KiB | 2762.823µs |
| wind-load | 1800 | 33.6ms | 176.784ms | 159576KiB | 3493.777µs |

三组均有实际同源身份、运行样本、current=final／FNV与本场Launcher0。最长帧均保留，不混入截图／FN短场，也不声明全部卡顿已解决。

## 画面、连续输入与生命周期

12个静镜头、3个连续右轴转动、Pause／FN、普通继续与常规菜单退出，共18张新设备图。默认中枢、2.39米互动、FN后与普通继续的灯／缓冲节点／人物／A条可复核。工作坊墙面仍可能遮人物；棚内高俯角人物胸部占满视野，不能把镜头几何避让写成全部建筑构图完成。新完整路线最终blocked=true、eye-target约1毫米，是自动路线进入建筑实体后的起点受阻回退，不表示全程人物／地标可见；移动碰撞仍是单独边界。

core-lifecycle有真实Pause、系统FN失焦／恢复和757ms SIGTERM，current=final及Launcher0成立。FN驻留1.8秒，世界时间只推进实际34ms，约一帧。日志仅3位小数，旧abs(delta-.033)<.001可能因舍入边界误拒；核算改为已约定最大单步0..50ms，保留34ms原值，不重开场或改数据。普通camera-continue恢复上一实际场的字节，经正常Saves.load／标题A继续，previous等于来源final；修复与结尾声音没有重播。core-menu-exit实际选中“保存并退出”，不使用退出组合键。

短`recovery-probe-core-default`用于验证真实Launcher日志与正常detach，只有1帧，含启动／截图，max295.445ms，独立保留，不混入长场预算。连续转镜头保留输入／快照／末帧图，实体摇杆手感仍需实际体验。

## 旧首场与失败记录

原首场实际8425帧、P99=33.6ms／max240.367ms／maxRSS165048KiB；最早sample早于Launcher创建log，下一次sample已经退出，不能当运行HWM／ELF采样。首次上传512kbit/s进程143、无回执；安装前SHA不符阻止安装。第二次1024kbit/s传输exit0／79.95秒、远端SHA匹配；之后只读预检曾超时，确认后才正常安装临时包。

旧首场SFTP收集Connection closed、随后NoRoute，未启动补场。用户确认上线后，按[恢复前缀recovery-20261229-212044](evidence/camera-device-recovery-20261229-212044-protected.json)下载保全log10326字节、current=final1789字节／78代、previous1775字节／77代，全部远端SHA／FNV通过，原档及input0确认。history／journal没有旧Launcher0，因此旧场明确unknown，不计入22成功场；observe前置改为旧场已完整保全并显式记录missing0，避免永久等待不可补历史日志。

## 清理与正式本地安装

22场后正常脱离strace，session TracerPid=0；input最终held_keys=0／各轴0，input／旧awake／新recovery-awake退出状态均0，临时ID正常uninstall，测试文件和/tmp工具删除。临时profile只剩.home/Pulse空配置，首次rmdir失败保留；随后nofollow删除该临时目录，并清理其外部空Pulse目录，未跟随符号链接。

正式交付第一次SFTP在36.49秒失去响应，仅上传失败。随后在独立delivery-awake租约下，RemoteOps协议完整传输7586091字节，SHA801通过。SSH执行gizlet install响应255／unknown；没有据此重装。只读确认无在途install进程、正式manifest正常ID／0.1.0／bin/energy-island、payload实际ELF5d42，随后实际ro挂载再核5d42并正常umount／rmdir，确认已经安装。

最后delivery-awake实际status0释放，original.gzl／挂载目录／helper及状态文件清除。最终MCP审计exit0：无临时或正式native进程、无UID20020进程、无本轮/tmp、输入socket／ready和临时profile；session TracerPid=0。原正式两档仍9b520d287a11…／73c2e3f6da93…，正式游戏没有启动。见[安装实际状态](evidence/camera-device-recovery-formal-install-readonly.json)、[只读挂载ELF](evidence/camera-device-recovery-formal-installed-mount.json)与[最终审计](evidence/camera-device-recovery-delivery-final-audit.json)。

所有历史失败与[原始调用](evidence/camera-device-calls.jsonl)保留，旧pending材料不覆盖。没有注册、上传商店或切stable；G07、全部供能顺序、玩家完整闭环、实体屏幕／按键／听感与完整第一版仍待后续。
