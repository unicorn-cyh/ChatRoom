#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QHostAddress>
#include <QStringList>
#include <QTcpServer>
#include <QThreadPool>

class ClientHandler;
class QJsonObject;

class ChatServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool start(const QHostAddress &address, quint16 port, QString *errorMessage = nullptr);
    void stop();

    bool isStopping() const;
    int clientCount() const;
    QStringList users() const;
    int maxThreadCount() const;
    int activeThreadCount() const;
    void setMaxThreadCount(int count);

signals:
    void started(const QString &address, quint16 port);
    void stopped();
    void userListChanged(const QStringList &users);
    void logMessage(const QString &message);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void handleMessage(ClientHandler *client, const QByteArray &data);
    void handleDisconnected(ClientHandler *client, const QString &reason);

private:
    void handleJoin(ClientHandler *client, const QJsonObject &message);
    void handleChat(ClientHandler *client, const QJsonObject &message);
    void handlePrivateChat(ClientHandler *client, const QJsonObject &message);
    void broadcast(const QJsonObject &message);
    void broadcastSystem(const QString &text);
    void sendUserList();
    void sendError(ClientHandler *client, const QString &text);
    void finishStop();

    QHash<ClientHandler *, QString> m_clients;
    QThreadPool m_threadPool;
    bool m_stopping;
};

#endif // CHATSERVER_H
