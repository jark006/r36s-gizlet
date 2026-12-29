# 环境活动候选真机待验

此为上一离线会话的历史待验记录；本轮用户确认上线后已完成同源真机验收与正式ID本地安装，见[新设备报告](device-environment.md)。本记录保留当时未发送／未安装的事实。此前95c8／3689候选的[真机报告](device-particles.md)保留历史适用范围。

## 候选与离线时状态

| 产物 | SHA-256 |
| --- | --- |
| 原生0.1.0／aarch64／lite包 | `c4eb05b5c6efaced703c5b1c7b9330e5aec089bd27c2da0848b2822cfeb99358` |
| 包内ELF | `c8974f5109063ac130b5652e4a4da3611efa473222666cdaefa06502e45bbfe1` |
| Web wasm | `d6bc2fb06355d69ad200f7a83285266223d2fee4f1ef99375df41754a8970532` |

原生包冻结副本在忽略的 `games/energy-island/build/environment/frozen-native.gzl`，同ELF临时验证包装为 `build/environment/replay.gzl`。本机／Web／源码／模型完整身份见[来源记录](evidence/environment-provenance.json)，构建产物不提交。

本轮首次RemoteOps set_remote／environment与SSH成功，实际设备为 `192.168.43.201:8022`、aarch64/lite，未运行游戏。普通ID两档最后读取均为SHA-256 `18691263aabc6546c8ce241161b178e2fd1e297ab94af7b4613920f20c1d720f`，swap_ab=false，A=east／B=south。

开始部署前，新RemoteOps代理的environment请求发生 `Host is unreachable`，`outcome=not_sent`、`prior_requests=0`；没有进入上传、安装、awake或Launcher启动。随后已有MCP代理一次3000ms健康检查也超时，停止重连。见[未发送原始响应](evidence/environment-device-calls.jsonl)及[设备待验记录](evidence/environment-device-pending.json)。原因未确定，不推断为设备休眠。

## 恢复后的验证

1. 先set_remote／environment和只读target、应用／进程、原档基线、输入与存储检查，确认没有普通游戏运行。重建时核对源码与候选身份；如包字节变化，记录新身份，不拼接旧候选数据。
2. 游戏目录运行 `python3 scripts/package-device-test.py --frames 20000 --replay --audio --no-screenshot`，独立核对包装与冻结包ELF相同，通过正常 `gizlet install` 和root SSH `gizlet start` 交给Launcher。临时ID为 `io.github.jark006.energy-island-validation`，保持普通ID存档。
3. 音频、真实保存与固定50ms自动路线开启，目标30 FPS；完整记录帧耗时／加载／RSS-HWM／系统余量／实际绘制峰值和Launcher退出，current必须等于最终State。单独检查新水纹、缓冲／通信灯与修前／修后／停供，并核对84三角活动成本计入统计。自动路线不覆盖所有boost或玩家逐步菜单。
4. 自然输入／菜单、FN失焦恢复与SIGTERM分场测试；再做实体体验与真实玩家闭环。诊断种子、截图／系统短场和纯性能长场分开记录。清理临时ID／文件／helper后，核对普通两档及正式候选安装状态。

离线会话当时没有新候选性能、生命周期、截图或正式ID安装结果，未将旧结果写成新候选通过。默认目标栏遮灯、机械归位／动作混合和供能高负载仍属于后续P07品质工作。
