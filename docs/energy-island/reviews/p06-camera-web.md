# P06 镜头遮挡候选 Web 与包独立复核

复核者：`web_validation` Agent，2026-12-29。主 Agent 负责生产源码、构建与画面复核；本复核者没有改动生产源码、资源、`dist/`、README 或总台账，没有重建或操作掌机，也没有提交／推送。

结论：冻结镜头候选的13项浏览器功能／存档保护、3场标准 Gamepad／菜单退出与2场隔离宿主音频检查全部通过；两包校验通过，固定官方提交的检查为0 error／0 warning。此报告只批准对应工程检查，不代替掌机预算、实体操作、屏幕／听感或 G06 总验收。

## 候选身份

| 产物 | SHA-256 |
| --- | --- |
| Web wasm | `81b0c5467e75b36be74fa4f1e23b1d719249041fa3e5512a27b50ec9ef9c4f10` |
| aarch64/lite 包 | `69d30d5a4e4c851d87b662f7c3923bb667bb70f5cd1041c1ec4fbd2e1341c51b` |
| Web/full 包 | `3ce912464a5190e239be2ff1f47d0386a2a66984d9a0945e37064ef4d3ca9f4f` |
| 包内 aarch64 ELF | `860f9a9a5f8fac7c88d3b7ecbde5e14f53ce46784a9f2d919eb0c10da0ca0847` |

实际启动前、每场结果与全部测试结束后的 wasm 身份一致；没有使用旧候选的成功结果。独立读取两包，包内 ELF／wasm 分别与本地冻结构建产物逐字节相同。完整脚本身份、大小与检查结果在 [camera-web-provenance.json](../p06/evidence/camera-web-provenance.json) 和 [包内产物核对](../p06/evidence/camera-web-package-artifacts.json)。

官方 skill、检查脚本均来自本地固定缓存提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`。本轮没有请求发布、绑定商店、上传或切换 stable。

## 实际命令与结果

在 `games/energy-island/` 使用 `/home/jark006/.cache/energy-island-tools/venv/bin/python`，顺序执行 `scripts/test_web.py`、`scripts/test_controls.py` 和 `scripts/test_hosted_audio.py` 的原测试逻辑；没有使用会重新构建的 `dev.sh test-web`。

音频脚本默认覆盖受版本控制的 `packaging/hosted-audio-baseline.json`。本轮仅在内存执行源码中，将这一固定输出路径替换为 `../../docs/energy-island/p06/evidence/camera-web-audio-results.json`；磁盘脚本与测试逻辑保持原样。测试报告记录的源码 SHA-256仍为磁盘原文件，执行方式与本说明一并构成本轮证据。

| 检查 | 实际结果与证据 |
| --- | --- |
| 浏览器功能／保存 | 13项通过，`errors=[]`：普通页真实输入／暂停／笔记／保存／刷新恢复，官方隔离宿主 CSP／输入／保存消息／iframe重建／失焦恢复，以及超限、未来版本、有效备份、读取异常、拷贝竞态保护和 Web 音频初始化；[结果](../p06/evidence/camera-web-functional-results.json)、[日志](../p06/evidence/camera-web-functional.log) |
| 标准 Gamepad／退出 | 普通页和隔离宿主均四种右轴反向、四向左轴位移／人物朝向一致、组合键不退出、暂停菜单退出保存与最终完整 State 相同；标题菜单退出没有创建新档。三场均 `pageerrors=[]`；[结果](../p06/evidence/camera-web-controls-results.json)、[日志](../p06/evidence/camera-web-controls.log) |
| 隔离宿主音频 | 两个独立冷 Context，分别纯宿主键盘与点击画面后恢复宿主键盘。均保留 `allow-scripts`／真实 CSP／localStorage 拒绝，关闭 Intro 后 AudioContext 为 running，五次2048样本采样有限且非零；无 pageerror、无自动播放策略覆盖；[结果](../p06/evidence/camera-web-audio-results.json)、[日志](../p06/evidence/camera-web-audio.log) |
| 包校验 | `python3 scripts/verify.py` 校验两个目标包通过；[日志](../p06/evidence/camera-web-package-check.log) |
| 官方检查 | `python3 /home/jark006/.cache/gizlet-skills/662b75076cebcbc89ce2a69692c6822e8fbb6a76/skills/gizlet-dev/scripts/check-project.py .` 为0 error／0 warning；[日志](../p06/evidence/camera-web-official-check.log) |

Chromium 实际版本为 `141.0.7390.37`，使用 `--no-sandbox`、`--enable-unsafe-swiftshader` 的现有主机检查环境。控制场模拟浏览器标准 Gamepad，输入仍由官方 guest／connectFrame 解析；没有复制自定义游戏键位映射。

## 证据边界

浏览器脚本验证输入、保存与音频输出，不专门验证苗圃遮挡修复的画面或每个镜头边界；遮挡数学与真实 raylib 截图由对应独立报告和主 Agent 负责。控制场日志中的 `screenshot_ok=true` 是未请求截图时的默认值，本报告不据此声称生成截图。

音频采样证明真实非零信号，headless Chromium 使用 `--mute-audio`，没有人的听感检查。浏览器帧指标来自主机软件渲染短场，不能当作 R36S 30 FPS 性能验收；掌机 FN／SIGTERM、实体按键、扬声器／耳机和屏幕仍以实际设备证据为准。
