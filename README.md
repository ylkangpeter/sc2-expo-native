# SC2 Expo Native (星际争霸2 合作任务原生轻量辅助悬浮窗)

> [!NOTE]
> 本项目是 Python/PyQt 原版 [**sc2-expo**](https://github.com/ylkangpeter/sc2-expo) 的全新 **C++20 + DirectX 11 + Dear ImGui** 原生重构版本。
> • 原版 Python 仓库地址：[https://github.com/ylkangpeter/sc2-expo](https://github.com/ylkangpeter/sc2-expo)
> • 本原生版本仓库地址：[https://github.com/ylkangpeter/sc2-expo-native](https://github.com/ylkangpeter/sc2-expo-native)

参考了优秀轻量化 Windows 原生工具（如 `SC2聊天过滤器v5.0`）的技术架构，实现了极致的小体积、高性能与零外部依赖运行，同时 **100% 保持原有业务逻辑与非侵入式原则**。

---

## 核心特性与对比

| 指标 / 特性 | 原版 (Python 3.11 + PyQt5) | 原生重写版 (C++20 + ImGui + DX11) | 优化幅度 |
| :--- | :--- | :--- | :--- |
| **单可执行程序体积** | ~40 MB (单文件打包) / 105 MB (解压) | **2.18 MB** (独立单文件) | **体积缩减 98%** |
| **内存占用 (RAM)** | ~180 MB - 250 MB | **~25 MB** | **内存占用降低 88%** |
| **启动速度** | 3 - 5 秒 (解压并加载 Python/Qt 运行时) | **< 0.05 秒** (原生立即启动) | **提升数十倍** |
| **运行依赖** | 需打包 Python 解释器、PyQt5 DLLs 等 | **零外部依赖** (仅依赖 Windows 原生系统库) | **绿色免安装** |
| **图形渲染** | Qt5 Widgets 软件/硬件混合绘制 | **DirectX 11 硬件加速** + DWM 桌面合成 | **无撕裂、真透明** |
| **悬浮窗架构** | 传统 Qt 窗口组合 | **极简实用工具窗口 (基准 180x350，高分屏自适应)** + 独立锁头窗 + 抽屉式指挥官面板 + **独立居中设置窗口** | **绝不遮挡或独占用户桌面** |
| **点击穿透机制** | 多子窗体层级控制 | **原生 Win32 `WS_EX_TRANSPARENT`** + 独立悬浮锁头常驻点击 + 全局热键 | **完全不干扰星际争霸2操作，随时可解锁** |
| **托盘与管理** | 依赖外部托盘脚本 | **系统任务栏原生托盘图标 (单击切换显示/隐藏，右键设置与管理菜单)** | **随时调整尺寸与Toast、锁定、退出** |

---

## 功能完整性保障 (与原版完全对齐)

1. **严格非侵入式 (Strictly Non-Intrusive)**:
   - 绝不修改 `SC2_x64.exe` 进程内存，绝不注入任何 DLL，绝不修改游戏数据。
   - 仅通过星际争霸 2 官方客户端本地内置开放 HTTP API (`http://localhost:6119/game` 和 `/ui`) 获取对局时间与状态。
2. **合作任务 17 张全地图自动识别**:
   - 完整移植 17 张合作任务地图的玩家数量与多语言 AI/中立生物名称匹配模式。
   - 支持简体中文、繁体中文、英文、韩文、俄文、德文、法文、波兰文、西班牙文、意大利文等所有游戏语言。
   - 自动检测新对局（玩家阵容变动或对局时钟重置），自动识别地图并加载时间轴。
3. **时间轴与红点波次动态显示**:
   - 实时读取并同步 `resources/maps/` 对应地图的波次时间表。
   - 过去事件灰度显示，当前/即将到来事件绿色高亮，并在表格中自动居中滚动。
   - 支持地图分支版本一键切换（如 `往日神庙-A / B`、`虚空撕裂-左 / 右`），提供界面切换按钮与全局热键。
4. **红点与关键目标全屏悬浮 Toast 提醒**:
   - 红点或目标波次进入预警时间窗口时自动弹出半透明 Toast。可在设置中将提前时间设为 5–30 秒，默认 30 秒。
   - 采用独立 Win32 分层原生窗体（`SC2ToastOverlayNative`），具备 100% 穿透特性。
   - 支持在设置中自由调整垂直屏幕高度比例（`toast_position_y`）、尺寸缩放比例（`toast_scale`）与显示持续时长。
   - 显示事件倒计时、波次描述、科技等级（T1~T7）以及敌方兵种组成图标与混合体数量。
   - 解锁主悬浮窗后，双击时间轴中任意一行即可按设置的时长预览该波次。可在桌面直接预览，即使已关闭自动预警。
5. **每周突变因子倒计时提醒与贴边极简布局**:
   - 包含 5 种高威胁突变因子：虚空演化 (`deployment`)、传播者 (`propagator`)、虚空裂隙 (`voidrifts`)、杀戮机器人 (`killbots`)、自爆机器人 (`bombbots`)。
   - 悬浮窗上提供一键启用/禁用图标，窗体底边紧贴 5 个突变图标，彻底杜绝多余空白留白。
6. **泽拉图全神器点位透视悬浮 (严格地图匹配)**:
   - 仅对存在泽拉图神器的 6 张地图（`死亡摇篮`、`湮灭快车`、`净网行动`、`营救矿工`、`亡者之夜`、`熔火危机`）开放神器展示。
   - 当对局为无神器地图时，严格杜绝误弹图，神器按钮自动禁用并显示 `当前地图无专属神器`。
   - 使用神器快捷键展开当前地图的高清泽拉图神器分布图（默认 `Ctrl + Shift + \`，也支持 `Ctrl + \`）。
   - 原版 6 张 13 MB 的 PNG 图片已优化为无损级 WebP，体积降至 1 MB 左右，通过 Windows WIC 硬件加速解码。
7. **指挥官快速替换器 (Commander Selector)**:
   - 支持国服 (`CN`)、韩服 (`KR`)、欧服 (`EU`)、美服 (`US`) 四大区域。
   - 18 位合作任务指挥官全头像网格排布 + 随机替换按钮。
   - 双击任意头像即可一键复制官方街机替换链接（如 `替换为raynor指挥官: battlenet:://starcraft/map/3/148741`）到 Windows 剪贴板，并弹出提示。
   - 支持排除黑名单中的指挥官进行随机替换。
8. **全局热键与免输入法冲突设计**:
   - `Ctrl + Shift + ]` 或 `Ctrl + ]`: 切换点击穿透锁定 / 解锁状态。
   - `Ctrl + Shift + [` 或 `Ctrl + [`: 切换当前地图的 A/B 或 左/右 分支版本。
   - `Ctrl + Shift + \` 或 `Ctrl + \`: 切换泽拉图神器点位透视图。
   - 以上为默认快捷键：每个动作保持对应的默认 `Ctrl + Shift` 组合时，也可使用不含 Shift 的备用组合键。自定义某个动作后，该动作的默认组合和备用组合都会由新快捷键取代。
   - 在托盘右键打开设置，找到「全局快捷键设置」，点击对应快捷键并按下新的组合键。注册成功后自动保存，录入时可按 `Esc` 取消，也可点击「恢复默认快捷键」。
   - 新组合键注册失败时会尝试恢复原绑定。可关闭占用该组合键的程序，或改用其他组合键。
9. **独立居中设置窗口 (设置 & Toast 字体/边框调色)**:
   - 托盘右键菜单提供 `设置` 选项。
   - 采用完全独立的 Win32 原生窗体（`SC2SettingsWindowNative`），默认居中显示于屏幕，可按住任意空白处或标题自由拖拽，**绝不与主悬浮窗粘连**。
   - 窗体尺寸大幅扩展至 **380 × 600**，布局宽裕舒适，所有滑动条、调色器、提示说明与按钮完整展示，不出现任何截断。
   - 支持滑动条实时动态调整主窗宽度 (基准 180，按分辨率比例自适应)、主窗高度 (基准 350)、表格高度 (基准 235)，调节即时联动原生主窗。
   - 支持文字字体缩放滑块（`font_scale` 0.8x ~ 2.8x，步长 0.1x，高分屏超大字号支持，排版自适应折行）。
   - 支持设置波次预警提前时间（5–30 秒）、Toast 垂直显示位置（默认 0.18）、Toast 整体尺寸缩放（默认 1.43x）和显示持续时间。
   - **Toast 颜色深度自定义**：新增 **Toast 文字颜色** (`toast_text_color`) 与 **Toast 边框颜色** (`toast_border_color`) 实时调色盘选择，支持点击色块开启完整调色板调节。
   - 提供 `[ 测试 Toast 效果 ]` 按钮，一键在屏幕上直观预览当前设置下的 Toast 颜色、缩放与垂直位置效果。
   - 「启用 Toast 提示音」默认关闭。开启后可从 `resources/sound` 中选择 WAV，点击「测试 Toast 效果」试听。安装包附带 7 个 WAV，可以增删，重启后更新列表。删掉当前音效会改用列表第一项。目录为空或缺失时，Toast 静音显示。
   - 音效来源：[Correct Answer GameShow](https://www.myinstants.com/en/instant/correct-answer-gameshow/)、[GTA V Notification](https://www.myinstants.com/en/instant/gta-v-notification-96319/)、[Asian Meme Huh?](https://www.myinstants.com/en/instant/asian-meme-huh-49043/)、[Buzzer](https://www.myinstants.com/en/instant/buzzer-89244/)、[Gunshot Meme](https://www.myinstants.com/en/instant/gunshot-meme-85218/)、[Metal Gear Alert](https://www.myinstants.com/en/instant/metal-gear-alert-sound-effect-82026/)、[Enemy Spotted](https://www.myinstants.com/en/instant/enemy-spotted/)。
   - 提供 `[ 保存设置 ]` 持久化到 `config.json` 与 `[ 恢复默认 ]` 一键复原全部标准默认值。
   - 移除了所有在非 Emoji 字体下会渲染成问号 `?` 的字符，界面文字干净规范。

---

## 目录结构

```text
sc2-expo-native/
├── build.py               # 原生编译与打包脚本 (编译、同步依赖、生成 dist 绿色免安装包)
├── dist/                  # [已加入 .gitignore] 打包输出目录 (免安装文件夹 + 便携 ZIP)
│   ├── sc2_expo/          # 完整免安装运行目录 (包含 sc2_expo.exe、config.json、ico、resources)
│   └── sc2_expo_native.zip# 开箱即用分发便携压缩包
├── config.json            # 应用程序默认配置文件
├── res/
│   └── resource.rc        # Windows 资源脚本 (图标、版本号等)
├── ico/                   # 图标资源目录 (指挥官头像、突变因子、兵种图标等)
├── resources/
│   ├── artifacts/         # 泽拉图神器地图 (优化后的 WebP 格式)
│   ├── commander/         # 指挥官替换配置文件
│   ├── maps/              # 17 张合作任务地图中英文时间轴配置
│   ├── mutator/           # 突变因子刷新时间表
│   ├── troops/            # 敌方部队配置 (人族、神族、虫族)
│   └── words.conf         # 多语言界面文本配置
├── src/
│   ├── main.cpp           # 程序主入口、DPI感知、DX11初始化、透明窗体事件循环、托盘图标
│   ├── overlay_ui.h/.cpp  # Dear ImGui 界面布局、倒计时预警、突变因子、抽屉式指挥官面板
│   ├── settings_window.h/.cpp # 独立居中设置窗口 (尺寸、字体、Toast缩放与颜色)
│   ├── toast_window.h/.cpp# 独立原生 DIB 硬件图层 Toast 悬浮通知窗
│   ├── artifact_viewer.h/.cpp # 独立 100% 穿透硬件加速泽拉图神器透视覆盖窗
│   ├── sc2_client.h/.cpp  # SC2 本地 API 异步轮询、对局状态与换局监测
│   ├── map_detector.h/.cpp# 17 张地图多语言名称特征识别
│   ├── schedule_manager.h/.cpp # 时间轴解析、时间换算、版本切换
│   ├── troop_manager.h/.cpp    # 敌方兵种配置加载与解析
│   ├── mutator_manager.h/.cpp  # 突变因子时间监听与告警触发
│   ├── commander_manager.h/.cpp# 街机替换链接与剪贴板操作
│   ├── texture_loader.h/.cpp   # WIC 图像硬件解码器 (原生 WebP / PNG)
│   ├── hotkeys.h/.cpp          # Win32 全局热键系统
│   └── config.h/.cpp           # 配置管理与 JSON 持久化
├── tests/
│   ├── test_main.cpp          # 核心业务模块与生命周期测试入口（共 178 项全模块自动化断言）
│   ├── test_overlay_lifecycle.cpp # 无需运行 SC2 的预览、断线恢复与 Toast 计时回归测试
│   ├── verify_app.py          # 真实窗体尺寸、非全屏、穿透属性、干净退出自动化测试
│   ├── test_lock_toggle.py    # 全局热键 Ctrl+Shift+] 点击穿透锁定切换自动化验证
│   ├── test_artifact_toggle.py# 全局热键 Ctrl+Shift+\ 神器点位全屏穿透显示/隐藏自动化验证
│   └── test_commander_toggle.py# 指挥官侧边抽屉面板动态伸缩自动化验证
└── vendor/
    ├── imgui/             # Dear ImGui 图形核心库与 DX11/Win32 后端
    └── nlohmann/          # 单头文件 nlohmann/json.hpp
```

---

## 使用与操作说明

1. **启动与界面**:
   - 直接双击运行 `dist/sc2_expo/sc2_expo.exe`。
   - 默认以 **180 × 350 基准尺寸工具窗口**（表格高度 235）呈现在屏幕上，高分屏（2K/4K）自动按比例平滑适配，去除了顶部冗余的标题拖拽标签和关闭按钮，更加通透极简。
   - **启动默认处于点击穿透锁定状态**，完全不干扰星际争霸 2 或桌面的任何操作。
   - 边框采用沉稳低调的深色半透明样式，杜绝刺眼的红绿色边框。
2. **常驻锁头与锁定/解锁操作**:
   - 悬浮窗正上方常驻一个精致的 **28 × 28 独立控制锁头 (`SC2LockWindowNative`)**。
   - **核心优势**：即使主窗口处于 100% 穿透状态（`WS_EX_TRANSPARENT`），该锁头窗口依然永远接收鼠标点击！
   - 点击锁头即可随时在 **锁定 (🔒 穿透状态)** 与 **解锁 (🔓 可交互状态)** 之间无缝切换；鼠标悬停有高亮与手型光标提示。
   - 亦可随时按下全局热键 `Ctrl + Shift + ]` 或 `Ctrl + ]`，或在系统托盘右键菜单中切换锁定。
   - 解锁状态下，直接按住主窗口背景或首行 `Time:` 即可拖拽移动，锁头自动吸附同步跟随，位置自动持久化到 `config.json`。
3. **系统任务栏托盘 (单击隐藏/显示 & 专属设置)**:
   - 程序在 Windows 任务栏通知区域常驻专属托盘图标。
   - **单击托盘左键**：一键切换主窗口与锁头的隐藏 / 显示状态。
   - **右键托盘图标**：弹出快捷菜单，支持锁定/解锁、分支版本切换、泽拉图神器、展开指挥官替换器、**设置** 与安全退出。
4. **独立设置面板 (Settings Window)**:
   - 从托盘菜单打开设置后，弹出独立的 **380 × 600 居中设置窗体**，可按住任意空白处或标题栏自由拖拽，完全不与主悬浮窗粘连。
   - 可直接拖动滑动条调整：主窗宽度 (基准 180)、主窗高度 (基准 350)、表格高度 (基准 235)、文字字体大小 (0.8x~2.8x)。
   - 可配置 Toast 垂直高度比例（默认 0.18）、Toast 整体尺寸缩放（默认 1.43x）、提示持续秒数。
   - **支持 Toast 字体与边框颜色自定义**：提供 `Toast文字颜色` 与 `Toast边框颜色` 调色板，并支持 `[ 测试 Toast 效果 ]` 随时查看实时效果。
   - 支持一键 `[ 保存设置 ]` 与 `[ 恢复默认 ]`。
5. **指挥官替换抽屉**:
   - 在解锁状态下，点击悬浮窗底部的 `[ 替换指挥官 ]`，窗口将向右平滑展开按 10 列头像自适应宽度的指挥官网格面板。
   - 单击任意指挥官头像即可一键复制对应的街机替换指令到剪贴板，并提示成功；点击 `[ 随机指挥官 (Random) ]` 可排除黑名单随机抽取。
   - 点击右上角 `[ 收起 X ]` 或再次点击按钮，窗口自动收回为紧凑尺寸。
6. **泽拉图神器点位透视 (严格对应地图)**:
   - 在游戏内任意时刻按下全局热键 `Ctrl + Shift + \` 或 `Ctrl + \`，若当前地图属于 6 张神器图之一，屏幕中央立即展示当前地图的高清泽拉图神器分布透视图及指示标。
   - 若当前地图无神器，将自动保持隐藏并给出相应提示，绝不乱弹图。再次按下快捷键快速关闭。

---

## 编译与测试指南

### 环境要求
- 编译工具链: LLVM-MinGW (Clang++ 17+)
- 运行环境: Windows 10 / 11 64-bit (亦支持在 WSL2 环境下调用 MinGW 交叉构建)

### 编译与打包
在本项目根目录下执行：
```bash
python build.py
```
打包脚本将：
1. 自动探测系统中的 MinGW/Clang++ 工具链（支持系统 `PATH` 及 WinGet 默认目录全自动查找，无需手动配置任何绝对路径）。
2. 编译生成原生 Windows 64 位高效可执行文件 `dist/sc2_expo/sc2_expo.exe` (约 2.18 MB)。
3. 自动同步所需配置与美术资源至独立免解压目录 `dist/sc2_expo/`。
4. 自动打包生成轻量便携绿色分发包 `dist/sc2_expo_native.zip` (约 2.27 MB)。
> 注：`dist/` 输出目录已完整加入 `.gitignore`，不纳入版本控制。

---

### 自动化单元测试套件 (`test_runner.exe`)

本项目提供了一套完全自包含的 **C++ 原生自动化回归测试套件**，用于在无需开启《星际争霸 2》游戏、无需图形显卡驱动介入的前提下，离线对全部核心业务逻辑与生命周期进行秒级回归验证。

#### 1. 快速运行测试

只需两步即可完成全套编译与自动化断言：

```bash
# 第一步：编译测试套件（生成独立的 test_runner.exe）
python build.py test

# 第二步：执行全套 178 项自动化断言检查
./test_runner.exe
```

测试执行完毕后将输出详细运行报告，例如：
```text
========================================
   SC2 Expo Native Verification Suite   
========================================
Running TestConfig...
Running TestMapDetector...
Running TestScheduleManager...
Running TestTroopManager...
Running TestMutatorManager...
Running TestCommanderManager...
Running TestTextureLoader (WIC decoding)...
Running TestArtifactViewer...
Running TestOverlayLifecycle (headless ImGui)...
========================================
Results: 178/178 tests passed.
[SUCCESS] ALL TESTS PASSED!
```

#### 2. 环境独立性与隐私安全保障

很多开发者关心测试程序是否会依赖本地特定环境或记录敏感路径，在此特别说明：
- **纯相对路径，零外部环境依赖**：测试源码（`tests/test_main.cpp` 与 `tests/test_overlay_lifecycle.cpp`）所有资源加载均基于仓库相对路径（如 `"resources/..."`、`"ico/..."`），不依赖任何特定系统盘符、用户名或注册表。
- **符号完全剥离（Strip）**：编译时携带 `-Wl,-s` 参数，已将所有调试符号与源码构建路径完全剔除，二进制内部不存在任何机器环境绝对路径。
- **版本控制与分发彻底隔离**：
  - `test_runner.exe` 在根目录生成后由 `.gitignore` **强制忽略**，绝不会被 Git 提交或推送到远端；
  - 正式分发包打包脚本 `build.py` 仅提取 `dist/sc2_expo/` 内容，**绝对不会将测试程序和测试代码打包进分发 ZIP**。
- **纯本地测试产物**：测试运行完毕后，如日常无需频繁测试，可随时直接删除根目录生成的 `test_runner.exe`，对主程序运行无任何影响。

#### 3. 涵盖的核心测试模块（共 178 项全模块断言）

| 测试模块 | 对应测试函数 | 核心测试点与保障逻辑 |
| :--- | :--- | :--- |
| **配置与高分屏迁移** | `TestConfig` | • 1080p、2K、4K 及 21:9 带鱼屏物理分辨率基准连续计算一致性<br>• Toast 缩放比例与调色板数据读写校验<br>• 旧版本未版本化配置（v1.0.0）平滑升级至 `config_version = 2` 的**非破坏性迁移验证**（确保老用户自定义配置不被重置） |
| **17 张地图特征识别** | `TestMapDetector` | • 覆盖所有 17 张合作任务地图的中英文玩家与中立生物特征匹配<br>• 双分支变种地图版本匹配（如往日神庙 A/B 判定） |
| **波次时间轴计算** | `TestScheduleManager` | • 17 张全地图波次时间解析与换算、格式化时间字符串对齐<br>• 敌方波次事件高亮与倒计时逻辑计算 |
| **敌方兵种与科技等级** | `TestTroopManager` | • 人族、神族、虫族各科技等级（T1~T7）部队配置加载<br>• 混合体数量与种类映射解析 |
| **突变因子预警监听** | `TestMutatorManager` | • 5 大高威胁突变因子预警触发条件计算<br>• 游戏时钟回绕重置判定与断线恢复去重防误报 |
| **指挥官替换指令** | `TestCommanderManager` | • 国服 (CN)、韩服 (KR)、欧服 (EU)、美服 (US) 街机替换链接生成<br>• 黑名单排除机制与随机指挥官选取<br>• 网格最大列数动态自适应计算（确保 10 列头像不截断） |
| **WIC 图像硬件解码** | `TestTextureLoader` | • Windows 原生 WIC 接口真实解码测试<br>• 无损 WebP 地图神器图与 PNG 突变因子/指挥官图标加载校验 |
| **泽拉图神器透视保护** | `TestArtifactViewer` | • 仅允许 6 张存在神器的专属地图开启透视图<br>• 无神器地图严格禁用判定与错误提示校验 |
| **无头无窗口生命周期** | `TestOverlayLifecycle` | • 利用 Dear ImGui Headless（无头上下文）模拟连续帧更新<br>• 验证 **2.8x 极端字号** 与 **2.0x 高 DPI** 组合下的排版稳定性<br>• 模拟 SC2 本地 API 断线恢复、新开对局重置、Toast 预警倒计时衰减 |

---

### Windows 原生 GUI 行为自动化验证 (Python 脚本)

除 C++ 原生测试套件外，`tests/` 目录下还提供了基于 Windows API 的窗体行为自动化脚本（在 Windows 桌面环境下运行）：
```bash
# 验证主悬浮窗真实物理尺寸、无边框、非全屏及穿透属性
python tests/verify_app.py

# 验证全局热键 (Ctrl+Shift+]) 切换点击穿透锁定的可靠性
python tests/test_lock_toggle.py

# 验证全局热键 (Ctrl+Shift+\) 展开/隐藏泽拉图神器透视层
python tests/test_artifact_toggle.py

# 验证指挥官侧边抽屉面板动态展开与收缩行为
python tests/test_commander_toggle.py
```
