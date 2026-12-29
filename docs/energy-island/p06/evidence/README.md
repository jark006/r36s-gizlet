# P06 原始证据范围

| 文件 | 实际输入与适用范围 |
| --- | --- |
| `positive-input.*`、`fn-input-final.*`、`root-poll.jsonl`、`uid-poll.jsonl`、`input-diagnostics.md` | 旧60 FPS预制作ELF `6d0a61b5…` 的Launcher／内核虚拟输入、保存及FN检查。完整身份在报告中；实体按键／听感未测 |
| `fsync-*` | 同一旧ELF的同步保存启停单变量对照，保留所有长帧与两个样本各自的实际帧数；不作为当前30 FPS预算 |
| `workshop-cn-640.png`、`energy-en-square.png` | 早期面板画面，保留历史输入；当前诊断图使用下列ui目录 |
| `ui-640-480/`、`ui-800-450/`、`ui-720-720-swap/`、`ui-capture-index.json` | 同一Scene／Game／字体的合成状态实际渲染；102张逐图审查、42张关键原图归档，范围与输入散列见索引和上层报告 |
| `host-30-*` | 新 `dddbdb51…` 主机ELF，30 FPS、固定50ms模拟、音频与真实保存启用的8425帧自动路线；current／final同代一致，previous保留上一代。部分事务直接执行，能源请求为空；是Linux工程验证 |
| `validation-current.log`、`official-check-current.log`、`candidate-provenance.json` | 当前0.1.0双目标构建／校验和官方固定skill检查；保存源码、资源、wasm、ELF及包的完整身份 |
| `device-30-offline.json` | 当前 `714d12e5…`／`dec1d6b2…` 原生候选的设备可达性失败；未上传／安装／启动，恢复后按上层待测流程验证 |
| `device-30-replay-*`、`device-30-input-*`、`device-30-sigterm-*`、`device-30-report.json`、`device-30-samples.json`、`device-30-cleanup.json`、`device-30-launcher-session.log` | 设备恢复后实际运行的 `714d12e5…`／`dec1d6b2…` 历史基线：完整30 FPS自动路线、普通输入与系统FN、终止保存及清理。新Bob模型／反向镜头／菜单退出须用新候选复验；旧退出组合场次只保留历史 |
| `bob-provenance.json`、`bob-validation*.log`、`bob-official-check.log` | 新93fce／71a3／e8ba候选81项源／资产／产物身份，1293规则与模型回归／两包／官方检查；最终统一入口产物哈希不变 |
| `bob-model-results.json`、`bob-web*`、`bob-controls*`、`bob-audio*` | 新同源模型CPU、13项Web功能、三场标准Gamepad／菜单退出与两场隔离音频。分别记录mock、标准手柄模拟与真实音频信号的边界，不代替实体体验 |
| `bob-ui/`、`bob-ui-index.json`、`bob-ui-*.log` | 同一capture／Scene在三视口、中英32情境共192图，归档22关键原图；合成状态用于显示检查，保留苗圃前景树遮挡品质风险 |
| `bob-host-*` | 新098e主机ELF10915帧完整自动保存路线，current=final78、previous77且FNV有效；共用显示、直接事务／关闭面板，无截图，不代替掌机或玩家菜单；incomplete143失败独立保留 |
| `bob-device-*` | 新候选两次只读不可达、未上传／安装／启动；本机验证包装与ELF一致，不能填写新真机性能或生命周期结果 |

当前阶段与原始证据解释在 [候选验证记录](../validation-current.md)。所有包留在忽略的build／dist目录；本目录没有发布凭证或可执行交付包。

最新工作入口为 [Bob候选本机验收](../validation-bob.md)，旧身份与新身份按上述范围分别使用。

原始终端日志保留捕获时的换行字节；本目录的 `.gitattributes` 禁止转换日志换行，并允许CRLF的行尾CR，避免改变已记录的SHA-256。
