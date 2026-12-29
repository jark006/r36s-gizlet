# P06 Bob原创角色管线追加验证

依据用户追加的Bob精细模型制作授权，先读取 `mcp__bob__spec(topic="all")`，以PIPE源生成林舟和砾，再执行每部件eval及 `render(preview=true)` 实际外形检查。该工作属于P06管线追加验证，不表示旧候选G06通过，也不表示角色已进入游戏或完成真机验收。

## 源与交付

| 角色 | 原创源 | 运行时导出 | 实际三角形／独立parts |
| --- | --- | --- | --- |
| 林舟 | [lin-zhou.pipe](../../../games/energy-island/models/bob/lin-zhou.pipe) | [lin-zhou.glb](../../../games/energy-island/assets/models/lin-zhou.glb) | 3226／40 |
| 砾 | [li.pipe](../../../games/energy-island/models/bob/li.pipe) | [li.glb](../../../games/energy-island/assets/models/li.glb) | 1252／13 |

两模型均使用 `eval(out=[...],scene=true)` 导出GLB，保留部件节点名称。源脚本/工具代码MIT，原创形象CC BY4.0；主 Agent 维护ASSETS与正式通知，本任务未修改它们。所有材质为不透明纯色，metallic=0，无纹理或透明混合；GLB含POSITION/NORMAL和材质baseColorFactor，运行时可将材质色烘入顶点色后按前缀合批。

## 模型与外形检查

林舟主体以XY原点为中轴、脚底Z=0，实际高1.69米。琥珀短外套有斜切轮廓、拉链与双口袋，深蓝裤/帽沿、可辨眼鼻眉、青绿围巾、带 flap/扣具的维修背包，右手短扳手。手套与袖口连接，裤脚与有倒角的靴连接；没有把手脚悬空摆成不相连方块。已查看正面三分之二和后视preview，确认脸部、围巾、工具与背包可辨。Bob studio曝光使预览偏柔和，实际GLB外套baseColorFactor为 `(0.83,0.53,0.24,1)`，游戏光照由主 Agent 验证。

砾的石壳宽0.55米，含铜提环的总高0.556米。单个青蓝观察镜有深色保护环和小高光，浅灰多面圆石壳、铜紧固点、后部维护板，双小足与壳体相接，脚底Z=0。已查看preview，轮廓与林舟明显不同，不引入透明玻璃/复杂材质。两者面朝PIPE的+Y。

## Bob逐部件检查

林舟40个和砾13个公开部件全部 `watertight=true`、`components=1`。eval未给warning。围巾/袖口/提环/镜头保护环为预期有孔的闭合固体，其genus=1不属于错误；其余主要部件genus=0。每个命名部件是一件独立固体，角色整体由多部件组合，不能把全部53件强行合并成单component来破坏关节批次。

原始eval结果与预览放在游戏 `build/bob/`：`lin-zhou-eval.json`、`li-eval.json`、`lin-zhou-preview.png`、`lin-zhou-back-preview.png`、`li-preview.png`。汇总 `characters-inspection.json`另检查实际GLB索引三角形、各前缀面数、包围盒、全部POSITION/NORMAL有限、索引在对应顶点范围内、OPAQUE材质及无外部纹理。

## 坐标必须只转换一次

PIPE采用米、Z向上，角色面朝+Y。**Bob GLB导出器已把PIPE `(x,y,z)` 烘成标准GLB `(x,z,-y)`**：POSITION的Y是高度、角色正面为-Z。网格节点没有额外translation/rotation/scale/matrix。运行时直接读取GLB的Y-up坐标，绝不能再交换Y/Z或再次反向前向；这会把角色侧放或转错。

实测GLB包围盒：林舟 `(-0.369,0,-0.2625)`～`(0.369,1.69,0.336)`；砾 `(-0.275,0,-0.25878)`～`(0.275,0.556,0.22)`。身体中轴/脚下原点在XY0，背包、鞋尖、工具使前后包围盒不对称，这是有意的外形，并非坐标漂移。

GLB中的相机/灯节点是Bob预览信息，运行时忽略。带`__`前缀的网格才加入角色批次，保持绝对局部POSITION；绕关节时使用 `T(pivot) * R * T(-pivot)`，最后再施加玩家世界位置/朝向，不能把每个部件重新居中。

## 关节pivot与合批

`core__`包含躯干、头、帽、脸、围巾、背包及装饰；同前缀可合为一个不透明顶点色Mesh。手臂/腿包含对应袖子、手/工具或裤脚/靴；关节表是本模型的局部坐标输入。

| 角色／前缀 | PIPE pivot (X,Y,Z) | GLB/游戏 pivot (X,Y,Z) | 实际三角形 |
| --- | --- | --- | --- |
| 林舟 core__ | (0,0,0.92) | (0,0.92,0) | 1960 |
| 林舟 left_arm__ | (-0.245,0,1.28) | (-0.245,1.28,0) | 296 |
| 林舟 right_arm__ | (0.245,0,1.28) | (0.245,1.28,0) | 402 |
| 林舟 left_leg__ | (-0.108,0,0.83) | (-0.108,0.83,0) | 284 |
| 林舟 right_leg__ | (0.108,0,0.83) | (0.108,0.83,0) | 284 |
| 砾 core__ | (0,0,0.30) | (0,0.30,0) | 908 |
| 砾 left_leg__ | (-0.126,0,0.195) | (-0.126,0.195,0) | 172 |
| 砾 right_leg__ | (0.126,0,0.195) | (0.126,0.195,0) | 172 |

场景/角色根原点均为 `(0,0,0)`脚下位置。core pivot仅供轻微躯干摆动，静态绘制不需要先减去0.92/0.30。手臂可绕游戏X轴作前后步相，腿同样绕其髋部；具体动画幅度、脚落地、工具动作与碰撞仍由主 Agent 集成验证。

## 身份与后续验证

| 文件 | SHA-256 |
| --- | --- |
| lin-zhou.pipe | `20aea1bd9f754211bf9bd8a39eeb8a3dd28d471323cb9cd8ccb899e35a06e9db` |
| lin-zhou.glb | `3564b9082bdbd6a41839e3af5d86ccd8f633f0f5a1bb710e7cb3275e24becbdd` |
| li.pipe | `1142ae6a6dc8581e8b537f21e539b93e79f2e0881b879c884d631f144fdad59a` |
| li.glb | `9ccff8a49b1eacc218b9c7431b9c5c3334e494c70dde3c4689f0463f80d2ce3d` |

两模型实际三角形均在指定2000～4500／500～1500范围内，尺寸和闭合检查通过，已具备可审查源与导出。下一步验证实际导入、材质色/法线、关节绕轴、7米视距辨识与完整场景帧耗时；Bob preview不能代替raylib或真机验证。

本任务仅写指定两份PIPE、两份GLB、`build/bob/`诊断与本文。没有修改源码、构建、ASSETS或Git提交/推送。
