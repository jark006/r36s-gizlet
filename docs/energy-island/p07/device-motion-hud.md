# P07 动作与 HUD 候选同源真机验收

2026-12-30，P07-02.04／P07-03.04，版本0.1.0。设备为R36S／Gizlet OS v0.36.0、aarch64/lite、640×480。冻结候选完成19个成功场、50份成功运行快照及15张实际设备渲染图；本批工程真机验收通过，G07完整品质、实体体验与玩家闭环仍未通过。

## 候选与方法

原生包SHA-256 `99214a3445a692314eafd7e23b220ad496f1a4cf44c023589d2fd28b401edffc`，ELF `4257e9201fa42521af7f1cd7a7b0c4d035b01eafb1ebc487b41842631e23ae11`。临时合集 `649de3c61d1050034f199b31991a56952958b984c1d4a53893d45b010b9aec43`只更换临时manifest／入口／CHECKSUMS并增加14份诊断种子，原始payload逐字节相同，见[候选身份](evidence/motion-hud-device-candidate.json)。原包没有修改生产代码或重新打包。

首次RemoteOps只读请求为Host is unreachable／not_sent，随后使用项目规定的root SSH临时askpass入口，不保存凭据。所有场经正常`gizlet install`／`gizlet start`交给Launcher；音频、真实保存与30 FPS均启用。长场AUTOPLAY=1、固定50ms模拟且不请求截图，其余场AUTOPLAY=0；三静止负载不请求截图。自然输入由内核虚拟手柄按实际`gizlet input resolve`映射发送，不冒充实体按键。

14份种子由真实Game导出并重新restore／valid_state核对，人物与取景、100材料及前置设施属于诊断输入。设施种子另验证首次Game.update确实选中对应设施，自举采集选中木料节点。普通继续只恢复上一实际场生成的current／previous字节，通过正常Saves.load和标题A继续，清除DEBUG_STATE／CAPTURE_SAVE，不使用合成种子替代读档。

有限工具入口为[device-motion-hud.py](../../../games/energy-island/scripts/device-motion-hud.py)、[种子生成器](../../../games/energy-island/tools/device-motion-seeds.cpp)、[本轮真实输入](evidence/motion-hud-device-runner.py)与[独立核算](evidence/motion-hud-device-analyze.py)。完整结果见[机器报告](evidence/motion-hud-device-report.json)与[原始调用](evidence/motion-hud-device-calls.jsonl)。

## 无截图完整自动路线

实际PID559191／监督559183、UID20019，运行路径ELF四次再次实算为4257，NoNewPrivs=1。实际数据见[日志](evidence/motion-hud-device-replay.log)、[指标](evidence/motion-hud-device-replay-metrics.json)和[运行采样](evidence/motion-hud-device-replay-samples.json)。

| 指标 | 实际结果 |
| --- | --- |
| 帧数／启动 | 8425／1768.119ms |
| P50／P95／P99 | 33.4／33.4／33.5ms |
| 最长帧 | 135.252ms，保留，未归因 |
| 报告最大RSS／运行采样HWM峰 | 159724／160068KiB |
| 运行样本MemAvailable最小值 | 607912KiB，约594MiB |
| 峰值调用／实际提交三角 | 124／95472 |
| 最终静态几何 | 20208三角，与动态提交分开 |
| 完整成果 | 三地方／中枢、两营地升级、四记录、结尾；current=final generation78，previous77 |
| 反馈总计 | 修复6／先兆3／地方声18／结尾音0 |

current与final逐字节相同，SHA-256 `7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`；完整代及FNV通过。该路线包含直接事务，不代表玩家完整菜单；没有FN验收，也没有请求全部供能组合。未请求截图时screenshot_ok默认true，不计截图成功。运行采样不证明长期无泄漏，未修改GPU频率或governor。

## 实际修复、动作与回访

| 场景 | 实际验证 |
| --- | --- |
| 风轮／潮闸归位初段 | 真实A进入设施、A确认，面板等待3.2秒不开始反馈；B返回后一次修复事件。输入脚本等待250ms后发送SIGTERM，从repair_started到final实际游戏时钟分别经过约0.367／0.400秒，均处于1.2秒归位初段；实际图可见归位与粒子，随后普通继续直接为修后姿势，无反馈重播 |
| 苗圃生命周期 | 635帧，实际一次修复，反馈开始后Pause／恢复、实际关闭共享余量、移动至渠旁、系统FN、砾页Panel13与SIGTERM754ms。focus时钟7.328→7.361，仅差0.033秒，反馈总计仍1；水纹保留 |
| 中枢结尾与退出 | 347帧，实际A确认修复、接听与两页确认，一次Ending事件、generation5；菜单“保存并退出”、current=final与Launcher0成立 |
| 四处普通继续 | 使用实际上场档，正常Saves.load／标题A继续；previous恰等于对应上场final，修复／供能／结尾事实保留，修复与Ending总计均0 |
| 人物动作 | idle、walk、sprint、stop、hop、collect各独立场；步行实际移动约2.03米，疾行约3.00米且体力下降；停步图已收势，小跳高度2.012→2.734米，采集图未提前产出材料。均真实输入、实际退出帧渲染与完整保存 |
| 中枢正向HUD | 合法pitch0.315／distance10、正向yaw0，塔顶金灯完整可见，目标栏让到右下，摘要不遮灯。该图不批准默认近镜头或全部建筑构图 |

四设施实际库存按wood／stone／crystal／brace／wire核对：苗圃100→96/98/100/99/99，风轮100→97/96/100/99/98，潮闸100→98/95/100/99/98；中枢诊断前置已实际耗料，初值91/89/100/97/95→91/83/100/95/92，仅扣中枢一次费用。前置与100库存不算玩家取得。

关键图：[风轮初段](evidence/motion-hud-device-wind-early-retry.png)、[风轮继续](evidence/motion-hud-device-wind-continue.png)、[潮闸初段](evidence/motion-hud-device-tide-early.png)、[潮闸继续](evidence/motion-hud-device-tide-continue.png)、[小跳](evidence/motion-hud-device-hop.png)、[采集](evidence/motion-hud-device-collect.png)、[正向中枢](evidence/motion-hud-device-beacon.png)。它们是同源设备渲染图，不是实体屏幕照片或连续试玩录像。

## 四请求争三供能

| 场景 | 帧／P99／最长 | 调用／实际提交三角 | 请求顺序 |
| --- | --- | --- | --- |
| combined | 1800／33.6／35.828ms | 87／73472 | Workshop／Garden／Wind／Tide |
| coast | 1800／33.6／189.665ms | 98／75024 | Tide／Workshop／Garden／Wind |
| wind-load | 1800／33.5／41.882ms | 111／92536 | Wind／Tide／Workshop／Garden |

每场前三请求获得三份供能，第四等待，current=final、Launcher0与音频初始化成功。coast无截图最长帧189.665ms完整保留，未归因或重开场；它不与截图／系统短场混合。coast的采样已无应用PID，是退出后样本，不计运行HWM／内存余量。

新静止负载种子未增加两营地升级，最终静态20136三角，不能与此前含升级的负载数字作严格同内容对照，也不代表量产最大规模。两升级已由本轮8425帧完整路线覆盖；全部供能顺序与玩家供能操作仍留后续。

## 失败边界、清理与正式安装

首个wind-early仅记录B，没有A／修复事件，generation0，虽然Launcher0及快照成立，也不计修复成功；原始场完整保留。增加稳定运行等待与实际4257身份核对后，wind-early-retry成功。收集器随后把feedback_totals的整数1也当修复事件，只修正解析、复核同一场原始日志，没有重开该成功场。

首次stop本机观察器在应用已SIGTERM结束／下载快照后退出143，尚未收齐metrics／Launcher，未计成功；当时原始调用、cmp／SHA及[边界记录](evidence/motion-hud-device-stop-observer-143.json)保留。随后完整重测通过，未把首场预算填入重测；由于复用了stop文件名，首场快照原字节没有独立留存，该限制明确保留。

input／awake两helper真实退出0，event4清理前后held_keys=0、八轴全0，QA设备／socket／ready消失，临时ID正常卸载，其两档和本轮精确`/tmp`路径已删除，见[清理](evidence/motion-hud-device-helper-cleanup.json)与[清理后只读复核](evidence/motion-hud-device-post-cleanup-readonly.json)。

正式原包独立SSH传输、远端SHA再次为99214，[正常安装](evidence/motion-hud-device-original-install.json)完成；只读临时挂载实算安装ELF为4257并卸载挂载，见[安装ELF](evidence/motion-hud-device-installed-elf.json)。本轮普通两档基线为9b520d28／73c2e3f6，最终完整SHA相同，见[基线](evidence/motion-hud-device-baseline.json)与[最终核对](evidence/motion-hud-device-final.json)。正式游戏未启动，不声明掌机商店下载安装或公开发布。

50份成功运行快照长度／FNV通过；另用冻结Game源码-Werror编译验证全部52份实际快照restore／valid_state，包括首个未修复风轮的两份，但该失败场不进入19成功场统计。

实体按键、实体屏幕、扬声器／耳机听感、连续动作与玩家理解仍未实测。默认近镜头截塔顶、设施／建筑遮挡、完整供能顺序与真实玩家闭环继续P07；G07、量产、完整第一版及公开发布尚未通过。
