# P07 三角建树缓存独立复核

2027-01-01，输入为 `365850d` 的角色／镜头查询树和本轮局部三角缓存实现。主 Agent 负责生产源码与设备操作；本作者新增独立探针、只读审查并归档本报告，没有修改生产源码或访问设备。本报告仅复核第三项建树缓存，不混入组合世界、固定高度缓存或中间 C733 真机结果。

## 结论与来源

独立结构／查询等价和主机构建成本检查通过：16个主机数据集、538组查询、30类非法输入拒绝、5次实际闭合体内部查询，共105161项字段关系，0失败。结果不表示16个设备场，也不批准最终真机性能、实体体验或G07。

旧参考直接读取 Git `365850d:games/energy-island/src/character_geometry.hpp` 和 `camera_geometry.hpp` 原文，只把 `namespace energy_island` 替换为 `triangle_reference`，与当前两类在同一C++23程序中编译。没有用当前建树方法重新生成“旧参考”。原文／编译参考的SHA及修改方式见 [参考来源](../p07/evidence/build-cost-host/triangle-build-references.json)，参考完整头文件亦已归档。

| 核心输入 | SHA-256 |
| --- | --- |
| 原 Character 参考 | `37cd4d341b487f991ed943b42680900ead68924541de12bdbdf38b9a4097a069` |
| 原 Camera 参考 | `fbb4aa9e907a22b5b75871ea87d1e59de83f73dffb7ae3a50e0b857c192e58c7` |
| 当前 `character_geometry.hpp` | `03ac2e8360b8116b05fda3ae97eac3352889185eca8daa43850c1fbd15dc1619` |
| 当前 `camera_geometry.hpp` | `bb091fa0474c5ad5c340245a8b6df6372b0ed5c313f1bef04070e3cef8412123` |
| `triangle_build.hpp` | `2855db327301d9df2e925d3d31e77e090784a56881c3c00881037edc0ea8089f` |
| 独立探针 | `e15d3d1670f34124f7cc11f7530fb34e0a8d8b7ee2a7f674769e758371000638` |

可重复运行 [独立脚本](../../../games/energy-island/scripts/test_triangle_build.py)。最终 [结果](../p07/evidence/build-cost-host/triangle-build-results.json)、[原输出](../p07/evidence/build-cost-host/triangle-build-probe.log)、[编译日志](../p07/evidence/build-cost-host/triangle-build-compile.log)、[before](../p07/evidence/build-cost-host/triangle-build-sources-before.json)／[after](../p07/evidence/build-cost-host/triangle-build-sources-after.json) 已归档；两次来源映射完全相等，归档时再读源码／SDK及参考SHA仍一致，原输出与结果的所有探针字段相等。

## 独立结构与查询检查

数据覆盖0、1、2、7、8、9、16、65、1024及24576个随机三角，以及同centroid、细长、退化、正负零、正负 `3e38f` 和12个独立闭合箱。逐bit比较全部原三角及稳定身份、`order`、每个BVH节点的包围盒／范围／子节点拓扑、闭合体范围／包围盒、体树顺序和节点。没有仅用最终渲染摘要判断树一致。

每组查询比较胶囊最近距离／真实三角身份、直立胶囊首交、有界滑动完整路径、任意方向端点连续推进及Camera球扫，输出和访问节点／三角／推进次数逐bit一致。闭合体内部查询实际出现，没有仅在所有物体外验证查询。非法输入覆盖NaN与正负无穷在三个角、三个轴的27组合，以及3个非法闭合体范围；新旧实现均返回失败，四棵既有哨兵树保持完整不变，非法胶囊／Camera查询行为也一致。

源码审查确认缓存保持a、b、c的最小／最大顺序，centroid按 `double(a) + b + c` 左结合再除以3，Character保留同中心按原索引比较，Camera仍仅用centroid `<`。轴选择、叶阈值、闭合体构建和全部查询算法未改变。符号零、同中心、极大坐标及退化集的结构逐bit检查支持这些边界。

## 小输入、持久对象与暂存峰值

输入三角总数不超过8时，不申请三角缓存，沿原三角直接计算节点；输入为空仍不建节点。大输入在递归过程中共享只读span，子叶仍采用阈值8和原范围规则，其包围盒也可读取上层局部缓存；不能把这描述为所有递归小叶都重新走直接三角路径。

缓存vector仅存在于 `build` 内，建树结束即释放，不写入几何成员或快照。探针直接断言新旧 `sizeof(CharacterGeometry)` 和 `sizeof(CameraGeometry)` 相等；独立 [本机布局核对](../p07/evidence/build-cost-host/triangle-build-layout.json) 为Character144字节、Camera72字节、每条 `TriangleBuildData` 48字节。span不持有缓存所有权，递归均在局部vector生命周期内完成。

新增暂存数据量为48×N字节，加分配器开销；24576三角的缓存数据为1179648字节，即1.125MiB。每次建树使用一个局部缓存，多类查询树顺序构建不要求同时保留全部缓存。这个数字是数据布局及请求量说明，不是进程HWM量测，不能据此宣称整次修复峰值内存只增加1.125MiB。最终设备HWM及系统余量仍需来自新候选采样。

## 主机构建中位成本

最终归档场对同一24576三角输入交替构建旧／新类型，一轮预热不计，随后各五次取中位；输入复制准备与对象析构不在计时内，计时覆盖真实 `build` 的验证、排序及建树。

| 查询树 | 旧参考中位 | 当前中位 |
| --- | ---: | ---: |
| Character | 10.938495ms | 4.706505ms |
| Camera | 9.709092ms | 4.411825ms |

作者首次同源运行分别为10.937641→4.710423ms与9.699604→4.416394ms；最终归档采用当前原日志中的上表值，没有将两个场混成一组统计。执行环境未隔离其他主机负载，因此表说明这次CPU建树成本，不提供真机速度倍数或严格统计显著性结论。

## 工具前置失败与后续边界

第一次参考检查误把关闭命名空间注释也计入声明数量，尚未编译即失败；[摘录](../p07/evidence/build-cost-host/triangle-build-initial-reference-failure.json) 明确原before来源未落盘。随后首次编译漏传SDK raylib头目录，[原编译错误](../p07/evidence/build-cost-host/triangle-build-compile-initial-failure.log) 保留。两项工具问题修正后重新编译执行通过，没有修改生产实现来满足探针，也没有把前置失败计入成功。

本轮第三项树结构、查询等价、局部生命周期和主机构建成本复核通过。组合世界、固定高度缓存及中间 C733 的其他结果由各自报告负责；最终新候选须重新完成完整主机／Web／双包与同源16场设备验收，不沿用或拼入中间数据。约束、玩家完整操作、全部供能渲染、实体体验和G07保持后续验收项。
