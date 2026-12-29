# P07 首批切片 Web 工程复测

执行者：`web_validation` Agent，2026-12-29。本轮执行者同时承担 P07 Scene 制作，因此这是制作后的工程复测，独立规则／总验收由其他审查者与主 Agent 完成。本次只新增 `scripts/test_slice_web.py`、本说明与 `p07/evidence/web-*` 证据，没有改动其他生产源码、资源、`dist/` 或总台账，没有重新构建、操作设备、提交或推送。

结论：冻结 Web 候选的13项功能／存档保护、3场标准 Gamepad／菜单退出、2场隔离宿主音频和新增3场切片菜单／长正文检查全部通过；两包校验通过，固定官方提交检查0 error／0 warning。此结论限工程检查，G07保持未通过，不代表实体手感、屏幕、听感、正式作品或量产验收。

## 候选身份与命令

| 产物 | SHA-256 |
| --- | --- |
| Web wasm | `e6b35745fc42ac2b761a8647be34df2815ca8107db10e526436cc7120ab5d9ca` |
| aarch64/lite 包 | `8689a52165f4e9619723048b1a520aa5e9f8f1f71cfa55ffcba12a284db8e310` |
| Web/full 包 | `c37690a25b7cb841071f06142829118077479b95551fe26c7b49dc3d69bcf919` |
| 新切片脚本 | `7050a04c23811aa28fdd235f40918c55c88537f013b0f0a803d42d936fba334a` |

开始前、每个脚本报告与全部检查结束后的 wasm 身份相同；独立读取包内 ELF／wasm，与本地冻结构建产物逐字节一致。全部脚本和包内产物身份、大小与证据哈希见 [web-provenance.json](evidence/web-provenance.json)。

在游戏目录，使用 `/home/jark006/.cache/energy-island-tools/venv/bin/python` 顺序执行：

```sh
python scripts/test_web.py
python scripts/test_controls.py
python scripts/test_hosted_audio.py
python scripts/test_slice_web.py
```

音频脚本默认覆盖已有 `packaging/hosted-audio-baseline.json`。本次仅在内存执行源码中，把固定输出路径替换为 `../../docs/energy-island/p07/evidence/web-audio-results.json`，磁盘脚本与测试逻辑保持原样，旧 P06 报告没有覆盖。新脚本默认结果在 `build/web-test/slice-results.json`，每次另保留带时间戳的 attempt；支持 `--output PATH`，不依赖构建目录中的设备种子。

另执行 `python3 scripts/verify.py` 和固定缓存提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76` 的 `check-project.py .`。没有用会重新构建的 `dev.sh test-web`；后续统一入口由主 Agent 接入新脚本。

## 既有回归结果

| 检查 | 实际结果与证据 |
| --- | --- |
| 功能／存档 | 13项通过，`errors=[]`：普通页真实输入／移动／暂停／笔记／保存／刷新恢复，官方隔离宿主 CSP／存储／输入／失焦恢复，超限／未来档与有效备份保护、读取异常／拷贝竞态和键盘音频解锁；[结果](evidence/web-functional-results.json)、[日志](evidence/web-functional.log) |
| 标准 Gamepad／菜单 | 普通页和隔离宿主的四向镜头反向、四向人物位移／朝向、组合键不退出、常规菜单退出保存等于完整 State；标题退出不创建新档。3场通过，pageerror为空；[结果](evidence/web-controls-results.json)、[日志](evidence/web-controls.log) |
| 隔离宿主音频 | 2个冷 Context，分别纯宿主键盘与点击画面后恢复宿主键盘；真实 CSP／`allow-scripts`／localStorage 拒绝，AudioContext running，每场五次2048样本有限且非零，无 pageerror，无自动播放策略覆盖；[结果](evidence/web-audio-results.json)、[日志](evidence/web-audio.log) |
| 包／官方规范 | 两目标 `verify.py` 通过；同提交官方检查0 error／0 warning；[包日志](evidence/web-package-check.log)、[官方日志](evidence/web-official-check.log) |

## 新增真实菜单与长正文检查

`test_slice_web.py` 从真实冷启动快照保留稳定节点 ID，重封当前 Schema／内容版本与 FNV，配置合法诊断起点。通过普通页存储或官方 `connectFrame`／guest 存档交接重新启动，加载后的实际完整快照必须与种子逐字节相同。修复、笔记、暂停与退出全部使用真实键盘输入，未调用调试事务完成修复或结尾。

普通页使用 `gizletInput.keysFor`，隔离宿主使用同一个官方 `connectFrame` 的 `keysFor`；优先选其返回的字母替代键。没有复制键位映射，也没有向隔离子页直接注入按键。Main 的 `feedback`、`feedback_totals` 与最后含 `target_fps`／`frames` 的报告分别解析，反馈行不会误判为最终退出报告。

| 场次 | 起点与实际结果 |
| --- | --- |
| `slice-standalone` | 五种库存各100，只发现渡口／未修苗圃，最后安全点苗圃；无记录／升级／结尾。真实 A 进入设施、A 确认，库存变为96／98／100／99／99且只增加一代；留面板3300ms时完整快照与世界时钟冻结，没有 `repair_started`；B 关闭后恰好一次地点2／1.2秒反馈，暂停550ms／恢复不重播。SELECT→R1→第5项→A 进入砾页，上下键和返回不改变快照；常规菜单退出，真实保存等于最终 State。修复／结尾总数1／0 |
| `slice-hosted` | 同一未修种子，独立冷 Context 与真正隔离 CSP／存储，真实宿主键盘执行同一流程。保存除 guest 内存相同外，官方宿主实际接收的文本也等于最终 State；修复／结尾总数1／0 |
| `slice-companion-scroll` | 第三个独立冷 Context，全部地点已发现但全部未修，无记录／升级／结尾，明确纯显示诊断事实。真实打开砾长正文，在避开动态 FPS 的正文区域截图：Down 后图像改变，Up 后图像逐字节恢复；阅读、滚动与返回的世界快照始终相同。退出保存等于最终 State；修复／结尾总数0／0 |

两场修复起点与设备 Agent 用实际 Game 编码并恢复复核的种子相同，SHA-256均为 `cbc6659d2ff69f1467295e7aa701904e1eb4372da9cf5f95f5a913a311b8b3a2`；独立长正文种子为 `10675f5969b700299bdaeed10bcbd0647b02ba432f0287cd59dd6132907c5d93`。诊断材料、发现事实都不是玩家游玩成果；三场没有拼接为一条采集通关路线。

完整结果在 [web-slice-results.json](evidence/web-slice-results.json)，原始 console、输入、反馈和退出日志在 [web-slice.log](evidence/web-slice.log)。种子与最终存档分别保留在 `evidence/web-slice-*-seed.save`／`*-final.save`，身份见 provenance。实际正文图：[滚动前](evidence/web-slice-scroll-before.png)、[向下后](evidence/web-slice-scroll-down.png)、[向上恢复](evidence/web-slice-scroll-restored.png)；滚动前／恢复 PNG 哈希相同，向下不同，制作者实际查看两图确认正文移动。

## 失败记录与证据边界

初版新脚本优先选择 B 的 `Backspace`，没有收到游戏输入，在已确认修复且面板冻结后失败；已改为官方返回的字母替代键。第二版普通页完整通过，但误向隔离 guest 查询键位，按官方契约返回空，在首次 A 前失败；已改为查询官方宿主。两次原始失败分别保留 [attempt1](evidence/web-slice-attempt1.json)、[attempt2](evidence/web-slice-attempt2.json)，并保留对应日志、失败图和快照；没有把它们与最后三场成功拼接。两项是本轮脚本适配错误，未据此声称生产修复行为失败。

两场流程的砾正文只有渡口／苗圃已知，可能未超过视口，它们仅证明上下键消费、时钟与快照只读；实际长正文滚动由第三独立显示场证明。截取的正文图属于诊断显示证据，不是商店截图或玩家成果。

音频采样证明非零信号，headless Chromium 使用 `--mute-audio`，没有人的听感检查。浏览器短场帧指标不能作为 R36S 30 FPS 预算；日志中未请求截图时的默认 `screenshot_ok=true` 也不表示截图成功。实体按键、FN／SIGTERM、屏幕、扬声器／耳机、玩家投入理解及完整差异负载仍按实际设备与 P07 验收记录确认。
