#ifndef CLIENTHANDLER_H
#define CLIENTHANDLER_H

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QRunnable>
#include <QString>

#include <atomic>

class QTcpSocket;

class ClientHandler : public QObject, public QRunnable
{
    Q_OBJECT

public:
    explicit ClientHandler(qintptr socketDescriptor, QObject *parent = nullptr);

    void run() override;

    // These two methods are thread-safe. Socket access remains in run()'s thread.
    void enqueueMessage(const QByteArray &message);
    void requestStop();

signals:
    void messageReceived(ClientHandler *client, const QByteArray &message);
    void disconnected(ClientHandler *client, const QString &reason);
    void logMessage(const QString &message);

private:
    bool flushOutgoing(QTcpSocket &socket);

    qintptr m_socketDescriptor;
    QMutex m_queueMutex;
    QQueue<QByteArray> m_outgoing;
    qint64 m_queuedBytes;
    std::atomic<bool> m_stopRequested;
};

Q_DECLARE_METATYPE(ClientHandler *)

#endif // CLIENTHANDLER_H
