# P06 Bob代表性环境资产

输入为用户新确认的Bob模型与短视距方向，以及P05暖岩海岛／青绿植被／铜与琥珀能源色表。本次仅制作五项代表性环境模型，未改游戏src、SDK、ASSETS或构建流程；不表示P07量产开始或新候选真机验收完成。

已通过`mcp__bob__spec(topic="all")`读取完整语言说明；每项使用`eval(scene=true,out=[...glb])`检查并导出，随后`render(preview=true)`生成实际图片并查看。源为本项目原创几何与纯不透明材质，无贴图、透明叶片或玻璃。源文件在`games/energy-island/models/bob/`，GLB在`games/energy-island/assets/models/`。

## 完成资产与预算

| 资产／源 | GLB实际三角面 | part数 | 主要辨识与细节 |
| --- | --- | --- | --- |
| [pine.pipe](../../../games/energy-island/models/bob/pine.pipe) | 1092 | 13 | 高6米，渐细主干、四根基与四分枝、四层不等尺寸／相位的树冠；低段数木枝、真实折面 |
| [rock.pipe](../../../games/energy-island/models/bob/rock.pipe) | 312 | 3 | 高1.4米，偏移的七层岩面、暖色岩层与独立碎片，平底接地 |
| [wood-bundle.pipe](../../../games/energy-island/models/bob/wood-bundle.pipe) | 452 | 14 | 三段长短不同的木料、六个明亮端面、三枝叉、两道椭圆绑绳 |
| [crystal.pipe](../../../games/energy-island/models/bob/crystal.pipe) | 384 | 8 | 高1.2米，六棱主簇／倾斜副簇与三小簇，角形底盘、铜封环 |
| [workshop.pipe](../../../games/energy-island/models/bob/workshop.pipe) | 2268 | 73 | 宽4.5米／高2.5米，木棚梁柱、斜撑、分块双坡顶与地板、后墙板、蓝绳；开放主入口，手摇加工台、工具板／挂钩、锤／扳手／螺丝刀与零件箱 |

均落在任务给定的三角预算内。所有导出的part名称以`core__`开头，逐项检查均watertight=true、components=1；最终五项warning均为0。绑绳、铜环、手轮和扳手闭合环具有预期的genus1，其余为genus0，均为封闭实体。

晶簇首次有三条almost-touch提示，小簇与底盘间距约1.8～6.5mm；已将各簇根部嵌入底盘，重跑eval确认warning0。工作台腿和零件箱也已按支承面修正，工具采用真实几何，不靠材质贴图画出细节。

GLB由场景导出保留parts与各自材质。五项均alphaMode OPAQUE，baseColor alpha1，没有textures或images。运行时预期将每个环境资产合批成1mesh，并把材质基础色转为顶点色；本次GLB仍保留源分件，尚未宣称运行时合批已完成。手摇台目前为静态代表模型，GLB不含动画。

## 坐标与包围盒

源脚本采用米、Z向上，根位置XY0、底Z0、正面+Y。**Bob的GLB导出器已经应用`(x,y,z)→(x,z,-y)`，GLB是Y向上、正面-Z。** 源part的GLB POSITION数据已转换，mesh节点没有再附加转轴；导入GLB时按该Y-up数据读取，避免二次交换。法线与顶点由同一导出器变换。

| 资产 | Bob源包围盒min | Bob源包围盒max | GLB包围盒min | GLB包围盒max |
| --- | --- | --- | --- | --- |
| pine | (-1.595,-1.653,0) | (1.655,1.601,6.000) | (-1.595,0,-1.601) | (1.655,6.000,1.653) |
| rock | (-1.048,-0.900,0) | (1.201,0.889,1.400) | (-1.048,0,-0.889) | (1.201,1.400,0.900) |
| wood-bundle | (-0.755,-0.420,0) | (0.815,0.436,0.695) | (-0.755,0,-0.436) | (0.815,0.695,0.420) |
| crystal | (-0.494,-0.417,0) | (0.475,0.430,1.200) | (-0.494,0,-0.430) | (0.475,1.200,0.417) |
| workshop | (-2.250,-1.360,0) | (2.250,1.360,2.500) | (-2.250,0,-1.360) | (2.250,2.500,1.360) |

以上米单位数值按显示取三位小数，未把视觉包围盒当作碰撞体。树根、晶底与木棚可按现有地形基点放置；主Agent负责实际挂点、碰撞和运行时合批。

## 导出身份

| GLB | SHA256 |
| --- | --- |
| [pine.glb](../../../games/energy-island/assets/models/pine.glb) | `3af7ecd27ea57b48523aded5e1078d8116332affff8e413d5b78346fe34f348c` |
| [rock.glb](../../../games/energy-island/assets/models/rock.glb) | `f01699f7b361e7d621bbbafe9e12c0032801806d61694458c103126790c8a85d` |
| [wood-bundle.glb](../../../games/energy-island/assets/models/wood-bundle.glb) | `825580feade7a53a3871c28dc4446f575697248e99dda54ef9a0baff630185c7` |
| [crystal.glb](../../../games/energy-island/assets/models/crystal.glb) | `3df6beb95a6167d3553770b0c2a7f98889f8606cb970a64b18f88a15b5b1a1a2` |
| [workshop.glb](../../../games/energy-island/assets/models/workshop.glb) | `4cc907352b3454cae7819afdf5bb5c963acf1961b40d9719165bf57c7b4f997b` |

完整源哈希、GLB尺寸、精确包围盒、每part检查及预览哈希位于本机`games/energy-island/build/bob/environment-verification.json`与各`<name>-eval.json`。五项相同脚本再次导出到`build/bob/<name>-repeat.glb`，均与正式导出逐字节一致。`build/`不提交；这些检查可从保留的PIPE重新执行。

## 实际预览与后续验证

已经分别查看[松树](../../../games/energy-island/build/bob/pine-preview.png)、[岩石](../../../games/energy-island/build/bob/rock-preview.png)、[木束](../../../games/energy-island/build/bob/wood-bundle-preview.png)、[晶簇](../../../games/energy-island/build/bob/crystal-preview.png)和[工作棚](../../../games/energy-island/build/bob/workshop-preview.png)的Bob预览。检查到四层树冠轮廓、岩层、三段端面及绑绳、六棱晶簇和工作棚开放入口；工作棚能看到手轮、工具与后墙结构。Bob预览的环境光和阴影用于检查几何，不能替代游戏着色、掌机小屏或真实商店截图。

主Agent已获知五项三角面及GLB坐标，可将材质基础色与几何合批接入新短视距场景。源与原创模型的许可按项目既定CC BY4.0登记，由主Agent同步ASSETS与包内通知。本次未修改许可清单，也没有重新构建或发布游戏。

新资产、短视距、镜头方向与菜单退出共同构成新的候选，必须重新检查游戏中的比例／遮挡／可读性、材料色与合批、主线／存档和完整30 FPS真机场景。旧714d/dec1真机结果只作历史技术背景，不验收新模型性能。
