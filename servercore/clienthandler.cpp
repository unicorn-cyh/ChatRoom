#include "clienthandler.h"

#include "protocol.h"

#include <QMutexLocker>
#include <QTcpSocket>

namespace {
const qint64 MaxPendingBytes = 1024 * 1024;
}

ClientHandler::ClientHandler(qintptr socketDescriptor, QObject *parent)
    : QObject(parent),
      m_socketDescriptor(socketDescriptor),
      m_queuedBytes(0),
      m_stopRequested(false)
{
    setAutoDelete(false);
}

void ClientHandler::enqueueMessage(const QByteArray &message)
{
    QMutexLocker locker(&m_queueMutex);
    if (m_queuedBytes + message.size() > MaxPendingBytes) {
        locker.unlock();
        emit logMessage(QStringLiteral("客户端发送队列超过 1 MB，连接将关闭"));
        requestStop();
        return;
    }

    m_outgoing.enqueue(message);
    m_queuedBytes += message.size();
}

void ClientHandler::requestStop()
{
    m_stopRequested.store(true);
}

bool ClientHandler::flushOutgoing(QTcpSocket &socket)
{
    QQueue<QByteArray> pending;
    {
        QMutexLocker locker(&m_queueMutex);
        pending.swap(m_outgoing);
        m_queuedBytes = 0;
    }

    for (const QByteArray &message : pending) {
        if (socket.write(message) == -1)
            return false;
    }

    if (!pending.isEmpty())
        socket.flush();

    return socket.state() != QAbstractSocket::UnconnectedState;
}

void ClientHandler::run()
{
    QString disconnectReason = QStringLiteral("客户端连接已断开");
    QTcpSocket socket;

    if (!socket.setSocketDescriptor(m_socketDescriptor)) {
        emit disconnected(this, socket.errorString());
        return;
    }

    QByteArray receiveBuffer;
    bool closeConnection = false;
    while (!m_stopRequested.load()) {
        if (!flushOutgoing(socket)) {
            disconnectReason = socket.errorString();
            break;
        }

        if (socket.state() == QAbstractSocket::UnconnectedState)
            break;

        if (socket.waitForReadyRead(100)) {
            receiveBuffer.append(socket.readAll());

            int newlineIndex = -1;
            while ((newlineIndex = receiveBuffer.indexOf('\n')) >= 0) {
                QByteArray line = receiveBuffer.left(newlineIndex);
                receiveBuffer.remove(0, newlineIndex + 1);
                if (line.endsWith('\r'))
                    line.chop(1);
                if (line.size() > ChatProtocol::MaxMessageBytes) {
                    disconnectReason = QStringLiteral("单条消息超过协议限制，连接已关闭");
                    closeConnection = true;
                    break;
                }
                if (!line.isEmpty())
                    emit messageReceived(this, line);
            }

            if (closeConnection)
                break;

            if (receiveBuffer.size() > ChatProtocol::MaxMessageBytes) {
                disconnectReason = QStringLiteral("消息长度超过协议限制，连接已关闭");
                break;
            }
        } else {
            const QAbstractSocket::SocketError error = socket.error();
            if (error != QAbstractSocket::SocketTimeoutError
                && error != QAbstractSocket::UnknownSocketError) {
                disconnectReason = socket.errorString();
                break;
            }
        }
    }

    // Flush an error or final response queued just before requestStop().
    flushOutgoing(socket);
    socket.flush();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForBytesWritten(300);
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForDisconnected(300);

    emit disconnected(this, disconnectReason);
}
