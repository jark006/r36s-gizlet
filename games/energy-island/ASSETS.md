# 内容来源与许可

代码、构建脚本及制作工具采用 MIT，版权 `2026 JARK006`。源代码中嵌入的剧情／对白仍是独立创作内容。

原创岛屿、角色、设施、模型形状／色表、分件动画设计、音乐音符／合成参数、音效、剧情及双语文本由本项目创作，版权 `2026 JARK006（jark006）`，采用 [CC BY4.0](https://creativecommons.org/licenses/by/4.0/)。署名“能源岛：回澜 — JARK006”，分发保留来源、许可及修改说明。完整条款位于 `packaging/licenses/CC-BY-4.0.txt`，署名与范围在 `ORIGINAL-CONTENT.txt`。

| 内容 | 源与运行时路径 | 当前状态 |
| --- | --- | --- |
| Bob角色／环境／设施 | `models/bob/*.pipe`、`assets/models/*.glb`／`*.eim`／`*.eim.geom` | 15项原创模型（既有11项与P08四件记录载体），PIPE生成代码与转换器MIT，模型造型及GLB／EIM与绑定原件／拓扑侧车输出CC BY4.0；部件封闭单组件无warning与实际preview完成。GLB已Y-up、正面-Z；Sun水面拆独立water组，未修隐藏，几何BIN与原版相同；顶点色按关节前缀合批，具体哈希／三角数见`assets/models/report.json`及P06三份Bob报告 |
| 地形、设施、角色与动画 | `src/content.*`、`src/scene.*`、`src/world_geometry.*` | 自有形状／色表与输出CC BY4.0；蓝绳／归家箭头、渠床／水纹和中枢灯由Scene生成，生成算法代码MIT，已有真实主机渲染，36合法状态静态几何独立检查通过 |
| 剧情、对白与记录 | P02文档、`src/content.*` | 原创CC BY4.0；双语规则／面板已集成，原始可选记录保持独立发现 |
| 音乐与音效 | `tools/gen_assets.py`、`assets/` | 原创CC BY4.0；保留P06十项WAV字节，P07新增苗圃／风轮／水闸／先兆／结尾五短音，均44100Hz单声道16-bit PCM；15项实际格式、峰值／DC／首尾与新短音预算校验通过，听感待实际确认 |
| 字体 fallback | Noto CJK SC 子集，`assets/fonts/` | OFL1.1；SC face2改名Energy Island Sans，固定源哈希，字符集随源码导出，以font-report.json为准；完整通知与重复导出证据已归档 |
| Gizlet Sans | Gizlet Runtime提供，原生优先使用 | 不复制运行时组合字体，不把所有组成统一改标OFL |
| SDK | `../../sdk/` | 自有代码 MIT，第三方原许可；包内通知同步 |
| raylib/device-input与运行库 | 固定上游／实际链接产物 | 原许可；44项来源通知已收集，两个目标包链接／清单核验通过，最终候选重验中 |

商店图标与独立横向封面由 `store/gen_art.py` 生成（CC BY4.0）；真实新档探索／地图／能源截图由 `store/capture.sh` 运行游戏捕获，未填入额外材料或修复成果。`tools/capture_ui.cpp` 的费用／供能／正文截图使用明确的诊断状态，只供工程排版检查，不进入商店。没有来源不明的外部美术或音乐。音频索引在 `assets/audio-report.json`，记录生成器身份、每项哈希与P07五短音的实际PCM峰值／DC／RMS；五短音设计及重复导出证据见[切片音源](../../docs/energy-island/p07/audio.md)。字体来源、字符和重复导出证据在 `assets/fonts/`，运行库来源在 `packaging/licenses/sources.json`。这些是P06管线与P07首批表现产物，最终P11候选仍需重新核对。

P07共享几何前置以现有GLB／EIM派生`.eim.geom`侧车，记录源node／primitive、闭合组件、语义和SHA绑定，不引入外部模型；生成器与纯CPU加载／世界生成代码MIT，原始造型及派生几何数据继续CC BY4.0。棚屋屋顶／支撑提高0.3米，地台与其他世界顶点保持同源；新版本尚未进行真机品质验收。

P08 B001正式任务、四记录状态文案、开场与结尾位于 `src/production_content.*`，正文采用CC BY4.0，组织与状态查询代码MIT。B002新增种子盒／工匠风铃／潮闸值班刻度／归家路标四模型：`memory-seed`、`memory-chime`、`memory-tide`、`memory-home`；67个Bob源原件闭合、单组件且无warning，四张实际preview见 `../../docs/energy-island/p08/evidence/models/`。记录互动位置沿用原数据，风铃以(0.5,1.9,0)为固定上挂点，路标本地+X按真实渡口方向旋转。导出以 `assets/models/report.json` 为同源索引；不引入新的外部来源。
