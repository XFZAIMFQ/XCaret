# XCaret 技术方案草案

2026-12-13 · 初始设计记录

> 实施时调整了优先级。当前默认只运行 XCaret.exe，不要求安装扩展。CLion、VS Code 和 Chrome 在本机都已经验证免插件路径。通用定位先使用 Win32、MSAA，再按环境尝试 UIA 或 Java Access Bridge。0.3.0 已移除 JetBrains 实验插件和管道通信，下文提及的插件方案仅供历史参考。标记由 Win32 分层窗口和预乘透明位图绘制。当前版本范围及实测结果见 [README](../README.md)，下文保留最初提案。

## 1. 产品范围

在文本插入光标旁显示当前输入状态，优先保证 Windows 上的 JetBrains 系列 IDE 和 VS Code 桌面版好用。首轮用 CLion、IntelliJ IDEA、VS Code 的代码编辑区验收，用标准 Win32 编辑框做对照。PyCharm 做跨产品复测。搜索框、重命名弹窗、集成终端、浏览器和其他应用分别记录覆盖情况，避免把编辑区的结果套用到整个应用。

首版只提示。保留用户现有输入习惯，不代切输入法、不改配色文件、不接管快捷键、不修改 IDE 的辅助功能设置。普通用户权限运行，不做进程注入。目标平台先定 Windows 11 x64。

## 2. 建议的工程组合

| 部分 | 选型 | 依据 |
| --- | --- | --- |
| 常驻程序 | C++20、Win32、COM、CMake Presets、Ninja、MSVC | CLion 和 VS Code 共用构建配置。直接调用窗口、输入法和辅助功能接口，常驻时不启动浏览器内核。 |
| 系统悬浮标记 | Win32 分层窗口、Direct2D / DirectWrite | 字形和图形按 DPI 缓存。光标移动时只移动小窗口，不逐帧重绘桌面。 |
| JetBrains 精确适配 | Kotlin、IntelliJ Platform SDK、Gradle，IDE 内绘制 | 由编辑器处理排版和滚动，避免跨进程换算 Java 屏幕坐标。先验证 CLion 与 IDEA。 |
| VS Code | 首选原生定位，必要时增加 TypeScript 扩展 | 先争取无需插件即可悬浮。扩展有文档位置和装饰能力，适合作为降级方案。 |
| 设置窗口 | 按需创建 WebView2，加载本地 HTML、CSS、TypeScript | 便于做实时预览和主题。关闭设置时销毁控制器。运行时缺失时仍能使用默认配置和托盘。 |

本机已发现 CLion、IDEA、VS Code、MSVC Build Tools、Windows SDK、CLion 自带的 CMake / Ninja、Node.js 和 WebView2 Runtime。未验证完整编译链。后续提供 Debug、Release 两套预设，机器路径放用户配置。无需安装 Visual Studio IDE。Kotlin 部分用 IDEA，原生部分用 CLion 或 VS Code，前端用 VS Code。首轮原型不依赖设置页。

选用 C++ 的主要依据是本地工具链和 Win32 接口占比。Rust + windows-rs 也可行，仍需处理相同的跨进程与 IDE 兼容问题。InputTip 的 [AutoHotkey 运行方式](https://inputtip.abgox.com/docs/zip-vs-exe) 和[多种光标捕获方式](https://inputtip.abgox.com/docs/tip/symbol-caret/caret-capture-mode) 有参考价值。XCaret 将捕获方式的选择留在程序内部，避免用户逐个窗口调规则。

## 3. 先验证输入状态

本机中文输入配置指向手心输入法。手心内部切到英文、切换到英文键盘、开启 Caps Lock 是三件不同的事。输入状态和光标位置独立采集，任何一方都不能仅靠按键推断。

1. 由前台窗口、GUI 线程信息取得真正的焦点窗口及其线程。读取目标线程的键盘布局，区分已知英文布局和中文输入配置。布局只提供一部分证据。
2. 对焦点窗口用 [ImmGetDefaultIMEWnd](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetdefaultimewnd) 获取默认 IME 窗口。通过带超时的消息，实验性查询 WM_IME_CONTROL 的 IMC_GETOPENSTATUS 和 IMC_GETCONVERSIONMODE。比较打开状态和[转换模式位](https://learn.microsoft.com/en-us/windows/win32/intl/ime-conversion-mode-values)。这些查询在第三方 TSF 输入法上的可用性需实测，消息返回 0 本身不能证明当前为英文。
3. 分别采样手心中文、手心英文、美式英文键盘，在同一窗口内切换、跨窗口切换、鼠标点状态栏切换，核对状态码能否稳定区分。Caps Lock 作为独立标志读取，验证本进程未获焦时读值是否更新。先保留原始结果，再根据实测建立手心映射。
4. 若两种模式返回值相同，检查手心可公开读取的模式指示或辅助功能属性。若仍无法区分，报告“当前输入法模式不可用”，隐藏不可靠标记。不能用猜测、按 Shift 翻转布尔值或沿用上一窗口状态来填补。将此项作为继续投入完整 UI 前的决策点。

每次焦点变化递增序号并立即隐藏旧标记。后台采样携带序号、目标窗口和时间戳，过期结果丢弃。焦点变化马上查，编辑中先试 50 ms 一次轻量状态检查，空闲时降频，重新活动立即刷新。静止光标下切换输入法也必须能更新。位置不随状态定时器反复遍历 UIA 树。

## 4. 分平台定位

### JetBrains 系列

CLion、IDEA 等使用 IntelliJ Platform 编辑器。编辑器自己维护光标和视觉排版，系统不一定能看到对应的 Win32 插入光标。JVM 的关联主要体现在这里。优先验证一个共用的小插件，同时用系统探针测无插件时能覆盖哪些区域。

- 插件在 IDE 事件分发线程上取活动编辑器的主光标，用 [CaretModel 和 VisualPosition](https://plugins.jetbrains.com/docs/intellij/coordinates-system.html) 及 [Editor.visualPositionToXY](https://github.com/JetBrains/intellij-community/blob/master/platform/editor-ui-api/src/com/intellij/openapi/editor/Editor.java) 得到内容组件内的位置。多光标只跟主光标。
- 监听光标、可见区域、焦点、布局和编辑器释放事件。把内容组件坐标转换到同一窗口的分层面板，在编辑器可见范围内画不可聚焦、鼠标命中始终为空的小标记。验证软换行、折叠、行内提示、字号变化、拆分窗口、代码补全。避开占位式 inlay，保持代码排版稳定。
- 由 Windows 程序推送状态和视觉参数，光标移动在 IDE 内完成。管道读写在后台，断连立即撤掉标记，释放监听器。仅使用平台通用 API，按目标 IDE 的 build 运行 Plugin Verifier 和真机测试。
- 无插件时先走通用路径。若用户希望免插件，再评估 [Java Access Bridge](https://inputtip.abgox.com/docs/tip/symbol-caret/use-inputtip-in-jetbrains) 的 getCaretLocation。当前 CLion 和 IDEA 的 JBR 目录含桥接 DLL，仍需验证启用状态和返回坐标。首版不自动修改 Java 配置或开启[屏幕阅读器模式](https://www.jetbrains.com/help/idea/accessibility.html)，后者会影响 IDE 交互。

### VS Code 桌面版

优先用下节的系统路径，分别记录代码编辑区、查找框、终端在默认设置下是否能返回稳定位置。尤其检查空行、行尾、滚动、窗口缩放和中文组词期间，排除固定停在左上角的伪光标。

若系统定位不稳定，试作本地 UI 扩展，用主选区 active、选区变化和活动编辑器变化驱动 [setDecorations](https://code.visualstudio.com/api/references/vscode-api#TextEditor)。先验证零宽装饰能否显示小点、换行与输入时是否引发位移。若装饰影响排版，就只保留可选状态栏提示，并把该场景记为未实现光标跟随。扩展需在本地运行，避免远程工作区连接到远端的输入法。

公开 API 提供文档行列，未发现通用的光标屏幕像素坐标接口。扩展[不能直接访问编辑器 DOM](https://code.visualstudio.com/api/extension-capabilities/overview)。不按字符数乘以字号推算，不修改 VS Code 内部文件。参考项目 [InputTip for VSCode](https://github.com/abgox/InputTip-for-VSCode) 采用改变颜色的路线，无法证明独立浮标一定可用。

### 系统通用路径

1. 用进程外 SetWinEventHook 监听前台、焦点、[光标位置变化](https://learn.microsoft.com/en-us/windows/win32/winauto/event-constants)及显示、隐藏事件。回调仅投递任务，合并积压更新。缺少事件时仅针对活动编辑器按需短时补查。
2. 优先读 [GetGUIThreadInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getguithreadinfo) 的 hwndCaret 和 rcCaret。按光标所属窗口把客户区逻辑坐标映射为屏幕物理坐标。拒绝无效句柄、不可见位置和与前台不匹配的结果。
3. 在独立 [COM MTA 工作线程](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-threading)上试 UI Automation 的 TextPattern2.GetCaretRange，检查活动标志，再尝试 TextPattern.GetSelection。空范围的 [GetBoundingRectangles](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationtextrange-getboundingrectangles) 可能为空。可在克隆范围上探测相邻字符边界，方向、换行或空行无法判定时放弃。只取几何信息，不取正文。再评估 MSAA 的 OBJID_CARET。
4. 屏幕叠层使用 Per-Monitor V2、无激活工具窗口、[分层窗口鼠标穿透](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features)。换屏重算比例和边界，支持负坐标。已识别密码框、失焦、离屏或定位失效时隐藏，不回退到鼠标位置。

### 显示权与通信

常驻程序维护唯一的输入状态。插件通过仅限本机当前用户的命名管道订阅，消息只含协议版本、会话号、状态、样式和显示权信息。禁止发送源码、文件路径、窗口标题和按键内容。先在 Windows 下打通 Java 与命名管道的连接和断开测试。

同一焦点只允许一方绘制。IDE 插件确认编辑区获焦且能绘制后申请显示权，主程序核对前台进程和会话，撤下系统浮标再授权。焦点进入其他控件时释放，前台变化、心跳超时或断连时撤销。VS Code 扩展宿主和窗口可能属于不同进程，试验阶段使用明确的每应用互斥模式，不直接按扩展宿主 PID 认领窗口。

## 5. 交互草案

- 默认在插入光标上方留 3 DIP，显示约 5 DIP 的小圆点，中文用青色、英文用灰色，大写锁定用向上箭头。切换时短暂展开为“中 / 英 / ⇪”，约 600 ms 后缩回。提供常显文字、仅中文、仅切换时提示。颜色、尺寸和时长均为待试用的初值。
- 坐标直接跟随，不加拖尾。靠近顶部时尝试下方。候选框和补全框的边界可获得时避让，无法判断时优先收起文字，只保留小标记。重点检查上一行代码是否被遮挡。
- 左键托盘打开单页设置，右键提供暂停或恢复、设置、退出。页面顶部为可输入的代码预览，下面依次是样式、显示时机、应用适配。改动即时预览，自动保存，可一键恢复默认。常用操作不进二级菜单。
- 适配页显示当前应用、定位来源、状态识别是否可用及具体失败原因。诊断默认关闭，启用后只在内存保留有限的时间、状态码和位置数据。配置按用户保存在本机，带版本号。

## 6. 开发顺序与通过条件

| 阶段 | 交付 | 继续条件 |
| --- | --- | --- |
| P0 可行性 | 一个原生诊断小程序，画十字定位点并显示状态码。同步试做最小 JetBrains 插件验证主光标位置。 | 手心中英可稳定区分。明确 CLion、IDEA、VS Code 默认配置下各自可用的定位方式和缺口。VS Code 失败时先验证装饰方案，再决定能否满足体验。 |
| P1 日用原型 | 常驻程序、托盘开关、原生小圆点、JetBrains 插件状态通信，按 P0 结果选用 VS Code 方案。 | 两类 IDE 编辑区通过跟随、切换和失焦测试。无重复浮标，无抢焦点和输入位移。 |
| P2 交互 | 设置页、实时预览、外观预设、应用开关、适配诊断。 | 一次打开设置即可完成常规调整，重启保留，关闭设置后释放 WebView2。 |
| P3 扩展验证 | PyCharm、输入框与终端、其他桌面应用、混合 DPI、性能和安装包。 | 发布各场景实测兼容表，标明需要插件、仅降级提示或暂不可用的情况。 |

首轮验收建议在每个目标编辑器中完成以下测试，数字是设计目标，尚无实测数据。

- 手心中英、英文键盘、Caps Lock 来回切换至少 30 次，覆盖键盘、点击切换和窗口切换。记录误判、未知、漏报次数。活跃时模式变化到可见提示的 P95 目标小于 100 ms，静止时单独测。
- 连续输入、方向键、鼠标定位、滚动、折行、行尾、空行、折叠、分屏、多个光标、候选框和补全框。关注标记是否随主光标走、是否干扰输入或改变换行。活动时位置跟随 P95 目标小于 50 ms。
- 在 100% 和 150% 缩放屏幕之间移动窗口，覆盖副屏在主屏左侧。切到设置、桌面、密码框、权限更高的窗口，模拟插件断连与 UIA 超时，确保旧标记不残留。
- 分别记录关闭设置后的空闲 CPU、工作集、持续输入负载和 IDE 响应。自动化测试覆盖状态映射、焦点序号、坐标转换、显示权和配置迁移，真实输入行为由桌面实测确认。
