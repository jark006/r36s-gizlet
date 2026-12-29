# P07 环境候选真机独立复核

由未操作设备、未修改生产实现的Agent对原始日志、包／运行／安装身份、状态与8张640×480图进行独立核对。结论为环境候选同源工程真机验收通过，G07完整品质、实体体验与玩家闭环未通过。

| 范围 | 独立核对 |
| --- | --- |
| 候选／长场 | 原包c4eb05、合集7da43d的原始payload相同；实际PID537677／UID20019／ELFc897、只读SquashFS／NoNewPrivs1。8425帧、P95/P99=33.4/33.5ms、max136.055ms、124调用／95472三角，日志与指标一致，Launcher0 |
| 保存／音频 | 32份运行快照长度与FNV通过，12已收齐场各current=final。长场gen78／previous77，四记录／两升级／三地方及中枢／结尾齐全；反馈6／3／18／0，地方声最小2.549秒，音频初始化成功，未测人的听感 |
| 内存 | 两运行采样HWM峰160060KiB／MemAvailable最小624848KiB；退出后615256排除，不写长期无泄漏 |
| 苗圃／普通继续 | 面板3.2秒无反馈，返回后仅1；实际100→96/98/100/99/99，Sun修复／export0，FN差.033，Companion13，SIGTERM728ms。普通Saves.load继续无修复重播，previous等于上一final，水纹保留 |
| 中枢／普通继续 | 三地方前置为诊断输入，中枢真实菜单只扣100/94/100/98/97，Ending事件／事实1，保存退出0。普通继续previous等于原Core-final，无修复／Ending重播，缓冲环及金色塔灯可辨 |
| 供能负载 | combined／coast／wind各1800帧、30FPS、音频true、Launcher0；P99=33.5／33.5／33.6，max37.951／42.934／59.351ms。四请求争三供能成立，84活动三角由combined实际距离与冻结Scene推导；总73544／87调用为设备结果，未测GPU单层计数 |
| 显示 | 八图全查：双面箭头／蓝绳清楚，未修渠无水，修后／停供／普通继续水纹保留；Core普通继续金灯可辨。前景树、默认HUD／镜头仍可能遮挡，不批准全部视觉品质 |
| 清理／正式安装 | input、awake新旧三个helper退出0，event4前后held0／八轴0，QA设备／socket／ready消失；临时ID／SAVE删除。原包远端c4、正常正式install、挂载ELFc897成立，普通两档1869不变，正式ID未启动 |

初次上传deadline/unknown、mode文件600导致Launcher1及收集脚本误要求首档previous均单列；“12已收齐场”不等于全部尝试均成功。AUTOPLAY长场不代替FN／全部boost／玩家菜单，未请求截图的默认true不作截图证据。系统／保存／截图短场的长帧不混入纯性能场。工程诊断库存与前置不算玩家取得。

完整身份、原始文件及方法见[设备报告](../p07/device-environment.md)与[机器报告](../p07/evidence/environment-device-report.json)。
