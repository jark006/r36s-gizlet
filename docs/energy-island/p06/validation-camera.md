# P06 装饰遮挡候选验收

2026-12-29继续能源岛开发，用户确认掌机已上线。本轮处理上一Bob候选明确保留的苗圃前景松树遮挡，并以同源原生／Web候选重新验证。遮挡实现已提交 `4036ed0`；真机结果与阶段结论以 [设备报告](device-camera.md) 和 [G06复核](../reviews/g06.md) 的本轮追加为准，不沿用旧设备数据。

## 行为与实现

`BobModel`在完整CPU验证时计算局部包围盒，全部分组上传成功后与原模型一起替换；坏输入或部分上传失败保持原部件和边界。每帧使用完成地形避让后的实际眼点到人物肩点视线，将它逆变换到装饰的局部空间，与扩张0.35米世界余量的包围盒检查相交。

相交的装饰树／岩本帧不提交，转开镜头后恢复。34米环境距离仍成立；设施、资源、记录、地形与存档事实不受装饰隐藏影响。没有增加透明排序、着色器或逐帧顶点扫描。该方案覆盖装饰遮挡，设施／建筑遮挡和硬裁剪边缘的视觉变化留待P07体验检查。

## 同源候选

基础版本0.1.0、30 FPS，官方skill固定提交为 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`。65条源码、PIPE／GLB／EIM、字体、脚本与产物身份见 [camera-provenance.json](evidence/camera-provenance.json)。

| 产物 | SHA-256 |
| --- | --- |
| 主机ELF | `866296d5b07d9ad0491549d3ef9d6018219baee55ad8600ab4694603faa093d9` |
| aarch64 ELF | `860f9a9a5f8fac7c88d3b7ecbde5e14f53ce46784a9f2d919eb0c10da0ca0847` |
| Web wasm | `81b0c5467e75b36be74fa4f1e23b1d719249041fa3e5512a27b50ec9ef9c4f10` |
| aarch64/lite包 | `69d30d5a4e4c851d87b662f7c3923bb667bb70f5cd1041c1ec4fbd2e1341c51b` |
| Web/full包 | `3ce912464a5190e239be2ff1f47d0386a2a66984d9a0945e37064ef4d3ca9f4f` |

## 本机验证

| 检查 | 实际结果与证据 |
| --- | --- |
| 统一入口 | `./scripts/dev.sh test`完整通过：1293规则断言0失败、模型回归、10项音频／字体／插画校验、两目标构建和包校验；[最终日志](evidence/camera-validation-final.log) |
| 模型与遮挡 | 330坏EIM读取、13坏GLB、11真实模型边界／重复导出、上传失败保护、四向关节、距离边界、27遮挡及2苗圃状态通过；[独立报告](../reviews/p06-camera.md)、[完整结果](evidence/camera-model-results.json) |
| 苗圃两态 | 每态隐藏一株挡线松树，减少1092个实际提交三角形；两态完整State、静态摘要、设施／资源提交矩阵保持原值。CPU mock验证，不代表GPU或实体操作 |
| 实际显示 | 同capture源码与Scene在640×480、1024×768、720×720，中英各8种设施未修／修后情境，共48张真实raylib合成诊断图；12张关键图归档，[索引](evidence/camera-ui-index.json) |
| Web功能 | 同wasm的13项输入／保存恢复／未来与超限保护、普通页及官方隔离宿主通过，errors为空；[功能结果](evidence/camera-web-functional-results.json) |
| Web控制与退出 | 三场标准Gamepad／菜单退出通过，左右轴、人物朝向、暂停退出最新State及标题不创建新档成立；[控制结果](evidence/camera-web-controls-results.json) |
| 隔离宿主音频 | 两个冷Context均输出有限、非零、时间递增的真实信号，无pageerror；不代表人的听感，[音频结果](evidence/camera-web-audio-results.json) |
| 官方与交付 | 同提交`check-project.py`为0 error／0 warning，两包内ELF／wasm逐字节匹配；[独立Web报告](../reviews/p06-camera-web.md) |

三种视口的苗圃图已直接查看：原来占据画面中央的松树隐藏，人物、砾和苗圃修复前后形态可辨，左右植被与岩石仍保留。原[未修前景遮挡图](evidence/bob-ui/ui-640-480/zh-scene-garden-raw.png)与[修正后同视角](evidence/camera-ui/ui-640-480/zh-scene-garden-raw.png)可直接比较。这是合成取景，不能充当玩家通关或实体屏幕验收。

显示复核另观察到新档英文瞬态提示过长，1024×768下仍可能越过底部通知框右边缘；没有把所有UI宣称为完成品质验收。此项与硬裁剪边缘、设施遮挡、陪伴回应、修复反馈及声景一起进入P07的正式表现与小屏验证。

最初统一入口在模型测试尚未更新`draw_decor`参数时失败，[原始日志](evidence/camera-validation-initial-failed.log)保留。独立测试作者补齐调用及回归后，最终统一入口完整通过；失败场未与成功场合并。

## 设备与交付

设备以正常Launcher安装／启动临时验证ID，所有场次使用本表同一860f9a ELF。原游戏两档先记录只读基线；完整路线、自然步长输入、系统FN、常规菜单退出、独立SIGTERM各自保留结果。最终设备指标、快照一致性、清理及正式ID本地安装写入 [device-camera.md](device-camera.md)。

完整设备路线已完成8425帧，固定50ms模拟、音频及真实保存启用，P50／P95为33.4ms、P99为33.5ms，最长131.491ms，启动1962.741ms；性能报告最大RSS157140KiB，独立进程采样HWM最高157504KiB，两者分别保留。峰值124次绘制调用／95208个实际提交三角形。current与退出State逐字节一致，generation78，previous77。自动路线直接执行部分事务并关闭面板，不能解释为玩家完整菜单通关或全部供能组合验收；未请求截图时默认`screenshot_ok=true`不构成截图证据。

同ELF自然步长短场确认四右轴反向、四左轴位移与正面一致、系统FN恢复人物位移0／游戏秒差0.033，以及常规暂停菜单保存退出；current=final，previous保留前次有效保存。独立SIGTERM场在852ms内使应用与监督进程均退出，完整保存与final一致；三场实际Launcher日志均status0。临时ID、输入和awake已清理，系统虚拟按键／轴／hat归零。

全部验证后通过正常`gizlet install`将69d30d正式ID候选安装到掌机，实际安装ELF再次核对为860f9a。没有启动正式游戏，普通游戏两档仍为原只读基线SHA-256 `18691263aabc6546c8ce241161b178e2fd1e297ab94af7b4613920f20c1d720f`；用户可从Launcher继续试玩。详见 [实际设备报告](device-camera.md) 和 [清理／安装记录](evidence/camera-device-cleanup-install.json)。

制作方法、可重复验证入口、预算与P07品质项汇总于 [P06预制作报告](preproduction.md)。

当前没有注册Store条目、上传、审核或stable构建。G06仅判技术预制作；P07及后续完整第一版的玩家理解、实体手感／屏幕／听感与正式内容品质须按其门槛实际验收。
