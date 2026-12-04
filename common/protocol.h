#ifndef CHAT_PROTOCOL_H
#define CHAT_PROTOCOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace ChatProtocol {

const int MaxMessageBytes = 64 * 1024;
const int MaxTextLength = 2000;
const int MaxNameLength = 20;

QByteArray encode(const QJsonObject &message);
QJsonObject decode(const QByteArray &line, QString *errorMessage = nullptr);
QString currentTime();

} // namespace ChatProtocol

#endif // CHAT_PROTOCOL_H
