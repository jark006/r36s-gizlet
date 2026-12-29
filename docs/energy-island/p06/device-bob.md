# P06 Bob新候选真机验证

本文为93fce／71a3冻结候选当时离线、未启动的历史记录。用户随后确认设备上线，装饰遮挡候选69d30d／860f9a已完成同源真机、清理与正式ID本地安装，最新结果见 [device-camera.md](device-camera.md)。不得将本文的旧离线状态写成当前状态，也不得把新候选结果移填到本候选。

工作包：P06-03／P06-06／P06-07。用户要求右摇杆双轴反向、人物正面与移动一致、Bob精细模型和较短渲染距离，并保留常规菜单退出。本轮结果必须来自重新构建的同一候选，不能用 [旧30 FPS基线](device-30.md) 批准新增行为。

## 当前状态

2026-12-29 13:28:34 UTC 的只读检查未连通设备。已执行 `set_remote(192.168.43.201, 8022)`；`environment` 请求在发送前返回 `Host is unreachable`，随后2秒主动探测为 `reachable=false`、`outcome=not_sent`。WSL路由使用 `eth1`／`192.168.43.227`，邻居为 `INCOMPLETE`；SSH 22同时返回 `No route to host`。这些结果只能确认当前不可达，不能推断断电、休眠或网络设置的根因。

本轮没有上传、安装、启动或输入注入，没有修改设备设置。原始状态见 [bob-device-offline.json](evidence/bob-device-offline.json)。停止持续轮询，等待候选冻结后再做一次有间隔的应用层复查。新候选真机30 FPS、菜单退出、存档、系统FN恢复、实体按键／屏幕／听感均待验证；G06保持未通过。

## 恢复后执行顺序

1. 由主Agent完成同源 `dev.sh test`、模型回归与双目标包校验，再记录原生 `.gzl` 和包内 ELF SHA-256；平台验证者不重建或修改被冻结的源码。
2. 成功调用 `environment` 后只读核对系统／Launcher、原游戏两档哈希及虚拟输入残留。仅使用临时 `io.github.jark006.energy-island-validation` ID，不清理普通游戏用户档。
3. 从冻结包运行 `python3 scripts/package-device-test.py --replay --frames 20000 --audio --no-screenshot` 生成临时验证包装；这里的 `--replay` 仅是打包工具参数，包装通过 `GIZLET_SDK_AUTOPLAY=1` 与 `ENERGY_ISLAND_TEST_SAVE=1` 启动ELF，**ELF命令行不得带 `--replay`**，否则公开回放模式禁用保存。逐字节核对包内ELF及入口脚本，再通过 RemoteOps上传、正常 `gizlet install`，用root SSH执行 `gizlet start` 交给Launcher；必要的临时awake连接按官方电源socket契约使用，退出即释放。
4. 长场每30～45秒只读采样进程RSS/HWM、GPU频率和日志，不复制大文件或注入输入。保留全部帧、最长帧、真实保存与退出行为；最终核对30 FPS、完整路线结尾、三地方设施／中枢、两升级／四记录及current与最终State逐字节一致。指标使用新 `peak_submitted_triangles`；旧 `triangles` 是静态几何，不能解释为Bob动态总负载。
5. 同ELF普通输入短场验证右轴横／纵反向、左轴四向人物朝向、暂停菜单保存与常规菜单退出。右轴动作前后通过实际保存快照比较camera yaw／pitch，截图核对模型外观；输入经官方 `gizlet input resolve` 及结构化RemoteOps参数发送，不能复制SDK键表。系统FN只用于打开系统菜单及失焦／恢复检查，游戏无FN动作；不发送任何退出组合键。
6. 同ELF单独SIGTERM场验证及时退出与最新快照落盘；核对Launcher退出码。每场独立保留日志／指标／档案，不拼接不同场次或候选。
7. 保存证据后清理临时应用、输入helper、awake连接及测试文件，确认keys／axes／hat归零、原游戏两档未改。自动回放、虚拟输入及渲染截图仅为工程证据，实体手感、实体屏幕与听感按实际检查记录。

## 候选身份与结果

主Agent已完成同源双目标构建／校验，并发送冻结身份。本机逐字节核对原生包内ELF与交叉编译产物一致；从该包生成长场和普通输入包装，版本仍为 `0.1.0`、ID仅改为临时验证应用，包内ELF完全相同，各CHECKSUMS逐项复算通过。包装仅用于本地开发验证，没有上传或公开发布。

| 文件 | SHA-256 |
| --- | --- |
| 原生候选 `.gzl` | `93fce4fd2a71dad4d2157d387835e80c19e4bc86f5c10fc99ece3e9f78062154` |
| 同源 aarch64 ELF | `71a385639dd6275e1875a9c8473238fdc584e16457cf679d18262b3d11a496db` |
| 长场临时包装 | `3b6cf88116bbbc5b7e7228faeacef01df696d07a2fedef14583d540aa249604c` |
| 普通输入临时包装 | `59ce039f789aa9b53acdd4a01b6fff22645dbb869f8ca90009d5e36b5867c5e8` |

长场包含DEBUGplay、AUTOPLAY1、AUDIO1、固定50ms、20000帧上限和TEST_SAVE1，关闭诊断截图；普通输入包含AUTOPLAY0、固定步长0、AUDIO1、6000帧上限、TEST_SAVE1与退出截图。两个包装均导出最终State，实际 `exec` 只运行ELF路径，不附加CLI `--replay`，因此未触发公开回放的禁用保存路径。实际路径和完整入口变量见 [bob-device-candidate.json](evidence/bob-device-candidate.json)；包装位于游戏 `build/device-bob/`，不提交构建产物。

冻结后在2026-12-29 13:30:19.291 UTC完成一次有间隔复查：2秒主动probe仍为 `reachable=false`、`outcome=not_sent`，`environment`仍未发送。详见 [bob-device-final-probe.json](evidence/bob-device-final-probe.json)。没有发出上传／安装／启动，不记录性能值；停止持续轮询，按上文保留恢复入口。只有真实启动完成的场次才可写入设备性能与生命周期结果。
