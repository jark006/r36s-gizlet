# 废铁磁暴 · Scrap Storm

Gizlet OS 俯视角动作游戏，由旧工作区 `r36s-workspace/games/scrap-storm` 移植而来，复用本工作区 [`sdk/`](../../sdk/README.md)（raylib 6、官方 `device-input`、Gizlet Sans、菜单、音频、存档与主循环）。

本作是 C++23 + raylib 6 + Gizlet `device-input` 原生游戏，当前不提供 `wasm32-unknown-emscripten` 浏览器包，仅分发 Gizlet OS 的 `aarch64-unknown-linux-gnu` / `lite` 包。

在废车场里驾驶磁铁小车，靠旋转的废铁刀片拆解来袭的机器人。战场长宽各扩为两倍，镜头以原有比例跟随磁车，贴近围栏时停在边界。

每局第一轮的刀片随机顺时针或逆时针旋转。每轮到 3 分 30 秒时，「废场督公」入场。击败督公后进入下一轮，刀片反向旋转，分数、废铁和改装保留，各部件恢复最多 2 点。新一轮敌人的外形和编队会变化，耐久、装甲和攻击伤害都会提高。

| 操作 | 掌机 | 键盘 |
| --- | --- | --- |
| 移动、选择菜单 | 左摇杆或十字键 | WASD 或方向键 |
| 释放磁暴、确认 | A | Z 或 Space |
| 返回 | B | X 或 Backspace |
| 暂停、继续 | Start | Enter |
| 退出 | Start + Select 或 Start + guide | Esc |

按键遵循 Gizlet 官方输入映射与 `GIZLET_SWAP_AB`。

靠近敌机留下的废铁即可吸取。武器耐久就是当前刀片数量，界面上每格对应一片。开局有一片，累计废铁逐片解锁，最多八片，后四片组成外圈。按 A 释放磁暴，对附近敌人造成伤害和击退，同时清除范围内的弹丸。吸取废铁也会缩短剩余充能时间。

受击从仍可承伤的部件中随机选一项。机体受损会减速，装备受损会缩小吸取范围并延长磁暴充能。武器每次受损少一片刀片并削弱磁暴，剩余刀片保持当前转速和单片伤害。装备耗尽时须贴近废铁拾取。机体或武器剩 1 点时，先由其他可承伤部件承受伤害。两者都剩 1 点，且可承伤的装备和临时补给都耗尽、防护罩已结束时，下一击会扣掉最后 1 点机体并结束游戏。

武器耐久最低为 1 点，最后一片刀仍会自动攻击。武器受损至只剩一片时，磁暴停用，补回刀片后恢复。应急维修和轮次结算最多补回两片，上限取决于已解锁的刀片数。

战场随机落下限时补给，靠近即可使用。电弧炮自动攻击近处敌人 12 秒，防护罩挡伤 7 秒，僚机沿刀片的反方向绕车并射击 18 秒。扩轨器让所有刀片的旋转半径扩大到原来的 150%、转速减半，持续 10 秒。常规武器剩 1 点或装备耗尽后，正在生效的电弧炮或僚机仍能分担对应部件的伤害。

升级时战斗暂停，从随机出现的零件中选一件。刀口和转子提高绕车武器的输出，线圈和电容强化拾取与磁暴，履带和底盘提供移速与耐久。部件受损时有机会选到应急维修。冲撞机在冲锋前会标出方向，炮台机会提前瞄准。督公轮流向前方和四周开火，耐久减半后加快攻击。

最高分保存在 `$GIZLET_SAVE_DIR/scrap-storm.sav`（12 字节高分记录，签名 `SCRP`）。标题与暂停菜单的「设置」可分别调节背景音乐与常规音效音量（0–100%，10% 一档，支持方向键或左摇杆切换与调节），保存于 `$GIZLET_SAVE_DIR/scrap-storm.cfg`。标题菜单的「关于」页展示游戏简介与仓库地址 `https://github.com/jark006/r36s-gizlet`。固定帧、自动游玩和调试场景沿用 SDK 的存档隔离。

游戏播放原创循环背景音乐；督公入场后切换到循环的督公音乐，击败督公进入下一轮时回到背景音乐。磁暴、击毁、拾取、改装、补给、护盾、受伤、通关、结算、突进车冲刺以及炮台、督公扇形弹幕、督公环形弹幕均有独立音效，督公两种弹幕的颜色与音效各不相同。

## 命令

```sh
cd games/scrap-storm
./scripts/dev.sh build        # 编译桌面版本 build/host/scrap-storm
./scripts/dev.sh run          # 编译并运行桌面版本
./scripts/dev.sh test         # 自测、交叉编译、打包并校验 .gzl
./scripts/dev.sh package      # 仅生成 aarch64-unknown-linux-gnu / lite 的 dist/*.gzl
./scripts/dev.sh run --self-test
./store/capture_screenshots.sh # 重拍商店截图 store/screenshots/*.png（1024×768）
python3 store/gen_cover.py     # 重新生成 1920×1080 商店封面（需要 Pillow）
```

需要先准备主机工具链与 SDK 依赖（见 [sdk/README.md](../../sdk/README.md)）。默认在相对路径 `../../sdk` 查找 SDK，可用 `GIZLET_SDK_DIR` 覆盖。

桌面运行常用环境变量：

```sh
GIZLET_SDK_FRAMES=8 GIZLET_SDK_DEBUG_STATE=boss GIZLET_SDK_AUDIO=0 \
GIZLET_SDK_SCREENSHOT=$PWD/build/boss.png ./build/host/scrap-storm
```

调试场景支持 `title`、`help`、`settings`、`about`、`play`、`pause`、`upgrade`、`boss`、`over`、`round`、`supply`、`edge`、`last-blade` 和 `wide-orbit`。`GIZLET_SDK_AUTOPLAY=1` 自动游玩，`GIZLET_SDK_FRAMES=N` 固定帧数退出，`GIZLET_SDK_FIXED_DELTA_MS=N` 固定步长，`GIZLET_SDK_AUDIO=0` 关闭音频，`GIZLET_SDK_SCREENSHOT=path.png` 保存最后一帧截图，`GIZLET_SDK_WINDOW=WxH` 设置桌面窗口尺寸，`GIZLET_SCRAP_STORM_MUSIC=path` 与 `GIZLET_SCRAP_STORM_BOSS_MUSIC=path` 分别覆盖背景音乐和督公音乐路径。不指定场景时，自动游玩与调试输出沿用原版汇总行并追加 `boss_music` 加载状态。

程序自测涵盖连续击败两次督公、相机边界、补给、保底刀片、扩轨器和致命伤害判定。

战场、磁车、机器人和特效均由游戏代码绘制。循环背景音乐、督公音乐与全部音效都是项目合成的原创素材（`assets/music.wav`、`assets/boss.wav`、`assets/sfx_*.wav`），运行时可独立调节音乐与音效音量。重新生成全部音频可运行 `python3 tools/gen_assets.py`；512×512 全出血图标位于 `store/icon.png`（由 `python3 store/gen_icon.py` 生成，并打入 `.gzl` 与 manifest）。商店页另配 `store/cover.png`（1920×1080）、5 张 1024×768 实机截图、双语 `about` 与 `controls`；素材来源与许可见 `ASSETS.md`，重新生成方式见 `store/README.md`。

## 发布

本项目采用本机 hosted 路线发布到 Gizlet Store：

- `gizlet.toml`：`hosted = "gizlet.io/jark006/scrap-storm"`
- 分享与安装页：<https://gizlet.io/jark006/scrap-storm>
- 更新流程：`./scripts/dev.sh package` 后用官方 `gizlet-publish.py upload` 上传，确认构建就绪后用 `stable --tag TAG` 切换正式通道；当前指针以 `status` 为准。

## 与旧版 R36S 的差异

- 输入、菜单、字体、音频、存档与主循环改用本工作区 `sdk/`；不再使用 SDL2/GLES 与 `r36s-workspace/runtime`。
- 渲染改为 raylib 6 即时 2D 绘制，固定 640×480 逻辑画布自动缩放，适配 R36S（640×480）与 R36MAX2（1024×768）。
- 运行与调试环境变量由 `R36S_*` 改为 `GIZLET_SDK_*`，存档位置由 `$R36S_SAVE_DIR` 改为 `$GIZLET_SAVE_DIR`。
- 游戏内界面文案保持原版简体中文；系统菜单（暂停、结算、弹窗）由 SDK 按 `GIZLET_LANG` 显示中/英文。

## 验收记录

- 主机：`./scripts/dev.sh test` 通过（`--self-test` 全部用例、aarch64 交叉编译、`.gzl` 打包与 manifest/ELF/CHECKSUMS 校验）；桌面生成全部 14 个调试场景截图，另验证 1024×768 窗口缩放与自动游玩输出（`audio=1 music=1`）。标题页选项、开局/敌群提示横幅、补给计时徽章与磁车改装选项卡片统一使用 `scene.cpp` 中的 `box_text_y` / `text_*_in_box` / `stacked_text_in_box`（基于 `Gfx::text_bounds` 字形墨迹）在矩形内垂直居中。
- 主机（0.1.3 音频与设置）：`sdk/scripts/test.sh` 与 `./scripts/dev.sh test` 通过（含设置面板、音量调节/解析、关于页、突进车冲刺、炮台与督公两种弹幕事件自测）；桌面 640×480 生成全部 14 个调试场景截图（含 `settings`、`about`）确认标题五项、设置滑块、关于页与仓库地址、暂停六项及督公弹幕配色；音频开启运行输出 `audio=1 music=1 boss_music=1` 且无素材加载报错。
- 主机（Store 上架素材）：`store/icon.png` 512×512、`store/cover.png` 1920×1080、`store/screenshots/` 5 张 1024×768 实机截图均已按实际显示尺寸检查；`./scripts/dev.sh test` 通过，打包后官方 `check-project.py` 仅剩发布路线与两条非阻断提示（未提供 web 包、无 PR 打包工作流），商店页字段、素材、双语说明与按键说明均通过检查。
- 发布（2026-12-18）：通过本机 hosted 路线创建 `gizlet.io/jark006/scrap-storm`；构建 `#1`（`v0.1.3-dev.1`）上传并通过商店校验，已切为 stable；stable `/install` 返回 `aarch64-unknown-linux-gnu` / `lite` 包与空 `runtimes[]`，封面、图标与 5 张截图资源均为 HTTP 200。商店审核已通过，并已在掌机上通过商店下载、安装和运行。
- 发布（2026-12-29，0.2.0）：`gizlet/skill` 提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`；`check-project.py` 0 error（仅无 Web 包的既有提示）；构建 `#2`（`v0.2.0-dev.2`）上传 ready 后切为 stable（previous stable `v0.1.3-dev.1`）；可见性 `listed`（待编辑精选）；dev 与 stable 的 `/install?split=2` 均返回 `v0.2.0-dev.2` 的 `aarch64-unknown-linux-gnu` / `lite` 包，分享页与 API 均 HTTP 200。本次商店审核与掌机商店下载安装运行待确认。
- 真机（192.168.43.201，Gizlet OS v0.21.1，Runtime 1，aarch64）：通过 root SSH 用 `gizlet install` 安装 0.1.1（manifest 含 `"icon": "icon.png"`，Launcher 成功加载图标）；`gizlet start io.github.jark006.scrap-storm` 交屏运行后由 Launcher 恢复。通过临时探针包在真实 DRM/OpenGL ES 环境生成标题、战斗、暂停、改装、督公、结算、说明、补给、扩轨等 640×480 截图，确认中文渲染与画布正常。
- 真机输入与存档：通过 `/dev/uinput` 虚拟手柄走真实 evdev 路径，验证 A 开始游戏、方向键移动、A 释放磁暴、Start 暂停/恢复、Start+Select 退出（进程退出码 0）。挂机游玩至结算写入 12 字节高分存档 `scrap-storm.sav`（`SCRP`、版本 1、分数 `0x0a`）；升级重装 0.1.1 前后存档哈希一致。音频设备与背景音乐初始化无报错。
- 真机（0.1.3 音频与设置）：通过 root SSH 安装 0.1.3 并用 `gizlet start` 交屏运行，自测通过；运行时打开 `/dev/snd/pcmC0D0p`，会话日志无音频素材加载错误。通过 `/dev/uinput` 虚拟手柄的十字键与左摇杆（`ABS_X`/`ABS_Y`）在标题页进入「设置」，验证摇杆上下切换音量项、左右调节数值，最终 `music=90`、`sfx=70` 写入 `$GIZLET_SAVE_DIR/scrap-storm.cfg`，且 Start+Select 正常退出（测试后已清理临时设置文件）。外放听感（循环衔接、督公音乐切换与各音效响度）仍需现场通过实体扬声器试听确认。
- 待现场确认：实体按键手感与外放听感（当前通过虚拟手柄与远程日志验证）。
- 性能（2026-12-29）：静态地面烘焙为 1180×688 离屏纹理、每帧单张贴图绘制；启动时预加载全部 UI 字形并预热地面缓存，消除中途新字形光栅化卡顿；地面缓存改在关窗前释放，修复宿主版退出段错误。真机实测（12000 帧自动游玩、音频开、到第 4 波）：平均每帧渲染 1.67ms → 1.15ms，超过 33ms 的帧 3 → 0，最大单帧 150.79ms → 22.05ms；`./scripts/dev.sh test` 通过。帧耗时统计在 `GIZLET_SDK_FRAMES` 调试运行时随结果打印。
- 版本 0.2.0（2026-12-29）：`gizlet.toml` 升到 0.2.0；「关于」页右上角显示 `v<版本>`（`SCRAP_STORM_VERSION` 宏由 `build.sh` 从 `gizlet.toml` 注入）。真机安装 0.2.0 后截图确认关于页版本号；`./scripts/dev.sh test` 通过。尚未上传商店。
