# B002 记录载体模型制作证据

2027-01-01，依据P05的`env_memory`与P04四记录位置，将种子盒、风铃、值班刻度板和归家路标制作成独立Bob模型。四份源文件在`games/energy-island/models/bob/memory-*.pipe`；使用Bob MCP eval导出GLB，逐项调用现有`tools/convert_models.py::convert`生成EIM及同源几何侧车，没有运行全局资产转换入口。

| 模型 | 原件数 | 实际三角数／组 | 世界挂置与动作 |
| --- | ---: | --- | --- |
| memory-seed | 20 | 856／core | 记录XZ处加地形高度，不缩放；蓝布、三格种子与打开的木盖 |
| memory-chime | 17 | 288／core、472／chime | 记录处加地形高度，不缩放；core固定，chime绕本地Y-up `(0.5,1.9,0)` 做轻微Z轴摆动 |
| memory-tide | 19 | 504／core | 记录处加地形高度，不缩放；五主刻度、四半刻度、旧高水位线与值班纸 |
| memory-home | 11 | 380／core | 记录处加地形高度，不缩放；本地箭头+X，Scene按记录到渡口的真实方向选择yaw |

所有67个原件均为封闭单组件，体积大于零，最终Bob eval无warning；`bob-eval.json`保存逐原件检查。最终四次`render preview=true`成功，预览PNG已实际查看；这些图片是模型制作预览，不是游戏画面或真机截图。风铃环绕角采用弧度，纸折角先局部旋转再平移，最终源、导出与预览一致。

`conversion.json`保存现有转换器返回的完整分组、三角归属、闭合性、源／导出哈希；四模型全部组件的semantic_mask为0，记录载体不参与角色阻挡。`summary.json`从实际EIM独立读取Y-up边界、分组三角数、GLB/EIM/侧车字节数与哈希，另记录PNG尺寸。总三角数2500，实际可见成本取决于Scene距离筛选与同时可见模型，不能把本报告数字当作掌机帧预算。

原创模型造型及导出使用CC BY 4.0，PIPE生成代码MIT，作者JARK006；来源为本项目四份原创PIPE。全局资源报告、Scene集成、加载器／绘制回归、ASSETS许可索引及主机／Web／掌机候选验证由主Agent另行集成，本报告不表示G07通过。
