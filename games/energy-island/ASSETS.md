# 内容来源与许可

代码、构建脚本及制作工具采用 MIT，版权 `2026 JARK006`。源代码中嵌入的剧情／对白仍是独立创作内容。

原创岛屿、角色、设施、模型形状／色表、分件动画设计、音乐音符／合成参数、音效、剧情及双语文本由本项目创作，版权 `2026 JARK006（jark006）`，采用 [CC BY4.0](https://creativecommons.org/licenses/by/4.0/)。署名“能源岛：回澜 — JARK006”，分发保留来源、许可及修改说明。完整条款位于 `packaging/licenses/CC-BY-4.0.txt`，署名与范围在 `ORIGINAL-CONTENT.txt`。

| 内容 | 源与运行时路径 | 当前状态 |
| --- | --- | --- |
| Bob角色／环境／设施 | `models/bob/*.pipe`、`assets/models/*.glb`／`*.eim` | 11项原创模型，PIPE生成代码与转换器MIT，模型造型及GLB／EIM几何输出CC BY4.0；部件封闭单组件无warning与实际preview完成。GLB已Y-up、正面-Z；顶点色按关节前缀合批，具体哈希／三角数见`assets/models/report.json`及P06三份Bob报告 |
| 地形、设施、角色与动画 | `src/content.*`、`src/scene.*` | 自有形状／色表与输出CC BY4.0；生成算法代码MIT，已有真实主机渲染，36合法状态静态几何独立检查通过 |
| 剧情、对白与记录 | P02文档、`src/content.*` | 原创CC BY4.0；双语规则／面板已集成，原始可选记录保持独立发现 |
| 音乐与音效 | `tools/`、`assets/` | 原创CC BY4.0；10项WAV已导出，参数／峰值／循环边缘校验通过 |
| 字体 fallback | Noto CJK SC 子集，`assets/fonts/` | OFL1.1；SC face2改名Energy Island Sans，固定源哈希，字符集随源码导出，以font-report.json为准；完整通知与重复导出证据已归档 |
| Gizlet Sans | Gizlet Runtime提供，原生优先使用 | 不复制运行时组合字体，不把所有组成统一改标OFL |
| SDK | `../../sdk/` | 自有代码 MIT，第三方原许可；包内通知同步 |
| raylib/device-input与运行库 | 固定上游／实际链接产物 | 原许可；44项来源通知已收集，两个目标包链接／清单核验通过，最终候选重验中 |

商店图标与独立横向封面由 `store/gen_art.py` 生成（CC BY4.0）；真实新档探索／地图／能源截图由 `store/capture.sh` 运行游戏捕获，未填入额外材料或修复成果。`tools/capture_ui.cpp` 的费用／供能／正文截图使用明确的诊断状态，只供工程排版检查，不进入商店。没有来源不明的外部美术或音乐。音频索引在 `assets/audio-report.json`，字体来源、字符和重复导出证据在 `assets/fonts/`，运行库来源在 `packaging/licenses/sources.json`。这些是P06产物，最终P11候选仍需重新核对。
