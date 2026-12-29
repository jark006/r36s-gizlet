# P06 Bob四设施模型管线

制作者：`review` Agent；2026-12-29。输入为主Agent安排的Bob精细设施追加任务，适用新模型候选；714d/dec1的设备结果仅为旧基线。本轮完成四个原创设施的PIPE源、GLB导出、封闭性检查、实际预览与GLB读取核对，不改游戏/SDK/构建，不操作设备，不判G06或P07通过。

## 源与造型

| 设施 | 源文件/导出 | 造型与互动接近 |
| --- | --- | --- |
| 苗圃 | [sun-garden.pipe](../../../games/energy-island/models/bob/sun-garden.pipe)、[GLB](../../../games/energy-island/assets/models/sun-garden.glb) | 两侧带铜箍的苗床、土壤/叶簇/种牌、后部水渠与出水铜管；六瓣扇形采光板、铜轴/轴承/摇柄与仪表。中央留空，不用台座封住(0,0) |
| 风轮 | [windmill.pipe](../../../games/energy-island/models/bob/windmill.pipe)、[GLB](../../../games/energy-island/assets/models/windmill.glb) | 两侧斜架/倒角石座、后部横撑、铜齿轮/仪表/检修箱/电缆；三叶宽轮有铜肋和青绿色端箍。开放中央接近，桥梁安全仍由Game管理 |
| 潮闸 | [tide-gate.pipe](../../../games/energy-island/models/bob/tide-gate.pipe)、[GLB](../../../games/energy-island/assets/models/tide-gate.glb) | 双石柱、铜拱架、水位刻度/浮标、铜泵/管路/仪表/手轮、卷筒/导轨；六片闸板与横箍。闸板置后方，(0,0)正面入口开放 |
| 中枢 | [island-core.pipe](../../../games/energy-island/models/bob/island-core.pipe)、[GLB](../../../games/energy-island/assets/models/island-core.glb) | 两侧斜座、后部细塔架、轴/线圈/检修面板/通风口/仪表/天线；缓冲环、铜嵌环与四个亮色节块。后塔缩入环内侧，中央地面开放 |

统一采用暖灰石材、青绿色机械、铜色细节、米白/淡金功能面；各part为纯色不透明材质，不依赖纹理、透明、PBR金属反射或导出灯光。GLB的材质色可由主Agent的导入器烘焙为顶点色；中枢亮色节块不是已验证的发光/照明效果。原创代码/生成器按MIT、造型按CC BY4.0，实际资源登记与包内通知由主Agent同步，本轮不越权修改ASSETS。

## 导出与活动契约

PIPE单位为米、Z向上、正面/入口+Y。Bob导出的GLB已经自动转为Y向上、正面-Z，实际顶点关系为`(x,y,z) → (x,z,-y)`。不要再手工旋转90度或把模型重复转轴。所有GLB网格节点均为烘焙顶点，无额外node的matrix/translation/rotation/scale；预览灯光与相机不是游戏资源批次。

| 设施 | 静态/活动前缀 | PIPE轴心 | GLB轴心与动作 |
| --- | --- | --- | --- |
| 苗圃 | `core__` / `rotor__` | `(0,-1.1,2.1)` | `(0,2.1,1.1)`；整组采光板绕X小幅倾转，包含镜片、铜肋、外框与中心盘，轴承/铜轴静止 |
| 风轮 | `core__` / `rotor__` | `(0,0.25,4.6)` | `(0,4.6,-0.25)`；整组三叶/端箍/肋/轮毂绕Z旋转，塔架/轴/轴承/齿轮静止 |
| 潮闸 | `core__` / `gate__` | 无旋转轴心 | `gate__`整体沿Y上移约1米；原始闸板组高度0.35～2.115，抬升后1.35～3.115；导轨0.34～4.33，保留余量 |
| 中枢 | `core__` / `rotor__` | `(0,0,3)` | `(0,3,0)`；整组缓冲环/铜嵌环/四节块绕Y缓慢转动，塔体/轴/检修/线圈静止 |

每个公开solid都使用`prefix__part`命名，实例有数值后缀；每个独立part封闭且为一块。主Agent按相同prefix合批成一个运行时mesh，四模型均仅两组；合批后的部件可以彼此分离，不把“整个批次只有一个连接组件”作为独立零件的错误验收要求。动画仅改变外观，不执行第二次扣料、修复、保存或通行提交。潮闸低水步道、风桥以及苗渠的安全/高度仍由既有Game地形事实负责。

## 实际检查

首次读取`mcp__bob__spec(topic="all")`，各源实际执行`eval(scene=true, out=[对应GLB])`；发现多组件时修正后重新导出。最终每个part均`watertight=true`、`components=1`，无warning；不是仅看导出文件存在。四项全部实际调用`render(preview=true)`并观看回图。

| 设施 | 独立part | GLB真实三角面 | 静件/活动三角面 | GLB字节 | 封闭/组件/警告 |
| --- | --- | --- | --- | --- | --- |
| 苗圃 | 69 | 3920 | 2904 / 1016 | 384816 | 全封闭 / 每part 1 / 0 |
| 风轮 | 55 | 3204 | 2496 / 708 | 313288 | 全封闭 / 每part 1 / 0 |
| 潮闸 | 74 | 3472 | 2844 / 628 | 349984 | 全封闭 / 每part 1 / 0 |
| 中枢 | 57 | 3820 | 2524 / 1296 | 366484 | 全封闭 / 每part 1 / 0 |

预算来自GLB索引真实读取，不把Bob polygon faces当作三角面。四项均处于1800～4000三角面的制作预算；四处同时渲染为14416三角面，完整场景成本必须由主Agent在新候选实测。读取了实际顶点/法线/索引，位置有限、法线长度平方0.98～1.02、索引合法，所有网格节点前缀有效；材质均OPAQUE/alpha1、无baseColorTexture，不能以此声称已在引擎合批正确。

GLB实际顶点包围盒（米，三位小数）：

| 设施 | min `(x,y,z)` | max `(x,y,z)` |
| --- | --- | --- |
| 苗圃 | `(-3.360,0,-1.425)` | `(3.360,3.812,1.950)` |
| 风轮 | `(-1.812,0,-0.545)` | `(1.702,6.780,1.000)` |
| 潮闸 | `(-2.840,0,-0.590)` | `(2.840,4.993,1.750)` |
| 中枢 | `(-2.290,0,-1.765)` | `(2.290,6.110,1.765)` |

本机预览位于`games/energy-island/build/bob/<name>-preview.png`，原始part检查位于`<name>-check.json`，实际GLB读取汇总位于`facilities-inspect.json`；build不提交。这些预览用于模型构图、部件/入口和视觉审查，不是真机截图或游戏渲染验收。实际观看确认：苗圃扇形轮廓/两床/水渠可辨，风轮三叶/斜架/铜齿轮可辨，潮闸双柱/刻度/泵/导轨可辨，中枢环/后塔/天线/检修面可辨。四项仍须在游戏默认视距、缩短裁剪距离和未修/修复/停供状态下验证。

## 冻结源与产物散列

| 设施 | PIPE SHA-256 | GLB SHA-256 |
| --- | --- | --- |
| 苗圃 | `faf01c840d9c7b885c21421f6f768cc1c133c7354ed90c087732c49ff57676ed` | `151c846eb9978d945433104d5db98e8e7d290a8babb93b025cc4143a3a0afd50` |
| 风轮 | `85918565fde2cd92284faa7922a73018ba82af21eaca1e70ed1aff6b327ca34f` | `db4c982df8a108f98f6b55d912bf65311c4f77add3739c990ad97ffe94ad11d8` |
| 潮闸 | `1689f4f5ccb18782049c5cf5f3f370c10cd7a619c299453d05869105fcca7402` | `0165c627c64af7d40ff0d573a996d007737ab5f29753d849d9183f8b862ff979` |
| 中枢 | `8c5b4d1140e3caead59edf9c805dd2c773a9e1e3087e685e8359a60862aac780` | `99d8e6f9dd8692972e515cff474a459dabbeae5bb8975a3b5cd36f017275eab7` |

重新生成在`games/energy-island/`执行Bob工具，逐设施使用实际PIPE全文作为script、scene=true，导出`assets/models/<name>.glb`；随后preview=true渲染。CLI等价入口：

```sh
bob eval --json --scene --out assets/models/windmill.glb models/bob/windmill.pipe
bob render --preview --out build/bob/windmill-preview.png models/bob/windmill.pipe
```

其他三项仅替换同名路径。后续修改需重跑part完整性、实际预览、GLB索引/顶点与帧成本；PIPE/GLB散列改变后更新报告。源模型/导出单独可审查，尚未完成的新引擎导入、运行时组装/动画、AABB裁剪/朝向、包装、同候选Web与真机完整路线由主Agent与独立工程复核承担。
