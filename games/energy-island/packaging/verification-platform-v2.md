# P06 平台最终复核与 Web 存档保护

本报告由 `platform_research` 编写，关联 P06-02／P06-06／P06-07。主 Agent已冻结本轮 `main`／`scene` 供验证；此报告记录真实Web构建与浏览器测试，不代替物理真机、完整第一版或G06最终门槛结论。

## 本轮构建

执行：`scripts/build.sh web`，再以固定 Playwright 1.56.0／Chromium Headless Shell 141.0.7390.37 执行 `scripts/test_web.py`。游戏与SDK为C++23，保持`-Wall -Wextra -Wpedantic -Werror`。Web使用官方guest输入／storage和Emscripten非阻塞主循环，没有链接原生Rust输入库。

本轮实际 `dist/web/game.wasm` 的SHA256：

```text
c9c6bcc83fea396de737d2eea20ae0472aeb2f078105ca3825bf6075bf264577
```

原始结果复制到 `platform-browser-results-v2.json`，明确包含同一wasm哈希。前轮基础平台报告／JSON保持原样；前轮存档独立审查的`7c31274d...`原始结果另保存在`platform-browser-results-storage-review.json`，不与本轮结果混用。

## 存档保护实现

`platform_web_load_failed()` 表示最近读取是否失败。只有`nullopt`且failed=false才表示确实缺档。Web读取未ready、JS异常、非字符串、超过2,000,000字节以及复制失败均设置failed；main读取后立即检查并保护原始主档／备份，拒绝自动和事务保存，不将错误当作新档入口。

长度查询与复制分别包裹try/catch。复制返回bool，并与第一次读取缓存的全文比较，连同长度检查阻止两次读取内容变更；不能只对长度相同就声称读取了一致快照。失败不通过C++异常传播。

无有效档时标题默认焦点为“新游戏”，真实A键一键进入。存在受保护原档时仍必须经过独立NewGame确认；默认“保留进度”，Down+A明确确认后才解除保护。测试通过真实UI输入验证这一流程，故障前的保存请求来自真实供能事务API，属于自动验证，不冒充玩家实体操作。

## 同一 Web 构建的九项实际检查

| 场景 | 结果 |
| --- | --- |
| 普通独立页面：默认焦点A开始、官方键盘移动、暂停、笔记、保存与刷新 | 通过；恢复背包、设施事实与同一代数 |
| 无allow-same-origin iframe与严格CSP：官方connectFrame、保存消息、重建、失焦／恢复 | 通过；localStorage访问实际被拒绝 |
| 官方隔离宿主交接2,000,001字符超限主档 | 通过；原字符串保留，供能事务保存拒绝；显式新档确认后才替换 |
| 普通页超限主档 | 通过；原字符串保留，保存拒绝，显式新档解除 |
| 缺主档且备份超限 | 通过；不能悄悄创建主档或覆盖备份；显式新档解除 |
| 普通页未来schema主档 | 通过；原字符串保留，保存拒绝，显式新档解除 |
| storage.getItem故障注入抛异常 | 通过；平台捕获，原字符串保留，显式新档解除 |
| 两次getItem之间全文变更故障注入 | 通过；复制拒绝，原字符串保留，显式新档解除 |
| Web音频初始化与纯键盘手势解锁 | 通过；首次动作创建设备，下一真实键盘手势使AudioContext进入running |

最终所有浏览器`pageerror`为空：`errors=[]`。故障注入页面分别检查没有未捕获JS异常。真实截图在`build/web-test/`，是浏览器证据；掌机屏幕／实体按键／听感由主 Agent独立验证。

## 验证边界与源组织

本次仅重建Web，没有重建host、aarch64或SDK；主 Agent负责原生候选与截图。此前原生包哈希不能拿来代表这轮新的主入口／场景。源码组织和字体时间戳修复已经进入本轮构建；字体来源、OFL与可重复性具体证据见`verification-fonts.md`，不重新套用旧字体输出到新输入。

工具和浏览器cache、`build/`、`dist/`及测试保存数据不提交；原始结果、实际包内许可与源代码由主 Agent按阶段提交。测试没有上传Store、绑定产品或切换stable。
