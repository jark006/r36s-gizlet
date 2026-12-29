# P07 原始证据范围

| 文件 | 候选与适用范围 |
| --- | --- |
| `provenance.json`、`validation.log`、`rules.json`、`audio-assets.json` | 初8689／2a28／e6候选58项输入、1316／1847规则、15音源及两包；旧源可从7d537ec恢复，忽略的build保留初包／ELF／wasm／字体 |
| `ui/`、`ui-index.json`、`ui-*.log` | 初候选同Scene／capture／字体，中英16新情境三视口96图，32关键图归档；合成状态不代表玩家成果 |
| `web-*` | 初e6候选13功能／3控制／2音频／3切片场，两次键位适配失败与最终成功分开；诊断种子／透明身份明确，不代替听感 |
| `device-*` | 初8689／2a28候选8425完整路线、原种子修复／SIGTERM783ms与683帧菜单场、143观察器失败／恢复、清理／正式安装；10档／48证据独立核对，不移填新结果 |
| `particles-provenance.json`、`particles-validation.log` | 粒子面向镜头最终95c8／3689／bcc／9bed候选，生产源666f4a9；58项最终输入及新统一test／两包通过，Game/Main/音源不改 |
| `particles-ui/`、`particles-ui-index.json`、`particles-ui-*.log` | 最终工具a3c282、Sceneeb4922、同字体，中英24情境三视口144图／64归档；含flash.9／.5早晚四向，不声明同设施距离或24片每时每角全露 |
| `particles-web-*` | 最终bcc候选重新执行13／3／2／3检查，官方0/0及包内产物匹配；旧web与packaging报告未覆盖，源码不变；制作作者工程复测由独立报告另核 |
| `particles-device-*` | 最终95c8／3689候选8425路线、真实右轴yaw3.120后的修复／SIGTERM842ms图、3622帧同PID恢复菜单／FN／砾／正常退出、143与元数据NameError、清理／正式安装；10档／47证据，不与旧场混用 |
| `environment-*`、`environment-ui/` | 环境批c4eb05／c897／d6bc候选，本机1316／1847、模型与新增环境回归、15音源／字体、两包与官方a70f1e5的0/0；120图／56归档、Web13／3／3／2通过。设备部署前失联、environment请求not_sent，本批未上传安装启动；旧真机不批准新场景 |

初候选解释见 [首批报告](../validation-batch01.md)，粒子历史见 [粒子最终验收](../validation-particles.md)，最新入口见 [环境批](../environment.md)。所有包和可执行文件留在忽略的build／dist；证据不包含发布凭证，不表示G07、量产、第一版或公开发布已通过。

`.save`为临时验证ID的工程状态，库存／发现条件按种子说明使用；普通游戏档只记录基线哈希，未当作公开玩家成果。PNG是实际渲染输出或合成诊断，不代替实体屏幕／按键／人的听感。

本目录`.gitattributes`保留原始终端CRLF与捕获尾部空白／空行，不转换日志或快照字节，保证机器报告中的SHA-256／FNV可重算。

本轮新增`environment-device-*`保存同源c4eb05／c897的12已收齐场、32运行快照／7种子、8实际图、合并包装／SSH传输／首次失败、运行身份、清理与正式安装；`environment-device-live-calls.jsonl`为本轮调用，旧`environment-device-calls.jsonl`仍是离线未发送历史。完整范围见[设备报告](../device-environment.md)，实体体验及G07未批准。
