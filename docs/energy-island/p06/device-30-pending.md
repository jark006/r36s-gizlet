# 30 FPS真机验证待恢复

用户已确定正式目标为30 FPS。当前平台作者只负责设备可达性监测，没有向设备发出本轮上传／安装／启动操作；G06不得用旧60 FPS样本或主机/Web结果代替。

## 实际阻塞

WSL仍为192.168.43.227/24，到测试机192.168.43.201的路由正确，但邻居状态INCOMPLETE、ping无应答。Windows宿主只读检查同样Ping超时、TCP8022连接失败，已知MAC为00:92:c3:8a:12:e4；没有更改网络配置。一次已知MAC唤醒探测后仍未恢复，不能声称设备已唤醒。

RemoteOps短周期probe持续返回reachable=false、连接超时或Host unreachable，outcome=not_sent。首次上传／安装请求与SSH启动均未到达；回放未启动，也没有本轮原生同ELF测试结果。工具中旧agent_info缓存不代表在线，判据必须是当前应用层连接成功。

机器可读证据：[device-30-offline.json](evidence/device-30-offline.json)。此处记录可达性阻塞，不推断设备断电、休眠或网络配置的具体根因。

## 恢复后的复测流程

先前统一候选与no-screenshot回放wrapper曾完成本地同ELF核对，但主Agent随后确认save_enabled先判autoplay，显式TEST_SAVE仍不能覆盖长回放的保存；该候选已作废，仅保留历史准备记录。保存优先级现已修复，最新714d/dec1候选已经冻结，no-screenshot/TEST_SAVE1包装也已完成本地同ELF与变量核对，可以在设备恢复后按下述流程测试。本轮只因设备离线，尚未发出上传、安装或启动；不得上传作废旧候选，也不得把未启动的真机回放记成含后台保存验证通过。

在`games/energy-island/`执行并保存产物：

```sh
./scripts/dev.sh test
python3 scripts/package-device-test.py --replay --frames 20000 --audio --no-screenshot
```

只由主Agent安排统一构建，平台作者不得与同target构建并行。临时validation包只调整内部wrapper，版本不改；逐字节核对包内ELF与本轮已校验原生包一致，核对DEBUG、audio=1、AUTOPLAY=1、固定50ms模拟步长及帧上限。通过RemoteOps上传和正常`gizlet install`安装，再从Launcher启动：

```sh
gizlet install /tmp/energy-island-30-replay.gzl
gizlet start io.github.jark006.energy-island-validation
```

Launcher操作按已验证root SSH入口执行。回放期间每30–45秒只读记录/proc RSS/HWM、可用GPU频率／driver数据与日志进度；不得截屏打断来改善或污染性能样本。长回放使用`--no-screenshot`，关闭仅为验证启用的最后一帧截图导出；全部实际游戏帧和退出行为继续保留。直到确认进程结束、最终JSON中replay_complete=true、target_fps=30、fixed_delta_ms=50后，才接受同一场最终State和metrics。检查结尾、地方设施／中枢、两项营地升级与四份记录，保存完整帧分位数及长帧，不删选失败片段；显式退出时保存/导出完整状态仍保留，不以取消退出保存改善数据。截图在同ELF单独场次取得，不能把没有截图的长场`screenshot_ok`默认值写成实际截图成功。

随后从同一ELF生成audio=1、普通输入的短场validation wrapper，用结构化RemoteOps.exec参数发送真实LF事件串，完成采石、暂停菜单保存、FN失焦/恢复及正常退出。核对最终inventory、同代存档、focus事件和完整metrics。不得把旧不同帧数／输入的60 FPS场次与新场次混合比较。

临时应用与虚拟手柄结束后清理，系统输入keys/axes/hat归零；普通游戏UID20018不随实验改写。所有自动回放／虚拟输入均是工程证据，实体手感和听感不得标为已通过。完整30 FPS门槛与最终G06结论由主Agent根据实际新候选证据判定。已作废旧包SHA256为`2fd7f41370d471940b206ff943749cef0943d82dfd9dc44ca7ac821ae86ee606`、ELF为`5322f8ba787a44b4d6e6f4e538141f43ceab3a3142ab8dd8f1c0861678b39f27`，仅保留未执行的准备记录。最新候选本地核对见下一节，真机仍须实际证明测试包装长回放启用后台保存；应用公开`--replay`仍不得覆盖个人存档。

## 最新冻结候选（保存优先级修复后）

主Agent修复显式TEST_SAVE的优先级并完成新dev.sh test，当前应使用：

- 原生包SHA256：`714d12e5fbe57d8211ba2810d6fbbeb75e03e55b2d69673743c8a2bd4d82d57a`。
- 同ELF SHA256：`dec1d6b236074749cb2e8862e08190dffa7ca723f257c79ec131b8b2629e866c`。

平台作者已从该包生成no-screenshot/TEST_SAVE1包装，逐字节核对同ELF及DEBUGplay、audio1、AUTOPLAY1、固定50ms、20000帧上限、退出State导出变量；还没有实际上传／安装／启动，持久保存也没有真机证据。设备恢复后只上传此候选，必须通过私有存档与最终State核对实际保存，不能仅靠wrapper变量写成“含保存长回放通过”。

上节2fd7/5322身份保留为作废候选，不能与714d/dec1混用。

本轮最后一次应用层只读probe在2026-12-29 04:41:04 UTC完成，2秒连接超时，reachable=false、outcome=not_sent。按主Agent安排停止本轮持续重连；未向设备发出任何本轮修改，待连接恢复后从上述冻结候选继续。
