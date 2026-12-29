# P06：30 FPS目标 Web 验证

用户已明确正式目标为30 FPS。本轮在主 Agent稳定的main/scene上构建Web；旧60 FPS记录保留为历史，不能用于新的性能门槛。

执行`./scripts/build.sh web`，再以固定Playwright 1.56.0 / Chromium 141.0.7390.37运行`scripts/test_web.py`。当前wasm SHA256：

```text
23ada82e1b7adb113540bc6fc46a3a997f2901084be31b989fa5b5a47280d3b7
```

原始结果复制到`platform-browser-results-30.json`，包含target_fps=30和同一wasm哈希；没有覆盖此前c9c6bcc8...及更早报告。

新增Intro按新档与恢复档区分：新游戏A开始，Intro期间game_seconds实际保持0，再A关闭才推进；继续有效档只按一次A。受保护档显式新档确认后也经过Intro，再A关闭。恢复、背包和设施事实继续使用同一文本快照与官方storage。

同一Web构建的九项实际检查全部通过：

| 检查 | 结果 |
| --- | --- |
| 普通页：新档简介／官方移动／暂停／笔记／保存／刷新同代恢复 | 通过 |
| 严格CSP、无allow-same-origin宿主：输入／storage消息／重建恢复／失焦恢复 | 通过 |
| 官方宿主2,000,001字符超限主档保存拒绝与显式新档解除 | 通过 |
| 普通页超限主档保护 | 通过 |
| 缺主档且备份超限保护 | 通过 |
| 未来schema主档保护 | 通过 |
| storage.getItem抛异常故障注入 | 通过，原档保留 |
| 两次读取全文变更故障注入 | 通过，复制拒绝 |
| 音频创建与后续真实键盘手势解锁 | 通过 |

最终`errors=[]`，故障页面无未捕获JS异常。Intro、暂停与笔记真实截图位于`build/web-test/`；这是浏览器功能验证，不是实体按键／听感验收，也不把配置30 FPS等同于硬件性能达标。原生30 FPS完整回放和FN测试由下一项同ELF真机任务验证。

本次仅构建Web目标，没有重建SDKhost/aarch64或游戏aarch64，没有修改main/game/scene，没有Store上传或发布。
