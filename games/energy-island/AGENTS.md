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

动作／归位／HUD批与镜头批既有设备结果保留历史。本轮共享几何、静态胶囊和支撑／移动分别通过独立 CPU 检查、完整主机／Web回归与双目标包校验。最新支撑批包括局部真实三角查询、0.18米低台阶、跳跃垂直扫掠与静态旧档有限调位，见[报告](../../docs/energy-island/p07/support-movement.md)。RemoteOps environment 返回 Host unreachable，请求未发送；最新源码未安装到掌机，旧 `5d42` 结果不适用于新候选。Bob动态件连续碰撞、动态脱离、互动站位／Replay、完整供能与实体体验继续，G07未通过。

本地候选安装属于开发验证；公开发布按 P12 与 `docs/release.md` 单独授权规则处理。

共享几何与静态胶囊首批见[碰撞报告](../../docs/energy-island/p07/collision.md)；支撑／移动批以[支撑与移动报告](../../docs/energy-island/p07/support-movement.md)为当前实现范围。15项新增探针、1319项自测、完整 `dev.sh test` 与 `dev.sh test-web`、双目标包通过。角色静态支撑／跳跃已在软件模拟验证，动态设施、互动／Replay与真机未完成。
