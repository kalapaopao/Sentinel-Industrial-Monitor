# LAN Camera Controller

局域网相机持续取流 + 录像 + 显示工具。

## 依赖

- ONVIF: libcurl, OpenSSL
- 视频: OpenCV 4 (FFmpeg backend)
- 编译: CMake, pkg-config

## 编译

```bash
cd lan-camera
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## 运行

```bash

./lan-camera 192.168.1.10 admin ""
./test-camera "rtsp://user:pass@192.168.1.10:554/stream"

```

程序自动 ONVIF 连接 → 获取 RTSP 地址 → 持续取流 → 录像到 `output_YYYYmmdd_HHMMSS.mp4`。按 `q` 键（显示窗口）或 Ctrl+C 退出。

如果中途崩了，.hevc 保留在目录，手动 ffmpeg -i Stream_xxx.hevc -c copy output.mp4 即可恢复
