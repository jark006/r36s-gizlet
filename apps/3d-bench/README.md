# 掌机 3D 性能测试

使用共享 C++23 + raylib 6 SDK，为 R36S / Gizlet OS 测量简单 3D 场景的合批性能，并对比逐物体绘制。当前版本 `0.2.0`，默认运行合批极限测试。本项目采用 MIT 许可，方块、球体、地面和配色均由代码生成，素材说明见 [ASSETS.md](ASSETS.md)。

在原生 640×480、固定 3 次 3D 绘制和 GPU 采样 480 MHz 下，当前场景的平均 60 FPS 边界位于 110,592–115,524 个提交三角形之间，平均 30 FPS 边界位于 265,404–270,324 之间。临界档位有偶发长帧，具体测量与限制见下方真机记录。

## 构建与运行

依赖、工具链和 SDK 链接方式见 [SDK 说明](../../sdk/README.md)。在本项目目录执行：

```sh
./scripts/dev.sh build       # 桌面可执行文件 build/host/3d-bench
./scripts/dev.sh run         # 桌面合批极限测试，需要显示环境
./scripts/dev.sh test        # 无窗口自测、aarch64 交叉编译、打包与校验
./scripts/dev.sh package     # dist/<id>-<version>-aarch64-unknown-linux-gnu-lite.gzl
```

快速桌面烟测：

```sh
GIZLET_SAVE_DIR=$PWD/build/smoke GIZLET_LANG=zh-CN ./scripts/dev.sh run --steps 1,2,4 --seconds 0.2 --warmup 0.1 --exit
```

`--compare` 运行原先的四档合批 / 逐物体对比，`--preview` 直接进入该模式的预览。其他参数：`--steps LIST` 指定最多 8 个合批密度，`--seconds N` 设置采样时长，`--warmup N` 设置预热时长，`--scale 0.25..1` 设置 3D 内部分辨率倍率，`--exit` 在保存结果后退出。支持 SDK 的 `GIZLET_SDK_WINDOW=WxH`、`GIZLET_SDK_FRAMES` 和 `GIZLET_SDK_SCREENSHOT`。

## 操作与结果

启动后自动测试并保留结果页。默认合批极限模式固定 4,096 个方块、64 个球体、地面、相机、方向光与雾，细分方块表面以增加几何负载；每帧始终为 3 次 3D 绘制调用。

| 按键 | 合批极限模式 | 对比模式 / 预览 |
| --- | --- | --- |
| A | 重新测试 | 重新测试 |
| B | 取消测量 | 取消测量或进入预览 |
| L1 / R1 | — | 预览时切换负载 |
| X | — | 预览时切换绘制模式 |
| 方向键 / 左摇杆 | — | 预览时调整相机 |
| Y | 保存结果页 | 保存预览截图 |
| FN | 系统菜单退出 | 系统菜单退出 |
| Start + Select | 直接退出，返回 Launcher | 直接退出，返回 Launcher |

输入由官方 `device-input` 解析，A/B 标签跟随配置。桌面默认 A 为 Enter / Space / K，B 为 Backspace / J，X 为 I，Y 为 U，L1/R1 为 Q/E，Start/Select 为 P/O。

结果均写入 `$GIZLET_SAVE_DIR`，不写只读包目录：

| 模式 | 原始数据 | 结果页 | 场景截图 |
| --- | --- | --- | --- |
| 合批极限 | `limit-results.json` | `limit-summary.png` | `limit-scene-N.png` |
| 四档对比 | `results.json` | `summary.png` | `scene-1.png` 至 `scene-8.png` |
| 手动预览 | — | — | `preview.png` |

合批默认密度为 `1,2,4,8,16,32`，对应约 7.4 万至 159.8 万个提交三角形。密度是方块面的三角形数倍率，球体与地面保持不变；非平方数密度由相邻细分等级均匀混合实现，报告实际取整后的提交量。每档释放上一档网格后重新加载。内存预算不足或前一档平均 FPS 低于 12 时停止增加，JSON 和结果页说明原因；结束后显示低负载背景。

Launcher 启动时读取私有数据目录的 `limit-steps.txt`（逗号或空白分隔的密度列表）和 `limit-scale.txt`（`0.25..1`）；CLI 参数可覆盖它们。删除这两个文件恢复默认。重复密度可用于复测。JSON 的 `stop_reason` 区分 `running`（部分结果）、`completed`、`memory_budget`、`fps_below_12`、`cancelled` 和 `interrupted`。

## 测量口径与验证

使用单调时钟测量完整帧，包含输入、HUD、GPU 提交和呈现等待，不调用 `glFinish`，不截断超过 250ms 的帧。每档预热 2 秒、采样至少 5 秒。字体与网格提前准备；截图、汇总、写盘和温度 / 频率读取在采样帧之外完成。平均 FPS 为总帧数除以总耗时，1% low 为最慢的向上取整 1% 帧的平均耗时倒数，P95 使用最近秩百分位。

软件限帧与请求的 VSync 均关闭，DRM/EGL 仍可能按面板刷新率等待。三角形数为提交量，包含地面，不等于可见三角形。使用 SDK 非索引网格、轻量方向光与雾，无视锥剔除、实例化、动态阴影或后处理。测试期间申请 Gizlet 电源租约，完成或取消后释放；不修改系统调频策略。温度、GPU/CPU 频率和可用内存缺失时记为 `-1`。

`dev.sh test` 检查场景数量、两种绘制模式的几何一致性、球体与细分面的非退化三角形和朝向、密度参数、完整帧统计与预热边界，并验证 aarch64 ELF、依赖、可执行权限和 CHECKSUMS。`verify.py` 默认只校验当前 TOML 版本的全部声明包，旧版本包可保留用于回退。桌面已检查 640×480、1024×768 和 720×720 的实际渲染；桌面 FPS 仅用于烟测。

## 真机记录：合批极限（0.2.0）

设备为 `192.168.43.201` 的 R36S，Gizlet OS v0.36.0，Runtime 1 / raylib 6，GPU `Mali-G31 MC1 (Panfrost)`，原生 640×480，电量 100%。通过 `gizlet install` 安装、`gizlet start` 经 Launcher 启动，应用以 UID 20017 运行。官方开发参考固定为 `gizlet/skill` 提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`。

[粗测原始数据](validation/limit-coarse.json)：

| 提交三角形 | 平均 FPS | 1% low | P95 ms |
| --- | ---: | ---: | ---: |
| 73,728 | 60.0 | 59.3 | 16.8 |
| 122,868 | 55.3 | 29.6 | 33.4 |
| 221,184 | 35.1 | 28.6 | 33.5 |
| 417,804 | 21.0 | 19.9 | 50.2 |
| 811,008 | 12.6 | 6.1 | 142.8 |

1,597,500 档位在内存预算检查处停止，未测得 FPS。811,008 档位可用内存下降且帧耗时波动较大，该点不代表纯几何处理吞吐。

[第一次细测](validation/limit-fine1.json)与[第二次细测](validation/limit-fine2.json)中，重复点的平均 FPS 变化不超过约 0.4%。第二次结果：

| 提交三角形 | 平均 FPS | 1% low | P95 ms |
| --- | ---: | ---: | ---: |
| 98,316 | 60.0 | 47.8 | 16.9 |
| 110,592 | 60.0 | 47.7 | 17.0 |
| 115,524 | 57.9 | 29.9 | 17.7 |
| 120,420 | 55.9 | 29.7 | 33.3 |
| 245,784 | 32.2 | 29.4 | 33.5 |
| 258,024 | 30.8 | 29.7 | 33.5 |
| 265,404 | 30.0 | 20.0 | 33.5 |
| 270,324 | 29.6 | 20.0 | 33.5 |

110,592 附近有偶发长帧；265,404 已出现约 50ms 的帧，1% low 约 20 FPS。98,316 与 258,024 可作为留有余量的对应负载参考；其他材质和玩法须另行验证。GPU 开始与结束采样均为 480 MHz，温度采样最高约 65.8°C，未确认发生热降频。

[320×240 对照](validation/limit-half.json)保持相同几何与着色器：221,184 三角形由 35.2 提升到 42.9 FPS（约 +22.0%），319,464 由 26.0 提升到 34.3 FPS（约 +31.8%）。降低像素数量仍有明显收益，当前场景同时受到几何处理、栅格化或片段处理的影响。

[性能曲线](validation/limit-curve.png)、[粗测结果页](validation/limit-coarse.png)和[最终结果页](validation/limit-final.png)已目视核对。掌机保留应用、原生分辨率与 8 个临界档位配置，A 可重测；临时上传包与虚拟手柄程序已清理。

真机测试包版本为 `0.2.0`，SHA-256：`d3cc234cc2ea55b6b24d61037edf12651387ecdbcc2b4f4cbb6ae4682b718ba9`。

## 真机记录：四档对比（0.1.0）

两种模式使用相同几何、相机和画质，球体与地面始终合批，逐物体模式只改变方块提交方式。

| 档位 | 方块 / 球体 | 提交三角形 | 合批 / 逐物体调用数 | 合批 FPS | 逐物体 FPS（两轮） |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 64 / 8 | 5,632 | 3 / 66 | 60.0 | 60.0 |
| 2 | 256 / 16 | 10,752 | 3 / 258 | 60.0 | 60.0 |
| 3 | 1,024 / 32 | 25,600 | 3 / 1,026 | 60.0 | 43.7–44.3 |
| 4 | 4,096 / 64 | 73,728 | 3 / 4,098 | 60.0 | 10.6–10.7 |

原始数据：[第一轮](validation/r36s-run1.json)、[第二轮](validation/r36s-run2.json)。[场景](validation/r36s-scene.png)、[结果页](validation/r36s-summary.png)与[预览截图](validation/r36s-preview.png)已核对。通过 `/dev/uinput` 虚拟手柄走真实 evdev 路径验证预览、负载 / 模式切换、相机调整、截图、重测、取消，以及 Start+Select 退出后 Launcher 恢复；尚未由人手逐项确认物理按键。

## 重绘曲线与发布状态

`tools/plot_limit.py` 使用已有真机 JSON 重绘 PNG / SVG。它是可选文档工具，需要 matplotlib 与中文字体，不参与应用构建或打包。需要隔离依赖时：

```sh
uv venv .venv
uv pip install --python .venv/bin/python matplotlib
.venv/bin/python tools/plot_limit.py
```

默认字体为 `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc`，可用 `--font PATH` 指定现有中文字体。

本项目仅本地安装测试，未发布 Store，没有发布 tag、dev 构建号、stable 版本或审核记录。官方项目检查的商店素材与发布路线尚未准备；本地测试和包校验已通过。暂不提供 Web 包：本测试针对 Gizlet OS 的 Mali/Panfrost、DRM/EGL 呈现和 evdev 输入，浏览器结果不能代表该设备路径。
