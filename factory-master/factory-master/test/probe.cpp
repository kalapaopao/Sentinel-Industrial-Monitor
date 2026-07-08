#include <cstdio>
#include <string>
#include <curl/curl.h>
#include "../communication/onvif_soap.h"
#include "../communication/onvif_auth.h"

static size_t writeCb(void* buf, size_t sz, size_t n, void* dst) {
    ((std::string*)dst)->append((char*)buf, sz * n);
    return sz * n;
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
                                   const std::string& startTag,
                                   const std::string& endTag) {
    auto s = xml.find(startTag);
    if (s == std::string::npos) return {};
    s += startTag.size();
    auto e = xml.find(endTag, s);
    if (e == std::string::npos) return {};
    return xml.substr(s, e - s);
}

static std::string extractXmlTag(const std::string& xml, const std::string& tag) {
    // try <tag> and :tag> variants
    auto start = xml.find('<' + tag + '>');
    if (start != std::string::npos) {
        start += tag.size() + 2;
        auto end = xml.find("</", start);
        return (end != std::string::npos) ? xml.substr(start, end - start) : "";
    }
    auto pos = xml.find(':' + tag + '>');
    if (pos == std::string::npos) return {};
    auto tag_start = xml.rfind('<', pos);
    if (tag_start == std::string::npos) return {};
    auto close = xml.find('>', tag_start);
    if (close == std::string::npos) return {};
    start = close + 1;
    auto end = xml.find("</", start);
    return (end != std::string::npos) ? xml.substr(start, end - start) : "";
}

int main(int argc, char* argv[]) {
    if (argc < 4) { fprintf(stderr, "Usage: %s ip user pass\n", argv[0]); return 1; }
    std::string ip = argv[1], user = argv[2], pass = argv[3];
    std::string device = "http://" + ip + ":8899/onvif/device_service";
    std::string media  = "http://" + ip + ":8899/onvif/media_service";

    auto sec = onvif::buildSecurityHeader(user, pass);

    // 1. GetCapabilities → 找 imaging 服务 URL
    auto resp = soapPost(device, onvif::buildEnvelope(
        "<tds:GetCapabilities><tds:Category>All</tds:Category></tds:GetCapabilities>", sec));

    // parse imaging service: <tt:Imaging><tt:XAddr>url</tt:XAddr></tt:Imaging>
    std::string imaging;
    {
        auto im = extractBetween(resp, "<tt:Imaging>", "</tt:Imaging>");
        if (!im.empty()) {
            auto xa = extractBetween(im, "<tt:XAddr>", "</tt:XAddr>");
            if (!xa.empty()) {
                imaging = xa;
                printf("Imaging service: %s\n\n", imaging.c_str());
            }
        }
    }
    if (imaging.empty())
        printf("Imaging: NOT SUPPORTED\n\n");

    // 2. 编码器配置 → 分辨率
    resp = soapPost(media, onvif::buildEnvelope(
        "<trt:GetVideoEncoderConfigurations/>", sec));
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
        // find closing </trt:Configurations>
        auto close = resp.find("</trt:Configurations>", f);
        if (close == std::string::npos) break;
        std::string seg = resp.substr(f, close - f);
        auto w = extractXmlTag(seg, "Width");
        auto h = extractXmlTag(seg, "Height");
        auto fr = extractXmlTag(seg, "FrameRateLimit");
        auto br = extractXmlTag(seg, "BitrateLimit");
        printf("  [%s] %sx%s @ %s fps, %s kbps\n",
               tok.c_str(), w.c_str(), h.c_str(), fr.c_str(), br.c_str());
        off = close + 1;
    }

    // 3. 曝光/增益
    if (!imaging.empty()) {
        // 获取视频源 token
        resp = soapPost(media, onvif::buildEnvelope(
            "<trt:GetVideoSources/>", sec));
        std::string src;
        auto p = resp.find("token=\"");
        if (p != std::string::npos) {
            p += 7;
            auto e = resp.find('"', p);
            src = resp.substr(p, e - p);
        }
        if (!src.empty()) {
            resp = soapPost(imaging, onvif::buildEnvelope(
                "<timg:GetImagingSettings>"
                "<timg:VideoSourceToken>" + src + "</timg:VideoSourceToken>"
                "</timg:GetImagingSettings>", sec));
            printf("--- Imaging ---\n");
            printf("  ExposureMode: %s\n",   extractXmlTag(resp, "Mode").c_str());
            printf("  ExposureTime: %s s\n", extractXmlTag(resp, "ExposureTime").c_str());
            printf("  Gain: %s\n",           extractXmlTag(resp, "Gain").c_str());
        }
    }
    return 0;
}
