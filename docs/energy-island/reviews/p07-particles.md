# P07 粒子镜头方向修复独立复核

复核者 `camera_review`，2026-12-30。仅核对本轮差异、冻结产物与新平台证据，没有重建、操作设备或修改生产源码。

**固定XY平面造成的背面／侧向显示缺陷已关闭，新候选工程／显示复验通过。** 早期仍有采光器的真实深度遮挡；24个提交三角不保证每时每角全部露出，G07未通过。旧[8689／2a28／e6报告](p07-batch01.md)与原始证据保持历史，本报告只使用新候选。

## 身份与证据

修正提交 `666f4a9`，基础版本0.1.0；Game／Main／音源未改。官方skill固定提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`。

| 产物 | SHA-256 |
| --- | --- |
| 原生包 | `95c86b4b39526d57ec1de9d099a908832539f06df10efef736244e3d4a457573` |
| aarch64 ELF | `368953a76f828010e0548610a08fb11d91edfa5380ccc4eae1b56da9aa4d768e` |
| Web包 | `9bedb40f96cfc53d9bd7169e978615406d8b43139ba50f3fbacbbfc2718eaf6f` |
| Web wasm | `bcc36fb36c0a9420b0afb0d9a9913df4c4994661e0ea9ad60eba6efb6886d8c8` |

独立核算[来源记录](../p07/evidence/particles-provenance.json)58条大小／SHA、两包及三个设备包装431条CHECKSUMS全部匹配。[新统一日志](../p07/evidence/particles-validation.log)与[官方结果](../p07/evidence/particles-web-official-check.log)确认检查通过、0 error／0 warning。

## 方向与实际图像

源码取实际 `view=normalized(eye-shoulder)`、水平right和归一化 `up=cross(view,right)`。现有三点顺序的叉积在正交基下为 `0.0238×view`，符号朝向镜头。保留72顶点／24三角、原XZ轨迹、1.2秒生命期与一次提交；没有新增镜像实现测试。

[144图索引](../p07/evidence/particles-ui-index.json)的全部源图、64归档副本及Scene／最终A3工具／字体哈希独立匹配，全部按最终工具重捕。复核者直接查看640后期flash0.5四向图：0／90／180／270均有可辨三角，反向不再整组消失，侧向也有完整轮廓；早期flash0.9正向多数仍被采光器面板遮住。

这些案例固定玩家在安全点、相机距离7，**相机距离相同不等于设施距离相同**。自然深度遮挡与方向缺陷分开记录，不从PNG要求数出24片；合成图不作为玩家采集／修复或实体体验证据。

## 新平台复测

[新Web报告](../p07/validation-particles-web.md)的13功能／3控制／2音频／3切片全部通过，同bcc wasm、pageerrors为空。17条执行资料独立匹配，29条旧Web／音频记录未覆盖。来源明确记录Web执行时的e0e0捕获工具和之后仅追加晚期案例的A3工具；工具不进入ELF，144图另按A3重捕，没有混写工具版本。诊断库存100不算采集，非零音频不算人的听感。

[新设备报告](../p07/device-particles.md)47条资料大小／SHA、10档长度／FNV独立成立。三场metrics／反馈总数与各自最后JSON一致，current各自等于final，三场Launcher均status0。

| 场次 | 实际结果与范围 |
| --- | --- |
| 完整自动路线 | 8425帧；P95／P99=33.4／33.5ms，max133.759ms，启动1766.644ms；HWM160012KiB，运行余量最低623272KiB；current=final78、previous77。峰值124调用／95208实际提交三角，完整长帧保留 |
| 反向修复／SIGTERM | 256帧，诊断种子经真实右轴转到yaw3.12020445；面板3.2秒无开始，B后一次地点2／1.2秒反馈；current=final1，SIGTERM842ms。独立查看[反向真机图](../p07/evidence/particles-device-feedback-final.png)，多片三角清楚可见，补足实际设备证据 |
| 菜单／FN | 原PID483669／483663在观察器143后继续，完整3622帧保留；P99=33.5ms／max310.239ms。元数据NameError仅从同场文件补录，没有重开；Pause／FN不重播、Companion13及常规退出成立，current=final1，focus差0.033游戏秒 |

两短场仅苗圃修复，库存100→96／98／100／99／99，不当作玩家采集或完整通关；含截图／系统菜单的帧不混入长场预算。自动路线ending计数0，仍不证明终局音实际触发。余量与有限采样不等于量产无泄漏或所有帧33.3ms内。

[清理／安装](../p07/evidence/particles-device-cleanup-install.json)核对input／awake退出0、held_keys及8轴／hat归零、临时ID卸载；正式95c8包正常安装，实际ELF为3689，原档18691263…未变，正式游戏未启动。

新[候选汇总](../p07/validation-particles.md)与上述证据一致。具体方向S2已关闭；早期机械遮挡、完整机械／动作／环境、建筑镜头、供能最大负载、实际终局Cue及实体按键／屏幕／扬声器耳机／玩家投入理解继续在P07。当前不批准G07、量产、第一版或公开发布。
