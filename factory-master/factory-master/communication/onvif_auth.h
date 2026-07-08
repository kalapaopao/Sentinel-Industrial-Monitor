#pragma once
#include <string>
#include <sstream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <cstdio>
#include <openssl/sha.h>
#include <openssl/rand.h>
#include "onvif_soap.h"

namespace onvif {

inline std::string base64Encode(const unsigned char* data, size_t len) {
    static const char* table =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((len + 2) / 3 * 4);
    for (size_t i = 0; i < len; i += 3) {
        unsigned int val = (unsigned int)data[i] << 16;
        if (i + 1 < len) val |= (unsigned int)data[i + 1] << 8;
        if (i + 2 < len) val |= data[i + 2];
        out += table[(val >> 18) & 0x3F];
        out += table[(val >> 12) & 0x3F];
        out += (i + 1 < len) ? table[(val >> 6) & 0x3F] : '=';
        out += (i + 2 < len) ? table[val & 0x3F] : '=';
    }
    return out;
}

inline std::vector<unsigned char> randomBytes(int count) {
    std::vector<unsigned char> buf(count);
    RAND_bytes(buf.data(), count);
    return buf;
}

inline std::string getUtcCreated() {
    time_t now = time(nullptr);
    struct tm utc;
    gmtime_r(&now, &utc);
    char buf[32];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
             utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
             utc.tm_hour, utc.tm_min, utc.tm_sec);
    return buf;
}

// Build WS-Security header for ONVIF UsernameToken authentication
inline std::string buildSecurityHeader(const std::string& username,
                                        const std::string& password) {
    auto nonce = randomBytes(16);
    std::string nonceB64 = base64Encode(nonce.data(), nonce.size());

    std::string created = getUtcCreated();

    // PasswordDigest = Base64(SHA1(nonce + created + password))
    std::vector<unsigned char> input;
    input.insert(input.end(), nonce.begin(), nonce.end());
    input.insert(input.end(), created.begin(), created.end());
    input.insert(input.end(), password.begin(), password.end());

    unsigned char sha1_out[SHA_DIGEST_LENGTH];
    SHA1(input.data(), input.size(), sha1_out);
    std::string digestB64 = base64Encode(sha1_out, SHA_DIGEST_LENGTH);

    std::ostringstream xml;
    xml << "<wsse:Security"
        << " xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\""
        << " xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\""
        << " s:mustUnderstand=\"true\">\n"
        << "  <wsse:UsernameToken wsu:Id=\"UsernameToken-1\">\n"
        << "    <wsse:Username>" << xmlEscape(username) << "</wsse:Username>\n"
        << "    <wsse:Password Type=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-username-token-profile-1.0#PasswordDigest\">"
        << digestB64 << "</wsse:Password>\n"
        << "    <wsse:Nonce EncodingType=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-soap-message-security-1.0#Base64Binary\">"
        << nonceB64 << "</wsse:Nonce>\n"
        << "    <wsu:Created>" << created << "</wsu:Created>\n"
        << "  </wsse:UsernameToken>\n"
        << "</wsse:Security>";
    return xml.str();
}

} // namespace onvif
