# P06 开场、笔记与正文滚动独立简审

审查者：`review` Agent；日期：2026-12-29。范围：新增Intro、Notes回看、四个真实memory、纯显示滚动、Ending确认与Main新档保护衔接；不重复已经通过的全套规则/异步保存测试，不打开WSLg窗口。

## 结论

当前内容与界面逻辑简审通过。真正新档进入开场，继续已有存档不重播，未来/坏档仍先经过独立新档确认；开场/回看/滚动不奖励材料、不改变权威State或存档Schema。四记录保持真实地点发现与稳定ID，Ending仍需两页确认且重看幂等。

实际小屏墨迹、滚动画面与四记录模型由主Agent截图/真机另验，本报告不冒充物理体验。Intro改变了Web真实新档输入流程，旧浏览器helper需适配并重跑新wasm，不能直接沿用此前九项结果。

## 输入身份

| 文件 | SHA-256 |
| --- | --- |
| [game.hpp](../../../games/energy-island/src/game.hpp) | `bfd7888e185160d3f5b0968d7e984edb75330a6d923a73cc6e7f0bde2c652a30` |
| [game.cpp](../../../games/energy-island/src/game.cpp) | `7d3297a9d6effbfde13f7fb378705ce934894ff85425248fbe6be017c1530854` |
| [main.cpp](../../../games/energy-island/src/main.cpp) | `fd50a8da831f3910810c6bc7300d85e87c798be41ec363570413dde39b9cc05f` |
| [scene.cpp](../../../games/energy-island/src/scene.cpp) | `416f649045fe2e0fb154d2027f3efa3e7e11526aebc7b9469cd9ce6449e3427c` |
| [self_test.cpp](../../../games/energy-island/src/self_test.cpp) | `9e7972fe81e3ba39d3f0a40281d97eb553089c4aac9da843efb8fb2c59d48fc1` |

## 实际代码检查

Panel::Intro追加在原Help之后，不改变已有枚举值；text_scroll位于Game显示状态而非State。快照仍为schema1/content1，仅保存既有四记录集合与ending_seen，没有开场奖励或新增任务真值。

Main在保护guard/显式新档解除之后判断new_start：新档generation0且来自真正新游戏才进入Intro；已有档has_save=true，即使代号0也不会误判。保护档首次从标题进入仍停NewGame，取消保留保护，显式确认等待旧job后解除再Intro。读档恢复仍返回Title、滚动归零，不自动插入开场。

Notes tab1现在5项，第一项开场随时回看，随后四项对应record索引selection-1；未读项不标记，已读项只显示。Intro回看用page100返回Notes首项；记录回看保留selection=index+1。上/下对纯文本只改变text_scroll，退出/翻页重置，消费边沿不透传到世界采集。

Scene先按真实文本测量包装成显示行，再夹取scroll起点到`max(0,行数-可见行数)`；绘制从起点直到面板底部。末端不会越过最后一行或滚到空窗口，当前文本数量在输入0～200范围内。Ending第1页确认只翻页、清滚动，第2页才提交ending_seen；取消不提交，重复查看不产生奖励。

四memory模型分别为种子盒/铜铃/刻度柱/返家路标，具有不同轮廓；已读状态仍有文字/笔记承认，不依靠颜色唯一表达。正文显示语义遵循P02角色/撤离/地方余量/中枢联系，设施检查与个人记录保持分离。

## 无窗口小探针

临时提取实际Main新档/保护/Intro guard，配真实Game/content；Saves只作为保护/等待计数stub，线程本身仍以此前异步审查证据为准。C++23、`-O1 -Wall -Wextra -Wpedantic -Werror`编译运行，不链接图形、不重建SDK或共享目标。

| 情境 | 结果 |
| --- | --- |
| 无档标题确认新游戏 | Intro成立，play_started置真，快照仍schema1/content1 |
| 代号0已有快照继续 | 不重播Intro，直接继续 |
| 保护档新游戏 | 首次仍NewGame且零解除；取消保留；显式确认才等待/解除并Intro |
| Intro滚动/关闭 | 0～200显示边界、关闭归零，逐次快照完全不变 |
| Notes首项回看 | 进入Intro page100，确认/返回到Notes首项，无State变化 |
| 四未读记录 | 不能从Notes偷标记为已读 |
| 四已读记录回看 | 对应索引正确，滚动不改快照，返回原记录行且清滚动 |
| Ending | 第1页/滚动/取消均不提交，第2页确认提交一次，重看快照不变 |
| 末端显示窗口 | 对当前范围0～200显示行的数学边界检查，最大起点覆盖最后一行 |

全部探针通过。1276项作者断言是额外作者证据，本轮未重复全套，不把断言数量当场景数量。Main异步所有权未改，不以显示probe重新宣称线程/真机通过。

## 下游重验

旧`test_web.py`新档路径只按一次A后等待game_seconds推进，现在会停在Intro。应由真实确认/返回关闭开场并重新运行同候选九项浏览器回归，保持实际产品流程；不要为了旧测试绕过Intro。当前30FPS目标、正文实际墨迹/滚动与多分辨率截图按主Agent同候选证据记录，G06仍待完整汇总。
