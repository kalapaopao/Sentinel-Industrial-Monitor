## probe
    读取相机参数
    编译：
        g++ -std=c++17 -o probe probe.cpp -lcurl -lssl -lcrypto
    运行：
        ./probe 192.168.1.10 admin ""
    结果：
        --- Encoder ---
        [000] 2304x1296 @ 20 fps, 2210 kbps
        [001] 800x448 @ 20 fps, 1024 kbps
        [002] 704x576 @ 1 fps, 512 kbps
        --- Imaging ---
        ExposureMode: OFF
        ExposureTime: 4000.0 s
        Gain: 0.0

## set
    调整相机参数
    编译：
        g++ -std=c++17 -o set set.cpp `pkg-config --cflags --libs opencv4` -lcurl -lcrypto -lssl
    运行：
        # 读当前值
            ./set read 192.168.1.10 admin ""

        # 写曝光为 MANUAL, 5ms, 增益 20
            ./set write 192.168.1.10 admin "" MANUAL 0.005 20

        # 再读确认
            ./set read 192.168.1.10 admin ""

        # 改分辨率（token 000: 2304x1296）
            ./set res 192.168.1.10 admin "" 000 1920 1080
        
        # 或直接看画面
            ./set show 192.168.1.10 admin ""
        
        运行结果：
```bash
nvidia@nvidia:~/code/lan-camera/test$ ./set res 192.168.1.10 admin "" 001 800 448
Set resolution failed (response: <?xml version="1.0" encoding="UTF-8"?><s:Envelope xmlns:s="http://www.w3.org/2003/05/soap-envelope" xmlns:e="http://www.w3.org/2003/05/soap-encoding" xmlns:wsa="http://www.w3.org/2005/08/addressing" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:wsaw="http://www.w3.org/2006/05/addressing/wsdl" xmlns:wsnt="http://docs.oasis-open.org/wsn/b-2" xmlns:wstop="http://docs.oasis-open.org/wsn/t-1" xmlns:wsntw="http://docs.oasis-open.org/wsn/bw-2" xmlns:wsrf-rw="http://docs.oasis-open.org/wsrf/rw-2" xmlns:wsrf-r="http://docs.oasis-open.org/wsrf/r-2" xmlns:wsrf-bf="http://docs.oasis-open.org/wsrf/bf-2" xmlns:wsdl="http://schemas.xmlsoap.org/wsdl" xmlns:wsoap12="http://schemas.xmlsoap.org/wsdl/soap12" xmlns:http="http://schemas.xmlsoap.org/wsdl/http" xmlns:d="http://schemas.xmlsoap.org/ws/2005/04/discovery" xmlns:wsadis="http://schemas.xmlsoap.org/ws/2004/08/addressing" xmlns:tt="http://www.onvif.org/ver10/schema" xmlns:tns1="http://www.onvif.org/ver10/topics" xmlns:tds="http://www.onvif.org/ver10/device/wsdl" xmlns:trt="http://www.onvif.org/ver10/media/wsdl" xmlns:tev="http://www.onvif.org/ver10/events/wsdl" xmlns:timg="http://www.onvif.org/ver20/imaging/wsdl" xmlns:tst="http://www.onvif.org/ver10/storage/wsdl" xmlns:dn="http://www.onvif.org/ver10/network/wsdl" xmlns:tr2="http://www.onvif.org/ver20/media/wsdl" xmlns:tptz="http://www.onvif.org/ver20/ptz/wsdl" xmlns:tan="http://www.onvif.org/ver20/analytics/wsdl" xmlns:axt="http://www.onvif.org/ver20/analytics" xmlns:tmd="http://www.onvif.org/ver10/deviceIO/wsdl" xmlns:ter="http://www.onvif.org/ver10/error"><s:Body><s:Fault><s:Code><s:Value>s:Sender</s:Value><s:Subcode><s:Value>ter:InvalidArgVal</s:Value><s:Subcode><s:Value>ter:ConfigModify</s:Value></s:Subcode></s:Subcode></s:Code><s:Reason><s:Text xml:lang="en">The configuration parameters are not possible to set</s:Text></s:Reason></s:Fault></s:Body></s:Envelope>)
Opening in BLOCKING MODE 
NvMMLiteOpen : Block : BlockType = 279 
NVMEDIA: Reading vendor.tegra.display-size : status: 6 
NvMMLiteBlockCreate : Block : BlockType = 279 
[ WARN:0] global /home/ubuntu/build_opencv/opencv/modules/videoio/src/cap_gstreamer.cpp (1063) open OpenCV | GStreamer warning: unable to query duration of stream
[ WARN:0] global /home/ubuntu/build_opencv/opencv/modules/videoio/src/cap_gstreamer.cpp (1100) open OpenCV | GStreamer warning: Cannot query video position: status=1, value=6, duration=-1
Recording 5 seconds to Stream_20260630_001735.hevc ...
Remuxing to Stream_20260630_001735.mp4 ...
Done: Stream_20260630_001735.mp4 (103 frames @ 20.6 fps)
```