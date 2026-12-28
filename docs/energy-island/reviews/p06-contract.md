# P06-01 工程与共享数据契约独立复核

审查者：`review` Agent；日期：2026-12-29。输入：`engineering-v1`、游戏内容/规则公共头文件、初始内容数据与工程/许可说明。未参与实现，未修改主要工程文件。

## 结论

P06-01 工程结构与数据契约复核通过。模块边界、稳定身份、同代权威状态、快照版本/迁移、未来/全坏档覆盖保护、消费预览与许可范围已明确，可继续实现并检验依赖任务。

该结论不是 G06 通过，也不代表游戏、快照事务、真实渲染或设备已验证。当前内容探针只验证 CPU 内容数据和公共头文件，不能证明连续空间/碰撞可达或正式品质。

## 输入身份

| 输入 | SHA-256 |
| --- | --- |
| [content.hpp](../../../games/energy-island/src/content.hpp) | `badb70563e518ed6d76ba074732696b4cebed8cd99495beb6ae250cded40eccf` |
| [content.cpp](../../../games/energy-island/src/content.cpp) | `94964c307f62458def4b65d33b77d4f188226e7852f9affa68088e1a8c3248a0` |
| [game.hpp](../../../games/energy-island/src/game.hpp) | `d2e61e2632a3af3d8a04dc779a7dee3d1ee15fb5e5d0b7c797f831b03831be85` |
| [architecture.md](../p06/architecture.md) | `b03ff545e63ecf7c51b782f4f49f401696c2f8c1b43c48beb93c0b303ace5bb7` |

同时阅读全文 [游戏 README](../../../games/energy-island/README.md)、[AGENTS](../../../games/energy-island/AGENTS.md)、[ASSETS](../../../games/energy-island/ASSETS.md)、游戏/SDK LICENSE、SDK README与许可来源研究。未发现将制作中工程写成完整第一版的表述。

## 契约检查

| 项目 | 结果与边界 |
| --- | --- |
| 模块/写入归属 | 通过。content定义身份和共享地形，game拥有权威状态/事务，scene只读表现，main负责输入/生命周期/保存，平台作者仅维护指定脚本/Web/资源/SDK路径 |
| 权威状态 | 通过。玩家、五物品、六地点、两营地升级、节点再生、记录/结尾和能源请求同代保存；有效供能与任务成果从真实状态推导，不另存可脱节副本 |
| 稳定身份 | 通过（契约）。内存数组/位域不是持久身份；快照写物品/地点/节点/记录/增益稳定ID并映射，显示翻译不改变身份，ID删除不复用 |
| 版本/迁移 | 通过（契约）。schema1/content1明确；content0按稳定ID迁移，新节点默认成熟，未知旧节点不冒充新节点；未来schema/content拒绝。实际编码/迁移仍待实现测试 |
| 事务 | 通过（契约）。候选State完整校验后一次替换；采集、制造、修复、升级和首次结尾必须同时承认材料/事实，失败无半代变化；实际游戏代码另审 |
| 保存覆盖保护 | 通过（契约）。main独立保护未来版本或全部档损坏的原文件，禁止自动保存；显式确认新档才解除，有效上一代可整体恢复并提示；写入故障与中断另测 |
| 预览确认 | 通过（契约）。新增已显示generation/准确产量字段；影响结果的变化先刷新并等待新边沿，UI与直接事务分别测试，不能只重算后静默改变产出 |
| 地形/就绪 | 通过（方案）。全岛常驻，CPU校验、GPU上传、权威状态应用与安全碰撞就绪后开放输入；共享高度函数，桥/闸查询永久修复。峰值、实际碰撞与返回仍待实测 |
| 输入/平台 | 通过（方案）。复用官方device-input，资源/保存使用环境目录；Web用官方guest/storage且只声称“已提交保存”；尚未检验主循环/桥接/实际保存 |
| 许可 | 通过（范围）。自有游戏和SDK代码MIT，SDK README明确仅include/src/tests/scripts并排除third_party；嵌入对白/原创资产CC BY4.0，Noto子集OFL另核对，不误标Gizlet Sans组合。实际通知与链接产物待打包检查 |

## 提出的问题与复核

初稿没有具体快照版本/ID映射、未来/全坏档覆盖保护或预览修订处理。已向主 Agent 提出；作者补充 architecture 的具体规则，并在 game.hpp 增加 `preview_generation_` / `preview_quantity_`。重新读取修正后文本，当前契约已解决这些缺项，实际实现尚不能沿用文档结论直接标为通过。

## 实际内容与头文件验证

独立临时探针使用 `g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror`，包含 content.hpp/game.hpp，链接初始content.cpp，无窗口/无SDK运行库，并在临时目录执行后清理。检查枚举Count与数组数量相符，各类稳定ID非空且唯一；全部地点/节点/记录坐标在岛体内且地形高度有限；三个渡口自举节点覆盖三类原料；四记录都有非空中英文本。

结果：`6 places, 54 nodes, 3 bootstrap kinds, 4 records; IDs/finite positions ok`。这只证明初始内容数据的上述不变量，不验证资源在障碍外、实际坡度、交互遮挡、修复捷径或存档。

游戏说明/AGENTS/ASSETS、architecture与SDK README共9个本地链接无缺失；Markdown检查排除了代码块，`git diff --check`通过。许可来源研究保留历史提案，architecture明确自定义内容条款未采用，以已采用标准CC BY4.0为准。

## 后续审查入口

game.cpp落盘后独立检查全部消费/恢复/能源事务、有效State、稳定ID编码/版本/损坏/未来处理与完整快照往返；main落盘后检查保存保护、上一代维护、失焦/信号/退出和Web语义；scene/资源/包完成后检查实际渲染、碰撞、来源通知与设备证据。G06仍待完整预制作验收，当前骨架不等于可交付游戏。
