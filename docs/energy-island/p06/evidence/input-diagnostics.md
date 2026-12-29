# 真机输入抬键诊断与结构化验证

受测设备192.168.43.201，Gizlet aarch64/lite；Launcher安装的临时validation包使用原生同一ELF，实际SHA256为`6d0a61b53f1916f43ebed6be816a685ac1a9c35bf7b665123e2d90a7a2259af8`。此为虚拟手柄与真实Launcher/内核验证，不是实体按键或听感试玩。

## SDK缺陷排除

未修改SDK原生输入或上游。用当前SDK和原静态Rust输入库交叉编译无窗口探针，三个独立句柄分别使用time恒0、真实单调time、当前SDK poll；同步观察内核EVIOCGKEY。root三句柄的Down按/抬为2→0，A按/抬为16→0，SDK move_y在Down抬起即1→0。Rust Evdev::poll每次都读pending events，time只控制重扫，冻结time不构成此次已打开设备抬键丢失的解释。

同UID20019且附加组与应用一致时，只能打开系统event4；QA event5/物理event3权限不可读，与应用日志一致。event4把方向键表示为ABS_HAT0Y，所以只检查EVIOCGKEY的545不能代表方向已释放。显式实际keyup后，三个句柄全部立即归零。

探针原始记录：`root-poll.jsonl`、`uid-poll.jsonl`。SDK库SHA256为`8b4db69312b2afd8b31ab766093c717083c82d69c7cd2e1d76c8afd387884aa4`，Rust静态库为`0f2e1264e649d78850f83bc6b233b6367bd3586e2d3e759147f0782bb341d2a6`。探针ELF为`6641214f868c46f492d56af4b427a29de20029fa6e6c2d7e3334e0dab5c0c1ab`。

## 已验证的结构化输入路径

重启超时退出的安全uinput helper后，所有正向输入都通过RemoteOps.exec的结构化args传真实LF事件串。helper仅在validation app活跃时允许keydown，任何时刻允许keyup。旧shell发送case保留“未通过”，根因未确认，不记作SDK缺陷。

同ELF/UID20019正向路线：Down500ms→抬起500ms→A100ms→抬起并等待3500ms完成基础石料整拾→START暂停→Down选择保存→A保存。日志A时move_y=0，人物最终停在z39.6120796；暂停菜单实际保存并在退出写出同代状态：

```text
ENERGY_ISLAND 1 1 1 1677 2603496800028036096
player -12 2.30024672 39.6120796 3.14159274 0 0.379999995 7 100 100 24.2554398 landing_workshop -
inventory wood 0 stone 1 crystal 0 brace 0 wire 0
```

原始`positive-input.log`和`positive-input.save`保留。wrapper实读确认frames1800、audio1、AUTOPLAY0、FIXED_DELTA0、ENERGY_ISLAND_TEST_SAVE1，状态输出在/tmp/energy-island-validation.save。

## FN、恢复、菜单与退出

另一次干净Launcher运行在play状态下发送短Down确认输入后，BTN_MODE打开系统FN菜单，间隔及方向导航后B返回；随后START进入游戏暂停菜单并保存。真实日志在play状态记录focus off为game_seconds1.836、focus on为1.854，相差约一个恢复帧18ms，期间约1.8秒的系统菜单不会推进游戏。恢复后的人物保持原位置，没有延续菜单方向输入。

最后START+SELECT退出，应用进程确实结束并写出最终快照／截图；最终日志含frames385、audio_ok=true、screenshot_ok=true。原始`fn-input-final.log`和`fn-input-final.save`保留。首次读取/tmp最终状态早于应用退出时可能看到上一场文件，只有确认进程结束并出现最终JSON后才接受本次状态，不能混用。

短FN验证的原始帧耗时：P50=16.7ms、P95=16.9ms、P99=85.6ms、max501.727ms，包含系统菜单切换、首次界面/音频操作与保存；不把它改写为全部性能门槛通过。正向采集场的1800帧P99为17.4ms，max419.057ms，仍保留原始长帧。

结束后系统event4全部按键、axes、hat为0；停止此次创建的helper job14/pid101092并删除远程临时探针，清理本地临时SSH授权脚本。普通应用UID20018未触碰，测试存档均属于validation UID20019。原始证据已下载到本build目录，是否进入正式文档由主Agent整合。
