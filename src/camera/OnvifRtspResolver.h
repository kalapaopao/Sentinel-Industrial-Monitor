#ifndef ONVIFRTSPRESOLVER_H
#define ONVIFRTSPRESOLVER_H

#include <QString>

class OnvifRtspResolver
{
public:
    struct Request {
        QString ip;
        QString username;
        QString password;
        int onvifPort = 8899;
        int profileIndex = 0;
        int timeoutMs = 3000;
    };

    struct Result {
        bool ok = false;
        QString url;
        QString error;
        int profileCount = 0;
        QString profileToken;
        QString profileName;
    };

    Result resolve(const Request &request) const;
};

#endif // ONVIFRTSPRESOLVER_H
