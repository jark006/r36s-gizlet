# P06 平台与资源管线验证

作者：`platform_research`；集成与门槛结论由主 Agent 维护。此报告关联 P06-02／P06-03／P06-06／P06-07，不宣称 G06、完整第一版或实体按键／听感验收已经通过。

## 实际产物

- `scripts/dev.sh` 提供 `build/run/test/package/web/test-web`；主机、aarch64 和 Web 使用同一游戏规则与内容。版本读取 `gizlet.toml` 的纯 SemVer；包采用固定排序、固定 ZIP 时间、规范普通文件权限和完整 SHA256 `CHECKSUMS`，manifest schema 2 不含 Store 字段。
- SDK `scripts/build.sh web` 构建当前 C++ SDK；`input.cpp` 的 Web 分支只搬运官方 `guest().poll()` 已解析的按钮／短按／摇杆／扳机到 `InputSample`，不链接原生 Rust 输入库、不建立 DOM 键位表。原生输入路径保留。
- `src/platform_web.*` 提供 ready／active／文本快照 load／save；页面等待 `guest().ready` 再启动 C++，通过 Emscripten 非阻塞主循环运行。存档使用官方 storage，界面仅承诺“已提交保存”。
- `tools/gen_assets.py` 以固定 seed 36072 生成 72 BPM D 大调五声音阶探索／恢复音乐、海岸环境和七种音效；10项 44.1kHz 单声道 WAV，音乐各26.6667秒；实际最大峰值0.344974，无削波、DC偏移低于0.02、音乐与环境循环边缘低于0.005。
- `tools/gen_fonts.py` 从全部 `src/*.cpp/hpp` 和备用中英字符生成 Noto CJK SC face 2 子集；name table 与 CFF 内部名均改为 `Energy Island Sans`，保留 Adobe／Google来源和完整 OFL。
- 512×512全出血图标及独立1280×720横向 key art 封面采用原创 CC BY4.0。封面为前景林舟／砾与岛内采光、风轮桥、潮闸水道、北脊通信塔和连接路线，独立于图标构图；640×360缩图实际检查通过。封面不是虚拟游戏截图，真实截图另由主 Agent 捕获。
- `packaging/licenses/` 包含自有游戏／SDK MIT、原创内容标准 CC BY4.0 legalcode、字体 OFL、raylib／device-input 与其六项实际 Rust crate 依赖、Rust标准库版权报告和许可、GCC GPL3+／Runtime Exception、Web Emscripten／musl／LLVM／raylib external通知。`tools/collect_licenses.py` 记录44项具体来源；不把第三方改标MIT。

## 执行命令与结果

| 命令／场景 | 实际结果 |
| --- | --- |
| `sdk/scripts/test.sh` | 8个core +4个真实render测试通过；aarch64交叉检查通过 |
| `sdk/scripts/build.sh web` | SDK Web 静态库编译成功；C++23／`-Werror` |
| `scripts/dev.sh test` | 1264项规则检查、0失败；资产验证、host/aarch64/Web构建、两包完整校验全部通过 |
| `scripts/validate_assets.py` | 实际WAV参数／峰值／DC／循环边缘、哈希、OTF格式、OFL、图标／封面尺寸通过 |
| `scripts/test_web.py` 普通页 | 官方键盘移动、暂停、笔记、保存及刷新同代恢复通过 |
| `scripts/test_web.py` 隔离宿主 | 无allow-same-origin，严格CSP，官方connectFrame输入／storage消息、iframe重建恢复、失焦与恢复通过；localStorage访问实际被拒绝 |
| `scripts/test_web.py` 音频 | 首次动作创建音频设备，下一真实键盘手势使AudioContext进入running；通过 |
| JavaScript错误 | 最终收集 `errors=[]` |
| `git diff --check` | 平台、工具、脚本及SDK改动通过 |

原始浏览器报告复制到 `platform-browser-results.json`；它直接关联统一 `dev.sh test` 生成、随后实际浏览器测试的 wasm：

```text
wasm SHA256
 e39fed15eb93f3b0d9cf04e4e3974e4037e6c1120b654b817f9b73353fa78656
```

该轮统一测试生成的包（后续集成修改后需要重新构建）：

```text
aarch64/lite .gzl
 6d2446c3a44768a5ff1d9d31617d60699f93b84992c27dd3d8e2b1270975bf1c
Web/full .gzl
 5f20f81b76c65d04c8bf07eb4bea9d2d0289a80516ac1d6ab6bf62d84a20fbfb
```

原创 Store 图像实际哈希：

```text
store/icon.png
 d78105b171ca0a3235eaec27c4924eddac28ac1369b5051cde528a6890eaec79
store/cover.png
 585a45bfc8ef99531a787db7f5837634cc4a04b1d85e86cbbcbae999bf57315b
```

本轮封面改动不进入 Web 游戏 wasm。主 Agent随后仍修改原生Saves保护、场景源校验和截图调试入口；上述包不是最终冻结候选。`platform-source-hashes.json` 为归档时工作区源文件散列，供下一次统一集成核对，不将其冒充先前构建的全部源文件冻结证据。

## 实际修复与边界

实际游戏 Web 回归发现 `main` 的 `display.should_close()` 调到 raylib `WindowShouldClose()`，该 Web 函数会无条件 `emscripten_sleep` 并触发无Asyncify构建的Abort。主 Agent已经将Web分支的窗口关闭条件固定为false，由浏览器主循环取消与页面生命周期退出，重新编译及实际浏览器回归通过。

Emscripten导出的占位函数可能早于wasm初始化出现；测试先等待bootstrap的RuntimeReady标记再读调试快照。Playwright `wait_for_function` 的内部eval会被真实CSP拒绝，测试改为调试协议evaluate轮询，没有放宽应用CSP。

Web音频首次动作只创建设备，需下一真实键盘／点击手势解锁。bootstrap不解析键位、不拦截按键，只在键盘手势中调用miniaudio已有unlock；隔离宿主postMessage不能冒充子iframe真实手势。实际听感、掌机扬声器／耳机、实体按键与完整真机性能由主 Agent按下一验证门槛记录。

页面文本和实际画面已留在 `build/web-test/{standalone,hosted}-{pause,journal}.png`，这些为真实浏览器捕获的开发证据，不作物理真机证据。英文地图右侧地点状态存在截短，已反馈主 Agent继续打磨；本报告不宣称小屏品质全部通过。

工具缓存与浏览器安装位于home ext4，不提交 cache、build、dist 或敏感信息。工具版本与可覆盖路径见 `docs/energy-island/research/platform.md`；本轮没有 Store上传、绑定、stable切换或子 Agent提交／推送。

## 美术源组织调整

后续按发布约束将图标／封面源函数和参数完整搬到 `store/gen_art.py`，`tools/gen_assets.py` 用同一 Python 调用它保留统一入口，`scripts/assets.sh` 跟踪该美术源的更新。单独执行美术导出后，icon／cover 的 SHA256 与上述已记录值完全相同，资产校验再次通过。本次只改变源组织，没有重建游戏／SDK；既有 raw 浏览器结果与源散列保持原样，不声称新组织的源属于此前已测二进制。
