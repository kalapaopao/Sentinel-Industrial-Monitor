#include "onvif_camera.h"
#include "onvif_auth.h"
#include <cstdio>
#include <chrono>
#include <curl/curl.h>

namespace onvif {

static size_t writeCb(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}

static int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string OnvifCamera::soapPost(const std::string& url,
                                   const std::string& soapXml,
                                   const std::string& soapAction) {
    CURL* curl = curl_easy_init();
    if (!curl) return {};

    std::string response;
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers,
        "Content-Type: application/soap+xml; charset=utf-8");

    if (!soapAction.empty()) {
        std::string action = "SOAPAction: \"http://www.onvif.org/ver10/"
            + std::string(soapAction.find("device") != std::string::npos
                          ? "device/wsdl/" : "media/wsdl/")
            + soapAction + "\"";
        headers = curl_slist_append(headers, action.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, soapXml.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)soapXml.size());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK)
        fprintf(stderr, "SOAP call %s failed: %s\n", soapAction.c_str(), curl_easy_strerror(res));

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return response;
}

OnvifCamera::~OnvifCamera() {}

bool OnvifCamera::connect(const CameraInfo& info,
                           const std::string& user,
                           const std::string& pass) {
    info_ = info;
    user_ = user;
    pass_ = pass;

    auto sec = buildSecurityHeader(user, pass);
    auto resp = soapPost(info.device_service,
                          buildGetDeviceInfo(sec), "GetDeviceInformation");

    if (resp.empty() || resp.find("Fault") != std::string::npos) {
        fprintf(stderr, "ONVIF connect failed to %s\n", info.ip.c_str());
        return false;
    }

    detail_ = parseDeviceInfo(resp);
    connected_ = true;
    printf("Connected: %s %s (sn: %s)\n",
           detail_.manufacturer.c_str(), detail_.model.c_str(),
           detail_.serial.c_str());
    return true;
}

bool OnvifCamera::syncTime() {
    auto sec = buildSecurityHeader(user_, pass_);
    time_t t = nowMs() / 1000;
    struct tm utc;
    gmtime_r(&t, &utc);

    auto resp = soapPost(info_.device_service,
        buildSetSystemDateAndTime(sec, true,
            utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
            utc.tm_hour, utc.tm_min, utc.tm_sec),
        "SetSystemDateAndTime");

    bool ok = resp.find("Fault") == std::string::npos;
    printf("%s - Time %s\n", info_.ip.c_str(), ok ? "synced" : "sync failed");
    return ok;
}

std::string OnvifCamera::getStreamUri(int channel) {
    auto sec = buildSecurityHeader(user_, pass_);

    auto profiles = parseProfiles(
        soapPost(info_.media_service, buildGetProfiles(sec), "GetProfiles"));

    if (profiles.empty()) {
        fprintf(stderr, "No RTSP URL\n");
        return {};
    }

    int idx = channel < (int)profiles.size() ? channel : 0;
    return parseUri(soapPost(info_.media_service,
        buildGetStreamUri(sec, profiles[idx].token, "RTSP"), "GetStreamUri"));
}

std::string OnvifCamera::connectAndGetUri(const CameraInfo& info,
                                           const std::string& user,
                                           const std::string& pass) {
    if (!connect(info, user, pass)) return {};
    syncTime();
    return getStreamUri();
}

} // namespace onvif
