#include "OnvifRtspResolver.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QEventLoop>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>

namespace {

QString xmlEscape(QString text)
{
    text.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    text.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    text.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    text.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    text.replace(QLatin1Char('\''), QStringLiteral("&apos;"));
    return text;
}

QString xmlUnescape(QString text)
{
    text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return text;
}

QByteArray randomBytes(int size)
{
    QByteArray bytes(size, Qt::Uninitialized);
    for (int i = 0; i < size; ++i) {
        bytes[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));
    }
    return bytes;
}

QString createdUtc()
{
    return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss'Z'"));
}

QString securityHeader(const QString &username, const QString &password)
{
    if (username.isEmpty()) {
        return QString();
    }

    const QByteArray nonce = randomBytes(16);
    const QString created = createdUtc();
    QByteArray digestInput;
    digestInput.append(nonce);
    digestInput.append(created.toUtf8());
    digestInput.append(password.toUtf8());

    const QByteArray digest = QCryptographicHash::hash(digestInput, QCryptographicHash::Sha1).toBase64();
    return QStringLiteral(
        "<wsse:Security xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\" "
        "xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\" "
        "s:mustUnderstand=\"true\">"
        "<wsse:UsernameToken wsu:Id=\"UsernameToken-1\">"
        "<wsse:Username>%1</wsse:Username>"
        "<wsse:Password Type=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-username-token-profile-1.0#PasswordDigest\">%2</wsse:Password>"
        "<wsse:Nonce EncodingType=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-soap-message-security-1.0#Base64Binary\">%3</wsse:Nonce>"
        "<wsu:Created>%4</wsu:Created>"
        "</wsse:UsernameToken>"
        "</wsse:Security>")
        .arg(xmlEscape(username),
             QString::fromLatin1(digest),
             QString::fromLatin1(nonce.toBase64()),
             created);
}

QString envelope(const QString &body, const QString &security)
{
    QString header;
    if (!security.isEmpty()) {
        header = QStringLiteral("<s:Header>%1</s:Header>").arg(security);
    }

    return QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<s:Envelope xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\" "
        "xmlns:a=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\" "
        "xmlns:tds=\"http://www.onvif.org/ver10/device/wsdl\" "
        "xmlns:trt=\"http://www.onvif.org/ver10/media/wsdl\" "
        "xmlns:tt=\"http://www.onvif.org/ver10/schema\" "
        "xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\" "
        "xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">"
        "%1<s:Body>%2</s:Body></s:Envelope>")
        .arg(header, body);
}

QString tagText(const QString &xml, const QString &tagName)
{
    const QRegularExpression re(QStringLiteral("<(?:\\w+:)?%1\\b[^>]*>(.*?)</(?:\\w+:)?%1>")
                                    .arg(QRegularExpression::escape(tagName)),
                                QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = re.match(xml);
    return match.hasMatch() ? xmlUnescape(match.captured(1).trimmed()) : QString();
}

struct Profile {
    QString token;
    QString name;
};

QList<Profile> parseProfiles(const QString &xml)
{
    QList<Profile> profiles;
    const QRegularExpression re(QStringLiteral("<(?:\\w+:)?Profiles\\b[^>]*\\btoken=\"([^\"]+)\"[^>]*>(.*?)</(?:\\w+:)?Profiles>"),
                                QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator it = re.globalMatch(xml);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        Profile profile;
        profile.token = match.captured(1);
        profile.name = tagText(match.captured(2), QStringLiteral("Name"));
        profiles.append(profile);
    }
    return profiles;
}

bool postSoap(const QUrl &url,
              const QString &body,
              int timeoutMs,
              QByteArray *response,
              QString *error)
{
    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/soap+xml; charset=utf-8"));

    QNetworkReply *reply = manager.post(request, body.toUtf8());
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(qMax(500, timeoutMs));
    loop.exec();

    const bool timedOut = !timer.isActive();
    timer.stop();
    if (timedOut) {
        if (error) {
            *error = QStringLiteral("ONVIF request timed out: %1").arg(url.toString());
        }
        reply->deleteLater();
        return false;
    }

    if (reply->error() != QNetworkReply::NoError) {
        if (error) {
            *error = reply->errorString();
        }
        reply->deleteLater();
        return false;
    }

    if (response) {
        *response = reply->readAll();
    }
    reply->deleteLater();
    return true;
}

} // namespace

OnvifRtspResolver::Result OnvifRtspResolver::resolve(const Request &request) const
{
    Result result;
    if (request.ip.trimmed().isEmpty()) {
        result.error = QStringLiteral("ONVIF IP is empty.");
        return result;
    }

    const QString mediaUrl = QStringLiteral("http://%1:%2/onvif/media_service")
                                 .arg(request.ip.trimmed())
                                 .arg(request.onvifPort);
    const QString security = securityHeader(request.username, request.password);

    QByteArray profilesResponse;
    if (!postSoap(QUrl(mediaUrl),
                  envelope(QStringLiteral("<trt:GetProfiles/>"), security),
                  request.timeoutMs,
                  &profilesResponse,
                  &result.error)) {
        return result;
    }

    const QList<Profile> profiles = parseProfiles(QString::fromUtf8(profilesResponse));
    result.profileCount = profiles.size();
    if (profiles.isEmpty()) {
        result.error = QStringLiteral("ONVIF returned no media profiles.");
        return result;
    }

    const int index = qBound(0, request.profileIndex, profiles.size() - 1);
    result.profileToken = profiles.at(index).token;
    result.profileName = profiles.at(index).name;

    const QString getStreamUriBody = QStringLiteral(
        "<trt:GetStreamUri>"
        "<trt:StreamSetup>"
        "<tt:Stream>RTP-Unicast</tt:Stream>"
        "<tt:Transport><tt:Protocol>RTSP</tt:Protocol></tt:Transport>"
        "</trt:StreamSetup>"
        "<trt:ProfileToken>%1</trt:ProfileToken>"
        "</trt:GetStreamUri>")
        .arg(xmlEscape(result.profileToken));

    QByteArray uriResponse;
    if (!postSoap(QUrl(mediaUrl),
                  envelope(getStreamUriBody, security),
                  request.timeoutMs,
                  &uriResponse,
                  &result.error)) {
        return result;
    }

    result.url = tagText(QString::fromUtf8(uriResponse), QStringLiteral("Uri"));
    result.ok = !result.url.isEmpty();
    if (!result.ok) {
        result.error = QStringLiteral("ONVIF GetStreamUri returned no RTSP URI.");
    }
    return result;
}
