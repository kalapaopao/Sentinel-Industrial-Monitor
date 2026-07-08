#pragma once
#include <string>
#include "onvif_soap.h"

struct CameraInfo {
    std::string ip;
    int onvif_port;
    std::string device_service;
    std::string media_service;
};

namespace onvif {

class OnvifCamera {
public:
    ~OnvifCamera();
    bool connect(const CameraInfo& info,
                 const std::string& user = "admin",
                 const std::string& pass = "");
    bool syncTime();
    std::string getStreamUri(int channel = 0);
    std::string connectAndGetUri(const CameraInfo& info,
                                 const std::string& user = "admin",
                                 const std::string& pass = "");

private:
    std::string soapPost(const std::string& url, const std::string& soapXml,
                          const std::string& soapAction);
    CameraInfo info_;
    std::string user_;
    std::string pass_;
    bool connected_ = false;
    DeviceDetail detail_;
};

} // namespace onvif
