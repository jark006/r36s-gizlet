# P06 原生异步保存独立审查

审查者：`review` Agent；日期：2026-12-29。输入main SHA-256：`4a62cea58d3cad10df6b76bb75adc0024899571f1ca1d4d047b603a4f62213d4`，见 [main.cpp](../../../games/energy-island/src/main.cpp)。未参与实现，未改src/，未重建同目标SDK或共享应用binary。

## 结论

当前原生异步保存复核通过。普通帧只提交一个完整CPU副本到后台，不等待IO；完成只由主线程消费，旧代成功不能清掉新代保存请求。显式保存/返回标题/退出与新档确认等待旧任务后串行处理最新快照。保存、任务创建和future异常转为保留内存的重试路径，未来/坏档保护继续成立。

本结论是线程边界、故障处理与独立慢写探针结果，不是30FPS真机性能、任意慢盘三秒退出、Web新候选或G06通过。新30FPS候选须使用同版本实际设备结果，不能沿用此前60FPS或同步保存数据。

## 所有权与时序检查

后台捕获Game值副本，State/节点/文本为独立所有权，不引用LiveState、输入或GPU。worker只调用Saves并返回完成值；LiveGame、GPU和完成notice仍在主线程。Saves.last_只在单worker或等待完成后的主线程修改；enabled/protected在普通worker期间没有写者，新档clear先等待。future最后声明，析构首先等待，然后才释放其引用的Saves/LiveGame，未发现引用悬空路径。

每帧complete_save(false)以零超时查询，ready后get一次；未ready直接返回。pending有效时不再创建第二writer，也不推进该次尝试计时。普通启动成功清除旧请求，期间新事务自行置请求；旧完成发现generation不同再次保持请求。显式/退出先complete_save(true)，然后同步保存最新LiveGame，避免旧任务在新快照之后倒序发布。

确认新档时Game先成为完整新状态，完成旧任务不会覆盖它；等待后清Saves.last_/protected，再保存新状态。Web编译不包含std::async/future路径，仍通过官方storage同步提交文本且不虚构落盘ack；平台已经独立验收，本轮不重复审其浏览器结果。

## 发现与修正

最初Game副本/async创建、worker编码/分配及future.get异常未捕获，可使进程直接退出。已向主Agent提出，作者在Saves.save、副本/async启动和future.get处捕获异常，保留完整LiveState并给出重试提示。独立注入线程创建system_error、保存runtime_error和future异常验证修正，不声称持续内存耗尽时一定能够分配提示文字。

同步等待旧IO仍可能在极慢/阻塞设备上超过系统退出窗口。正常退出时等待完整旧任务再保存最新快照；Gizlet约三秒后可能强停，原子发布应保持原完整档。本报告没有承诺任意IO下进程自行三秒内退出，普通真机/终止路径由同候选实测。

## 独立慢写与故障探针

临时Harness提取当前实际Saves、async启动与complete_save代码，仅在实际write入口插入可控120ms延迟/异常，并把async启动封装为可注入system_error。Game/content与SDK save/env实际代码不改；不链接图形、不打开窗口。C++23、`-O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -pthread`编译运行，启用ASan泄漏检查及ASan/UBSan遇错终止。

| 情境 | 实际结果 |
| --- | --- |
| 120ms慢写启动 | 启动和IO开始观察小于70ms，普通调用没有等待写完 |
| 非阻塞完成查询 | 慢写未完时查询小于50ms，future仍有效，LiveState不变 |
| 单任务/单writer | pending时拒绝再启动，监测最大同时IO writer为1 |
| 保存期间新事务 | 先保存旧代，期间成功制造产生新代；旧完成不清新请求，LiveState完整保留 |
| 显式flush最新状态 | 等旧任务后保存新代，current为最新完整快照，previous为原完整快照 |
| worker写入异常 | 保存返回失败、当前原字节保留、LiveState不变并请求重试；去除故障后正常保存 |
| future.get异常 | 转为失败notice/请求，不传播到主循环，不修改LiveState |
| async启动资源失败 | system_error被捕获，无有效future，LiveState/保存请求保留；移除故障后可重新启动 |
| 未来保护档 | 后台保存拒绝且原字节保留；显式新档确认后才解除 |
| 慢写期间确认新档 | 确认等待超过70ms，旧任务完成后clear；新State保持不变，最终current为完整新档 |
| 析构时仍pending | future先等待慢写，IO结束后才销毁Harness，文件完整且无活动writer残留 |
| 同代完成 | 不额外请求新保存，has_save置真，静默成功保留原操作notice |

全部探针通过，未出现ASan/UBSan诊断或泄漏失败。延迟阈值仅为本机本次可控测试结果，未运行TSan；数据race结论来自实际所有权/屏障/单writer审查与并发时序探针，不声称穷举全部线程调度。

## 后续门槛

原生主机/真机必须以30FPS同候选检查完整帧、普通后台IO、显式保存/退出、存档恢复、长期内存及真实Launcher生命周期。此前 [同步入口](p06-engineering.md) 与 [小范围打磨](p06-polish.md) 的原子文件/保护规则仍可作不受影响的证据；异步时序与新候选性能以本报告及实际重验为准，不能直接沿用旧帧数据。
