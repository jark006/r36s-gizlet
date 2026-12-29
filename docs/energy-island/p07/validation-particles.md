# P07 粒子朝向最终候选验收

2026-12-30，P07首批复核发现修复粒子固定在世界XY平面，背向／侧向镜头会被背面剔除。本轮最小修正每片朝向实际镜头，设计与首批实现分别为`1b9b3db`／`7d537ec`，修正提交`666f4a9`已推送。旧8689／2a28／e6候选的[首批报告](validation-batch01.md)与全部原始证据保留，本文件仅使用新95c8／3689／bcc候选，不移填旧预算或截图。

## 修正与可见性

Scene从完成地形避让后的实际eye／shoulder求view，使用水平right与`up=cross(view,right)`构造三角；点序使法线朝向view。保留原XZ扩散轨迹、1.2秒生命期、24片／72顶点及一次提交，Game、Main、声音、扣料、安全通路与存档规则均未改变。

四向诊断保持玩家在苗圃安全点、相机距离7、pitch0.38，分别yaw0／90／180／270度。早期flash0.9与后期flash0.5都捕获；后期四向能看到反馈，背面／侧边不再因原XY平面整组消失。早期yaw0仍有采光器面板的真实深度遮挡，不能声称24片每帧全露或所有镜头／建筑遮挡品质完成；相同相机距离也不等于相同设施距离。

同最终Scene／capture／字体的中英24情境在640×480、1024×768和720×720共144图，64关键图归档，[索引](evidence/particles-ui-index.json)记录所有哈希。全部按最终capture工具重新生成，没有把旧120／96图套入新源码身份。图形为合成状态，不能作为玩家采集或实体屏幕证据。

## 冻结身份与本机检查

基础版本0.1.0、30 FPS，skill／检查脚本固定提交`662b75076cebcbc89ce2a69692c6822e8fbb6a76`。58条最终输入／产物见[particles-provenance.json](evidence/particles-provenance.json)，旧包、ELF、wasm与字体在忽略的`build/p07-initial-candidate/`另存。

| 产物 | SHA-256 |
| --- | --- |
| 主机ELF | `4c72605358db6a1283e98a8aac4c9e198b73677635aea85a80bd20eafc6b670c` |
| aarch64 ELF | `368953a76f828010e0548610a08fb11d91edfa5380ccc4eae1b56da9aa4d768e` |
| Web wasm | `bcc36fb36c0a9420b0afb0d9a9913df4c4994661e0ea9ad60eba6efb6886d8c8` |
| aarch64/lite包 | `95c86b4b39526d57ec1de9d099a908832539f06df10efef736244e3d4a457573` |
| Web/full包 | `9bedb40f96cfc53d9bd7169e978615406d8b43139ba50f3fbacbbfc2718eaf6f` |

`./scripts/dev.sh test`在新候选完整通过：1316内置规则、1847独立切片、原330坏EIM／13坏GLB／11模型／27遮挡及两苗圃、15音源／字体／图像、两目标构建／包校验，[原始日志](evidence/particles-validation.log)。数学方向与四向GPU图分别复核，不新增重复实现的数学测试。

同bcc wasm重新执行13功能／3控制／2音频／3切片，全部通过；两包内ELF／wasm一致，官方0 error／0 warning。新脚本仍7050版本，两流程实际确认只扣一次费用、面板3.3秒无开始／B返回一次反馈、Pause不重播、砾页只读／菜单退出saved=final；独立长正文Down变化／Up恢复。全部为新候选结果，旧web-*与packaging音频报告哈希未覆盖，见[新Web报告](validation-particles-web.md)。

## 新同源设备场

新95c8包通过Launcher安装运行三场。完整自动路线8425帧，P99=33.5ms／max133.759ms，启动1766.644ms，报告最大RSS159656KiB，峰值124次3D提交／95208实际三角，current=final78／previous77。反馈总数6修复／3先兆／18地方声／ending0；自动结尾事务不算终局音实际播放。采用短前台采样保持同PID，没有重开完整路线；运行中归档HWM最高160012KiB、MemAvailable最低623272KiB。

独立未修cbc诊断种子场用真实右轴将镜头转到yaw3.12020445，真实菜单确认修复、面板等待3.2秒没有开始、B返回一次place2反馈。库存100→96/98/100/99/99，generation1、仅苗圃修复、current=final；SIGTERM在842ms内结束应用／监督，真实640×480反向视角图仍有多片清楚粒子，直接验证原背面问题。诊断库存不是玩家采集成果，含截图终止场不并入纯性能。

另一未修种子菜单场检查Pause／FN不重播、完整Companion13路径和常规保存退出。观察器143后保持实际PID483669／483663继续，只补暂停菜单三次Down／A，整场3622帧全部保留；不与旧683帧比较性能。恢复脚本的`signal_ms`未初始化导致本机元数据NameError，设备已正常退出；只从同场真实文件重建记录／读取Launcher，没有重开游戏，失败日志保留。三场current=final、Launcher均status0，10档FNV有效。

全部场次完成后清理临时ID／input／awake helper、系统held_keys及8轴／hat归零；正式ID正常安装新95c8包，实际SquashFS ELF核对为3689，未启动正式游戏，普通两档仍为本轮基线18691263…。完整指标、快照、观察器失败／恢复、实际截图与清理安装见[新设备报告](device-particles.md)。

## 批次结论与后续

最终工程／显示／平台结论由[独立粒子复核](../reviews/p07-particles.md)汇总。具体背面／侧边方向问题已按新源与新证据处置，不把旧候选的S2记录写成当前未修；早期机械遮挡、完整机械归位／动作、环境线索／水流灯、镜头建筑、供能高负载和实体按键／屏幕／扬声器耳机仍在P07。

本轮完成P07-01及P07-02.01／03.01首批工程与制作，完整P07-02／03继续进行，G07未通过；量产、第一版和公开发布尚未完成。
