# JiYu Trainer（haliChina 研究合并分支）

![build](https://github.com/haliChina/JiYuTrainer/actions/workflows/build.yml/badge.svg)

> 本仓库是 [imengyu/JiYuTrainer](https://github.com/imengyu/JiYuTrainer) 的 fork，用于极域电子教室协议的防御性研究。上游已标记为废弃，本分支仅作为研究用途，不用于破解或绕过任何组织的安全管理。

## 本分支合并的内容

- **协议研究成果**（见 `docs/`、`tools/`、`JiYuTrainer/JyProtocol.h`）
  - `docs/极域电子教室_网络请求分析报告.md`：一次课堂会话的 netsh trace 抓包分析（TCP 4806 策略下发、UDP 5512/4988/4809 控制通道、FPPA 白名单等）。
  - `docs/极域协议参考.md`：把抓包结论与社区公开实现交叉整理成的协议参考。
  - `tools/jy_policy_parser.py`：FPPA 白名单 / MESS / ANNO 报文的离线解析工具，`selftest` 自检通过。
  - `JiYuTrainer/JyProtocol.h`：端口、魔数、字段偏移常量。
- **画面替换（来自 [zsyn666/JiYuTrainer_Next](https://github.com/zsyn666/JiYuTrainer_Next)）**
  - 在 hooks 中按 `FakeScreenMode`（Real / Blocked / Image）重定向 `GetDesktopWindow` / `GetWindowDC` / `CreateDCW` / `CreateDCA` 抓屏路径，支持用本地图片替换教师端看到的画面，失败时回退黑屏；并新增 `DeleteDC` 钩子避免误删共享表面。
  - 补齐 GDI 抓屏路径（参考 Dzjs 的屏幕 DC 判据）：`BitBlt` / `StretchBlt` 在源为屏幕 DC 时用假画面覆盖目标 DC，`GetDIBits` 在读取屏幕位图时覆写像素缓冲区（24/32bpp，其余位深回落黑屏），`PrintWindow` 在真实抓取后覆盖抓取结果；修复原版 `faGetWindowDC` 误从 `GetDesktopWindow` 解析的问题。
  - 老 Sciter UI 新增「防护」页：选择图片、开关替换、状态提示。
- **防护与修复（重写自 [yunsjxh/Dzjs-Trainer](https://github.com/yunsjxh/Dzjs-Trainer) 的成果，界面全部沿用原版 Sciter HTML UI，未引入其 C++ 自绘界面）**
  - 键盘锁拦截：`BlockKeyboardLock`（默认开）拦截 `WH_KEYBOARD`/`WH_KEYBOARD_LL` 钩子（A/W 两版），并拦截 `ShowCursor(FALSE)`、`SetCursor(NULL)`、`ClipCursor`、`SetCursorPos`、`BlockInput(TRUE)`。
  - 广播窗口化比例：`WindowedPercent`（25-95，默认 70），替代原先固定的 3/4 × 4/5。
  - DXGI 抓屏接管：`DxgiRewrite`（0=关、1=仅记录、2=改写，默认 0）。开启后钩住 `IDXGIOutput1::DuplicateOutput` 与 `IDXGIOutputDuplication::AcquireNextFrame`，把桌面复制拿到的帧换成当前替换画面（黑屏/图片）；默认关闭，确认目标机走 DXGI 后再开。
  - 系统修复：18 项被机房策略锁住的系统入口（任务管理器、注册表编辑器、命令提示符、运行框、控制面板、驱动器盘符、隐藏文件、IFEO 劫持等）逐项或一键放开，并提供 12 个系统工具入口。
  - 窗口化输入钩子释放：记录宿主安装的鼠标/键盘钩子（含转发的 TDMaster 钩子），窗口化生效时摘除并复位 `ClipCursor`/`BlockInput`/`ShowCursor`，窗口化期间拒绝宿主新装的输入钩子。
  - 关机/重启拦截增强：除 `ExitWindowsEx` 外，新增 `InitiateSystemShutdownExW/A`、`InitiateSystemShutdownW/A`、`NtShutdownSystem`、`NtSetSystemPowerState`、`NtInitiatePowerAction` 的弹窗确认拦截。
- **多产品识别（只读）**
  - `JiYuTrainer/EduProducts.h` 移植 Dzjs 的产品识别表（极域、伽卡他卡、红蜘蛛、联想传奇、Veyon），规则为「进程名 + 路径特征」双命中（部分产品辅以同目录伴生文件）。
  - 老 UI 的「防护」页显示检测到的教室软件及 PID，支持手动刷新；只做检测，不注入、不接管、不结束进程。
- **未合并的部分**：Dzjs Trainer 的 x64 驱动、视频替换、多产品进程注入/接管、独立更新器等。抓屏替换以本分支的 `FakeScreen` 表面实现，未引入 Dzjs 的 ReplaceState 状态机与编码器替换路径；其余依赖额外驱动的部分不在本次研究合并范围内。

## 设置项（`JiYuTrainer.ini` 的 `[JTSettings]`）

| 键 | 默认 | 说明 |
|---|---|---|
| `FakeScreenEnabled` | FALSE | 启用画面替换 |
| `FakeScreenImage` | 空 | 替换图片路径（png/jpg/bmp） |
| `BlockKeyboardLock` | TRUE | 拦截键盘锁定与输入封锁 |
| `WindowedPercent` | 70 | 广播窗口化比例（25-95） |
| `DxgiRewrite` | 0 | DXGI 抓屏接管：0 关闭 / 1 仅记录 / 2 改写（需重新注入生效） |
| `TrayIcon` | 空 | 托盘图标 .ico 路径；为空时使用程序自带图标 |
| `TrayName` | JiYuTrainer | 托盘悬停名称 |

## 协议研究工具（`tools/jy_policy_parser.py`）

除离线解析外，新增两个**发送类**研究命令，默认只构造不发送，必须显式 `--confirm` 才会真正发网络包：

```bash
# 构造教师端 -> 学生端的 MESS 控制命令（UDP 5512，feature id 写在偏移 32）
python3 tools/jy_policy_parser.py send-mess --target 192.168.1.10 --feature 3 --dry-run

# 把 FPPA 应用白名单按 TRFD + BRFD 分片重放给目标（TCP 4806）
python3 tools/jy_policy_parser.py replay-fppa policy.bin --target 192.168.1.10 --dry-run
```

- `replay-fppa` 会先解析 FPPA（校验魔数、统计白名单条目），再按文档格式构造 `TRFD` 文件描述帧与 `BRFD` 分片。
- **BRFD 分片头部是否还有序号/偏移字段尚未确认**，当前按「前缀 + 魔数 + 长度 + 数据」的最简形式构造，属于推断实现；`--handshake` 会先发 `WORB`（同为推断）。请用真实抓包核对后再依赖。
- 自检：`python3 tools/jy_policy_parser.py selftest`，包含 MESS/TRFD/BRFD 构造与本地模拟 TCP 服务器回读。

> 风险与免责：这两个命令会向目标主机发送真实数据包，可能改变对方极域客户端的应用白名单/控制状态。仅在你拥有、管理或已获得明确授权的实验设备与网络上使用；不要用于绕过组织的安全管理、影响他人设备或干扰正常教学秩序。因使用本工具造成的任何后果由使用者自行承担。

## 源码编码约定

原仓库的 C++ 源码与 HTML 混杂 GBK / UTF-8 编码，在非中文代码页的构建机（如 GitHub Actions 的英文版 `windows-latest`）上会被 MSVC 按 cp1252 解读，导致程序运行时界面与状态文案全部乱码。本分支已统一为：

- 参与编译的 C/C++ 源码与 Sciter HTML 全部使用 **UTF-8 with BOM**，HTML `<head>` 内附 `<meta charset="utf-8" />`；`.rc` 保持 UTF-16LE。
- 四个 vcxproj 的 `ClCompile` 均加入 `/utf-8`（源码与执行字符集统一为 UTF-8）。
- 构建后运行 `python tools/verify_release.py Release/JiYuTrainer.exe`，检查产物中存在正确的 UTF-16 中文字符串、不存在 cp1252 乱码、内嵌 HTML 为 UTF-8。
- 修改源码请保持 UTF-8 BOM + 原有换行风格，不要用会改变编码的编辑器。

---

## 构建

### 依赖

- Visual Studio 2022（v143 工具集）+ Windows SDK
- Sciter 引擎已随仓库提供（`Release/sciter.zip`，x86 4.4.6.4），构建时嵌入主程序
- `JiYuTrainerDriver` 需要 WDK，默认不构建

### 命令行

```bat
msbuild JiYuTrainer.sln "/t:JiYuTrainerUI;JiYuTrainerHooks;JiYuTrainerUpdater;JiYuTrainer" /p:Configuration=Release /p:Platform=x86 /p:PlatformToolset=v143
```

产物在 `Release/`：`JiYuTrainer.exe`（已内嵌 hooks DLL、驱动与 Sciter 引擎，可单文件运行）与 `JiYuTrainerHooks.dll`。

### 云端构建

- push / PR 自动触发 `.github/workflows/build.yml`
- 覆盖：Python 协议工具自检、C++ 协议常量测试、x86 主程序 / Hooks / Updater / UI、Hooks x64
- artifact 附 `SHA256SUMS.txt`；仓库不提交任何预编译 exe/sys
- 驱动不在 CI 范围（需要 WDK，`windows-latest` 镜像不自带）

## 托盘与进程名伪装（实验性）

- **托盘图标/名称**：在 `JiYuTrainer.ini` 的 `[JTSettings]` 中设置 `TrayIcon=<图标路径>` 与 `TrayName=<显示名称>`；未设置或图标加载失败时回退程序默认图标与名称。
- **进程名**：进程名跟随可执行文件名。把 `JiYuTrainer.exe` 复制为其它名字（例如 `notepad.exe`）后，任务管理器中显示的就是新文件名。
- **独立分发包**：需要伪装分发时，单独打一个目录：改名后的 exe + 对应 `.ico` + 写好 `TrayIcon`/`TrayName` 的 ini，不要与主构建混在一起。主构建保持原名与原图标。
- **系统图标（不占额外内存）**：`TrayIcon` 支持 `system:<模块>,<资源ID>`，直接用 `LoadLibraryEx` + `LoadImage` 复用系统图标资源，例如：
  `TrayIcon=system:imageres.dll,2`、`TrayIcon=system:shell32.dll,1`。模块只从系统目录加载，避免同目录 DLL 劫持。
  注意：资源 ID 随 Windows 版本变化，使用前请在目标系统上确认；加载失败会自动回退程序图标。
- **内置图标**：`assets/icons/` 提供 6 个原创几何图标，可直接配合 `TrayIcon` 使用：
  `document.ico`（文档）、`terminal.ico`（终端）、`settings.ico`（设置）、`shield.ico`（盾牌）、`info.ico`（信息）、`folder.ico`（文件夹）。
  示例：`TrayIcon=assets\icons\document.ico`（相对 exe 所在目录）。图标由 `tools/make_icons.py` 生成，可自行调整配色后重新生成。

> 风险与免责：进程名/图标伪装属于规避检测的手段，可能触发安全软件或被管理方认定为违规。仅在你拥有、管理或已获明确授权的实验设备上评估使用；不要用于规避组织的安全管理或伪装成系统程序误导他人。因使用伪装分发造成的后果由使用者自行承担。

## 已知限制

- **驱动未签名且不入库**：`JiYuTrainerDriver.sys` 需要用 WDK 自行构建，并需要测试签名或关闭驱动签名强制才能加载；本分支不提供签名，也不承诺可复现构建。CI 构建时会在 `Release/` 生成一个**空占位** `.sys` 仅为通过资源编译，产物中的驱动资源不可用。
- **更新检查已禁用**：原实现的明文 HTTP 更新通道与内置 HTTP 库已移除；请从源码或 CI 产物获取新版本，并核对 SHA256。
- **教师端模拟未合并**：Dzjs 的教师端依赖仓库外的 `JiYuTeacherGui.exe` 二进制，未纳入本分支。

## 技术决策：Sciter SDK

- 现状：UI 基于 `JiYuTrainerUI/sciter-sdk/`，引擎 `sciter.dll` 版本 **4.4.6.4（x86，2021-03-29）**，API 头 `SCITER_API_VERSION 0x10007`。
- 决策：**维持现状，不迁移**。老 UI 的 HTML/CSS/JS 与 4.x 行为深度绑定，迁移到 Sciter 5 或其他 UI 方案等于重写界面，成本与回归风险远高于收益；本项目定位是协议与防护研究，不是 UI 框架升级。
- 风险边界（接受）：上游已停止维护该版本，安全修复与新版 Windows 兼容性无保障；引擎二进制未签名、未做哈希校验。如出现启动失败或渲染异常，优先排查引擎兼容性，而不是继续叠加 UI 功能。
- 若未来要迁移：单独立项评估 Sciter 5 或其他方案，先做界面行为对照表，不在本仓直接替换。

## 免责声明

本项目用于电子教室软件的协议分析与防御性研究，不用于破解软件、绕过组织安全管理或影响他人设备。因使用本项目造成的任何后果由使用者自行承担。
