#include <cstdio>
#include <string>
#include <sstream>
#include <chrono>
#include <ctime>
#include <opencv2/opencv.hpp>
#include <curl/curl.h>
#include "../communication/onvif_soap.h"
#include "../communication/onvif_auth.h"

static size_t writeCb(void* buf, size_t sz, size_t n, void* dst) {
    ((std::string*)dst)->append((char*)buf, sz * n);
    return sz * n;
}

static std::string myEnvelope(const std::string& body,
                               const std::string& security = "") {
    std::ostringstream xml;
    xml << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        << "<s:Envelope xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\"\n"
        << "  xmlns:a=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\"\n"
        << "  xmlns:tds=\"http://www.onvif.org/ver10/device/wsdl\"\n"
        << "  xmlns:trt=\"http://www.onvif.org/ver10/media/wsdl\"\n"
        << "  xmlns:tt=\"http://www.onvif.org/ver10/schema\"\n"
        << "  xmlns:timg=\"http://www.onvif.org/ver20/imaging/wsdl\"\n"
        << "  xmlns:dn=\"http://www.onvif.org/ver10/network/wsdl\"\n"
        << "  xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\"\n"
        << "  xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">\n";
    if (!security.empty())
        xml << "  <s:Header>\n" << security << "\n  </s:Header>\n";
    xml << "  <s:Body>\n" << body << "\n  </s:Body>\n"
        << "</s:Envelope>";
    return xml.str();
}

static std::string soapPost(const std::string& url, const std::string& xml) {
    CURL* curl = curl_easy_init();
    if (!curl) return {};
    std::string resp;
    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Content-Type: application/soap+xml; charset=utf-8");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, xml.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)xml.size());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_perform(curl);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);
    return resp;
}

static std::string extractBetween(const std::string& xml,
                                   const std::string& start,
                                   const std::string& end) {
    auto s = xml.find(start);
    if (s == std::string::npos) return {};
    s += start.size();
    auto e = xml.find(end, s);
    return (e == std::string::npos) ? "" : xml.substr(s, e - s);
}

static std::string extractTag(const std::string& xml, const std::string& tag) {
    auto start = xml.find('<' + tag + '>');
    if (start != std::string::npos) {
        start += tag.size() + 2;
        auto end = xml.find("</", start);
        return (end != std::string::npos) ? xml.substr(start, end - start) : "";
    }
    auto pos = xml.find(':' + tag + '>');
    if (pos == std::string::npos) return {};
    auto ts = xml.rfind('<', pos);
    if (ts == std::string::npos) return {};
    auto close = xml.find('>', ts);
    if (close == std::string::npos) return {};
    start = close + 1;
    auto end = xml.find("</", start);
    return (end != std::string::npos) ? xml.substr(start, end - start) : "";
}

static void showRtsp(const std::string& ip, const std::string& user,
                      const std::string& pass) {
    std::string url = "rtsp://" + user + ":" + pass + "@" + ip + ":554/stream";
    auto now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    char name[64];
    strftime(name, sizeof(name), "Stream_%Y%m%d_%H%M%S", localtime(&now));
    std::string hevc = std::string(name) + ".hevc";
    std::string mp4  = std::string(name) + ".mp4";

    std::string pipeline =
        "rtspsrc location=\"" + url + "\""
        " latency=0 drop-on-latency=true protocols=tcp ! "
        "rtph265depay ! h265parse ! tee name=t "
        "t.src_0 ! queue ! nvv4l2decoder ! nvvidconv ! "
        "video/x-raw,format=BGRx ! videoconvert ! "
        "video/x-raw,format=BGR ! appsink "
        "t.src_1 ! queue qos=false max-size-buffers=0 "
        "max-size-time=0 max-size-bytes=0 ! filesink location=" + hevc;

    cv::VideoCapture cap(pipeline, cv::CAP_GSTREAMER);
    if (!cap.isOpened()) { fprintf(stderr, "Open RTSP failed\n"); return; }
    printf("Recording 5 seconds to %s ...\n", hevc.c_str());

    int total = 0;
    auto t0 = std::chrono::steady_clock::now();
    while (true) {
        cv::Mat frame;
        if (!cap.read(frame) || frame.empty()) break;
        total++;
        auto elapsed = std::chrono::steady_clock::now() - t0;
        if (elapsed > std::chrono::seconds(5)) break;
    }
    cap.release();

    printf("Remuxing to %s ...\n", mp4.c_str());
    std::string cmd = "ffmpeg -y -i " + hevc + " -c copy " + mp4 + " 2>/dev/null";
    if (system(cmd.c_str()) == 0) {
        remove(hevc.c_str());
        printf("Done: %s (%d frames @ %.1f fps)\n", mp4.c_str(), total, total / 5.0);
    } else {
        printf("Remux failed, keeping %s\n", hevc.c_str());
    }
}

static int doRead(const std::string& ip, const std::string& user, const std::string& pass) {
    std::string device = "http://" + ip + ":8899/onvif/device_service";
    std::string media  = "http://" + ip + ":8899/onvif/media_service";
    auto sec = onvif::buildSecurityHeader(user, pass);

    auto resp = soapPost(device, myEnvelope(
        "<tds:GetCapabilities><tds:Category>All</tds:Category></tds:GetCapabilities>", sec));

    std::string imaging;
    auto im = extractBetween(resp, "<tt:Imaging>", "</tt:Imaging>");
    if (!im.empty()) {
        auto xa = extractBetween(im, "<tt:XAddr>", "</tt:XAddr>");
        if (!xa.empty()) imaging = xa;
    }

    // 编码器
    resp = soapPost(media, myEnvelope("<trt:GetVideoEncoderConfigurations/>", sec));
    printf("--- Encoder ---\n");
    size_t off = 0;
    while (true) {
        auto f = resp.find("<trt:Configurations ", off);
        if (f == std::string::npos) {
            f = resp.find("<trt:Configurations>", off);
            if (f == std::string::npos) break;
        }
        auto ts = resp.find("token=\"", f);
        std::string tok;
        if (ts != std::string::npos && ts < resp.find('>', f)) {
            ts += 7;
            auto te = resp.find('"', ts);
            tok = resp.substr(ts, te - ts);
        }
        auto close = resp.find("</trt:Configurations>", f);
        if (close == std::string::npos) break;
        std::string seg = resp.substr(f, close - f);
        printf("  [%s] %sx%s @ %s fps, %s kbps\n",
               tok.c_str(),
               extractTag(seg, "Width").c_str(),
               extractTag(seg, "Height").c_str(),
               extractTag(seg, "FrameRateLimit").c_str(),
               extractTag(seg, "BitrateLimit").c_str());
        off = close + 1;
    }

    // 曝光/增益
    if (imaging.empty()) { printf("Imaging: NOT SUPPORTED\n"); return 0; }
    resp = soapPost(media, myEnvelope("<trt:GetVideoSources/>", sec));
    std::string src;
    auto p = resp.find("token=\"");
    if (p != std::string::npos) {
        p += 7;
        src = resp.substr(p, resp.find('"', p) - p);
    }
    if (src.empty()) { printf("No video source\n"); return 0; }
    resp = soapPost(imaging, myEnvelope(
        "<timg:GetImagingSettings>"
        "<timg:VideoSourceToken>" + src + "</timg:VideoSourceToken>"
        "</timg:GetImagingSettings>", sec));
    printf("--- Imaging ---\n");
    printf("  ExposureMode: %s\n",  extractTag(resp, "Mode").c_str());
    printf("  ExposureTime: %s s\n", extractTag(resp, "ExposureTime").c_str());
    printf("  Gain: %s\n",          extractTag(resp, "Gain").c_str());
    return 0;
}

static int doWrite(const std::string& ip, const std::string& user, const std::string& pass,
                   const std::string& mode, float time, float gain) {
    std::string device = "http://" + ip + ":8899/onvif/device_service";
    std::string media  = "http://" + ip + ":8899/onvif/media_service";
    auto sec = onvif::buildSecurityHeader(user, pass);

    // 先 probe 找 imaging 地址
    auto resp = soapPost(device, myEnvelope(
        "<tds:GetCapabilities><tds:Category>All</tds:Category></tds:GetCapabilities>", sec));
    std::string imaging;
    auto im = extractBetween(resp, "<tt:Imaging>", "</tt:Imaging>");
    if (!im.empty()) {
        auto xa = extractBetween(im, "<tt:XAddr>", "</tt:XAddr>");
        if (!xa.empty()) imaging = xa;
    }
    if (imaging.empty()) { fprintf(stderr, "No Imaging service\n"); return 1; }

    // 拿 video source token
    resp = soapPost(media, myEnvelope("<trt:GetVideoSources/>", sec));
    std::string src;
    auto p = resp.find("token=\"");
    if (p != std::string::npos) {
        p += 7;
        src = resp.substr(p, resp.find('"', p) - p);
    }
    if (src.empty()) { fprintf(stderr, "No video source\n"); return 1; }

    // 构建设置 XML
    std::ostringstream body;
    body << "<timg:SetImagingSettings ForcePersistence=\"true\">\n"
         << "  <timg:VideoSourceToken>" << src << "</timg:VideoSourceToken>\n"
         << "  <timg:ImagingSettings>\n"
         << "    <tt:Exposure>\n"
         << "      <tt:Mode>" << mode << "</tt:Mode>\n"
         << "      <tt:ExposureTime>" << time << "</tt:ExposureTime>\n"
         << "    </tt:Exposure>\n"
         << "    <tt:Gain>" << gain << "</tt:Gain>\n"
         << "  </timg:ImagingSettings>\n"
         << "</timg:SetImagingSettings>";

    resp = soapPost(imaging, myEnvelope(body.str(), sec));
    if (resp.find("Fault") != std::string::npos)
        printf("Set failed (response: %s)\n", resp.c_str());
    else
        printf("Set OK\n");
    showRtsp(ip, user, pass);
    return 0;
}

static int doRes(const std::string& ip, const std::string& user, const std::string& pass,
                 const std::string& token, int w, int h) {
    std::string media = "http://" + ip + ":8899/onvif/media_service";
    auto sec = onvif::buildSecurityHeader(user, pass);

    // 先读当前编码配置完整内容
    auto resp = soapPost(media, myEnvelope("<trt:GetVideoEncoderConfigurations/>", sec));
    auto f = resp.find("token=\"" + token + "\"");
    if (f == std::string::npos) { fprintf(stderr, "Token %s not found\n", token.c_str()); return 1; }
    // 找到该配置的开始标签
    auto cfg_start = resp.rfind("<trt:Configurations", f);
    if (cfg_start == std::string::npos) { fprintf(stderr, "Parse error\n"); return 1; }
    auto cfg_end = resp.find("</trt:Configurations>", cfg_start);
    if (cfg_end == std::string::npos) { fprintf(stderr, "Parse error\n"); return 1; }
    std::string seg = resp.substr(cfg_start, cfg_end - cfg_start);

    // 替换宽高
    auto oldW = extractTag(seg, "Width");
    auto oldH = extractTag(seg, "Height");
    auto oldFr = extractTag(seg, "FrameRateLimit");
    auto oldBr = extractTag(seg, "BitrateLimit");
    auto oldQual = extractTag(seg, "Quality");
    auto oldEnc = extractTag(seg, "Encoding");
    auto oldName = extractTag(seg, "Name");

    // 构造回写 XML
    std::ostringstream body;
    body << "<trt:SetVideoEncoderConfiguration>\n"
         << "  <trt:Configuration token=\"" << token << "\">\n"
         << "    <tt:Name>" << oldName << "</tt:Name>\n"
         << "    <tt:UseCount>1</tt:UseCount>\n"
         << "    <tt:Encoding>" << oldEnc << "</tt:Encoding>\n"
         << "    <tt:Resolution>\n"
         << "      <tt:Width>" << w << "</tt:Width>\n"
         << "      <tt:Height>" << h << "</tt:Height>\n"
         << "    </tt:Resolution>\n"
         << "    <tt:Quality>" << oldQual << "</tt:Quality>\n"
         << "    <tt:RateControl>\n"
         << "      <tt:FrameRateLimit>" << oldFr << "</tt:FrameRateLimit>\n"
         << "      <tt:EncodingInterval>0</tt:EncodingInterval>\n"
         << "      <tt:BitrateLimit>" << oldBr << "</tt:BitrateLimit>\n"
         << "    </tt:RateControl>\n"
         << "    <tt:SessionTimeout>PT10S</tt:SessionTimeout>\n"
         << "  </trt:Configuration>\n"
         << "  <trt:ForcePersistence>true</trt:ForcePersistence>\n"
         << "</trt:SetVideoEncoderConfiguration>";

    resp = soapPost(media, myEnvelope(body.str(), sec));
    if (resp.find("Fault") != std::string::npos)
        printf("Set resolution failed (response: %s)\n", resp.c_str());
    else
        printf("Resolution set to %dx%d\n", w, h);
    showRtsp(ip, user, pass);
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage:\n");
        printf("  %s read  ip user pass                           — 读当前值\n", argv[0]);
        printf("  %s write ip user pass mode time gain            — 写曝光/增益，写完显示画面\n", argv[0]);
        printf("  %s res   ip user pass token width height        — 改分辨率，改完显示画面\n", argv[0]);
        printf("  %s show  ip user pass                            — 直接显示画面\n", argv[0]);
        return 1;
    }
    std::string cmd = argv[1];
    if (cmd == "read" && argc >= 5)
        return doRead(argv[2], argv[3], argv[4]);
    if (cmd == "write" && argc >= 8)
        return doWrite(argv[2], argv[3], argv[4], argv[5],
                       std::stof(argv[6]), std::stof(argv[7]));
    if (cmd == "res" && argc >= 8)
        return doRes(argv[2], argv[3], argv[4], argv[5],
                     std::stoi(argv[6]), std::stoi(argv[7]));
    if (cmd == "show" && argc >= 5) {
        showRtsp(argv[2], argv[3], argv[4]);
        return 0;
    }
    fprintf(stderr, "Bad args\n");
    return 1;
}
