# P07 真实几何镜头与中枢构图独立复核

2026-12-30，P07-02.05／P07-03.05。由未修改生产Game／Scene的Agent审查镜头契约，编写独立CPU探针并查看实际诊断画面。最终生产Scene `86b5cfc`、CameraGeometry `fbb4aa9`、HUD `4865891` 的2934项CPU检查、新批22场同源设备工程与关键画面复核通过；正式原包已本地安装并实际核对ELF`5d42b6`，清理与原档保留确认。不由此批准G07、实体体验、完整第一版或公开发布。

## 独立方法与结果

在游戏目录执行 `python3 scripts/test_camera.py`。结果2934项检查、0失败，编译前后核对源代码哈希，见[独立脚本](../../../games/energy-island/scripts/test_camera.py)与[最终结果](../p07/evidence/camera-review-results.json)。实际渲染使用CPU mock；球扫参考只计算静态点到三角距离，再对时间采样和二分，没有调用生产扫球或BVH算法。

| 范围 | 已确认结果 |
| --- | --- |
| 解析边界 | 31情境覆盖双面、面／边／顶点、两类相切、退化线段／点、零长、零半径、起点受阻、非有限输入与负半径；15种旋转／平移／统一缩放保持接触比例 |
| 几何与BVH | 开放整组包围盒不充作实心体；非法几何拒绝替换旧树，空树合法替换。49局部三角及2000远处三角的240条线段与独立点距参考相符，远处几何未进入近处窄相检查 |
| 真实绘制对照 | 从实际 `near_world_` 顶点及 `draw_places` 提交矩阵重建三角；5个旧合法失败输入和四设施13个归位／正常阶段、三轴共156组相符。设施fixture先用诊断库存执行四次真实Repair事务，再有效读档，逐阶段检查State有效性 |
| 镜头安全 | 原肩点线段、构图候选的抬升目标线段与滤波后的最终target→eye都执行真实球扫，接触前保留0.05米余量；5个旧失败场的最终线段在真实表面之前。查询不改变快照、上传数量或3D提交 |
| 有界构图 | 108种互动／远近／侧向／合法极限镜头保持距离增量≤2米、总距≤10米、目标抬升≤1.2米；真正默认镜头的灯、四节点和全身投影在三视口内留边。该108组没有起点受阻，不推广到任意建筑内部 |
| 连续与生命周期 | 331个连续样本覆盖绕棚、缩距、解除遮挡、向外恢复、Pause与同一世界时刻恢复；本组最大向外步长0.013208米／帧。有效读档清除旧缩距缓存，游戏状态与快照不因查询改变 |
| 起点受阻 | 独立合成三角位于合法Game肩点时，明确返回blocked，眼点有限且非零长；没有把此fallback写作完整安全视线或解决了人物移动碰撞 |
| 查询上界 | 本组最大18次球扫／1170个BVH节点／547个窄相三角，包含12组构图候选与最终复查。这是CPU探针数量，不能代替新ELF真机耗时与内存预算 |

## HUD与实际画面

独立查看640×480英文、1024×768中文、720×720中文默认图，以及通知、砾回应、工作坊近镜头与棚内朝向图。默认中枢塔顶完整、人物清楚；通知和砾栏正文可读，方屏上下黑边保持。静帧不证明连续摇杆手感。

初版2.40米互动图的上左目标栏覆盖塔灯。对2.39／2.40米、已修转角0／0.12及坏位-0.45的72个固定候选计算真实安全与HUD占位，默认0.38／7米输入只有9米／抬升1.2米同时满足全身和设施构图；正常转角下该候选原HUD仍与灯交叠，调整构图评分不能产生第二个有效候选。

在现有目标栏候选末尾追加y=84位置后，2.39米的三个转角都能让灯、节点、人物与砾的保护区保持零交叠，既有零交叠位置优先顺序不变。最终独立探针额外检查正常转角0和最大0.12的两组真实互动HUD，目标与摘要对所有保护区均零交叠。诊断互动距离改为2.39米，并通过实际Game更新目标。

最终已逐项查看640×480、1024×768、720×720各中英文的六张 `camera-core-interaction.png` 新图：目标栏位于塔灯下方，塔顶灯与四缓冲节点清楚，人物全身可辨；实际A条分别显示 `Island core · View facility` 和“山脊中枢 · 查看设施”，英语目标保留两行，中文正文完整。方屏保持上下黑边。六图确认了这次互动HUD修正，未用此前2.40米的旧图替代。

工作坊crossing图虽已截在实体之前，建筑近墙仍占满画面并遮住人物；棚内缩距使人物很大，部分朝向头部或腿部越出画框。人物目前可以进入建筑实体，镜头避让没有补齐人物移动碰撞或所有狭小空间的可读性。本批关闭已记录的建筑穿透和真正默认截顶问题，不能宣称全部建筑体验完成。

同源真机的完整路线、差异负载、真实菜单／FN／继续／退出、查询耗时与HWM由[本批设备报告](../p07/device-camera.md)单独记录，不沿用4257候选预算。诊断库存、合成状态和自动规则不算玩家采集或完整闭环；实体按键、实体屏幕、扬声器／耳机听感与玩家理解仍需各自实际证据。

## 断连时的同源设备待验复核

本次独立复核仅检查本地证据，没有新开测试或清理。21个来源文件与生产提交`8e3c77b`及当前文件一致；冻结原生包`801da5`／ELF`5d42b6`、临时包`d6a769`与安装前远端SHA和正常install回执一致。独立逐项比较92个原payload，均未改变；原包93项、临时包120项CHECKSUMS和26份本机诊断种子的FNV通过。这些是包和诊断输入的身份，不是设备运行快照验收。

首场实际start后，退出时读取的唯一一条尾部报告8425帧／generation78、P99=33.6ms／max240.367ms、maxRSS165048KiB，camera单帧峰值18次／1770节点／959三角／3558.975µs，与设备文档一致。此条读取已无应用PID，不能计作同PID运行ELF、HWM或运行中系统余量采样。一次exit0的cmp／SHA回执支持current与final相同，尚无快照字节和FNV；本地`camera-device-replay-first.log`为下载失败留下的0字节文件，没有完整日志、当前候选Launcher finished0回执或设备图，不计成完整成功场。

该条camera日志的最终`blocked=true`，eye与target相距约0.001米，保留为自动路线末端的受阻镜头边界；8425帧完成不能证明全程人物与镜头视线安全。最长帧未归因，query峰值没有被直接当作长帧原因。

后续22场补验计划尚未启动；首场已经运行但未收齐，不能合称所有场均未运行，也不能计为22场已验证。临时ID、input、最长1800秒awake与临时文件未取得最终清理回执，正式候选未安装到正式ID；正式两档只有测试前`9b520`／`73c2`基线，最终原档保护状态仍待只读复核。本轮设备待验，不由本机／Web通过替代真机、G07或实体体验。

## 恢复后的保全与新场前提

设备恢复后，独立读取`recovery-20261229-212044`的完整本地证据。旧log10326字节／SHA`ebd039d`与远端回执一致，current与final各1789字节且逐字节相同，previous1775字节；独立核对三份FNV与SHA，分别为generation78／78／77，最终内容包含四记录、两升级与ending1，见[保全记录](../p07/evidence/camera-device-recovery-20261229-212044-protected.json)。这补齐了首场文件内容，未补出首场运行中的HWM或Launcher退出码。

[恢复基线](../p07/evidence/camera-device-recovery-20261229-212044-baseline.json)没有应用或监督进程，input590752仍存活且held_keys与全部可见轴为0，正式两档仍为`9b520`／`73c2`。远端临时包仍为`d6a769`；从已安装`payload.sqfs`实际读取的ELF为`5d42b6`。所查Launcher文件与journal没有给出旧first的finished0，因此该场仍为unknown，不把新场退出码填回旧场。

旧首场缺少退出回执不应永久阻止独立新场。历史保护的条件是先保全完整旧log／current／previous／final、核对远端SHA与两代FNV，并记录旧退出码缺失；新场使用独立label，取得自己的start、同PID／ELF、运行中HWM／MemAvailable、current=final与FNV及Launcher0。上述保全、无应用进程、零输入和冻结身份条件已满足，可以继续同一包的新验证，无需重装或重写旧证据。新场的运行采样与结束结果必须独立收齐，不能从旧first补数。

恢复读取的`boot-session`脚本显示系统只保留前262144字节，之后继续读入并丢弃，当前session.log已达到上限；旧0缺失不能简单归为日志轮换，新场也不能依赖该文件尾部取得退出码。应使用新场对应的独立Launcher状态或父进程wait回执，并把来源与监督PID、时间窗口一同保留。游戏最终日志、应用进程消失和SIGTERM命令成功均不能单独冒充Launcher退出0。

此前start后曾先观察到log缺失，随后同场出现应用PID；新场遇到此类窗口应有界只读等待身份，不能立即清档或重复启动。恢复时的原档与输入核对不等于全部新场完成后的最终清理、正式安装或原档保护结论。自动路线末端blocked回退、近墙与棚内构图、实体按键／屏幕／听感及玩家理解边界继续保留。

## 独立Launcher退出回执短场

从本地Debian `Packages.xz` 独立核对strace 6.13+ds-1 arm64条目的SHA：实际deb1295248字节／`d793af7`一致；提取二进制为ELF64／AArch64、SHA`e4f0c42`，与设备version回执一致。仅作为`/tmp`诊断工具使用，没有安装系统包或改入游戏包。

短场`recovery-probe-core-default`仅附加session父PID498的write／writev／wait4／waitid，不使用-f。实际原生PID606049、监督PID606043、ELF`5d42b6`与NoNewPrivs1记录齐全；[原始trace](../p07/evidence/camera-device-recovery-probe-core-default-launcher-trace.log)包含本ID的starting、本监督PID的wait4退出0、对应SIGCHLD及真实finished0输出，与[派生回执](../p07/evidence/camera-device-recovery-probe-core-default-launcher.json)一致。更早的Launcher UI PID591735未被当作本场监督PID，末尾新UI606111的未完成wait也未影响本场完整回执。strace时间前缀记录wait4进入时刻，不能直接用它当作退出时刻。

该场current=final共1719字节／generation4，FNV独立通过；新档没有previous，不制造缺失备份。实际640×480设备图中的塔灯、节点和人物清楚。该场仅1帧、含启动和退出截图，295.5ms分位数不混入完整路线或1800帧负载预算；它验证退出回执的方法，不批准完整性能。

短场后真实detach回执显示session PID498仍在、TracerPid恢复0并输出detached；随后新批附加的TracerPid为606790。新批每场退出证据按监督PID及本场starting／finished窗口独立核对，不能把归一化字符串或下一场输出当作本场来源；结果见下列新批审查。

## 新批完整保存路线

新场`recovery-run-20261229-213535-replay`独立收齐，不能替代旧first缺失的退出回执。实际8425帧／generation78／replay_complete，P50／P95／P99=33.4／33.4／33.6ms，最长233.795ms、启动1977.805ms、报告maxRSS164012KiB。29条运行采样均为原生PID607425／监督PID607417、ELF`5d42b6`与NoNewPrivs1，原生TracerPid全部0；实际HWM峰164320KiB、运行中MemAvailable最小600476KiB，没有把退出后的系统余量或短probe并入该组。

current=final共1789字节／SHA`7cdceab`／generation78，previous1775字节／SHA`1d2d1be`／generation77，三份FNV独立通过；完整最终内容包含四记录、两升级、ending1。原始trace唯一匹配本监督PID的wait4退出0，其前后本ID的starting与真实finished0输出一致。该新场的Launcher0与完整状态成立，旧first继续unknown。

本场13个camera标量全部有限，单帧峰18次／1770节点／959三角／3558.256µs；最终仍为framed=true／blocked=true、eye与target约1毫米。最长帧未归因，不能由聚合query峰值推定原因，也不能把该自动路线写作全程建筑视线或玩家完整菜单体验。新批其余场、最终原档／清理与正式安装按下节各自回执核对。

## 新批22场工程复核

新批22场、50份运行快照与18张设备图已逐文件独立核对，与[本批核算报告](../p07/evidence/camera-device-recovery-run-20261229-213535-report.json)一致。每场current=final，存在的previous全部FNV有效；每场原生PID／监督PID与ELF`5d42b6`一致，原始trace中本监督PID的wait4退出0唯一，并在本场的starting／finished窗口取得真实输出。13个camera标量有限、单帧查询≤18，设备图片SHA与下载回执一致。短退出场的高P99包含截图，未混入以下无截图负载预算。

| 无截图负载 | 帧数 | P99／最长帧ms | 实际HWM KiB | 运行MemAvailable最小KiB |
| --- | --- | --- | --- | --- |
| combined | 1800 | 33.5／131.999 | 159604 | 632424 |
| coast | 1800 | 33.5／40.575 | 159256 | 625956 |
| wind-load | 1800 | 33.6／176.784 | 159576 | 621932 |

三组各有7条同PID／同ELF运行采样，原生TracerPid为0，没有把session父进程的strace当作游戏进程跟踪。新replay的29条采样与这三组分别核算，旧first及1帧退出回执probe没有混入新批统计；各最长帧仍保留，未由query聚合峰值归因。

`core-lifecycle`实际Pause由None→Pause→None，FN焦点off在2.947秒、on在2.981秒，差0.034秒，对比虚拟系统菜单输入等待1.8秒只恢复约一帧，未补离焦壁钟。三位小数打印和30FPS帧间抖动不能按精确0.033秒作硬相等判断。该场SIGTERM到应用及监督退出757ms；普通继续场743ms，previous逐字节等于生命周期场的final，首次修复／结尾反馈为0。`core-menu-exit`没有发SIGTERM，以START、四次Down和A退出，实际截图选中“保存并退出”，本场Launcher0成立。

已逐项查看全部18张新批设备图。默认、2.39米互动、生命周期恢复与普通继续的塔灯／节点清楚，互动A条正确，目标栏让开灯；菜单退出的实际选择与输入回执一致。绕工作坊后视线恢复；工作坊近墙仍遮住人物，棚内多朝向截去头脚，高俯角下胸部占满画面。镜头安全缩距的工程验证通过，不把这些狭小空间的构图写作完整品质通过。静帧与虚拟输入仍不替代实体按键、屏幕或听感；最终清理、正式安装与原档保护由随后独立回执确认。

新批结束后的清理回执已核对：session TracerPid恢复0，input／awake退出0，清理前后held_keys及全部可见轴为0；临时ID与测试save移除，最终进程列表没有原生游戏或本轮helper，正式两档仍为`9b520`／`73c2`。诊断strace与原临时文件删除回执为exit0。

之后正式原包第一次上传实际exit1／36.49秒连接超时；后续RemoteOps完整传输7586091字节、SHA`801da5`，只读预检同值。再发送的正常install命令实际SSH exit255且没有输出，当时安装结果为unknown，原调用记录保留，没有盲目重复安装。

随后[正式状态只读回执](../p07/evidence/camera-device-recovery-formal-install-readonly.json)确认正常ID／0.1.0及payload中的实际ELF`5d42b6`，原档仍`9b520`／`73c2`；[实际只读挂载](../p07/evidence/camera-device-recovery-formal-installed-mount.json)再次核得相同ELF，`/proc/mounts`为squashfs／ro。已检查记录的执行命令，正常EXIT trap执行umount与rmdir，后续审计中挂载目录已不存在。安装实际状态由这两次读取确认，不把SSH 255回填为成功响应，也不由CLI版本号单独推断。

正式交付后的第一次rmdir因临时profile内`.home`／Pulse残留失败，保留该失败回执；随后只对临时ID目录nofollow删除5项，外部`/tmp/pulse-s6YhteYQrpJA`经列出为空后rmdir成功。[最终审计](../p07/evidence/camera-device-recovery-delivery-final-audit.json)的记录命令以退出断言核对无UID20020进程、无临时或正式native、本轮`/tmp`程序与文件、输入socket／ready和临时profile；实际exit0、无超时或截断，session TracerPid为0、原两档完整SHA与测试前一致。delivery-awake也实际status0释放，正式游戏本轮没有启动。

本批本地交付与清理已完成。旧first退出码unknown、两次长帧240.367／233.795ms未归因、自动路线末端约1毫米blocked回退，以及近墙／棚内构图和实体体验边界继续保留；本机、Web或22场工程通过没有被用作G07、玩家完整理解或商店发布的批准。
