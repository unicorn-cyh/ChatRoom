#include "protocol.h"

#include <QDateTime>
#include <QJsonDocument>

namespace ChatProtocol {

QByteArray encode(const QJsonObject &message)
{
    QByteArray data = QJsonDocument(message).toJson(QJsonDocument::Compact);
    data.append('\n');
    return data;
}

QJsonObject decode(const QByteArray &line, QString *errorMessage)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (errorMessage)
            *errorMessage = QStringLiteral("JSON 格式错误：%1").arg(parseError.errorString());
        return QJsonObject();
    }

    if (!document.isObject()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("消息必须是 JSON 对象");
        return QJsonObject();
    }

    const QJsonObject message = document.object();
    if (message.value(QStringLiteral("type")).toString().isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("消息缺少有效的 type 字段");
        return QJsonObject();
    }

    return message;
}

QString currentTime()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

} // namespace ChatProtocol
