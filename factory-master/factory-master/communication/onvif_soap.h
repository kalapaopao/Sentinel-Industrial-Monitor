#pragma once
#include <string>
#include <sstream>
#include <vector>


namespace onvif {

inline std::string xmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out += c;
        }
    }
    return out;
}

inline std::string extractXmlTag(const std::string& xml, const std::string& tagName) {
    auto start = xml.find('<' + tagName + '>');
    if (start != std::string::npos) {
        start += tagName.length() + 2;
        auto end = xml.find("</", start);
        return (end != std::string::npos) ? xml.substr(start, end - start) : "";
    }
    auto pos = xml.find(':' + tagName + '>');
    if (pos == std::string::npos) return {};
    auto tag_start = xml.rfind('<', pos);
    if (tag_start == std::string::npos) return {};
    auto close = xml.find('>', tag_start);
    if (close == std::string::npos) return {};
    start = close + 1;
    auto end = xml.find("</", start);
    if (end == std::string::npos) return {};
    return xml.substr(start, end - start);
}

inline std::string buildEnvelope(const std::string& body,
                                  const std::string& securityHeader = "") {
    std::ostringstream xml;
    xml << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        << "<s:Envelope xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\"\n"
        << "  xmlns:a=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\"\n"
        << "  xmlns:tds=\"http://www.onvif.org/ver10/device/wsdl\"\n"
        << "  xmlns:trt=\"http://www.onvif.org/ver10/media/wsdl\"\n"
        << "  xmlns:tt=\"http://www.onvif.org/ver10/schema\"\n"
        << "  xmlns:dn=\"http://www.onvif.org/ver10/network/wsdl\"\n"
        << "  xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\"\n"
        << "  xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">\n";
    if (!securityHeader.empty())
        xml << "  <s:Header>\n" << securityHeader << "\n  </s:Header>\n";
    xml << "  <s:Body>\n" << body << "\n  </s:Body>\n"
        << "</s:Envelope>";
    return xml.str();
}

inline std::string buildGetDeviceInfo(const std::string& security) {
    return buildEnvelope("    <tds:GetDeviceInformation/>", security);
}

inline std::string buildSetSystemDateAndTime(const std::string& security,
                                               bool utc,
                                               int year, int month, int day,
                                               int hour, int min, int sec) {
    std::ostringstream body;
    body << "    <tds:SetSystemDateAndTime>\n"
         << "      <tds:DateTimeType>" << (utc ? "Manual" : "NTP") << "</tds:DateTimeType>\n"
         << "      <tds:DaylightSavings>false</tds:DaylightSavings>\n"
         << "      <tds:UTCDateTime>\n"
         << "        <tt:Time>\n"
         << "          <tt:Hour>" << hour << "</tt:Hour>\n"
         << "          <tt:Minute>" << min << "</tt:Minute>\n"
         << "          <tt:Second>" << sec << "</tt:Second>\n"
         << "        </tt:Time>\n"
         << "        <tt:Date>\n"
         << "          <tt:Year>" << year << "</tt:Year>\n"
         << "          <tt:Month>" << month << "</tt:Month>\n"
         << "          <tt:Day>" << day << "</tt:Day>\n"
         << "        </tt:Date>\n"
         << "      </tds:UTCDateTime>\n"
         << "    </tds:SetSystemDateAndTime>";
    return buildEnvelope(body.str(), security);
}

inline std::string buildGetProfiles(const std::string& security) {
    return buildEnvelope("    <trt:GetProfiles/>", security);
}

inline std::string buildGetStreamUri(const std::string& security,
                                      const std::string& profile_token,
                                      const std::string& protocol) {
    std::ostringstream body;
    body << "    <trt:GetStreamUri>\n"
         << "      <trt:StreamSetup>\n"
         << "        <tt:Stream>RTP-Unicast</tt:Stream>\n"
         << "        <tt:Transport>\n"
         << "          <tt:Protocol>" << protocol << "</tt:Protocol>\n"
         << "        </tt:Transport>\n"
         << "      </trt:StreamSetup>\n"
         << "      <trt:ProfileToken>" << xmlEscape(profile_token) << "</trt:ProfileToken>\n"
         << "    </trt:GetStreamUri>";
    return buildEnvelope(body.str(), security);
}

struct DeviceDetail {
    std::string manufacturer;
    std::string model;
    std::string firmware;
    std::string serial;
    std::string hardware;
};

inline DeviceDetail parseDeviceInfo(const std::string& xml) {
    DeviceDetail d;
    d.manufacturer = extractXmlTag(xml, "Manufacturer");
    d.model = extractXmlTag(xml, "Model");
    d.firmware = extractXmlTag(xml, "FirmwareVersion");
    d.serial = extractXmlTag(xml, "SerialNumber");
    d.hardware = extractXmlTag(xml, "HardwareId");
    return d;
}

struct ProfileInfo {
    std::string token;
    std::string name;
};

inline std::vector<ProfileInfo> parseProfiles(const std::string& xml) {
    std::vector<ProfileInfo> profiles;
    size_t pos = 0;
    while (true) {
        auto found = xml.find("Profiles ", pos);
        if (found == std::string::npos) break;
        while (found > 0 && xml[found - 1] != '<') --found;
        auto tok_pos = xml.find("token=\"", found);
        if (tok_pos != std::string::npos) {
            tok_pos += 7;
            auto tok_end = xml.find('"', tok_pos);
            if (tok_end != std::string::npos) {
                ProfileInfo p;
                p.token = xml.substr(tok_pos, tok_end - tok_pos);
                p.name = extractXmlTag(xml.substr(found), "Name");
                profiles.push_back(p);
            }
        }
        auto close = xml.find('>', found);
        pos = (close != std::string::npos) ? close + 1 : found + 1;
    }
    return profiles;
}

inline std::string parseUri(const std::string& xml) {
    return extractXmlTag(xml, "Uri");
}

} // namespace onvif
