#include <cstdio>
#include <string>
#include <chrono>
#include <iostream>
#include "onvif_camera.h"
#include "tools/Display/ImageViewer.hpp"
#include "tools/Display/VideoRecorder.hpp"
#include "tools/Display/StreamRecorder.hpp"
#include "config.hpp"
#include "tools/log/logger.hpp"
#include "function.hpp"

int main(int argc, char* argv[]) {
    setbuf(stdout, NULL);
    setbuf(stderr, NULL);

    std::string ip    = argc > 1 ? argv[1] : "192.168.1.10";
    std::string user  = argc > 2 ? argv[2] : "admin";
    std::string pass  = argc > 3 ? argv[3] : "";
    CameraInfo info{ip, 8899,
        "http://" + ip + ":8899/onvif/device_service",
        "http://" + ip + ":8899/onvif/media_service"};

    onvif::OnvifCamera cam;
    auto cfg = rm_auto_aim::Config::load("../common/config.yaml");
    rm_auto_aim::ArmorProcessor processor(cfg.Detector);

    std::string rtsp_url = cam.connectAndGetUri(info, user, pass);
    if (rtsp_url.empty()) return 1;

    Tools::StreamRecorder streamRec(rtsp_url);
    std::string pipeline = streamRec.buildPipeline();

    cv::VideoCapture cap(pipeline, cv::CAP_GSTREAMER);
    if (!cap.isOpened()) { fprintf(stderr, "Open RTSP failed\n"); return 1; }

    cv::Mat frame;
    
    if (!cap.read(frame)) { fprintf(stderr, "No frame\n"); return 1; }

    double fps = cap.get(cv::CAP_PROP_FPS);
    if (fps <= 0 || fps > 120) fps = 20;

    Tools::VideoRecorder rec(frame.cols, frame.rows, fps);
    Tools::ImageViewer disp("Camera");
    while (disp.isRunning()) {
        // cap.read(frame); // 包含grab和retrieve
        bool ret = cap.grab();
        if (!ret) break;
        cap.retrieve(frame);
        if (frame.empty()) break;

        auto start = std::chrono::steady_clock::now();
        processor.armors_function(frame);
        auto end = std::chrono::steady_clock::now();
        auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::cout << "Armor processing time: " << duration_ms.count() << " ms" << std::endl;

        rec.recordFrame(frame);
        disp.displayFPS(frame);
        disp.showFrame(frame);
    }

    cap.release();
    cv::destroyAllWindows();

    return 0;
}
