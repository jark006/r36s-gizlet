# P07 动作与HUD候选真机独立复核

2026-12-30，P07-02.04／P07-03.04。由未操作设备、未修改生产Game／Scene的Agent只读核对本轮包、原始日志、运行快照、实际PNG、清理与正式安装结果。结论为本批同源工程真机验收通过；G07完整品质、实体体验与玩家完整闭环未通过。

主报告为[设备验收](../p07/device-motion-hud.md)，结构化结果为[机器报告](../p07/evidence/motion-hud-device-report.json)。本复核等待19个成功场和全部清理／安装结果齐全后形成，未以阶段中间状态批准交付。

## 同源与原始数据

| 范围 | 独立核对结果 |
| --- | --- |
| 原包与合集 | 本地原包SHA-256为 `99214a3445a692314eafd7e23b220ad496f1a4cf44c023589d2fd28b401edffc`，合集为 `649de3c61d1050034f199b31991a56952958b984c1d4a53893d45b010b9aec43`，均与远端记录一致；93／108条CHECKSUMS分别全部通过。独立逐项比较ZIP，原文件只改变manifest／CHECKSUMS，新增14种子与 `bin/validation.sh`，没有删除或替换原始payload |
| ELF与运行 | 两包内ELF均为 `4257e9201fa42521af7f1cd7a7b0c4d035b01eafb1ebc487b41842631e23ae11`。8425帧场四份运行采样均为实际PID559191／监督559183、UID20019、NoNewPrivs=1，并实算同一4257；自然操作场各有同源运行身份 |
| 19成功场 | 每场原始日志末尾metrics及feedback_totals与机器报告逐项完全一致；原始Launcher收集均含实际 `finished with status 0`。不以收集命令exit0代替应用退出0 |
| 运行快照 | 独立复算全部52份实际文件的头部长度及FNV，全部有效；其中50份属于19成功场，另两份为未修复的首次wind-early，不进入成功计数。19场各current与final逐字节相同；四普通继续previous分别等于对应上场final |
| 诊断种子 | 独立复算合集内14份种子的长度／FNV，通过。材料、地方修复／供能前置和取景是诊断输入，不当作玩家取得或完整游玩成果 |
| 实际图 | 19成功场包含15张PNG，独立检查PNG头、尺寸均为640×480，并逐张查看。无截图的8425帧与三负载场不计默认screenshot_ok=true为截图证据 |

上述原包、合集与运行身份见[候选](../p07/evidence/motion-hud-device-candidate.json)、[远端合集](../p07/evidence/motion-hud-device-bundle-remote-sha.json)和[运行采样](../p07/evidence/motion-hud-device-replay-samples.json)。本机与Web生产源未因本次设备验证改变；本报告不混用旧c4／c897候选结果。

## 性能与采样

| 场景 | 帧／P99／最长帧 | 调用／实际提交三角 |
| --- | --- | --- |
| 完整自动路线 | 8425／33.5／135.252ms | 124／95472 |
| combined | 1800／33.6／35.828ms | 87／73472 |
| coast | 1800／33.6／189.665ms | 98／75024 |
| wind-load | 1800／33.5／41.882ms | 111／92536 |

自动路线启动1768.119ms，P50／P95均33.4ms，报告最大RSS159724KiB；四份有实际应用PID的采样HWM峰160068KiB、MemAvailable最小607912KiB，约594MiB。combined与wind-load各有实际4257运行采样；coast采样没有应用PID，是退出后样本，其612512KiB余量不计运行内存依据。没有把采样写成长期无泄漏或零增长。

自动路线final为generation78、previous77，三地方与中枢、两营地升级、四记录及结尾齐全，current／final SHA为 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`。反馈总计修复6／先兆3／地方声18／结尾音0，与直接自动事务方法一致，不能当作玩家完整菜单或系统FN验收。

三静止负载四请求竞争三份供能，其顺序分别为Workshop／Garden／Wind／Tide、Tide／Workshop／Garden／Wind、Wind／Tide／Workshop／Garden；新种子及final均没有两营地升级，静态20136三角。两升级只由本轮完整自动路线覆盖，不把三负载当量产最大场或所有供能顺序。coast无截图最长189.665ms和自动路线最长135.252ms均保留、未归因；自然输入短场包含菜单、截图、保存或系统等待，未混进上表预算。

## 实际操作与画面

| 范围 | 独立核对 |
| --- | --- |
| 四设施成本 | Sun从100材料到96／98／100／99／99，Wind到97／96／100／99／98，Tide到98／95／100／99／98；Core种子前置已经实际耗料，91／89／100／97／95到91／83／100／95／92。各成功场原始event=feedback的repair_started恰1，不把feedback_totals的整数1算第二个事件 |
| 面板与归位 | Wind／Tide日志含A进设施、A确认、B回世界，面板等待不播放反馈；最终截图有初段粒子，普通继续为正常转角／抬升门位且无粒子重播。反馈开始至final世界时钟分别约0.367／0.400秒，均在1.2秒归位初段；输入程序的250ms等待不当作最终反馈精确耗时 |
| 苗圃生命周期 | 面板单独日志repair_started为0，B后开始一次；实际Pause／恢复、关闭Sun共享余量、移至渠旁、FN、砾页Panel13及SIGTERM成立。focus时钟7.328→7.361，差0.033秒，反馈总计仍1，current与final一致 |
| 普通继续 | 四场清除DEBUG_STATE／CAPTURE_SAVE，经正常Saves.load和标题A继续；恢复的是上场实际current／previous字节，最终previous严格等于来源final，repair_started及Ending均0。四张图均为世界而非标题远景 |
| 中枢结尾／菜单退出 | Core原始输入包含实际修复、接听及两页确认，Ending总计1、final generation5且ending=1；实际暂停菜单“保存并退出”图、Launcher0和完整final成立。Core普通继续保留结尾事实，不重播修复或Ending |
| 动作与采集 | 待机、步行、疾行、停步、小跳和采集均有独立真实虚拟输入及实际图。根据种子与final独立计算，步行位移约2.030米、疾行3.001米且体力100→91.997；小跳y从2.0122→2.7344米。停步图腿部已归直，采集图有进度条、材料仍100，未提前产出。静帧不证明连续动作手感 |
| SIGTERM | 14场SIGTERM原始结果均exit0，最长939ms，记录包含应用和监督进程退出；Core菜单退出另行成立，不与SIGTERM混为一种操作 |

逐张实际图确认：风轮／潮闸归位初段和普通继续姿势不同；苗圃停供／继续仍有水纹与新绿，但前景树挡住部分苗床／水渠；Core退出图为实际菜单，继续图为已修世界。[正向beacon图](../p07/evidence/motion-hud-device-beacon.png)采用合法0.315俯角／10米、塔顶金灯完整可见，目标栏位于右下，让开灯、人物和砾。[Core普通继续](../p07/evidence/motion-hud-device-core-continue.png)仍截去塔顶，不能由beacon取景批准默认近镜头或全部建筑构图。

## 清理、正式安装与失败边界

input／awake两个helper状态均为实际退出0，event4清理前后held_keys=0、八轴全0；QA设备、socket与ready消失。临时ID已卸载，两档及本轮精确 `/tmp/energy-island-motion-hud-*` 路径不再存在。复核依据为[helper清理](../p07/evidence/motion-hud-device-helper-cleanup.json)与[清理后只读检查](../p07/evidence/motion-hud-device-post-cleanup-readonly.json)，不把系统自有event4当成应删除的QA设备。

正式原包远端SHA为99214，[正常install](../p07/evidence/motion-hud-device-original-install.json)完成；只读SquashFS挂载实算安装ELF为4257，已卸载临时挂载，见[安装ELF](../p07/evidence/motion-hud-device-installed-elf.json)。普通两档[本轮基线](../p07/evidence/motion-hud-device-baseline.json)与[最终检查](../p07/evidence/motion-hud-device-final.json)完整SHA一致，分别为 `9b520d287a11dd42d266ee2348b43dcdd98d674848a002073e525e8d2a815f3d` 与 `73c2e3f6da93114f1eec08a2baa9b0b921de2c797d434a389e84c8182e088f14`；没有沿用旧1869两档基线。正式游戏未启动，未声明商店下载安装运行或公开发布。

首次RemoteOps请求Host is unreachable／not_sent，不是已执行操作。首次wind-early没有A／修复，虽Launcher0、两快照有效，也未计修复成功；重测wind-early-retry单独完整成立。随后整数1解析修正只重新核算同一成功场日志，没有重开或移填性能。

首次stop观察器143在已SIGTERM／部分收集后发生，缺完整metrics／Launcher，不进入19成功场；[失败记录](../p07/evidence/motion-hud-device-stop-observer-143.json)保留原始调用、当时cmp／SHA与重测身份。首场原始快照因文件名复用没有独立留存，不能再做FNV复算；50成功快照与另两份wind快照的统计不包含它。

本批工程真机结果支持当前候选、有限动作／修复／回访与三种负载。实体按键、实体屏幕、扬声器／耳机听感、连续手感、玩家理解、全部供能顺序及完整玩家闭环仍未验收；默认截顶、设施／建筑遮挡与G07品质继续后续工作，未批准量产、完整第一版或公开发布。
