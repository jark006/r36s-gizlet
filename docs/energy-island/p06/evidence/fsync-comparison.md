# 原生同步保存单变量对照

同一设备192.168.43.201 / aarch64-lite，同一Launcher validation ID与UID20019，同一ELF：`6d0a61b53f1916f43ebed6be816a685ac1a9c35bf7b665123e2d90a7a2259af8`。未重编SDK或游戏。

两个临时包装只改变`ENERGY_ISLAND_TEST_SAVE=0/1`及相应CHECKSUMS；解压逐项比较确认其他内容完全相同。DEBUG=play、audio1、frames上限1800、AUTOPLAY0、FIXED_DELTA0保持；DEBUG原生入口不加载已有档，两轮都从相同空state/gen0开始。

先NoSave，再Save，均通过正常`gizlet install`与Launcher启动，使用同一个真实LF结构化输入串：等待4s→短Down/keyup→FN菜单→Up/B导航恢复→START暂停→Down/A保存→START+SELECT退出。每轮实际确认进程结束并出现最终JSON，全部帧保留，没有按场景或长帧删选。

| 项目 | NoSave | Save |
| --- | --- | --- |
| 完整帧数 | 357 | 340 |
| Startup ms | 1584.017 | 1601.472 |
| P50 ms | 16.7 | 16.7 |
| P95 ms | 16.9 | 16.9 |
| P99 ms | 21.6 | 42.2 |
| Max ms | 332.202 | 393.481 |
| Max RSS KiB | 153832 | 153960 |
| Draw calls峰值 | 107 | 107 |
| 三角形 | 18540 | 18540 |
| Generation | 0 | 0 |
| audio_ok / screenshot_ok | true / true | true / true |

NoSave的P99下降20.6ms，约48.8%，max下降61.279ms。两轮本次P99都低于50ms，NoSave仍存在332ms长帧，说明关闭保存不是所有长帧的完整解释。这个对照支持“保存路径增加帧延迟”，但未在函数内部计时拆出单次fsync与保存后文本/截图开销，不能将差异全部归因于某个fsync调用，也不能用旧385帧/1800帧不同输入样本代替本次对照。

完整原始日志和最终快照为`fsync-disabled.log/.save`与`fsync-enabled.log/.save`；`fsync-comparison.json`包含metrics、包内ELF、实际变量、输入约束和raw哈希。

临时包SHA256：

```text
Save=0 .gzl
 d99010f7e2adbab103aee25b7eb921aa37f6bf07111b5a5ccf8dcb7f4a40e5b6
Save=1 .gzl
 33e28cca5c98d0a02354539512376e0886c41a4d24c78a5515b10c447c3762c7
```

结束后validation安装恢复为Save=1包装；停止自建安全helper，远程临时helper/两包与本地临时SSH授权脚本已清理，系统event4按键/axes/hat全部归零。普通游戏UID20018未触碰。此处为虚拟输入和真实性能验证，不作为实体按键或听感试玩，不宣布G06通过。
