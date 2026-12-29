# P06 Bob导入／短距／分组关节独立技术复核

历史复核记录：HUD静态三角数问题已由主Agent修正；最新源码、导出边界与重复回归结论见[当前Bob独立复核](p06-bob-current.md)。下文保留当时的输入哈希与检查范围。

本报告由平台Agent独立复核。被审引擎的转换器、BobModel与Scene导入／关节／短距逻辑由主Agent实现；复核者此前只制作环境模型，没有参与该引擎实现。本次不修改src、SDK、构建或设备，不打开窗口，不重建游戏目标；只在临时build目录编译CPU探针并mock上传／绘制。

当前结论：导入数据保护、标准Y-up、prefix合批、CPU失败保护、分组关节与短距边界检查通过。调试HUD仍以旧静态triangles_显示“tris”，已发主Agent修正，最终结论待该指标说明关闭。新候选完整30 FPS、实体输入／屏幕／听感和G06整体门槛不由本报告代替。

## 输入与方法

读取[转换器](../../../games/energy-island/tools/convert_models.py)、[BobModel接口](../../../games/energy-island/src/bob_model.hpp)、[读取实现](../../../games/energy-island/src/bob_model.cpp)、[Scene](../../../games/energy-island/src/scene.cpp)及SDK已有Mesh3d／Mat4实现，并核对11项真实GLB／EIM与`assets/models/report.json`。

CPU loader探针直接编译实际bob_model.cpp，以计数器mock Render3d::upload_mesh，记录每个输入是否成功、上传次数、parts、triangles及原模型是否保留。另编译实际Scene::draw_character／draw_nodes／draw_decor／rebuild_world与Game／content／SDK math3d，mock Renderer记录真实提交矩阵和顶点，不调用任何窗口或GPU函数。临时探针使用`-std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror`；Scene探针通过函数节与gc-sections丢弃未调用UI路径。

本机原始资料在`games/energy-island/build/bob-import-review/`：`loader_probe.cpp`、`scene_probe.cpp`、`check.py`、`results.json`与`scene-results.json`。build不提交；报告记录实际方法、输入身份与原始结果哈希，不把mock upload成功写成真实GPU通过。

## 导入边界与已关闭问题

初次复核发现三个实质问题，均先交给主Agent修改，再对最新实际代码复测：

1. loader原来读完首组就上传，后续损坏／重复group／尾随才拒绝。现先解析并完整验证全部CPU数据与EOF，随后统一上传，失败时不替换原模型。
2. runtime原来只检查位置有限。现与转换器一致，三个位置分量均要求绝对值小于512，并验证group为小写字母、数字、下划线。
3. converter原来未拒绝负offset、声明buffer长度之外的view及负mesh引用。负mesh实测会被Python索引成最后mesh并改变模型三角数；现在view/accessor非负、完整范围在声明buffer内，索引经显式0≤index<len检查后读取。

165种坏EIM逐一在空模型及已有有效模型两种前提执行，共330次检查，全部load=false、upload=0；已有模型的parts／triangles保留。覆盖有效小档每一字节位置的截断、magic、group0/33、名字0/128／大写／NUL、vertex0／非3倍数／200001、重复group、尾随、超16MiB、NaN／Inf／1e30／±512位置、坏法线和越界颜色，以及首组有效但第二组损坏。

八种坏GLB元数据均拒绝：负view offset、负accessor offset、view超声明范围、accessor超限、额外node变换、坏group、声明buffer为0、负mesh引用。没有依赖Python负索引读取或在坏输入下输出“看似有效”的替代模型。

11份真实EIM均成功，mock upload次数恰好等于prefix groups数，上传完成后所有mesh ready、三角数与实际转换报告一致。11份真实GLB复制到临时目录后重跑实际convert，EIM均与资源目录逐字节相同；未改资源目录文件。模拟第二次GPU upload失败时，函数返回false，旧模型保持完整；实际Mesh3d为RAII，候选资源由局部容器管理。该mock不验证驱动的内存不足或真实GPU释放行为。

## 坐标、合批与就绪

Bob GLB已是标准Y-up／正面-Z，转换器明确要求mesh节点不带额外matrix／rotation／translation／scale，直接保留已烘焙POSITION，NORMAL只做单位化；runtime同样不交换轴。根位置与源GLB一致，不发生第二次Z-up转换。

按name的第一个`__`之前prefix合批：五环境模型分别只有core一组；林舟保留core／left_arm／right_arm／left_leg／right_leg五组，砾保留core／left_leg／right_leg三组；苗圃、风轮、中枢为core／rotor，潮闸为core／gate。输出sorted groups保持确定次序，真实11模型的上传次数和part／triangles均符合该契约。

EIM文件16MiB、groups1～32、group名1～127字节、每组顶点1～200000且为3倍数，所有位置／法线／颜色有限，位置和颜色有明确范围，法线长度平方0.8～1.2，重复名字及尾随数据拒绝。CPU完整验证后才上传。App在scene.init失败或scene.ready不足时退出；ready同时要求世界、near_world、Bob全部模型与RenderTarget有效，不会从部分就绪状态开始主循环。

## 分组关节与方向

实际Scene::draw_character的CPU／mock提交矩阵检查四个基本朝向、walk_phase0.7，模型正面-Z与预期世界方向相同，最大误差`1.51e-7`。手臂肩关节和腿部髋关节经`root × T(pivot) × Rx × T(-pivot)`后保持固定，最大误差`2.38e-7`；整组附属物随该组移动。每次角色探针先把计数设为0，再确认一次绘制实际提交1个投影底形＋林舟5组＋砾3组，计数为64＋3226＋1252三角面。完整每帧计数重置另由Scene::draw源码复核。

角色全局yaw来自Game::facing_direction，无镜像缩放；四向前方向量正确。砾位于玩家后侧并按同一地形取高度。设施活动prefix及轴心与Bob源契约一致：苗圃绕(0,2.1,1.1)的X，风轮绕(0,4.6,-0.25)的Z，中枢绕(0,3,0)的Y；gate只沿Y上移1米。这些是刚体分组关节，不宣称GLTF蒙皮或完整动作审美已经验收。

## 近景、资源和统计

实际rebuild_world的CPU顶点记录显示：world18540三角面、near_world10476三角面，移除8064三角面的旧decor段。near保留terrain连续前缀30816顶点，以及原世界后续设施／通路段的逐字节相同suffix；源码的terrain_end..decor_end正是旧树／岩装饰，没有把旧远树继续绘制在正常游玩场景。Title保留全岛旧静态视图，正常游玩使用near_world。

实际draw_decor的33.99／34.01m两边界测试，仅近侧提交Bob模型，环境／设施中心按XZ距离34m裁剪。draw_nodes在23.99／24.01／27.99／28.01m四边界验证：资源本体按28m显示；勘测条件满足的潮闸晶簇，24m以内另提交独立铜色ring，24m外本体仍可显示但marker不提交。marker未通过改变晶簇固有颜色伪装。

submitted_triangles在每次Scene::draw开头重新赋值为海面2＋本帧world／near静态量，随后真实Bob parts、动态基本体和修复粒子逐次加入；没有跨帧累加。main单独记录peak_submitted_triangles，因此旧静态triangles字段不代表新完整负载。调试HUD当前仍使用triangles_，已建议改为submitted_triangles_；不能在该HUD修正前把所显示18540解释为当前新模型总负载。

## 实际输入身份与剩余验收

复测输入SHA256：convert_models.py `f96fe0742ca9dbed480053a6e06e2c2ec28b048de5b3178eab84713d1324c968`；bob_model.cpp `4d1f5f7756b6b55dcdad5739a32271ac788fa92f03b1f08b0177d13c3ef7bdc8`；Scene.cpp `f550fe0bc60e3deea858c8ba346ad3655c182d3f987564ec099365ae7c19f4de`。模型资源哈希逐一与实际report.json核对。

原始CPU结果SHA256：results.json `8bf12d63f878d97e848380bdcd2eb8975e1028c15f2637986bfd30393945409a`；scene-results.json `18b467f6e71cff750a4283df116ed7844f244ba6c7fc1ea84aa406db58a073b9`。前者包含完整330次失败保护与真实资源、GLB mutation结果；后者包含实际提交矩阵、距离边界和world／near差异。

本报告没有取得新候选真机性能、实体手感、屏幕或听感，没有沿用旧714d/dec1作为新行为验收。主Agent须把修改后的同一候选重建、校验并冻结，再执行完整30FPS、左右轴方向、菜单退出、保存与系统生命周期验证。
