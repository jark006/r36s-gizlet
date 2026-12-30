# 能源岛游戏工程协作指南

遵守仓库根目录与 [制作协作指南](../../docs/energy-island/AGENTS.md)，先读 [README](README.md)、`docs/gizlet.md`、P02–P05当前设计、[P06预制作报告](../../docs/energy-island/p06/preproduction.md)和 [P07切片入口](../../docs/energy-island/p07/README.md)。用户已将后续开发全权委托 Agent，并要求阶段成果分别提交推送，由主 Agent 统一执行。

- C++23、4空格、中文注释，`energy_island` 命名空间；保持 `-Wall -Wextra -Wpedantic -Werror`。
- `content.*` 为稳定内容与地形输入，`game.*` 为无窗口规则／同代快照，`scene.*` 为图形，`main.cpp` 为生命周期与平台保存；输入使用 SDK 官方 device-input，不复制映射。
- 每个文件一个写入者。主 Agent 维护接口／内容／集成；子 Agent 仅修改获指派路径。
- 原创代码与工具 MIT，模型／音源／叙事 CC BY4.0，Noto 子集 OFL；`ASSETS.md`、资源生成器、包内通知同步。
- P06与G06技术预制作已通过，P07高质量切片进行中，首批陪伴／反馈／声景通过工程验证；正式量产仍依G07及P08范围任务，不把诊断种子或自动路线当作玩家体验完成。未测实体按键与听感不得写成通过。
- `scripts/dev.sh` 提供 build/run/test/package/web/test-web；`build/`、`dist/`、`save/` 不提交。
- 所有资源按 `GIZLET_APP_DIR` 解析，保存按 `GIZLET_SAVE_DIR`；Web 使用官方 guest input/storage。
- 主线修复、扣料、节点耗尽、制造产出与结尾事实必须一致。未来版本或无有效档不得悄悄覆盖原存档。
- FN／guide完全属于系统，游戏不绑定或消费；退出只通过标题／暂停菜单，不提供任何退出组合键。
- 右摇杆横／纵轴均按用户要求反向；角色模型正面与实际移动方向一致。Bob MCP制作更精细的原创模型，配合较短的渲染距离按30 FPS真机验证。

动作／归位／HUD批已通过本机／Web／同源真机，正式99214包／4257 ELF已本地安装、原档9b520／73c2未改，见[本批报告](../../docs/energy-island/p07/motion-hud.md)。19成功场不表示全部尝试成功，海岸189.665ms长帧未归因；旧环境c4、粒子95c8及离线／失败记录保留历史。HUD保护屏内灯、人物与砾。本轮镜头球扫／动态设施逆查询、平滑恢复及默认／约2.39米互动中枢构图通过本机／Web，2934独立检查／96图／26专用Web场与官方0/0成立，实现8e3c77b已推送，见[镜头报告](../../docs/energy-island/p07/camera.md)。设备恢复后，新批801da5／5d42完成22成功场／50快照／18图、8425帧P99=33.6ms／HWM164320KiB／current=final78／previous77及三负载／真实输入／FN／继续／退出的同源工程验收；正式5d42本地已装、原档9b520／73c2未改、工具已清、正式游戏未启动，见[设备报告](../../docs/energy-island/p07/device-camera.md)。旧first Launcher0未知与传输／安装响应失败保留，不移填结果。下一批按[移动碰撞方案](../../docs/energy-island/p07/collision-plan.md)接入共享支撑、跳跃／低台阶、动态设施与真实站位；胶囊静态水平首批已实现但尚未真机，全部供能、玩家闭环与实体体验继续，G07未通过。

本地候选安装属于开发验证；公开发布按 P12 与 `docs/release.md` 单独授权规则处理。

最新共享几何与角色碰撞首批已按用户继续补齐构建／测试：ModelGeometry纯标准库与11侧车419组件、WorldGeometry与facility_pose统一来源，棚顶／支撑提高0.3米，CharacterGeometry从共享体积原件建立BVH并接入 Game 水平移动。1319项自测、18项窄相、共享世界／环境／动作／HUD／2932镜头、新Web、双包及官方0/0通过，详见[碰撞首批](../../docs/energy-island/p07/collision.md)。新碰撞代码未真机验收或安装，支撑、低台阶、跳跃上下扫掠、动态件、旧档调位、互动站位与Replay仍待，机上最后确认仍旧5d42，不沿用旧22场结论。
