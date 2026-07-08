#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <chrono>
#include <iostream>
#include <opencv2/opencv.hpp>
#include <csignal>
#include "config.hpp"
#include "function.hpp"

static volatile sig_atomic_t g_running = 1;
static char g_hevc_path[256] = {};
void handle_sigint(int) { g_running = 0; }

static void remux_to_mp4(const char* src) {
    std::string dst = std::string(src);
    auto pos = dst.rfind('.');
    if (pos != std::string::npos) dst = dst.substr(0, pos);
    dst += ".mp4";

    std::cout << "\nRemuxing to " << dst << " ..." << std::endl;
    std::string cmd = "ffmpeg -y -i \"" + std::string(src)
                    + "\" -c copy \"" + dst + "\" 2>/dev/null";
    int ret = system(cmd.c_str());
    if (ret == 0) {
        remove(src);
        std::cout << "Done: " << dst << std::endl;
    } else {
        std::cerr << "Remux failed, keeping " << src << std::endl;
    }
}

int main(int argc, char* argv[]) {
    setbuf(stdout, NULL);
    setbuf(stderr, NULL);

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <rtsp_url>\n", argv[0]);
        return 1;
    }
    std::string rtsp_url = argv[1];

    auto now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    char name[64];
    strftime(name, sizeof(name), "Stream_%Y%m%d_%H%M%S.hevc", localtime(&now));

    std::string pipeline =
        "rtspsrc location=\"" + rtsp_url + "\""
        " latency=0 drop-on-latency=true protocols=tcp ! "
        "rtph265depay ! h265parse ! tee name=t "
        "t.src_0 ! queue ! nvv4l2decoder ! nvvidconv ! "
        "video/x-raw,format=BGRx ! videoconvert ! "
        "video/x-raw,format=BGR ! appsink "
        "t.src_1 ! queue qos=false max-size-buffers=0 "
        "max-size-time=0 max-size-bytes=0 ! filesink location=" + std::string(name);

    cv::VideoCapture cap(pipeline, cv::CAP_GSTREAMER);
    if (!cap.isOpened()) {
        fprintf(stderr, "Open RTSP failed\n");
        return 1;
    }

    strcpy(g_hevc_path, name);
    printf("Recording raw H.265 stream to %s\n", name);

    cv::Mat frame;
    int frame_count = 0;
    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);

    auto cfg = rm_auto_aim::Config::load("../common/config.yaml");
    rm_auto_aim::ArmorProcessor processor(cfg.Detector);

    while (g_running) {
        auto t0 = std::chrono::steady_clock::now();
        bool ret = cap.grab();
        auto t1 = std::chrono::steady_clock::now();
        if (!ret) {
            fprintf(stderr, "grab failed at frame %d\n", frame_count);
            break;
        }
        cap.retrieve(frame);
        auto t2 = std::chrono::steady_clock::now();

        if (frame.empty()) break;

        processor.armors_function(frame);

        auto wait_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
        auto decode_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
        std::cout << "wait: " << wait_ms << " ms, decode: " << decode_ms << " ms" << std::endl;

        cv::imshow("Camera", frame);
        int key = cv::waitKey(1);
        if (key == 'q' || key == 'Q') break;

        frame_count++;
    }

    cap.release();
    cv::destroyAllWindows();
    printf("Total frames: %d\n", frame_count);

    if (g_hevc_path[0]) remux_to_mp4(g_hevc_path);

    return 0;
}
