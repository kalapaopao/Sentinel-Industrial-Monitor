# TL3576NanoQmlMonitor 本次开发汇报

更新时间：2026-07-04 00:31

## 1. 本次目标

本次主要处理两个问题：

1. 首页 UI 和 Figma 原版相比不工整，卡片、底部文字、日志区都有偏移。
2. 双击已连接摄像头 slot 后进入的详情页也需要统一成同一套视觉比例和布局。

最终采用的方向是：保留 Figma 原始 1920x1080 设计坐标，不再手工重新排版，然后按 1440x900 窗口做统一缩放。当前缩放因子为：

```qml
viewScale = Math.min(root.width / 1920, root.height / 1080) * 0.94
```

这样可以保持 Figma 原版的间距、卡片比例和整体秩序，同时比原始 1920x1080 视觉稿略小一些，适合 1440x900 窗口查看。

## 2. 本次完成内容

### 首页 Overview

- 将首页从之前的手工坐标，改为 Figma 原版 1920x1080 坐标体系。
- 使用 Figma 导出的 `header.png`、`footer.png` 作为视觉底图。
- 8 个摄像头 slot 使用 Figma 原始坐标：

```text
第一行 x: 38, 504, 972, 1436
第二行 x: 38, 506, 972, 1438
第一行 y: 103, 102, 104, 103
第二行 y: 448.2, 449.2, 449.2, 449.2
```

- 修复 footer 静态日志残影：Figma footer 图片里原本带有示例日志，所以增加真实日志区域遮罩，只显示当前程序的 `logModel`。
- 保留加号添加摄像头、减号释放摄像头、双击已连接 slot 进入详情页的交互。

### 摄像头 slot

- 已连接状态下也保留白色卡片底板，避免画面和标题区看起来悬空。
- 给标题区增加白色覆盖层，避免 Figma PNG 中的示例文字和动态通道名叠影。
- 保持摄像头画面在 slot 内 `PreserveAspectCrop` 适配显示。

### 详情页 MonitorDetail

- 双击已连接 slot 后可以进入详情页。
- 详情页也改成 1920x1080 设计坐标 + 1440x900 缩放方案。
- 左侧显示实时摄像头画面。
- 右侧改成干净的三块信息面板：
  - 通道状态；
  - TL3576 -> Nano -> TL3576 的识别/通讯流程；
  - 设备连接详情。
- 右侧不再直接使用带内容的 Figma 整图，避免静态文字和动态文字重叠。

## 3. 之前遇到的问题、尝试和最终解决方式

### 问题一：程序一开始看起来像卡死、空白

尝试过：

- 给 Qt Creator 项目运行环境添加 `QML2_IMPORT_PATH`、`QT_PLUGIN_PATH`。
- 写单独的 bat 启动脚本。
- 直接运行 exe 观察是否能打开。

后来发现：

- 只改运行环境并不能解决根因。
- 空白/异常退出需要同时检查 QML 加载、Qt 插件路径、FFmpeg DLL、运行日志。
- 单独 bat 反而会增加排查变量，不适合放进项目里作为主要方案。

有效方案：

- 在 `main.cpp` 增加 `runtime.log` 日志输出。
- 用 Qt Creator 自身的 Kit 运行项目。
- 使用 `--probe-camera` 做最小化验证：启动完整 QML，自动打开默认摄像头，自动退出。

经验：

> Qt Quick 程序打不开时，不要只盯着界面；先让程序把 QML 加载、库路径、摄像头连接状态写到日志里。日志比“看起来卡死”可靠。

### 问题二：网络摄像头能连接但画面不显示

尝试过：

- 直接照搬 TL3576 上的 GStreamer/MPP 思路。
- 在 Windows 上尝试 FFmpeg 打开 RTSP。
- 先用低延迟参数减少缓存。

遇到的问题：

- Windows 不能直接使用 TL3576 上的 MPP/GStreamer 硬件解码路径。
- 摄像头 H.265 码流在过低延迟参数下容易出现：

```text
Could not find ref with POC
Error constructing the frame RPS
```

有效方案：

- Windows 端使用 FFmpeg。
- 优先使用 `d3d11va` 硬解码，失败再回退。
- RTSP 使用 TCP。
- 放宽 FFmpeg 的 probe、analyze、reorder queue 和 max delay 参数，不再极端追求零缓存。
- 在 worker 内统一 resize 到 `640x360` 后交给 QML slot 显示。

当前验证结果：

```text
decoder backend = d3d11va
source = QSize(2304, 1296)
target = QSize(640, 360)
decoded frame 1
decoded frame 50
decoded frame 100
```

经验：

> 工业摄像头 RTSP/H.265 更重要的是稳定解码。过度低延迟会破坏参考帧重排，导致 RPS/POC 错误。先稳定出图，再逐步优化延迟。

### 问题三：首页 UI 越改越不像 Figma 原版

尝试过：

- 手工重画卡片、按钮、日志区。
- 按视觉感觉调整 x/y。
- 使用部分 Figma PNG 做卡片背景。

问题原因：

- Figma 原版是 1920x1080，之前页面虽然也用 1920 画布，但 slot 坐标是手工写的：

```text
旧坐标 x: 110, 564, 1018, 1472
旧坐标 y: 118 / 518
```

- Figma 原版坐标实际是：

```text
原版 x: 38, 504, 972, 1436 ...
原版 y: 103 / 448 ...
```

- 坐标体系不一致，所以卡片、标题、footer 都会看起来歪。

有效方案：

- 不再靠目测重排。
- 直接读取 `stitch_demo/qt_quick3` 中 Figma 导出的坐标。
- 保留 1920x1080 设计画布，再统一缩放到 1440x900。

经验：

> 从 Figma 导出的 QML 不能只“看起来参考一下”。真正要对齐，应该保留原始设计坐标体系，然后做整体缩放。手工重排很容易越调越歪。

### 问题四：详情页右侧有重影和错位

尝试过：

- 直接使用 Figma 导出的右侧面板 PNG。
- 在 PNG 上叠加动态文字。

问题原因：

- Figma 右侧面板 PNG 里已经带有静态文字和示例内容。
- 动态文字再叠上去，就会出现重影和压线。

有效方案：

- 对于带内容的整图，不再直接作为动态面板底图。
- 只复用 Figma 的尺寸、间距、圆角和色彩。
- 面板内容全部用 QML 动态绘制。

经验：

> Figma 静态 PNG 可以当背景，但如果它自带文字，就不适合再叠动态文字。动态业务页面最好只复用无文字底板，或者用 QML 重建面板。

### 问题五：命令行 Release 编译失败

现象：

```text
undefined reference to `__imp___argc'
```

原因：

- 命令行 PATH 中 `C:/msys64/ucrt64` 的 linker 抢在 Qt MinGW 前面。
- 导致 Qt 6.10.2 MinGW 13.1 的对象文件和 MSYS2 UCRT linker 混用。

有效方案：

- 不修改系统环境变量。
- 只在当前 PowerShell 命令中临时设置 PATH：

```powershell
$env:PATH='D:\mySoftware\Qt\Tools\mingw1310_64\bin;D:\mySoftware\Qt\6.10.2\mingw_64\bin;' + $env:PATH
mingw32-make -f Makefile.Debug -j4
```

经验：

> Qt Creator 能编译，不代表外部命令行也一定用同一套工具链。Windows 上如果同时装了 MSYS2/Qt MinGW，要优先检查 `ld.exe` 来自哪里。

## 4. 修改文件

- `qml/pages/OverviewPage.qml`
  - 改为 Figma 1920x1080 坐标体系；
  - 统一按 1440x900 缩放；
  - 使用 Figma header/footer 资源；
  - 修复 8 个 slot 的坐标；
  - 修复 footer 静态日志残影。

- `qml/components/CameraSlot.qml`
  - 增加已连接状态下的白色卡片底；
  - 增加标题区白色遮罩；
  - 保持摄像头画面在 slot 内自适应裁切显示。

- `qml/pages/MonitorDetailPage.qml`
  - 重做详情页为同一套 Figma 比例坐标；
  - 增加实时画面、通道状态、识别流程、设备连接详情；
  - 修复右侧静态图重影问题。

- `qml.qrc`
  - 增加 Figma header/footer 和详情页相关资源。

- `README_本次开发汇报.md`
  - 重写本次开发、问题复盘、经验总结和验收说明。

## 5. 新增文件

没有新增项目文件。

## 6. 删除文件

没有删除项目文件。

说明：本次过程中只更新了已有文件。临时截图保存到了系统临时目录 `%TEMP%`，不属于项目文件。

## 7. 执行过的命令

只读查阅：

```powershell
Get-ChildItem -Force E:\study\TL3576NanoQmlMonitor
Get-ChildItem -Recurse -File E:\study\TL3576NanoQmlMonitor\qml
Get-Content -Raw -Encoding UTF8 qml/pages/OverviewPage.qml
Get-Content -Raw -Encoding UTF8 qml/pages/MonitorDetailPage.qml
Get-Content -Raw -Encoding UTF8 qml/components/CameraSlot.qml
Select-String / rg 查找 Figma 导出坐标和资源引用
```

实际操作：

```powershell
D:\mySoftware\Qt\6.10.2\mingw_64\bin\qmake.exe ..\..\TL3576NanoQmlMonitor.pro
```

```powershell
$env:PATH='D:\mySoftware\Qt\Tools\mingw1310_64\bin;D:\mySoftware\Qt\6.10.2\mingw_64\bin;' + $env:PATH
D:\mySoftware\Qt\Tools\mingw1310_64\bin\mingw32-make.exe -f Makefile.Debug -j4
```

```powershell
$env:PATH='D:\mySoftware\Qt\Tools\mingw1310_64\bin;D:\mySoftware\Qt\6.10.2\mingw_64\bin;D:\shared folders\CamStream\build-msvc;' + $env:PATH
E:\study\TL3576NanoQmlMonitor\build\Desktop_Qt_6_10_2_MinGW_64_bit-Debug\debug\TL3576NanoQmlMonitor.exe --probe-camera
```

验证辅助：

```powershell
Start-Process TL3576NanoQmlMonitor.exe
Win32 SetForegroundWindow / CopyFromScreen 截取窗口布局
```

## 8. 编译、运行与测试情况

### 编译

Debug 编译通过。

```text
debug\TL3576NanoQmlMonitor.exe 生成成功
FFmpeg DLL 已复制到 debug 输出目录
```

Release 曾经在命令行失败，原因是 PATH 混用了 MSYS2 UCRT linker，不是本次 QML 修改导致。Qt Creator 使用正确 Kit 时不应受这个命令行 PATH 问题影响。

### 运行

已执行：

```text
TL3576NanoQmlMonitor.exe --probe-camera
```

结果：

```text
Application starting
Qt version: 6.10.2
Probe camera mode enabled
decoder backend = d3d11va
source = QSize(2304, 1296)
target = QSize(640, 360)
decoded frame 1 / 50 / 100
```

### UI 验证

已进行窗口截图检查：

- 首页 8 个 slot 能在窗口内完整显示；
- footer 静态日志残影已清掉；
- 双击已连接 slot 可进入详情页；
- 详情页左侧显示实时摄像头画面；
- 详情页右侧不再有静态文字重影。

## 9. 风险点与未完成内容

- 当前 UI 以 1440x900 为主要目标做了缩放；如果以后要适配 1920x1080、1366x768、触摸屏等，需要再做响应式策略。
- 首页 header/footer 使用 Figma PNG，因此按钮视觉是静态图，只有我额外覆盖 MouseArea 的位置才有交互。后续如果要让所有按钮都有真实 hover/pressed 状态，建议逐步把 header/footer 拆成纯 QML 控件。
- 详情页右侧流程目前是 UI 占位逻辑，TL3576 和 Nano 的真实 TCP 任务状态还没有接入。
- 摄像头验证基于当前网络摄像头 `192.168.1.10:554`。如果换摄像头品牌或 URL 规则，可能需要调整 RTSP URL 生成方式。

## 10. 验收方式

1. 用 Qt Creator 打开：

```text
E:\study\TL3576NanoQmlMonitor\TL3576NanoQmlMonitor.pro
```

2. 选择 Kit：

```text
Desktop Qt 6.10.2 MinGW 64-bit
Debug
```

3. 重新构建并运行。

4. 首页验收：

- 窗口大小为 1440x900；
- 8 个 slot 排列工整；
- 卡片底部标题、加号按钮没有明显错位；
- footer 日志区没有静态残影；
- 点击空 slot 的加号，会弹出摄像头配置对话框。

5. 摄像头验收：

使用当前参数：

```text
ip: 192.168.1.10
用户名: admin
密码: 空
端口: 554
码流: 主码流
传输: TCP
```

预期结果：

- slot 内出现实时画面；
- 日志中出现 `Live stream started`；
- `runtime.log` 中出现 `decoder backend = d3d11va`；
- 画面 resize 到 `640x360` 后显示到 slot。

6. 详情页验收：

- 双击已经显示画面的 slot；
- 页面进入详情页；
- 左侧显示大画面；
- 右侧三块信息面板不重叠；
- 点击“返回概览”回到首页；
- 点击“释放通道”释放当前摄像头并返回首页。
