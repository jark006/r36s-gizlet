# P07 世界构建成本方案独立复核

2027-01-01，输入为 `365850d`。本作者只读分析 `WorldGeometry::build`、`attach_models`、`build_candidate`、Scene 调用与现有探针，仅新增本报告，没有修改生产代码或访问设备。

## 结论与范围

候选移交已消除 Scene 的第二次完整世界构建，但一次事务仍先建四棵基础查询树，再为基础几何与 Bob 合并结果重建四棵树。最低风险方案是保留公开 `build(game)` 的完整可查询语义，新增原子 `build_with_models(game, models)`；只在这条内部组合路径跳过最终会被覆盖的基础四树。保留模型附加、活动原件、完整运动包络、最终合并树及修复事务规则。

建议先分项确认基础建树占比，再做上述优化与前后等价检查。现有真机只量测基础世界整体约0.23–0.28秒、附加约0.37–0.42秒，不能将整个基础时间算作可节省建树时间；当前修复剩余0.64–0.71秒、Scene约0.14秒也不是新方案的性能结论。

## 可追踪输入

| 输入文件 | SHA-256 |
| --- | --- |
| `world_geometry.cpp` | `d62b396ad6eedc450bf5e6f1246c3abb14ebf57bc1e0e5b66f43d24eb7cdcf6d` |
| `world_geometry.hpp` | `d22f939d641e56aae025d3c3fdbe485c298270bf6f28c982fd1a0f0677bc5ecf` |
| `character_geometry.hpp` | `37cd4d341b487f991ed943b42680900ead68924541de12bdbdf38b9a4097a069` |
| `camera_geometry.hpp` | `fbb4aa9e907a22b5b75871ea87d1e59de83f73dffb7ae3a50e0b857c192e58c7` |
| `scene.cpp` | `a95df98080b3cf8613111348b1e8e62288dbe08b4f8790e3487a4908ba278439` |

历史候选移交与16场工程结果见 [上批独立复核](p07-frame-cost-profile.md)，当前 G07 未通过。

## 重复构建的源码依据

`build` 先生成全部地形、装饰及基础设施顶点，验证有限值、颜色、原件身份／覆盖范围，分类角色体、肩球、互动和支撑三角，再建立2米支撑表。约第516行随后为 `character_geometry`、`shoulder_geometry`、`interaction_geometry` 和 `interaction_rays` 建树，最后保存查询树及其基础输入数组。

`attach_models` 复制这些基础输入，按六地点加入 Bob 固定三角、体、互动身份及挂点，同时为 rotor／gate 建立局部动态原件树及完整运动球。约第797行再为最终角色、肩球、互动和射线建树，覆盖 `build` 的四棵基础树。因此串联 `build + attach_models` 中，第一次四树没有参与任何查询或成为最终世界。

`attach_models` 的输入依赖是 `character_triangles_`／`character_volumes_`、`shoulder_base_triangles_`／`shoulder_base_volumes_`、`interaction_base_triangles_`／`interaction_base_identities_` 和基础挂点。它没有读取已建的四棵基础树。设施变换读取权威 State 的 `ground_height` 和刚体时相，不向半成品世界发起查询。支撑表和世界顶点仍须正常生成，不能随四树一并跳过。

公开 `build` 单独被共享世界、支撑、碰撞及故障探针使用，必须返回完整可查询基础世界；公开 `attach_models` 也被重复附加和故障测试使用，不能为了优化把基础数组破坏性移动走。角色语义仍按原 `kGeometryVolume` 分类，不能改成全部 `kGeometryCharacter`，否则地形会成为不合原契约的直立胶囊实体。

## 最小实现建议

抽取私有 `build_base(const Game &, bool finalize_queries)`，保留当前生成／校验／分类／支撑／近景／摘要流程，只有四棵查询树及基础互动射线的转换受该私有开关控制。公开 `build` 调用 `build_base(game, true)`，因此所有既有单独调用行为保持一致。不要提供外部可见的“未完成世界”开关。

新增公开 `build_with_models(game, models)`：在局部 `WorldGeometry next` 执行 `next.build_base(game, false)`，然后原 `next.attach_models(game, models)`；全部成功后一次移动至调用方对象。任何失败保留调用方原世界，局部半成品不能被 Game、Scene、保存或查询 API 持有。基础输入数组仍完整，最终四树由附加路径按原始输入顺序与算法构建一次。

只有两处生产入口需改：Scene 缓存未命中时用组合入口生成；`build_candidate` 在原源世界 `models_attached_` 为真时用组合入口，否则仍用普通 `build`。Game 的候选先验、同代 State 提交、缓存身份／呈现代、Scene 上传失败重试不需要修改。Scene 命中已验证候选时仍不构建 CPU 世界。

五个模型均为空的数组也应执行原 `attach_models`，保存 `models_attached_=true` 及原模型源身份语义，不能仅根据空数组退化成普通 `build`。组合入口保留基础数组，之后公开再次 `attach_models` 仍应能重新产生同样的最终世界。

本轮不建议同时合并角色／肩树、共享动态原件树、改BVH算法或预存基础世界。它们会扩大查询与所有权影响，难以隔离一次最终建树的成本和等价性。

## 分项插桩建议

使用现有 `OperationProfile`，继续由 `ENERGY_ISLAND_PROFILE=1` 控制；关闭时不读时钟、不输出，不新增逐三角日志。每个对象最多16项，现有帧及外层候选字段保持可追踪；组合入口改变计时边界时应明确标记，不能把合并总时间继续解释为单纯基础世界时间。

基础构建可记录：地形生成、装饰／设施生成、摘要与原件验证、语义分类、支撑网格、基础角色树、基础肩树、基础互动树、射线转换及基础射线树、基础发布。组合路径中跳过的四树明确记为跳过或接近零，不能把空计时当作已完成建树。普通公开 `build` 则保留真实四树成本。

模型附加可先记录基础数组复制、六地点附加整体、最终角色树、最终肩树、最终射线转换／树、最终互动树、身份排序与发布。若六地点附加整体仍是主要成本，可在每个地点内部单独用一个 profile 记录肩球／动态件、互动／挂点、角色／动态件三段，不重排原有循环。单个外层 profile 不应直接连续塞入18个地点分段而超过16项容量。

诊断日志的嵌套打印／刷新进入父阶段，自己的输出不进入自身总量；最终性能结论应有同源 profile-off 对照。`mesh_upload_submit` 仍只是主线程提交，不能写为 GPU 完成。任何失败profile需关联错误和最终状态，不以析构输出当作成功操作证明。

## 回归与验收边界

新增独立比较：同一 `Game` 与五个真实 Bob 模型，旧公开 `build + attach_models` 对照新组合入口，覆盖36合法世界、六地点附近及至少三个活动时相。逐位核对世界／近景顶点、摘要、原件范围、支撑、挂点与模型身份；核对当前胶囊、完整周期安全点、肩球、互动视线、短段可走及活动件移动／脱离结果。最终BVH原始三角身份、闭合体范围及稳定排序必须一致，不能仅比较渲染摘要。

原子失败比较应包括已有有效输出哨兵、非有限模型三角／不合法候选、全封闭无落点、空／部分模型数组、重复公开附加。组合失败不改源世界或输出哨兵；候选失败不扣料／不推进代数，成功修复与两升级只提交一次。单独公开 `build` 仍应能够直接提供支撑、互动与胶囊查询。

继续运行现有573事务、504动态、2045访问、888候选移交、116原生保存及六修复顺序／完整 Replay；共享世界、支撑、模型、切片、镜头、Web、双包和官方验收按最终源码完成。尤其保留两次GPU上传失败后的旧Scene／候选重试、同revision读档／新游戏、Game复制不持有大对象和普通继续不重播反馈。

主机先隔离新旧实现的重复冷构建与相同查询，避免同时运行编译或浏览器干扰成本。新冻结候选的真机至少覆盖启动、三个修复开关对照、完整无截图 Replay、FN／TERM／继续／菜单及原档审计；不沿用91a旧性能。明确剩余一次最终建树、动态树、顶点生成、镜头与上传成本。实体体验、全部供能渲染、G07和公开发布不由此优化自动批准。

本报告只批准上述实现路线及验收边界，不提供尚未实施方案的性能改善数值。

## 实现后的独立源码与专用探针

主 Agent 已实现公开 `build_with_models`、私有 `build_base` 和两处生产入口替换。本作者重新只读审查，未发现阻断问题：普通 `build` 仍传入true，组合路径在局部next中传入false，原始顶点／身份验证、语义分类、支撑格、近景和基础数组完整保留；只有随后覆盖的四树／基础射线转换跳过。模型附加和最终查询树成功后才发布，坏输入保留调用方完整世界，Game候选复用与Scene上传原子流程未改变。

新增 [独立探针](../../../games/energy-island/scripts/test_world_build.py) 使用真实 Bob 模型，以旧公开 `build + attach_models` 为参考比较组合入口。最终结果为36合法世界、2592个实际查询情境／2592个动态连续段、空模型及五种部分模型、3类原子失败和6次实际缓存事务，0失败；合计21702937项字段检查。数量包含逐bit顶点、三角和BVH节点关系，不能当作相同数量的独立玩家情境。

逐bit比较涵盖完整／近景九float顶点、摘要与原件语义、角色／肩／互动／射线四树的原三角、顺序、拓扑和闭合体范围、动态原件与全周期运动球、固定挂点、完整支撑三角及2米格引用。每个世界在三时相、六地点、四个站位查询支撑、当前完整胶囊、全周期／肩球安全、检修视线、真实可走段、静态连续移动和动态推进／脱离。样本实际包含2052清空／540阻挡及1512可见／1080遮挡，没有以全部空查询得到一致。

空／部分模型组合后可继续公开附加和重复附加；原始基础数组未被移走。普通单独 `build` 实际四棵树完整，未附加源世界的 `build_candidate` 也保持完整基础候选及未附加身份。坏模型分别验证组合输出哨兵、候选输出哨兵和真实Game升级失败；源世界、权威快照、材料和代数保留，失败不登记缓存。两升级及四修复成功候选与另建旧串联参考逐bit一致，公开缓存入口仍移动原缓冲且只消费一次。

最终 [结果](../p07/evidence/build-cost-host/world-build-results.json)、[原输出](../p07/evidence/build-cost-host/world-build-probe.log)、[编译日志](../p07/evidence/build-cost-host/world-build-compile.log) 和 [before](../p07/evidence/build-cost-host/world-build-sources-before.json)／[after](../p07/evidence/build-cost-host/world-build-sources-after.json) 来源均已归档。C++23／`-O2 -Wall -Wextra -Wpedantic -Werror` 编译通过，`ENERGY_ISLAND_PROFILE=0` 时原输出仅最终结果；before与after精确相等，归档时再读所有源码／模型SHA也相等。本探针无窗口／真实GPU，不访问设备，不证明真机预算或实体手感。

| 最终专用输入 | SHA-256 |
| --- | --- |
| `world_geometry.cpp` | `dcde71e0cb05a56f2a190b49253143e8e2d6462817c76e098d06f11fcd371bda` |
| `world_geometry.hpp` | `1a38a71a2dbb1dcf695b1b86571cb49f3fb1741cbb34a18fbc4332f4bf46b869` |
| `content.cpp` | `da706e684f6fc57ad37093f91e753e6402a08f98c0940b6a4d8cf7777f7e5da7` |
| `test_world_build.py` | `8e7634757dcca8a451f67841bfde3d56b710656cdf10b1f26144962487c304ec` |

主 Agent 同时增加六地点固定自然高度缓存。当前专用探针比较同一最终content输入下两条构建路径，不替代该缓存自身前后等价检查；该项应关联独立高度探针与其目标平台结果。

初次专用探针通过21510764项时尚未加入未附加候选分支，结果保留在 [初次来源](../p07/evidence/build-cost-host/world-build-initial-results.json)。补分支后的第二场程序没有几何断言失败，但验证期间content.cpp发生变化，来源保护拒绝该场；[漂移状态](../p07/evidence/build-cost-host/world-build-drift-status.json) 和 [原输出](../p07/evidence/build-cost-host/world-build-drift-probe.log) 保留。该场原before映射没有落盘，明确不能重构为冻结来源；最终脚本补存before／after后重新编译运行通过，没有混用第二场结果。

新插桩区分 `world_base` 的 `query_trees`／`query_trees_skipped`、`world_models` 的附加／最终树、`combined_world` 的组合总量，以及外层准确的 `cpu_world_and_models`。旧分析器的两段字段不能直接解释新合并总量；新的真机证据需用独立适配器并与旧场隔离。完整主机／Web／双包、目标平台高度缓存、同源真机及最后交付仍由主 Agent 继续验收，G07未通过。
