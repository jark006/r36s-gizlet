# P07 镜头候选真机进度与恢复

2026-12-30，P07-02.05／P07-03.05。生产源`8e3c77b`，冻结原生包已正常安装到独立临时ID，首个完整自动路线实际完成8425帧。但运行采样与文件收集未收齐，设备后续不可达，本批真机验收尚未通过；未沿用4257预算或填入旧场证据。

## 冻结身份与已执行步骤

| 对象 | SHA-256 |
| --- | --- |
| 原生包 | `801da5049d9e4b8978ab898c148e8826aac8ea260931a78832a5002d877bd599` |
| 包内ELF | `5d42b6bdf6e16af2008ec30f17716050e0adc4e4c06b04b139e280d8b7d4fc2d` |
| 临时包 | `d6a7694368cdd5822eedb6687077b48fcd29e3963d8cb7afcdce6cf6cfa1b756` |

[候选身份](evidence/camera-device-candidate.json)证明全部原payload逐字节相同，仅增加临时入口／manifest／CHECKSUMS与26份合法诊断种子。[种子生成器](../../../games/energy-island/tools/device-camera-seeds.cpp)从冻结Game源码重建并经restore_snapshot／valid_state核对，源码哈希见[生成记录](evidence/camera-device-seed-generation.json)。材料、前置和取景为诊断输入，不当作玩家成果；真正互动样本使用2.39米，避开2.40米浮点边界。

RemoteOps初次只读environment返回Host is unreachable／not_sent，随后root SSH只读确认target=aarch64/lite、swap_ab=false、Debian13/trixie、内核7.1.2-gizlet-r36s。冻结前再次读取正式两档，仍为`9b520d287a11dd42d266ee2348b43dcdd98d674848a002073e525e8d2a815f3d`与`73c2e3f6da93114f1eec08a2baa9b0b921de2c797d434a389e84c8182e088f14`，见[基线](evidence/camera-device-baseline.json)。最后断连后的正式档复核尚未执行。

首次512kbit/s上传本机命令退出143、无传输回执；后续安装前SHA不符，预检阻止安装，见[失败记录](evidence/camera-device-upload-first-failure.json)。第二次1024kbit/s上传实际exit0／79.95秒，[远端SHA](evidence/camera-device-bundle-remote-sha.json)匹配；之后只读预检曾超时，未调用install。重试只读预检成功后，正常gizlet install实际exit0，[临时ID](evidence/camera-device-bundle-install.json)为`io.github.jark006.energy-island-camera-validation`。

输入helper仅在build中派生替换旧临时ID字面量，原公共工具及生产包不改写，[原／派生SHA](evidence/camera-device-input-source.json)已记录。input与1800秒awake helper启动；gizlet start交给Launcher，最后只读确认应用PID591044／监督591033／UID20020，运行路径位于Gizlet v0.36.0的native临时挂载，见[启动只读记录](evidence/camera-device-start-readonly.json)。

## 首个完整运行的已取得结果

下列结果来自退出后实际读取的[原始尾部](evidence/camera-device-replay-first-observer-samples.json)。该次读取已无应用PID，不能当作运行中HWM、余量或ELF采样。首个sample更早发生在Launcher尚未创建log时，tail缺文件exit1，随后确认应用存活且没有重启或重装。

| 指标 | 实际日志结果 |
| --- | --- |
| 完整帧／生成代 | 8425／78，replay_complete=true |
| 启动 | 1906.593ms |
| P50／P95／P99 | 33.4／33.4／33.6ms |
| 最长帧 | 240.367ms，保留，未归因 |
| 报告maxRSS | 165048KiB；缺运行中独立HWM采样 |
| 峰值绘制／提交三角 | 124／95472 |
| camera查询总计／单帧峰值 | 26985／18 |
| 单帧查询节点／三角峰值 | 1770／959 |
| 单帧查询耗时峰值 | 3558.975µs；不能据此归因最长帧 |
| 反馈总计 | 修复6／先兆3／地方声18／结尾音0 |

首场实际camera_totals最终为`framed=true／blocked=true`，eye与target距离约1毫米。这是自动路线实际到达建筑内部后起点受阻的回退镜头，不表示完整路线镜头安全或全程人物／地标可见；人物进入建筑实体仍是单独的移动碰撞边界。

[实际cmp与SHA回执](evidence/camera-device-replay-first-save-check.json)为exit0，current与final同SHA`7cdceab3a905192bf320a951bbd173850035f2c3320237c84227d9333ed673cf`，previous为`1d2d1bec87889f4e127face8bb41829bbfc8122555a5e78912e54383355d86f7`。SFTP下载log随后Connection closed，改用SSH直接读取二进制并逐文件核SHA，但下一次save-check已No route。快照字节、FNV、实际Launcher finished0与同PID运行采样尚未收齐，不计入完成验收的成功场。

## 待恢复步骤与清理状态

[有限验证入口](../../../games/energy-island/scripts/device-camera.py)、[实际输入runner](evidence/camera-device-runner.py)、[10秒自动采样runner](evidence/camera-device-budget-runner.py)及[独立核算](evidence/camera-device-analyze.py)已准备。新自动观察器未成功运行，没有新场start记录；此前提前安排观察器的尝试未执行新场，不把它写为补采样成功。

恢复后先只读确认当前进程、Launcher记录、原档与临时文件；先保全首场current／previous／final／log，不能因收集失败直接重启或清档。随后按同一冻结包补一场从启动早期每10秒采样到退出的完整路线，再跑三组1800帧无截图负载、12个静镜头、3个连续转动、Pause／FN、真实普通继续与菜单退出。22场后续补验尚未启动；首replay已实际运行，但未收齐、不计成功。中枢A条／塔灯／HUD同图与设备画面也未验收。

在项目目录先运行`python3 -B scripts/device-camera.py collect --case replay --label replay-first`，收齐后再用`python3 -B scripts/device-camera.py observe`；测试凭据从调用环境提供。observe要求首场current=final、两代FNV与Launcher0，使用独立后台进程输出`camera-device-progress.json`和`build/device-camera/batch.log`；不会自动清理或正式安装。仍存活的helper先复用，不能直接重复启动helper或因SSH超时重装同包。

临时ID、input与awake以及/tmp本轮文件尚未清理；最后确认input PID590752、awake PID590959，awake最长1800秒自动释放，断连后是否已退出未知。正式候选没有替换到正式ID，旧正式4257安装保持最后已知状态，正式游戏未在本轮启动。清理与正式本地安装是独立动作，安装时点由主Agent统一安排；不要删除临时证据后才补收。

[初始输入状态](evidence/camera-device-input-before.json)实际为held_keys=0、全部可见轴为0。本轮未发送虚拟手柄按键／轴事件；这不代替断连后的最终零输入复核或helper退出确认。

本页不表示公开发布、实体按键／屏幕／听感、G07或完整第一版通过。所有失败与原始调用保留在[调用记录](evidence/camera-device-calls.jsonl)。

最后一轮有界只读复核：201的TCP22超时／8022NoRoute，SSH目标与原档入口实际exit255／3.06秒NoRoute，RemoteOps明确切回201后3秒probe仍不可达／not_sent，见[SSH复核](evidence/camera-device-final-readonly-summary.json)、[TCP复核](evidence/camera-device-readonly-latest.json)与[RemoteOps复核](evidence/camera-device-final-remote-probe.json)。未执行补场、清理或正式安装。
