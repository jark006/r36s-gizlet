# Gizlet SDK 示例（应用模板）

一个可运行、可打包的小型 3D 示例游戏，用来演示 [`sdk/`](../../sdk/README.md) 的全部基础能力，也可作为新应用或游戏的起点：

- 标题 / 暂停 / 结算菜单（`GameMenu`）与操作说明弹窗
- 官方输入映射（方向键/摇杆移动，Start 暂停，Start+Select/guide 退出，A/B 标签跟随 `GIZLET_SWAP_AB`）
- 640×480 逻辑画布自动缩放，Gizlet Sans 中英文与粗体、Phosphor 图标表读取
- 离屏 `RenderTarget` + 3D 方块、平面方向光、雾、粒子流式三角形与 2D HUD 合成
- 合成音效（收集/胜利/超时）、流式背景音乐 `assets/music.wav`
- `GIZLET_SAVE_DIR` 下的原子高分存档
- 主机编译/打包脚本与 `.gzl` 校验

操作：方向键或左摇杆移动，收集 5 个黄色方块，限时 60 秒；Start 暂停，A 确认，B 返回。

## 命令

```sh
cd apps/sdk-demo
./scripts/dev.sh build        # 编译桌面版本 build/host/sdk-demo
./scripts/dev.sh run          # 编译并运行桌面版本
./scripts/dev.sh test         # 自测、交叉编译、打包并校验 .gzl
./scripts/dev.sh package      # 仅生成 aarch64-unknown-linux-gnu / lite 的 dist/*.gzl
```

需要先准备主机工具链与 SDK 依赖（见 [sdk/README.md](../../sdk/README.md)）。默认在相对路径 `../../sdk` 查找 SDK，可用 `GIZLET_SDK_DIR` 覆盖。

桌面运行常用环境变量：

```sh
GIZLET_SDK_FRAMES=3 GIZLET_SDK_FIXED_DELTA_MS=16 \
GIZLET_SDK_DEBUG_STATE=play GIZLET_SDK_AUDIO=0 \
GIZLET_SDK_SCREENSHOT=$PWD/build/play.png ./build/host/sdk-demo
```

`GIZLET_SDK_DEBUG_STATE` 支持 `title|help|play|pause|over`；`GIZLET_SDK_AUTOPLAY=1` 自动完成一局演示；`GIZLET_SDK_FPS=1` 显示 FPS。

## 作为新项目模板

1. 复制整个 `apps/sdk-demo/` 到 `apps/<name>/`（或根目录下其他两层的项目目录），改 `gizlet.toml` 的 `id`、`name`、`names`、`descriptions` 与入口名。
2. 按需重命名 `scripts/build.sh`、`scripts/pack.py`、`scripts/verify.py` 中的二进制名 `sdk-demo`，替换 `src/` 与 `assets/`，保留 `scripts/dev.sh` 的命令约定。
3. 更新 `README.md`、`AGENTS.md` 与 `LICENSE`，加入自己的美术/音频素材及许可证；上架 Store 前补充 `store/` 图标、封面、截图、about 与控制说明，并运行官方 skill 的 `check-project.py`。
4. 运行 `./scripts/dev.sh test`，再在真机用 `gizlet install dist/*.gzl` 验证物理按键、屏幕可读性、声音、存档与退出。

## 真机验证记录

在 192.168.43.201（Gizlet OS v0.21.1，Runtime 1 `r1-e755729b`，640×480，aarch64）上通过 root SSH 完成：

- `gizlet install dist/*.gzl` 安装成功，应用以独立非 root 用户运行。
- `gizlet start io.github.jark006.gizlet-sdk-demo` 通过 Launcher 切屏启动成功，退出后 Launcher 自动恢复；DRM/OpenGL ES 3.0 初始化成功，3D 着色器在设备上编译并渲染。
- 通过 `/dev/uinput` 创建虚拟手柄并走真实 evdev 路径：A 开始游戏、D-pad 移动收集目标、Start 暂停、Start+Select 退出均生效；`GIZLET_SAVE_DIR` 下生成 12 字节高分存档（签名 `SDKD`、版本 1、分数 1）。
- 通过临时探针包在设备上自动截图，确认 Gizlet Sans 中英文、HUD、3D 光照立方体与 2D/3D 合成画面正常。
- 音频设备（miniaudio | ALSA）初始化成功且背景音乐加载无报错；受远程环境限制未进行实际听感确认。
