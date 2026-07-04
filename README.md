# TL3576NanoQmlMonitor

TL3576NanoQmlMonitor 是一个基于 Qt Quick/QML 的工业监控上位机原型项目，用于后续实现 TL3576 开发板与 Nano 开发板之间的 TCP 通讯、识别流程协同，以及多路网络摄像头画面管理。

当前版本重点完成了上位机 UI、网络摄像头 RTSP 预览、8 路摄像头 slot 管理和双击进入监控详情页的基础流程。

## 项目定位

本项目面向以下使用场景：

1. TL3576 开发板进行初次识别。
2. TL3576 通过 TCP 触发 Nano 开发板继续处理。
3. Nano 完成二次识别后，将识别结果返回 TL3576。
4. 上位机展示设备状态、摄像头画面、运行日志和后续识别流程状态。

当前 TCP 识别流程状态仍是 UI 占位，后续需要接入真实通讯协议和识别结果数据。

## 当前已实现功能

- Qt Quick/QML 上位机主界面。
- 1440x900 目标窗口布局。
- 8 个网络摄像头展示 slot。
- 每个 slot 支持添加、释放和状态展示。
- 点击 slot 加号弹出摄像头配置对话框。
- 支持 RTSP 网络摄像头预览。
- Windows 下使用 FFmpeg 打开 RTSP 流。
- 优先使用 D3D11VA 硬解码。
- 将摄像头画面 resize 到 640x360 后显示到 slot。
- 双击已连接的 slot 进入监控详情页。
- 详情页显示大画面、通道状态、识别流程占位和设备连接详情。
- 运行日志控制台。
- 程序运行日志输出到 `runtime.log`，方便排查 QML、插件、摄像头和解码问题。

## 技术栈

- Qt Quick / QML
- C++17
- Qt Network
- FFmpeg
- RTSP over TCP
- D3D11VA 硬解码，Windows
- TL3576 交叉编译环境预留

## 目录结构

```text
TL3576NanoQmlMonitor/
├── main.cpp
├── TL3576NanoQmlMonitor.pro
├── qml.qrc
├── README.md
├── README_本次开发汇报.md
├── qml/
│   ├── Main.qml
│   ├── components/
│   │   ├── AppButton.qml
│   │   ├── CameraConfigDialog.qml
│   │   ├── CameraSlot.qml
│   │   └── LabeledInput.qml
│   └── pages/
│       ├── OverviewPage.qml
│       └── MonitorDetailPage.qml
├── src/
│   └── camera/
│       ├── CameraController.*
│       ├── CameraImageProvider.*
│       ├── FfmpegRtspWorker.h
│       ├── FfmpegRtspWorker_win.cpp
│       └── FfmpegRtspWorker_stub.cpp
└── stitch_demo/
    └── qt_quick3/
        └── Figma 导出的 QML 和图片资源
```

## 关键模块说明

### `qml/Main.qml`

应用入口 QML，负责：

- 页面切换；
- slot 数据模型；
- 日志模型；
- 摄像头配置对话框；
- QML 与 `CameraController` 的交互。

### `qml/pages/OverviewPage.qml`

首页概览页面，负责：

- 显示 8 个摄像头 slot；
- 显示运行日志；
- 处理添加摄像头、释放摄像头、双击进入详情页等交互。

该页面使用 Figma 原始 1920x1080 坐标体系，再按 1440x900 目标窗口统一缩放。

### `qml/components/CameraSlot.qml`

单个摄像头展示卡片，负责：

- 显示空置、连接中、在线、异常状态；
- 显示摄像头实时画面；
- 提供加号/减号按钮；
- 双击已连接画面进入详情页。

### `qml/pages/MonitorDetailPage.qml`

摄像头详情页，负责：

- 显示当前 slot 的大画面；
- 显示通道状态；
- 显示 TL3576 -> Nano -> TL3576 识别流程占位；
- 显示设备连接信息；
- 显示当前通道日志。

### `src/camera/CameraController.*`

摄像头控制器，负责：

- 接收 QML 传入的摄像头配置；
- 创建和管理摄像头 worker；
- 提供 QML 图片源；
- 发送 slot 状态、日志和画面刷新信号。

### `src/camera/FfmpegRtspWorker_win.cpp`

Windows 下的 RTSP 解码 worker，负责：

- 使用 FFmpeg 打开 RTSP 流；
- 使用 TCP 传输；
- 优先使用 D3D11VA 硬解码；
- 将解码后的画面转换为 QImage；
- resize 到目标尺寸后发送给 `CameraController`。

### `src/camera/FfmpegRtspWorker_stub.cpp`

非 Windows 平台的占位实现。

TL3576 上后续需要替换或扩展为适合 RK3576/TL3576 环境的解码方案，例如 GStreamer、MPP 或板端已有视频链路。

## 默认摄像头参数

当前默认测试摄像头参数：

```text
IP: 192.168.1.10
用户名: admin
密码: 空
端口: 554
码流: 主码流
传输方式: TCP
显示 resize: 640x360
```

当前生成的 RTSP URL 形式类似：

```text
rtsp://192.168.1.10:554/user=admin&password=&channel=1&stream=0.sdp?
```

不同品牌摄像头的 RTSP URL 规则可能不同，后续如果更换摄像头，需要调整 URL 生成逻辑。

## Windows 开发环境

当前项目在以下环境中验证：

```text
Qt: 6.10.2
Kit: Desktop Qt 6.10.2 MinGW 64-bit
Compiler: MinGW 13.1 64-bit
FFmpeg: win64 shared build
```

项目文件中 Windows 依赖路径：

```qmake
INCLUDEPATH += "D:/shared folders/CamStream/third_party/ffmpeg_extract/ffmpeg-master-latest-win64-gpl-shared/include"

LIBS += -L"D:/shared folders/CamStream/third_party/ffmpeg_extract/ffmpeg-master-latest-win64-gpl-shared/lib"

FFMPEG_DLL_DIR = "D:/shared folders/CamStream/build-msvc"
```

如果本机路径不同，需要修改 `TL3576NanoQmlMonitor.pro` 中对应路径。

## 构建方式

推荐使用 Qt Creator：

1. 打开 `TL3576NanoQmlMonitor.pro`。
2. 选择 `Desktop Qt 6.10.2 MinGW 64-bit`。
3. 选择 Debug。
4. 执行重新构建。
5. 运行项目。

命令行 Debug 构建示例：

```powershell
cd E:\study\TL3576NanoQmlMonitor\build\Desktop_Qt_6_10_2_MinGW_64_bit-Debug

$env:PATH='D:\mySoftware\Qt\Tools\mingw1310_64\bin;D:\mySoftware\Qt\6.10.2\mingw_64\bin;' + $env:PATH

D:\mySoftware\Qt\6.10.2\mingw_64\bin\qmake.exe ..\..\TL3576NanoQmlMonitor.pro

D:\mySoftware\Qt\Tools\mingw1310_64\bin\mingw32-make.exe -f Makefile.Debug -j4
```

注意：如果系统中同时安装了 MSYS2，命令行构建时需要确认 Qt MinGW 的 `bin` 位于 PATH 前面，否则可能出现 linker 混用问题。

## 运行方式

Qt Creator 中直接运行即可。

运行后可以：

1. 在首页点击空 slot 的加号。
2. 输入摄像头 IP、用户名、端口、码流和传输方式。
3. 确认后等待画面显示。
4. 双击已连接 slot 进入详情页。
5. 点击返回概览回到首页。
6. 点击释放通道关闭当前摄像头。

## 摄像头自检

程序支持一个简单的摄像头 probe 模式：

```powershell
TL3576NanoQmlMonitor.exe --probe-camera
```

该模式会：

1. 启动完整 QML；
2. 使用默认参数打开 slot 0；
3. 等待摄像头出帧；
4. 约 9 秒后自动退出。

运行日志会写入 exe 同目录下的：

```text
runtime.log
```

典型成功日志：

```text
Probe camera mode enabled
CameraController::openSlot parsed config ip = "192.168.1.10" port = 554 user = "admin" mainStream = true tcp = true target = QSize(640, 360)
FfmpegRtspWorker decoder backend = "d3d11va" source = QSize(2304, 1296) target = QSize(640, 360)
FfmpegRtspWorker decoded frame 1 slot = 0 image size = QSize(640, 360)
```

## TL3576 交叉编译说明

项目文件中保留了 TL3576 SDK 构建提示：

```bash
source /home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/environment
/home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/sysroots/x86_64-linux/bin/qmake
make
```

需要注意：

- Windows 下使用的是 FFmpeg + D3D11VA。
- TL3576 板端不能直接使用 Windows 的 `FfmpegRtspWorker_win.cpp`。
- 板端后续应根据 sysroot 中的实际库选择 GStreamer、MPP 或 FFmpeg 方案。
- 当前 `FfmpegRtspWorker_stub.cpp` 是非 Windows 占位实现，后续需要替换为 TL3576 真实解码实现。

## 后续开发计划

### 1. TL3576 与 Nano TCP 通讯

建议后续增加独立通讯模块，例如：

```text
src/tcp/
├── BoardTcpClient.*
├── BoardTcpServer.*
├── RecognitionProtocol.*
└── RecognitionSession.*
```

建议流程：

```text
TL3576 初次识别
    ↓
TL3576 通过 TCP 发送触发消息给 Nano
    ↓
Nano 执行二次识别
    ↓
Nano 通过 TCP 返回识别结果
    ↓
TL3576 汇总结果并上报给上位机 UI
```

### 2. 摄像头对象池

当前 UI 已有 8 个 slot，后续可以把摄像头 worker 管理进一步对象池化：

- slot 空闲；
- slot 分配中；
- slot 连接中；
- slot 在线；
- slot 异常；
- slot 释放中。

### 3. 多摄像头性能优化

后续如果同时接入多路摄像头，需要重点验证：

- 多路 RTSP 连接稳定性；
- 硬解码资源占用；
- UI 刷新频率；
- QImage 拷贝开销；
- slot 缩略图帧率限制；
- 详情页大画面与首页缩略图的刷新策略。

### 4. UI 组件化

当前首页部分使用 Figma PNG 作为视觉资源。后续如果需要更强交互和自适应能力，建议逐步将 header、footer、按钮、日志控制台拆成纯 QML 组件。

## 已知风险

- 当前重点适配 1440x900，其他分辨率需要继续验收。
- 当前 TCP 通讯流程只是 UI 占位，还没有接入真实协议。
- Windows 摄像头解码已验证，TL3576 板端解码链路仍需单独实现。
- 不同摄像头品牌的 RTSP URL 规则可能不同。
- 如果命令行构建混用了 MSYS2 linker，可能出现链接错误，应优先使用 Qt Creator Kit 构建。

## 相关文档

- `README_本次开发汇报.md`：记录最近一次开发过程、遇到的问题、尝试过的方案、最终解决方式和验收记录。
