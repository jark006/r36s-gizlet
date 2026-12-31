# P07 修复事务几何先验与安全返回

2026-12-31，P07-02.06／P07-03.06。接续[活动设施批](dynamic-collision.md)，完成修复／营地升级的候选 CPU 几何先验，以及无落点返回／恢复和场景未就绪的保护。该批不表示 G07 通过。

## 行为与实现

`WorldGeometry::build_candidate` 从候选 Game 的永久事实建立独立世界，使用当前成功附着的同一组 Bob 模型；所有步骤成功后才替换输出，失败不触碰原世界。模型由 Scene 或探针持有，候选世界只借用已验证的不可变 CPU 输入，不重新读取磁盘或上传 GPU。

修复、棚屋与压机建设在材料／事实提交之前，先验证候选世界、真实三角支撑和完整角色胶囊。角色在新实体内时，于候选世界检查最后安全点及渡口的有限候选；位置、扣料、修复事实与 generation 一起提交。失败保持原快照、原料、经济成果和原几何。调位不恢复体力／稳定度，反馈仍只开始一次。无窗口纯规则测试保留独立于 Scene 的接口；生产入口仍必须绑定完整世界。

普通 Y 返回先在 Game 副本清除过时机械反馈，再按最终姿态检查落点；所有落点失败时不提交、不回血，封锁移动和保存，仍可从常规菜单退出。危险恢复同样先清反馈，成功后记录实际目的地；无落点或事务提交失败时不报告成功。有限落点在当前和归位两种姿态下均检查真实实体，尚未证明整个运动周期的包络。

Scene 重建 CPU、GPU 或镜头几何失败而永久版本不符时，Game 不继续使用旧 BVH 移动或保存；场景再次就绪后再绑定和放置。新游戏与成功读档设置独立待放置状态，Scene即使几何版本未变也重新验证位置；成功前不允许保存，避免同版本的新档绕过封锁。Saves 保留已验证的原存档输入字节，下一次正常保存的 previous 使用原字节，避免把旧位置调位后的重编码当作原备份。未来／全坏／超限输入的既有保护继续保持。

`character_totals` 的统计范围明确为 `dynamic_movement`，仅包括活动件运动阶段，不把它当作静态移动、支撑和互动的完整成本。

## 验证

独立 `scripts/test_geometry_transactions.py` 最终571项检查通过（首轮531项基础场，增加同版本放置、合法棚台中心／边缘恢复），覆盖真实 Bob 的六种地方顺序、两营地升级、精确一次扣料／一代、不回血、已穿入真实支撑柱的故障种子同代调位、NaN候选失效／未build世界、场景未就绪和巨大闭合原件无落点保护。该种子不是玩家路线。初次误选苗圃空洞作为穿入点导致探针失败，改用真实 `mirror_support` 柱位，没有放宽重叠要求。

独立 `scripts/test_placement_saves.py` 在真实 Main::Saves 与 SDK 原生保存后端完成7场／116项检查，正常事务、旧位置调位和有效备份恢复后的 previous 逐字节等于原输入；几何未就绪／无落点／pending-only 两档拒写。编译前后项目源码、SDK实现及库摘要一致，结果见 `evidence/geometry-transactions-native-saves.json`。测试已接入统一入口，最终冻结的完整test内实际执行116项原生保存检查。

继承的活动设施候选完整主机／Web结果已按SHA核对归档。初次整套回归运行至动作检查后，为修正独立复核发现的同版本新游戏放置缺口主动中止（143），日志归档 `evidence/geometry-transactions-test-review-stop.log`，不能记为完整通过。第二次完整入口已完成全部CPU及双包校验，但主Agent在执行中接入新保存脚本，改变shell读取偏移，末尾解析失败（2）；日志保留 `evidence/geometry-transactions-test-script-edit-failure.log`，不计完整通过。最后修正合法平台读档与边缘支撑后，源码 `Game e123ae86` 冻结的完整 `dev.sh test` 已0通过：1319规则、18胶囊／15支撑／504动态／571事务／116原生保存、共享世界1862652、1847切片／292动作／194 HUD／2932镜头、模型／资产与双包校验全部通过，见 `evidence/collision-final-host.log`。完整 `dev.sh test-web` 的13功能／3手柄／3切片／26镜头／2音频同wasm691b2c47全部通过，官方固定a70f1e5校验0 error／0 warning。原生包b96bb88a、ELF97b4c0d3、Web包02da0980及包内wasm身份在 `evidence/collision-final-provenance.json`，Web页面入口的HTML摘要与wasm摘要分别记录。

Web首次运行的13功能、3手柄场与3切片场通过，镜头在旧棚屋种子精确恢复断言处失败；原记录见 `evidence/geometry-transactions-camera-fixture-failure.json` 与 `evidence/geometry-transactions-web-fixture-failure.log`。六种旧种子的脚点为2.27940416米，实际共享棚台顶面为2.57024670米，原脚点落在实体平台内；种子生成器现读取真实Bob和WorldGeometry，只将脚点提高0.29084254米，并检查完整角色胶囊。水平位置、取景和经济事实不变；默认Web种子从当前源码生成到独立build/camera-web/seeds，保留旧设备种子及证据。精确恢复和全部镜头断言继续保持。独立复核还发现正常平台高度会被旧restore压回地形、平台边缘会被地形参考窗口排除；现保留正常输入高度，以原脚点查询最高支撑并在落脚后重验完整实体。平台中心和东侧(-6.3,39.5)的完整快照、经济／代数与几何重新放置均精确保持；原先中间Web场为修正边缘问题主动终止，最终完整Web0通过。

## 未完成范围

本轮初始RemoteOps不可达记录保留。用户确认设备上线后，environment与实际系统／输入检查成功，取得新boot `e1f9bada` 与普通两档 `f75ff4b6/e77f923e`、generation14、长度/FNV有效；不能沿用旧9b520/73c2。初次在线已启动30分钟preflight awake请求。上传前设备再次不可达，MCP outcome=not_sent，SSH22 No route及Windows22/8022均失败；没有上传、安装、启动或量测新候选。临时52ea验证包与原生ELF逐字节一致，571／116及工具就绪；用户随后明确掌机暂时离线，停止本轮重连。待设备恢复后按[设备执行入口](../../../games/energy-island/scripts/device_collision.py)完成实际验证并在线释放preflight awake。最新原始网络与候选记录在 `evidence/collision-device/`。

完整安全点运动包络／危险／肩点球与通行连接、固定检修挂点和互动视线、Replay可达站位、全部供能与玩家闭环、实体按键／屏幕／听感继续下一工作包。G07、量产、第一版和公开发布均未通过。
