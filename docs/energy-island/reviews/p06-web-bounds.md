# P06 Web 存档边界独立复核

审查者：`review` Agent；日期：2026-12-29。范围：Web快照读取/提交统一256KiB、未知/未来主档优先保护、有效backup不提前覆盖及四项新增真实浏览器情境。仅修改本报告，未重建、运行App、改源码或开启P07。

## 结论

本轮Web存档边界复核通过。超256KiB、读取异常和复制失败均作为读取失败处理，Main先保护当前原档；小型未来档也先拒绝，不先用有效旧backup覆盖。只有明确新游戏确认才解除保护。缺主档而backup超限时不悄悄创建当前档。提交上限与原生一致。

同一30FPS wasm的13项浏览器检查全部通过，错误列表为空。此结果只证明本轮Web输入/保存/隔离和边界回归，不能替代G06、完整作品、实际设备性能、物理按键/屏幕或听感验收。

## 输入与结果身份

| 文件/构建 | SHA-256 |
| --- | --- |
| [platform_web.cpp](../../../games/energy-island/src/platform_web.cpp) | `1f9ff8a94ca0442009409a82a8595cb1a7c95a3f2a73bd50d17201a29d5ab7f8` |
| [platform_web.hpp](../../../games/energy-island/src/platform_web.hpp) | `478b9d59123964aad59df30048af0027878307425f038744f0b7a117e20bb144` |
| [main.cpp](../../../games/energy-island/src/main.cpp) | `fd50a8da831f3910810c6bc7300d85e87c798be41ec363570413dde39b9cc05f` |
| [test_web.py](../../../games/energy-island/scripts/test_web.py) | `c0bea7b2bb2cb4613133da16cff9caebcc6eafd4f1f0e82291217da00e2d6142` |
| 受测`dist/web/game.wasm` | `fe5b5db28161d2c6106aa4d7a0ecb84d145463a2bef02b69003051acc6410708` |
| [归档原始浏览器结果](../../../games/energy-island/packaging/platform-browser-results-bounds.json) | `8ae96cbb0bf7f362cc6804df788142536c31fa0bf5638f7ab06124281ccde2c4` |

独立全文读取实现和测试，结果完成后核对13项、`errors=[]`、无failure、target_fps=30；审查时实算wasm与结果哈希一致。归档JSON与`build/web-test/results-30.json`逐字节相同。脚本实际输出为results-30.json，旧results.json及旧九项报告没有混用。

## 实际实现检查

`kMaxSnapshotBytes=256*1024`同时用于load和save。长度查询接收该limit，只有limit内的字符串缓存全文；missing返回-1，其余未ready/类型/异常返回失败或超限长度。C++在长度失败/超限时置last_load_failed并返回nullopt，不分配超限buffer。复制检查缓存身份、全文及UTF-8长度，失败也置读取失败。

Saves.load读取当前档后立即检查read_failed：保护、清除自动保存请求、保留原文件并返回，不能先使用validbackup。当前档是可读取的小型未来格式时，restore_snapshot返回Future，跳过backup覆盖路径。确实缺主档时尝试backup；backup失败置保护，不创建新当前档。Saves.save的保护检查先于编码和写入。

Main新档guard仍先显示独立NewGame确认，默认保留；未确认不解除。确认后才等待旧任务/解除保护，真正新档进入Intro。测试现已通过真实确认/返回离开Intro后检查模拟推进，没有绕过新增产品流程。Web成功只表示提交官方storage，不虚构宿主持久化ack。

## 新增四情境与完整回归

| 新增情境 | 测试实际断言与结果 |
| --- | --- |
| 300KiB未知主档＋有效backup | 供能事务请求保存后原主字符串保留；首次新档操作不覆盖，明确确认后才生成当前格式；通过 |
| 约1.2MiB未来主档＋有效backup | 超限读取优先保护，不能因backup有效而丢弃未知原档；明确确认才解除；通过 |
| 小型未来主档＋有效backup | Future拒绝并保留主档，不能回退覆盖；明确确认才解除；通过 |
| 缺主档＋300KiB backup | 保存请求与未确认新档均不创建主档、不覆盖backup；确认后才生成当前格式；通过 |

原九项同时重新覆盖：普通页官方输入/移动/暂停/笔记/保存刷新、严格隔离宿主输入/storage/重建/失焦恢复、宿主超限档、普通超限主档/backup、小型未来主档、getItem异常、两次全文变化和音频设备键盘手势解锁。总共13项同wasm结果，没有拼接旧版本。

测试保留无allow-same-origin iframe与严格CSP，并实际拒绝子iframe localStorage；故障注入只用于对应storage行为，保存请求通过真实事务API，解除保护用真实UI输入。独立审查没有再次启动浏览器，依据主Agent完成的原始运行、源码断言及当前构建身份，自动UI证据不冒充物理操作或听感。

## 验证边界

本报告补齐此前Web2,000,000字节读限与原生256KiB不一致的风险，重点证明有效backup不能掩盖超限/未来原档。未新增存档schema、输入映射、并发线程或公开发布。本候选后续若改变入口/快照/读取策略/二进制，应按影响重新回归；G06仍须完整管线、状态/性能与实际设备门槛汇总，当前不进入P07。
