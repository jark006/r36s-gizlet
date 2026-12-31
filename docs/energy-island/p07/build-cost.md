# P07 世界构建成本与三角数据缓存

2027-01-01，接续365850d／正式91a候选，工作包P07-02／03。本批合并基础／模型查询建树、缓存六个固定自然高度、预计算建树用的三角包围盒与双精度中心。最终e52候选已完成三处真实菜单修复对照，关闭计时后最长帧减少45%～50%；完整路线、16场独立核算及正式本地安装／清理完成，G07未通过。

## 实际修复对照

同boot abfb9912-bd86-4d54-a102-efe933713029、同原始91a包／最终e52包、同30 FPS／同三场菜单输入：A打开、A确认、等待并重复确认、B回世界开始一次反馈、暂停菜单退出。每场费用只扣一次，修复反馈一次，current=final、FNV及世界digest成立。诊断库存和前置不作为玩家成果。

| 场景 | 91a关闭计时max | e52关闭计时max | 减少 | 91a／e52启动 |
| --- | ---: | ---: | ---: | ---: |
| 苗圃 | 810.466ms | 441.838ms | 45.5% | 2746.962／2362.037ms |
| 风轮 | 820.971ms | 414.538ms | 49.5% | 2749.947／2300.748ms |
| 中枢 | 847.222ms | 448.282ms | 47.1% | 2771.691／2316.027ms |

每候选／场景一场off，on分项另列；不能从短场P99推断长期纯玩法预算，不能将启动2.3秒写为所有冷启动成本。新on显示一次CPU候选约313ms，Scene复用约92～95ms，最终查询树约167ms／Camera约58ms；原同项约330ms／110ms，GPU两网格提交仍约25ms。嵌套日志扰动计入父阶段，最终改善以off数据为准。

原生包314e9b5ff85d28e63ebd331c4aae44abb295ecbdb40d272545adfd707e1f5fa6／ELF e52e730e44600864ea230fdb87d1b74f2bf2e6f711487f291984fb8de952cda4，最后完整dev.sh test再次生成的原包与受测包逐字节一致。当前Web wasm64578a47882a3126430c1dbc16e9a5c103ce0e71159464a3d85ec1d24257f372，最终浏览器13功能／3输入／3修复切片／26镜头／2隔离音频检查均通过。原始数据在[evidence/device-build-cost](evidence/device-build-cost)，新执行器为[device_build_cost.py](../../../games/energy-island/scripts/device_build_cost.py)。

## 实现与安全边界

公开build(game)仍交付完整基础世界。私有build_base(game,false)仅供新build_with_models使用，省去随后被模型合并覆盖的角色／肩球／互动／射线四树；完整顶点、原件、校验、支撑和挂点照常生成。组合入口只操作局部next，模型与最终四树全部成功后才交付。公开attach_models和动态原件独立建树保持原语义。Scene未命中候选和带模型的事务使用新入口，上一批已验证候选移交保持原流程。

base_height只缓存六个固定地点的float自然高度，按原地点顺序执行全部六次乘加，包括weight=0。只在首次计算时使用两个volatile float坐标，避免Web编译期数学折叠与实际运行库的末位差异；正常查询不读volatile。不缓存修复后整块地形，不改风桥／潮区闭区间、角色、模型、画质、供能、材料或保存格式。

CharacterGeometry和CameraGeometry只在总三角数>8时生成临时TriangleBuildData数组，保存按原a→b→c顺序的包围盒与double(a)+b+c再除3的中心。递归只读span，按原order索引；Character保留index tie、Camera保持仅centroid<。总输入≤8沿用直接叶路径，大输入递归的小叶读同一个缓存。volume、查询和动态连续碰撞算法均未改，数据在build结束释放，不进入成员或快照。每条48字节，24576三角暂占1.125MiB；两持久类大小仍144／72字节，实际完整场HWM214356KiB／运行MemAvailable最小582976KiB。

## 独立验证与基准

[世界探针](../../../games/energy-island/scripts/test_world_build.py)比较原公开build+attach与组合入口，36合法状态、2592查询／动态段、空与5部分模型、重复attach、3原子失败和6缓存事务通过。全部顶点、四树输入／拓扑、闭合体、支撑格和挂点逐位一致；字段数量不作为玩家情境数量。见[独立复核](../reviews/p07-build-cost-plan.md)。

[地形探针](../../../games/energy-island/scripts/test_terrain_cache.py)并存编译365850d完整旧content.cpp与当前源码，host／实际ARM／真实Web各300000逐点与3轮基准均0失败。各平台旧／新输出FNV分别为82254eafc53eb739、33d51d8cefe792bc、a7bb612dba9ef23e，只要求同平台相等。每轮524288次查询的三轮中位：host50.491→24.536ms、ARM1043.611→420.899ms、Web70.4→32.3ms，均为函数成本，不当作游戏帧。见[地形复核](../reviews/p07-terrain-cost-plan.md)。

[三角缓存探针](../../../games/energy-island/scripts/test_triangle_build.py)直接从365850d取旧两Header，仅改namespace与当前类同编译。16样本集、538查询、30非有限／坏volume失败保护、5闭合体内部查询、完整三角／order／节点／拓扑／持久大小逐bit通过，共105161字段，来源SHA一致。24576三角5次主机中位Character10.938→4.707ms、Camera9.709→4.412ms，不代替真机。见[独立复核](../reviews/p07-triangle-build.md)。

最终完整主机包含1319规则、上述探针、888候选移交、动态／事务／访问／导航／全部供能／保存／模型／动作／HUD／镜头／资产及两包，退出0；最后源码保持冻结。正式真机完整Replay、FN／SIGTERM、标题继续、菜单退出与最后安装／清理全部收齐。

## 来源恢复与失败保全

首次只读观测原普通档ee53／2fb61后，真正首次设备写入前保全18代e43e1a90231f2f8345050396851b28592c865da7f4ede33792825a43d7751caa／9d6c77143fbcf50739096a64fb1cb539f79c626315a907cd940524abeb55c1d8，不能沿用上轮f75／e77。旧基线已安装0后断网，首场未开始；旧boot与13b2早期ARM探针、安装0及请求失败移到baseline-prior-boot。用户确认上线后只读取得新abfb boot，无Native、旧helper／tmp已随重启停止，原两档不变，临时payload仍91a；恢复同源包装与工具后才跑新场。

中间C733只含前两项优化，完整主机／Web／双包及三on／三off通过（max687／710／675ms），但分项显示最终查询树仍约330ms，故继续第三项。本地冻结包、原始12场中的6个中间场移到reuse-intermediate保留，不计最终16场、不移填预算。

首次普通缓存host／早期ARM通过，Web总780失败（含基准摘要），首8个有限高度各差1ulp；只用初始化运行时计算修正，未用误差容忍掩盖。旧Web包装曾忽略callMain返回值，status正确failed但exit_code不准确，最终包装和point／benchmark分开计数已修并验证。世界探针遇源码变动的场次被来源保护拒绝，三角探针两个前置工具错误均保留，未计成功。全部小型证据在[evidence/build-cost-host](evidence/build-cost-host)。

官方默认分支仍e837a6ecd390a3723321183cec99298850c0bf34，指南／脚本同源。剩余约0.4秒修复停顿、完整玩家按钮路线、全部供能渲染组合、实体手感／屏幕／声音与G07继续；本批没有Store注册、绑定、上传或stable操作。

长路线的主机采样命令退出143，原17次采样与退出记录保全；随后只读核对实际Native仍同PID22143／ELF e52／新boot与原两档一致，未重启或重开场，续采并合并已有样本。该主机退出不当作原生游戏失败或重跑预算。

## 最终完整候选与本地交付

无截图实际Game Replay同一PID22143／ELF e52完成9368帧／generation70，六地点、四修复、两升级、四记录与结尾，0fallback；current=final70、previous69。P95/P99=33.4/33.5ms、max421.655ms、startup2361.541ms，报告maxRSS213884KiB、合并20次实际样本HWM214356KiB／MemAvailable最小582976KiB；120次提交／95320峰值实际三角，最后world digest与旧完整基线一致。

三生命周期场实际FN世界时间只增加33ms，871ms SIGTERM与696ms普通继续退出，继续previous与来源final逐字节相等；修复与结尾首次反馈未重播，普通菜单退出和Launcher0成立。所有输入均为虚拟手柄经过实际系统与原生游戏，不代替玩家从零按钮闭环或实体屏幕／手感／听感。

[独立分析器](../../../games/energy-island/scripts/analyze_build_cost.py)与[最终冻结结果](evidence/device-build-cost/independent-analysis.json)核对6原版基线＋10最终候选场，共16场／11193项检查通过。旧boot未开始的基线和中间C733六场分开保全，不计入最终预算。续采手动collect曾未写profiles汇总，分析器正确拒绝15/16；随后仅从实际raw.log派生空profiles数组，确认off并重验全部通过，未伪造或重开场。

正式314e原包正常gizlet install返回0，并只读提取已安装payload.sqfs ELF e52核SHA，与临时受测及最后完整构建一致；见[安装与ELF](evidence/device-build-cost/reuse/frame-cost-formal-install.json)。Agent没有启动正式游戏，原18代两档仍e43e／9d6。临时ID、profile、输入／唤醒工具、CPU探针与全部本批/tmp已清，最后[只读审计](evidence/device-build-cost/reuse/frame-cost-final-audit.json)退出0，无Native或虚拟输入残留。

最终主机／Web五类JSON、同提交官方0 error／0 warning和[源码／两包来源](evidence/build-cost-host/provenance.json)归档。前后原包唯变化为原生程序、生成字体与CHECKSUMS，所有模型／音源／图像不变；字体因扫描源码注释产生差异，完整列表在[包差异](evidence/build-cost-host/package-differences.json)，不称所有资源逐字节相同。

本轮三个性能假设均有隔离函数／树结构证明和最终同输入实测。剩余约0.4秒同步修复长帧与2.3秒启动，下一批应评估分帧／异步候选准备及Camera/GPU提交预算，另补所有供能渲染排列、玩家完整按钮路线与实体品质。G07未通过；没有公开发布或stable操作。
