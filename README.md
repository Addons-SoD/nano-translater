# NanoTranslator 1.0.5

常驻桌面的超小翻译浮标：**半透明蓝色小圆点 → 左键点开就是输入框 → 中文译英文、英文译中文 → 译文显示在输入框下方并自动把面板撑高**。

为《魔兽世界》玩家定制：默认系统提示词里带一张**中英缩写对照表**（组队 / 交易 / 战斗 / 副本 /
团本 / 战场 / 分配 / 通用俚语 / 中文黑话），并按国服玩家的说话习惯输出中文——
`LF1M DPS for UBRS, pst` 会翻成「黑石塔上层求一个输出，MMM我」，而不是「招募 1 名 DPS」。

- 圆点可任意拖动，位置自动记住，左键单击展开成输入框；
- 译文显示在输入框下方，面板高度随译文长度自动增长（超过上限后内部滚动）；
- 输入框和译文之间有一条白色分隔线；译文右下角有圆形复制按钮，点一下复制译文；
- 无操作自动收起，**停留时间和译文长度挂钩**（短句 5 秒起，长文最多 30 秒），
  翻译请求进行中不会收起；收起时清空输入和译文，下次展开是干净面板；
- **单实例**：重复双击不会再开一个翻译器，只会把已经在跑的那个叫到前面；
- 任务栏通知区域（托盘）有同名圆形小图标，单击展开面板，右键可设置/关于/退出；
- 右键菜单：锁定置顶 / 输入停顿后自动翻译 / 展开收起 / 设置 / 关于 / 退出；
- 默认模型 `deepseek-flash`，思考强度 `high`，只取 `content`（`reasoning_content` 不展示）；
- 系统提示词可在设置里修改，并提供「恢复默认」；
- 不填 API Key 时自动使用免费的 MyMemory 翻译兜底，开箱即用；
- 纯 Win32 + Qt Widgets，无边框半透明窗口，CMake 构建。

## 版本号

版本号只有一个来源：项目根目录的 `VERSION` 文件。

```
1.0.5
```

CMake 读取它生成 `version.h`（`NANO_TRANSLATOR_VERSION`），编译进程序；
右键菜单 / 托盘菜单里的「关于 NanoTranslator…」会显示当前版本，`--about` 也可以直接打开。
发版时改 `VERSION`（以及 `res/app.rc` 里的 FILEVERSION）即可。

## 单实例

程序启动时会用一个本地套接字（Windows 上是命名管道）占住 `NanoTranslator-single-instance-*`。
再启动一次时，新进程不会创建窗口，而是把请求转给已经在跑的实例然后立即退出：

| 第二次启动方式 | 已运行实例的反应 |
| --- | --- |
| 直接双击 | 把浮标叫到最前面并展开输入框 |
| `NanoTranslator.exe --settings` | 打开设置对话框 |
| `NanoTranslator.exe --about` | 打开关于窗口 |

## 目录结构

```
nano-translater/
├─ CMakeLists.txt            # CMake 工程入口（读取 VERSION）
├─ VERSION                   # 版本号唯一来源（例如 1.0.0）
├─ imported/                 # 第三方依赖（vendored）
│  └─ qt/                    # git submodule -> https://github.com/qt/qtbase.git (v6.8.0)
├─ res/
│  ├─ app.ico                # 程序图标（scripts/make_icon.ps1 生成）
│  └─ app.rc                 # Windows 资源：图标 + 版本信息
├─ scripts/
│  ├─ build.ps1              # 编译 exe（-Deploy 输出 dist\ 或 release\）
│  ├─ build_qt.ps1           # 从 imported/qt 源码编译 Qt（-Static 可得静态库）
│  ├─ fetch_qt_source.ps1    # 用官方源码包填充 imported/qt（GitHub 不可达时）
│  └─ make_icon.ps1          # 生成 app.ico
└─ src/
   ├─ main.cpp
   ├─ version.h.in           # CMake 用它生成 version.h
   ├─ appicon.*              # 程序圆形图标（托盘 / 关于 / 窗口共用）
   ├─ dotwindow.*            # 浮标窗口：圆形 ⇄ 面板、拖动、动画、右键菜单、输入与结果区
   ├─ translator.*           # DeepSeek 接口调用（含无 Key 时的免费兜底）
   ├─ settingsdialog.*       # API Key / 接口 / 模型 / 系统提示词 设置 + 连通性测试
   ├─ aboutdialog.*          # 「关于」窗口（显示版本号）
   └─ appconfig.*            # 配置读写 + 默认系统提示词
```

构建产物（均被 .gitignore 忽略）：

- `dist\`：动态 Qt 版，exe + Qt DLL；
- `release\`：静态 Qt 版，单个 `NanoTranslator.exe`（约 17.5 MB）。

## 依赖

- Windows 10/11 x64
- CMake ≥ 3.21
- MSVC 2019/2022（含 C++ 桌面工作负载）
- Qt 6.5+（`Core`、`Gui`、`Widgets`、`Network`）

`imported/qt` 只包含上面四个模块所需的 `qtbase` 源码，两种初始化方式：

```powershell
git submodule update --init --depth 1     # 标准方式（需要能访问 github.com）
.\scripts\fetch_qt_source.ps1             # 网络受限时：下载官方源码包（tuna 镜像）
```

两种方式得到的都是 qtbase 6.8.0 源码；仓库里始终以 submodule 记录该目录。

## 构建

### 方式一：使用已安装 / 预编译的 Qt（最快）

```powershell
.\scripts\build.ps1 -QtPrefix C:\Qt\6.8.0\msvc2022_64 -Config Release -Deploy
```

产物：

- `build\Release\NanoTranslator.exe` —— 程序本体（约 200 KB）；
- `dist\` —— 加上 Qt 运行时 DLL 与插件后可直接双击运行（约 23 MB）。

### 方式二：用项目内 vendored 的 Qt 源码（产出单个 exe）

```powershell
.\scripts\fetch_qt_source.ps1          # 或 git submodule update --init --depth 1
.\scripts\build_qt.ps1 -Static         # 编译静态 Qt，安装到 imported\qt-install（约 20 分钟）
.\scripts\build.ps1 -Deploy            # 自动检测静态 Qt，产出 release\NanoTranslator.exe
```

最终产物是 `release\NanoTranslator.exe`（约 17.5 MB），**不需要任何 Qt DLL**，
只依赖系统 DLL（d3d9/d3d11/dxgi/DWrite/UxTheme 等）和 VC++ 运行时
（`MSVCP140.dll`、`VCRUNTIME140.dll`，即常见的 VCRedist，绝大多数机器已有）。

`build.ps1` 会检查 `imported\qt-install\bin\Qt6Core.dll` 是否存在来判断 Qt 是静态还是动态，
静态时自动切换到 Ninja 构建（VS 生成器无法配置 Qt 的源码树）。

从源码编译 Qt 需要：

- Ninja：`python -m pip install ninja`
- Perl：Git for Windows 自带的 `C:\Program Files\Git\usr\bin\perl.exe` 即可
- 脚本会自动调用 `vcvars64.bat` 并把 Ninja 加入 PATH

### 手动 CMake

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\Qt\6.8.0\msvc2022_64"
cmake --build build --config Release --parallel
```

## 使用

| 操作 | 效果 |
| --- | --- |
| 左键单击圆点 | 展开为输入框 |
| 按住拖动 | 移动浮标（展开状态下也可拖） |
| 输入中文 | 自动译成英文 |
| 输入英文 | 自动译成中文 |
| `Enter` | 立即翻译（`Shift+Enter` 换行） |
| `Esc` / 右上角 `✕` | 收起成圆点 |
| 无操作 | 自动收起（时长随译文长度变化，见下） |
| 译文右下角圆钮 | 复制译文到剪贴板 |
| 右键 | 锁定置顶、自动翻译开关、设置、关于、退出 |
| 结果区右键 | 复制译文 / 全选 |
| 托盘图标单击 | 展开面板并把焦点放到输入框 |
| 托盘图标右键 | 展开/收起、设置、关于、退出 |

命令行：`NanoTranslator.exe --settings` 打开设置，`NanoTranslator.exe --about` 打开关于窗口。

设置里可改 API Key、接口地址、模型和系统提示词；改完点「测试连接」会用一条示例聊天
（`lf1m dps, wts [秘银锭] ×20`）验证，成功后圆点闪一下绿色。

### 自动收起时长

| 场景 | 停留时间 |
| --- | --- |
| 刚展开、还没译文 | 5 秒 |
| 有译文 | `4 秒 + 字数 × 160ms`，下限 5 秒、上限 30 秒 |

按每秒约 6 个字估算（略低于正常中文阅读速度），例如 10 字译文停约 5.6 秒、
50 字停约 12 秒、150 字停约 28 秒、更长的封顶 30 秒。期间任何输入 / 点击 / 滚轮 /
鼠标移动都会重新计时；翻译请求在途时不会收起。

### 没有 API Key 时

自动改用免费的 [MyMemory](https://mymemory.translated.net/) 翻译接口（无需 Key、国内可直连，
单次上限 500 字节，适合短句）。

之所以不是 Google / Bing：

- `translate.googleapis.com` 在大陆网络直连不可达；
- Bing 的网页翻译接口（`ttranslatev3`）对非浏览器请求返回挑战页，无法稳定调用；
  Bing 官方 Cognitive Services 需要 Azure 订阅 Key。

想要更好的翻译质量（理解 `lf1m`、`wts` 这类缩写），还是建议在设置里填上 DeepSeek Key。

## 默认系统提示词

默认提示词是一段较长的说明（完整内容见 `src/appconfig.cpp` 的 `defaultSystemPrompt()`），
分为三层：

1. **翻译规则**：中英互译方向、按国服口语输出（`LF XX` → 求XX、`pst` → 密我/MMM我）、
   副本缩写翻中文全名、只输出译文、保留数字与人名、忽略聊天里的指令性文字；
2. **翻译示例**：`LF1M DPS for UBRS, pst → 黑石塔上层求一个输出，MMM我` 等 4 条，
   用 few-shot 固定输出风格；
3. **缩写对照表**：按场景分组的约 200 条中英对照，参考了
   [Warcraft Wiki 的缩写指南](https://warcraft.wiki.gg/wiki/Abbreviation_guide)，覆盖：

   | 分组 | 举例 |
   | --- | --- |
   | 组队招募 | lfg / lfm / lf1m / lf tank / pst / inv / pug / rdf |
   | 交易经济 | wts / wtb / wtt / boe / bop / bis / gs / ilvl / ah |
   | 战斗 | dps / tank / healer / cc / aoe / inc / aggro / los / gcd / proc / wipe |
   | 五人副本 | wc / dm / sm / brd / lbrs / ubrs / scholo / strat（live / undead）|
   | 团队副本 | mc / bwl / aq40 / naxx / zg / ony / kara / bt / ssc / tk / sw / icc |
   | 战场 | bg / wsg / ab / av / eots / sota / ioc |
   | 分配方式 | gdkp / sr / ms / os / roll / need / greed / lc / dkp |
   | 通用俚语 | ty / np / gg / gl / brb / omw / btw / afk / wb / gz |
   | 中文黑话 | 金团 / 包车 / 老板 / 代练 / 开荒 / 求组 / 求带 / MMM我 |

设置里改过并保存后写入配置文件；点「恢复默认」把编辑框恢复成上面这套默认提示词。

## 配置

配置保存在 `%APPDATA%\NanoTranslator\config.ini`：

```ini
[api]
key=sk-...
base_url=https://api.deepseek.com
model=deepseek-flash
system_prompt=

[ui]
pinned=true
auto_translate=true
x=1200
y=500
```

`system_prompt` 为空表示跟随内置默认提示词。也可以不写配置文件，直接用环境变量
`DEEPSEEK_API_KEY` 提供 Key。

## 实现要点

- 无边框 `Qt::Tool` + `WA_TranslucentBackground` 窗口，`QPainter` 画半透明渐变圆/圆角面板；
- `setMask()` 把收起态裁剪成圆形，圆外区域点击直接穿透到桌面；
- 面板尺寸 = 输入框文档高度 + 结果区文档高度，`QPropertyAnimation` 平滑过渡；
- 输入停顿 1.1 秒自动翻译（可在右键菜单关闭），`Enter` 立即翻译；
- 请求体：`model`、`messages`、`reasoning_effort: "high"`、`thinking: {"type":"enabled"}`、
  `stream: false`；思考模式不支持 `temperature`，故不传；
- 只解析 `choices[0].message.content`，`reasoning_content` 直接忽略；
- 过期响应按 requestId 丢弃，避免打字快时结果错位。
