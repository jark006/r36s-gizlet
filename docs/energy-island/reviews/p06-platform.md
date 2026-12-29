# P06 平台阶段独立复核

审查者：`review` Agent；日期：2026-12-29。范围：SDK Web输入/构建、页面接入、Web存档失败语义、构建/打包脚本与平台作者归档的真实浏览器证据。未参与平台实现，未重建同目标SDK或重复整套平台测试。

## 结论

当前平台阶段复核通过，可以按P06平台部分独立提交。官方输入搬运、原生/Web条件边界、存档失败保护、严格沙箱回归、资源/打包流程有一致实现与实际证据。归档九项浏览器结果对应同一wasm，错误列表为空；不沿用旧三项版本或不同构建的成功结果。

用户最新明确正式30FPS并允许调整场景/玩法；后续30FPS与异步保存改动需要同候选重新构建、验证受影响平台和真机性能。本报告不是该新候选的验收，不是G06、完整第一版、物理输入/听感或全部设备兼容通过。

## 输入与证据身份

| 输入 | SHA-256 |
| --- | --- |
| [SDK input.cpp](../../../sdk/src/input.cpp) | `3c5099ffc333fcb93a5af000f57e64f3a537298586278b7d394dafd4872bd849` |
| [SDK build.sh](../../../sdk/scripts/build.sh) | `21e35997a661260c8807408008ed02c6dfd65406877f99e0dccfdff50d967a83` |
| [platform_web.cpp](../../../games/energy-island/src/platform_web.cpp) | `3530b1f8c5aad2715a9975cecd61acc93783aa8ef48590e43ba184fdfb132436` |
| [platform_web.hpp](../../../games/energy-island/src/platform_web.hpp) | `478b9d59123964aad59df30048af0027878307425f038744f0b7a117e20bb144` |
| [test_web.py](../../../games/energy-island/scripts/test_web.py) | `eede1df42bb4ce766ce64d2bc63e280b03f1656756464aaccea1949b9695cd5d` |
| [bootstrap.js](../../../games/energy-island/web/bootstrap.js) | `e3a626d329891e23ce11bfc1bba63a8b341b2a9f9e9e5f3172b167b4becda2d2` |
| [v2 原始浏览器报告](../../../games/energy-island/packaging/platform-browser-results-v2.json) | `c1a5d97904f944cf3bf0c2cfa61ae3140132d2454e30d1e8249ced440bb01146` |

独立读取v2归档JSON与`build/web-test/results-storage-v2.json`，逐对象比较完全相同，九项结果、`errors=[]`且无failure。归档wasm SHA-256为`c9c6bcc83fea396de737d2eea20ae0472aeb2f078105ca3825bf6075bf264577`，审查时现有`dist/web/game.wasm`实算哈希一致。平台源散列文件已明确只是归档时工作区身份，不能冒充此前全部构建源码冻结。

## 实际代码检查

SDK Web分支仅调用官方`guest().poll()`并搬运已解析的bits/pressBits/sticks/raw/triggers/keyboardIsGamepad至52字节WebState，static_assert限定布局，再经同一InputSample边沿处理。未复制DOM键位表；原生C ABI/Rust解析留在非Web分支。Web震动调用官方能力/rumble，LED为安全空操作，符合官方Web契约。

页面调用官方guest，等待ready后加载Emscripten游戏；主循环非阻塞，active由官方guest提供。屏幕按钮通过官方press/release，keysFor只用于提示；键盘监听仅解锁miniaudio，不解析或拦截游戏键位。网页资源使用相对路径，官方输入为同源`/sdk/input/1.js`。

存档接口只有nullopt且load_failed=false代表缺失。未ready、读取异常、非字符串、超2,000,000字节及复制失败均置失败标记；复制与第一次缓存的全文及长度核对，不能把同长度变化当一致快照。main先检查失败保护当前档，backup失败也保护，显式新档才解除；成功提交准确显示“已提交保存”，不虚构官方落盘ack。

## 浏览器证据复核

平台作者实际Chromium/Playwright回归的九项为：普通页输入/移动/暂停/笔记/保存刷新；严格隔离宿主connectFrame输入/保存/iframe重建/失焦恢复；宿主超限主档；普通页超限主档；仅超限backup；未来主档；getItem抛异常；两次读取全文变更；音频初始化及下一真实键盘手势解锁。各故障案例检查原字符串保留、事务保存拒绝及真实UI新档确认才解除。

独立审查测试源码确认iframe只有`allow-scripts`，响应CSP含sandbox且没有allow-same-origin；子iframe实际访问localStorage被拒绝。宿主输入/保存使用官方connectFrame协议；测试调试API只用于明确的事务/状态注入，普通操作用真实键盘输入。失焦测试在宿主visibility状态切换后确认模拟时间冻结/恢复。没有为Playwright等待放宽应用CSP。

本次独立审查未再运行浏览器，结论依据对实际源码、原始结果与现存wasm身份的核查；音频running是浏览器设备状态，不是人类听感。旧报告三项与storage-review另一wasm保留为历史证据，不混进本轮九项。

## 脚本与交付检查

dev入口覆盖build/run/test/package/web/test-web；版本来自gizlet.toml纯SemVer。host/aarch64链接与Web静态构建分开，Web不链接原生Rust库。pack采用schema2、规范manifest字段、固定排序/时间/普通权限、SHA-256 CHECKSUMS和禁止ZIP64；verify核对字段/权限/文件集合、实际ELF目标及NEEDED/RPATH和wasm签名、必要通知。

独立对所有当前Python脚本做AST解析、全部POSIX sh脚本做`sh -n`，通过；`git diff --check`通过。实际平台构建、资源/字体/通知及包校验见 [平台v2报告](../../../games/energy-island/packaging/verification-platform-v2.md) 和保留的基础报告。本轮没有重复SDK已通过的8个逻辑/4个渲染测试，也没有将作者包结果冒充最终30FPS候选。

## 后续重验

主线程State/GPU与异步原生保存的边界必须另行实现和审查，未来/坏档保护、失败通知、导航/退出等待与三秒终止不能从同步报告直接沿用。30FPS候选需重新检查完整帧/长帧/保存负载与同候选实际设备，Web入口变化后重新运行九项回归。G06仍待这些与完整管线/设备门槛汇总。
