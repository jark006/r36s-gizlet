# P06 当前候选本机验证记录

历史候选说明：本文保存714d/dec1及1dbb基线的原始验收范围。后续设备恢复结果见[旧真机基线](device-30.md)，最新Bob／输入／短视距候选以[本机验收](validation-bob.md)为入口；不要将本文旧身份与新源码结果混用。

本记录属于工程与管线验证，G06仍未通过，P07未开始。用户目标为30 FPS；主机、浏览器和真机结果分别记录，不以包构建成功替代设备运行。

## 候选身份

基础版本0.1.0。当前源码含开场／正文滚动、英文词边界／中文闭合标点换行、多行保存通知、后台单写入者及显式诊断保存开关修正。

源码、资源、脚本和两个交付包的完整输入散列在 [candidate-provenance.json](evidence/candidate-provenance.json)。不提交build／dist目录，包可用项目脚本重新构建。

| 产物 | SHA-256 |
| --- | --- |
| 主机ELF | `dddbdb51542b56a5f0987309f94e5790a5d969be2bd648dc3b95783ee42d0efb` |
| aarch64 ELF | `dec1d6b236074749cb2e8862e08190dffa7ca723f257c79ec131b8b2629e866c` |
| Web wasm | `1dbb61c795fde9ebbafcc27a6d840a9a2201b6dceed27050fb24dd559a37746d` |
| aarch64/lite .gzl | `714d12e5fbe57d8211ba2810d6fbbeb75e03e55b2d69673743c8a2bd4d82d57a` |
| Web/full .gzl | `3699e9900bd363db2c2bb63189f9cf4be475c26715a5c3985ca54bf21e41b8d8` |

此前2fd7f413／5322f8ba及更早候选没有执行30 FPS完整真机复测，且其自动回放会先禁用保存，即使TEST_SAVE=1也无效。它们不作为含保存长程结果；当前显式诊断开关优先，普通自动演示默认仍禁保存。CLI `--replay`也仍禁保存，需要测保存时使用AUTOPLAY及明确的TEST_SAVE开关，验证目录与玩家正常档隔离。

## 已完成的本机检查

| 检查 | 实际结果与证据 |
| --- | --- |
| `./scripts/dev.sh test` | 1276项规则断言0失败，10项音频／字体／插画资产通过，两个目标交叉构建及包内checksum／manifest／许可／依赖校验通过；原始 [validation-current.log](evidence/validation-current.log) |
| 官方项目检查 | 固定skill提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76` 的 `check-project.py`，0 error／0 warning；[原始输出](evidence/official-check-current.log) |
| 最新wasm真实浏览器 | 13项全部通过、errors为空，包含普通页／严格CSP无同源隔离宿主、输入、保存恢复、未来／超大主档搭配有效备份及故障保护；[原始结果](../../../games/energy-island/packaging/platform-browser-results-current.json) |
| 显示与按钮标签 | 中英文各17情境，640×480、800×450、720×720交换AB共102图，逐图独立复核；[报告](ui-render-review.md)与[散列索引](evidence/ui-capture-index.json)。只证明这些合成状态下的显示 |
| 诊断包装帧边界 | 与SDK同步限制1～600000；0、-1、600001、700000实际调用均拒绝且已有包字节保留。长场`--no-screenshot`不导出截图，另场截图不混入性能样本 |

普通原生保存的10种读取／恢复故障、12类异步异常／慢写探针以及静态36合法状态几何的独立结果分别在 `reviews/p06-engineering.md`、`p06-async.md`、`p06-polish.md`；这些报告注明各自源码散列与验证边界，不声称当前真机性能通过。

## 长程与设备状态

当前主机30 FPS自动路线已结束，使用固定50ms模拟步长、音频启用、显式TEST_SAVE=1及独立保存目录。实际8425帧，启动425.141ms，P50／P95／P99均33.4ms，最大36.714ms，进程最大RSS194760KiB，绘制调用峰值181，最终静态19944三角形。它是Linux主机的同源长程工程结果，不是R36S预算标定。

最终generation78、replay_complete=true，六地点已发现、三处地方与中枢已修、四份记忆已读、两项营地升级和结尾事实齐全。真实current与最终State逐字节相同，previous保留generation77；三份文本长度与FNV校验通过。原始 [结果](evidence/host-30-results.json)、[完整日志](evidence/host-30-replay.log)、[最终状态](evidence/host-30-final.save)已归档，经 [诊断独立复核](../reviews/p06-diagnostics.md)。

本场没有请求截图，不把screenshot_ok默认值写成实际截图成功。路线会关闭面板并直接执行部分事务，能源请求保持全空；不能代表玩家菜单／供能选择或实体手感。

前一场主机进程以143结束，没有最终JSON或State导出，且未生成保存文件；原因未确认，不记为完整路线通过。新场独立运行并保留完整原始日志。

设备当前网络不可达，详见 [待恢复流程](device-30-pending.md)。新候选未上传、未安装、未开始30 FPS真机复测。实体屏幕／按键手感和扬声器／耳机听感也未确认；G06依赖的真机预算与生命周期检查仍待实际执行，不能用旧60 FPS样本或本机结果替代。
