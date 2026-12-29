# P06 诊断入口可靠性独立小审

审查者：`review` Agent；日期：2026-12-29。范围：显式测试保存开关、实际目标/步长报告、诊断帧边界及截图分场。仅修改本报告，未运行App、重建候选或修改源码。

## 当前结论

诊断接口与本轮主机长路线证据复核通过。显式TEST_SAVE优先于AUTOPLAY默认禁止保存，CLI `--replay`仍禁保存；JSON记录实际配置目标与模拟步长，测试包帧范围与SDK同步，长场可取消最终截图。新同候选Web十三项已通过；主机8425帧自动路线已完整结束，最终JSON、真实current/previous与最终状态一致性已独立核对。

本报告不是G06、完整第一版、物理按键/听感或设备兼容验收。target_fps是实际配置的目标，不等于已经达到的帧率；固定步长自动路线不能用来推断自然游玩时长。

## 输入与候选身份

| 输入/构建 | SHA-256 |
| --- | --- |
| [main.cpp](../../../games/energy-island/src/main.cpp) | `6b16daf76dbdf2a5e83885ffd0d3dd710c1ad1c816f089779bae7af88975a22d` |
| [package-device-test.py](../../../games/energy-island/scripts/package-device-test.py) | `42a600a4b42456afd2b86f2a8db411437bd67a1500986b96156d94a7f04ace73` |
| 当前原生ELF | `dec1d6b236074749cb2e8862e08190dffa7ca723f257c79ec131b8b2629e866c` |
| 当前Web wasm | `1dbb61c795fde9ebbafcc27a6d840a9a2201b6dceed27050fb24dd559a37746d` |

以上源码、ELF与wasm由独立只读哈希核对。诊断脚本AST解析通过；`git diff --check`通过。候选后续变化需按影响重验，不混用此前60FPS或旧二进制证据。

## 保存开关与报告检查

save_enabled现在先检查`ENERGY_ISLAND_TEST_SAVE`显式启用，再检查正常持久化/Web且非AUTOPLAY的默认规则。验证wrapper只设置AUTOPLAY，不传CLI `--replay`，因此TEST_SAVE=1真正启用被测保存；普通AUTOPLAY未显式启用仍不保存，CLI `--replay`构造时另外强制禁保存。

实验应使用专用保存目录或内部验证ID；这种强制测试模式不代表用户默认回放会写正常进度。仅看到状态导出文件不等于测试了游戏保存，必须核查实际island.save/previous与保存请求。修正前先判非AUTOPLAY会掩盖TEST_SAVE，旧场景不能算作保存负载通过。

main把读取环境后的target_fps同时传Display配置并记录到最终JSON，fixed_delta_ms记录RunOptions真实步长。30FPS目标、固定50ms自动模拟与自然delta=0可以从报告区分；完整帧统计仍计入游戏保存/呈现，不能把模拟推进速度当实际性能或游玩时长。

## 帧上限与截图分场

独立发现脚本只要求正数而SDK仅接受0～600000：过大值会退回0、失去自动结束条件。作者已限制1～600000，与SDK同步。主Agent实际输入0、-1、600001、700000均返回2，既有诊断包哈希未变；这些检查在读取源包前完成，非法参数不改构建产物。

`--no-screenshot`生成明确unset，避免继承已有GIZLET_SDK_SCREENSHOT；长场性能采样不导出最终截图，真实截图在另场捕获。游戏必要保存/退出仍保留；诊断最终状态导出和报告不能当作游戏实际持久化证据。短截图场不能代替长程性能/内存/保存路线，长场也不能代替画面检查。

## 同候选真实证据

当前Web结果为`build/web-test/results-30.json`，独立读取十三项、`errors=[]`，wasm身份与表中1dbb61c7…一致；不沿用旧九项/旧wasm。此为浏览器功能回归，不能据target_fps标签声明实机稳定30FPS。

主机长路线PID72604，独立读取其专用目录：检查时island.save为1808字节/generation64，previous为1797字节/generation63。按实际长度与FNV完整性封装独立核算均通过，证明真实保存已发生。

| 检查时文件 | SHA-256 |
| --- | --- |
| island.save | `b3121d4afc91f2d7d9ceb0958bb19682877966c34aaf879e0fa394c15cedc60a` |
| island.previous | `acdf0cae9d845f4f58a4813680a5e539e93e71b25212d186b26cd591604442c2` |

以上是运行中的历史采样，不是最终冻结文件；检查时尚无final JSON，因此当时没有判定路线贯通。随后主Agent归档完整结果，独立复核如下；此前退出143且无最终JSON的场景仍不作通过证据。

## 最终长路线独立核对

实际原始证据见 [host-30-results.json](../p06/evidence/host-30-results.json) 与 [host-30-replay.log](../p06/evidence/host-30-replay.log)。归档结果SHA-256为`f879de0d398670dfd08e67ab578be0eb5a1d794c82aa60ec4cb44ab2f494362f`；独立读取日志最终JSON，与结果metrics对象一致，四个归档文件散列逐项匹配。现存host ELF实算与结果记录的`dddbdb51542b56a5f0987309f94e5790a5d969be2bd648dc3b95783ee42d0efb`一致。

| 最终指标 | 实际值 |
| --- | --- |
| 版本/配置 | 0.1.0，target_fps=30，fixed_delta_ms=50 |
| 帧数 | 8425 |
| P50/P95/P99 | 33.4/33.4/33.4ms |
| 最大帧/启动 | 36.714ms / 425.141ms |
| 峰值RSS | 194760KiB（WSL主机） |
| 最大绘制调用/静态三角面 | 181 / 19944 |
| 音频/路线 | audio_ok=true，replay_complete=true |
| 最终generation/静态摘要 | 78 / `32ef6c947c70b941` |
| 截图 | screenshot_requested=false；screenshot_ok=true不代表本场执行过截图 |

独立比较 [final.save](../p06/evidence/host-30-final.save) 与 [current.save](../p06/evidence/host-30-current.save) 逐字节相同，均1788字节/generation78，SHA-256均为`55e6638b19978e5bf17b1e808aee240107801c74d2e8d0330ba906c2b2bcf9f2`。[previous.save](../p06/evidence/host-30-previous.save) 为1778字节/generation77，SHA-256为`367ea3c69a9eb0a48fe4961d5460a04abc57fd85f30f0ea5cedd44ca154dbbde`。三文件长度/FNV完整性封装均独立核算通过。

最终状态包含四个稳定memory ID、两项营地升级、ending_seen=1、六地点发现、三地方与中枢全部修复，事实与最终JSON generation78一致。由此确认本场真正执行游戏保存，而不是只生成诊断状态导出。

这是AUTOPLAY/部分直接事务API并强制关闭面板的主机自动路线，不能称作玩家完整菜单通关。固定步长、音频设备状态、主机分位数与峰值RSS均有明确实验边界；不能替代R36S性能、物理按键、真实听感、完整开放顺序/所有UI或G06门槛。相同最终字节支持该路线确定性，不是所有操作序列都已穷举的证明。
