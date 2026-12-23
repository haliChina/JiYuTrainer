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
- **未合并的部分**：Dzjs Trainer 的 x64 驱动、DXGI 抓屏与视频替换、多产品进程注入/接管、独立更新器等。抓屏替换以本分支的 `FakeScreen` 表面实现，未引入 Dzjs 的 ReplaceState 状态机与编码器替换路径；其余依赖额外驱动的部分不在本次研究合并范围内。

## 设置项（`JiYuTrainer.ini` 的 `[JTSettings]`）

| 键 | 默认 | 说明 |
|---|---|---|
| `FakeScreenEnabled` | FALSE | 启用画面替换 |
| `FakeScreenImage` | 空 | 替换图片路径（png/jpg/bmp） |
| `BlockKeyboardLock` | TRUE | 拦截键盘锁定与输入封锁 |
| `WindowedPercent` | 70 | 广播窗口化比例（25-95） |
| `DxgiRewrite` | 0 | DXGI 抓屏接管：0 关闭 / 1 仅记录 / 2 改写（需重新注入生效） |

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

# 已废弃。本项目将永远不再更新

---

<p align="center">
  <a href="#">
    <img alt="JiYu Trainer" src="https://imengyu.top/assets/images/jy/JiYuTrainerLogo256.png" width="128">
  </a>
</p>
<p align="center">
  <img alt="JiYu Trainer Title" src="https://imengyu.top/assets/images/jy/JiYuTrainerTitle.png">
</p>
<p align="center">不再被极域电子教室控制</p>

<p align="center">
  <a href="#"><img src="https://img.shields.io/badge/language-C++-blue.svg"></a>
  <a href="https://github.com/imengyu/JiYuTrainer/releases"><img src="https://img.shields.io/badge/version-1.7-greeb.svg"></a>
  <a href="https://github.com/imengyu/JiYuTrainer/blob/master/LICENSE"><img src="https://img.shields.io/badge/liscence-MIT-orange.svg"></a>
</p>

---

简介
---

本软件研发目的就是为了对抗极域电子教室，如果您的学校机房使用极域电子教室来控制学生电脑的话，本软件很可能会帮到你。

> 讲师讲课无聊啰嗦缓慢？想自己试试操作，却被该死的全屏广播控制，什么都不能干？拔掉网线后虽然自由了但是又看不到老师的演示了？

如果你被以上问题困扰，本软件可能是您非常想要的。

这是一个可以使 **极域电子教室全屏广播失效** 的软件，也就是说，在被老师全屏广播时，会将其自动调整为窗口模式，你不仅可以自由操作电脑，也还可以看老师的演示，自由+学习两不误，这不是很爽的事情吗？其还可以防止被老师控制（有点狠），以及自动关闭 “**黑屏安静**” 这种东西；由于本软件是将全屏调整为窗口，因此老师并不会发现你断线或是进行了非法操作。

如果你喜欢这个软件，不妨向你的好友推荐一下吧！

如果你觉得这个软件不错，不妨加个小星星⭐吧，你的喜欢是对我最大的支持！

功能
---
* 在不影响极域正常运行的情况下将 全屏的广播 转为 窗口广播 模式，您不仅可自己操作，也可看老师讲解课程。
* 内置强杀、启停极域 StudentMain.exe 进程功能，无需依赖其他软件。
* 内置破解极域解锁卸载密码功能，支持新版极域。
* 反监视功能，经测试，开启反监视，教师端就无法监视您所用的电脑。
* 防控制功能，防止教师通过极域控制您所用的电脑。
* 监控极域远程执行命令，您可以自由选择是否允许教师端远程执行的命令。
* 通过极域电子教室对同学的电脑远程发送信息或远程执行命令。

下载
---

* [下载软件最新版已编译版本](https://raw.githubusercontent.com/imengyu/JiYuTrainer/master/Release/JiYuTrainer.exe) 

提示：**由于本软件会对极域电子教室进行必要的操作（远程注入、替换模块），某些杀毒软件可能会报毒，您可能需要关闭杀毒软件或添加白名单**。

---

![截图](https://imengyu.top/assets/images/jy/ScreenShots.png)

操作方法
---

本软件专为小白设计，默认情况下，您不需要修改任何参数，直接运行exe，并最小化即可，软件会自动进行操作。

> 附加说明：本软件不依赖任何运行库，您只需复制一个 **JiYuTrainer.exe** 至目标电脑即可运行，本软件已将需要的DLL打包，它会自动进行安装。 

[完整帮助文档](https://raw.githubusercontent.com/imengyu/JiYuTrainer/master/帮助.png)

---

一些提示
---

**Q: 教师端限制了U盘，要怎么把 JiYuTrainer 复制到电脑上运行？** <br/>
**A: 你可以先卸载掉极域的驱动再插入U盘。具体操作方法如下：** <br/>

1. 先以管理员身份运行cmd：
![CMD](https://imengyu.top/assets/images/jy/sc0.png)
2. 输入以下命令卸载TDFileFilter驱动：
```
sc stop TDFileFilter 
sc delete TDFileFilter 
```
![sc](https://imengyu.top/assets/images/jy/sc1.png)

然后再插入U盘，就没有限制了，可以直接运行JiYuTrainer。

**Q: 教师端限制了网络，要怎么办？** <br/>
**A: JiYuTrainer 可以自动卸载网络驱动，这可能有效，如果该方法无效，<br/>可尝试下载PCHunter软件，该软件有最强力的方法删除驱动（也可用它来杀死任何进程）**<br/>

1. 如图打开PCHunter软件，打开“驱动模块”页面。
2. 找到极域的网络驱动“TDNetFilter.sys”，并选择卸载驱动。
3. 稍等一下，刷新网页，此时网络即可正常访问。
4. 最好你也可顺便把极域的其他进程一并杀死，防止它因为驱动卸载掉还操作而导致系统蓝屏。

![pch](https://imengyu.top/assets/images/jy/pchunter1.png)

#### 已测试极域电子教室版本：

* 2010版 （5.01.64.942 / 5.01 Baseline）
* 2015豪华版
* 2016豪华版 （2.07.0.13488 / 2.07 CMPC） 

#### 操作系统版本: 

* 系统版本要求: Win7/Win8/Win8.1/Win10

> 抱歉：因为最近一次做了较大改动，一些功能XP适配不了了，所以此后JiYuTrainer都不再支持WindowXP了，
如果您要在WindowXP上使用JiYuTrainer，只能使用[旧版](https://raw.githubusercontent.com/imengyu/JiYuTrainer/master/Release/JiYuTrainerOldForWinXP.exe)。

编译以及生成
---

| 支持的编译工具：||
|:-|:-:|
| [Visual Studio](https://www.visualstudio.com/) 2019 | (推荐) |
| gcc 4.7+ (需要自己配置环境) | (不推荐) |

|如果需要编译驱动模块，您还需要安装:||
|:-|:-:|
|[WDK8](https://www.microsoft.com/en-us/download/details.aspx?id=42273) 或以上||

构建步骤：
1. 使用Visual Studio打开项目JiYuTrainer.sln
2. 在顶部工具栏选择配置为Release，平台为x86.
3. 在解决方案资源管理器中右键“JiYuTrainer”项目，点击“生成”。
4. 等待生成完毕。不用理会JiYuTrainerDriver的编译错误，因为无须生成驱动，源码里已经有生成好的驱动了。
5. 在项目目录/Release下就有构建完成的程序了。

使用的第三方库
---

*第三方库已经包含在项目中，不需要您自己安装*

- [Jiyu_udp_attack](https://github.com/ht0Ruial/Jiyu_udp_attack) (由ht0Ruial大佬提供UDP攻击的原理代码)
- [curl](https://github.com/curl/curl) (用于自动更新模块)
- [mhook](https://github.com/martona/mhook) (用于 JiYu HOOKER 模块)
- [MemoryModule](https://github.com/fancycode/MemoryModule)
- [XZip-XUnZip](https://github.com/yuanjia1011/XZip-XUnZip)

其他
---

这个项目大致功能目标已经完成了，<br/>
作者也毕业要工作了，再不会去机房上课了😔，<br/>
以后可能没有太多时间更新，所以基本除了BUG修复可能不会做大修改了。<br/>
<br/>
如果您有其他功能需求，可以fork项目之后自己研究开发。<br/>
如果你想把自己开发的特殊功能放在JiYuTrainer供大家使用的话，
你可以把功能开发完成后PullRequest让我把你的代码合并到主分支中。<br/>
<br/>
如果你喜欢这个项目，<br/>
不妨推荐给你的好友吧😉

许可
---

[MIT License](https://github.com/imengyu/JiYuTrainer/blob/master/LICENSE) (free, open source)


