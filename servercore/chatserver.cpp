#include "chatserver.h"

#include "clienthandler.h"
#include "protocol.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <QTcpSocket>

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent),
      m_stopping(false)
{
    qRegisterMetaType<ClientHandler *>("ClientHandler*");
    m_threadPool.setMaxThreadCount(qMax(4, QThread::idealThreadCount()));
}

ChatServer::~ChatServer()
{
    m_stopping = true;
    close();

    const QList<ClientHandler *> clients = m_clients.keys();
    for (ClientHandler *client : clients)
        client->requestStop();

    m_threadPool.waitForDone();
    qDeleteAll(m_clients.keys());
    m_clients.clear();
}

bool ChatServer::start(const QHostAddress &address, quint16 port, QString *errorMessage)
{
    if (isListening() || m_stopping) {
        if (errorMessage)
            *errorMessage = QStringLiteral("服务器正在运行或停止中");
        return false;
    }

    if (!listen(address, port)) {
        if (errorMessage)
            *errorMessage = errorString();
        return false;
    }

    emit started(serverAddress().toString(), serverPort());
    emit logMessage(QStringLiteral("服务器已启动，监听 %1:%2，线程池上限 %3")
                        .arg(serverAddress().toString())
                        .arg(serverPort())
                        .arg(m_threadPool.maxThreadCount()));
    return true;
}

void ChatServer::stop()
{
    if (m_stopping)
        return;

    if (!isListening() && m_clients.isEmpty())
        return;

    m_stopping = true;
    close();
    emit logMessage(QStringLiteral("服务器已停止监听，正在关闭客户端连接..."));

    const QList<ClientHandler *> clients = m_clients.keys();
    for (ClientHandler *client : clients)
        client->requestStop();

    if (m_clients.isEmpty())
        finishStop();
}

bool ChatServer::isStopping() const
{
    return m_stopping;
}

int ChatServer::clientCount() const
{
    int count = 0;
    for (const QString &name : m_clients.values()) {
        if (!name.isEmpty())
            ++count;
    }
    return count;
}

QStringList ChatServer::users() const
{
    QStringList result = m_clients.values();
    result.removeAll(QString());
    result.sort(Qt::CaseInsensitive);
    return result;
}

int ChatServer::maxThreadCount() const
{
    return m_threadPool.maxThreadCount();
}

int ChatServer::activeThreadCount() const
{
    return m_threadPool.activeThreadCount();
}

void ChatServer::setMaxThreadCount(int count)
{
    m_threadPool.setMaxThreadCount(qMax(1, count));
}

void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    if (m_stopping) {
        QTcpSocket socket;
        if (socket.setSocketDescriptor(socketDescriptor))
            socket.disconnectFromHost();
        return;
    }

    if (m_clients.size() >= m_threadPool.maxThreadCount()) {
        QTcpSocket socket;
        if (socket.setSocketDescriptor(socketDescriptor)) {
            QJsonObject busy;
            busy.insert(QStringLiteral("type"), QStringLiteral("error"));
            busy.insert(QStringLiteral("text"), QStringLiteral("服务器繁忙，请稍后重试"));
            socket.write(ChatProtocol::encode(busy));
            socket.flush();
            socket.waitForBytesWritten(100);
            socket.disconnectFromHost();
        }
        emit logMessage(QStringLiteral("线程池已满，已拒绝新连接并返回繁忙提示"));
        return;
    }

    ClientHandler *client = new ClientHandler(socketDescriptor);
    m_clients.insert(client, QString());

    connect(client, &ClientHandler::messageReceived,
            this, &ChatServer::handleMessage, Qt::QueuedConnection);
    connect(client, &ClientHandler::disconnected,
            this, &ChatServer::handleDisconnected, Qt::QueuedConnection);
    connect(client, &ClientHandler::logMessage,
            this, &ChatServer::logMessage, Qt::QueuedConnection);

    m_threadPool.start(client);
    emit logMessage(QStringLiteral("收到新的客户端连接，已交给线程池处理"));
}

void ChatServer::handleMessage(ClientHandler *client, const QByteArray &data)
{
    if (!m_clients.contains(client) || m_stopping)
        return;

    QString error;
    const QJsonObject message = ChatProtocol::decode(data, &error);
    if (!error.isEmpty()) {
        sendError(client, error);
        emit logMessage(QStringLiteral("收到无效消息：%1").arg(error));
        return;
    }

    const QString type = message.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("join"))
        handleJoin(client, message);
    else if (type == QStringLiteral("chat"))
        handleChat(client, message);
    else if (type == QStringLiteral("private"))
        handlePrivateChat(client, message);
    else if (type == QStringLiteral("leave"))
        client->requestStop();
    else
        sendError(client, QStringLiteral("不支持的消息类型：%1").arg(type));
}

void ChatServer::handleDisconnected(ClientHandler *client, const QString &reason)
{
    if (!m_clients.contains(client))
        return;

    const QString name = m_clients.take(client);
    client->deleteLater();

    if (!name.isEmpty()) {
        emit logMessage(QStringLiteral("%1 退出聊天室（%2）").arg(name, reason));
        if (!m_stopping) {
            broadcastSystem(QStringLiteral("%1 离开了聊天室").arg(name));
            sendUserList();
        }
    } else {
        emit logMessage(QStringLiteral("未登录连接已断开（%1）").arg(reason));
    }

    if (m_stopping && m_clients.isEmpty())
        finishStop();
}

void ChatServer::handleJoin(ClientHandler *client, const QJsonObject &message)
{
    if (!m_clients.value(client).isEmpty()) {
        sendError(client, QStringLiteral("当前连接已经登录"));
        return;
    }

    const QString name = message.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty() || name.size() > ChatProtocol::MaxNameLength) {
        sendError(client, QStringLiteral("昵称不能为空，且不能超过 %1 个字符")
                              .arg(ChatProtocol::MaxNameLength));
        return;
    }

    const QStringList currentUsers = users();
    for (const QString &existingName : currentUsers) {
        if (existingName.compare(name, Qt::CaseInsensitive) == 0) {
            sendError(client, QStringLiteral("昵称“%1”已被使用").arg(name));
            client->requestStop();
            return;
        }
    }

    m_clients[client] = name;

    QJsonObject acknowledgement;
    acknowledgement.insert(QStringLiteral("type"), QStringLiteral("join_ok"));
    acknowledgement.insert(QStringLiteral("name"), name);
    client->enqueueMessage(ChatProtocol::encode(acknowledgement));

    emit logMessage(QStringLiteral("%1 加入聊天室").arg(name));
    broadcastSystem(QStringLiteral("%1 加入了聊天室").arg(name));
    sendUserList();
}

void ChatServer::handleChat(ClientHandler *client, const QJsonObject &message)
{
    const QString sender = m_clients.value(client);
    if (sender.isEmpty()) {
        sendError(client, QStringLiteral("请先登录再发送消息"));
        return;
    }

    const QString text = message.value(QStringLiteral("text")).toString();
    if (text.trimmed().isEmpty() || text.size() > ChatProtocol::MaxTextLength) {
        sendError(client, QStringLiteral("消息不能为空，且不能超过 %1 个字符")
                              .arg(ChatProtocol::MaxTextLength));
        return;
    }

    QJsonObject outgoing;
    outgoing.insert(QStringLiteral("type"), QStringLiteral("chat"));
    outgoing.insert(QStringLiteral("from"), sender);
    outgoing.insert(QStringLiteral("text"), text);
    outgoing.insert(QStringLiteral("time"), ChatProtocol::currentTime());
    broadcast(outgoing);
}

void ChatServer::handlePrivateChat(ClientHandler *client, const QJsonObject &message)
{
    const QString sender = m_clients.value(client);
    if (sender.isEmpty()) {
        sendError(client, QStringLiteral("请先登录再发送私聊"));
        return;
    }

    const QString targetName = message.value(QStringLiteral("to")).toString();
    const QString text = message.value(QStringLiteral("text")).toString();
    if (targetName.compare(sender, Qt::CaseInsensitive) == 0) {
        sendError(client, QStringLiteral("不能私聊自己"));
        return;
    }
    if (targetName.trimmed().isEmpty() || text.trimmed().isEmpty()
        || text.size() > ChatProtocol::MaxTextLength) {
        sendError(client, QStringLiteral("私聊对象和消息不能为空，且消息长度不能超过限制"));
        return;
    }

    ClientHandler *target = nullptr;
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (it.value().compare(targetName, Qt::CaseInsensitive) == 0) {
            target = it.key();
            break;
        }
    }

    if (!target) {
        sendError(client, QStringLiteral("用户“%1”不存在或已离线").arg(targetName));
        return;
    }

    QJsonObject outgoing;
    outgoing.insert(QStringLiteral("type"), QStringLiteral("private"));
    outgoing.insert(QStringLiteral("from"), sender);
    outgoing.insert(QStringLiteral("to"), targetName);
    outgoing.insert(QStringLiteral("text"), text);
    outgoing.insert(QStringLiteral("time"), ChatProtocol::currentTime());

    const QByteArray encoded = ChatProtocol::encode(outgoing);
    target->enqueueMessage(encoded);
    client->enqueueMessage(encoded);
    emit logMessage(QStringLiteral("私聊：%1 -> %2").arg(sender, targetName));
}

void ChatServer::broadcast(const QJsonObject &message)
{
    const QByteArray encoded = ChatProtocol::encode(message);
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (!it.value().isEmpty())
            it.key()->enqueueMessage(encoded);
    }
}

void ChatServer::broadcastSystem(const QString &text)
{
    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("system"));
    message.insert(QStringLiteral("text"), text);
    message.insert(QStringLiteral("time"), ChatProtocol::currentTime());
    broadcast(message);
}

void ChatServer::sendUserList()
{
    QJsonArray userArray;
    const QStringList currentUsers = users();
    for (const QString &name : currentUsers)
        userArray.append(name);

    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("user_list"));
    message.insert(QStringLiteral("users"), userArray);
    broadcast(message);
    emit userListChanged(currentUsers);
}

void ChatServer::sendError(ClientHandler *client, const QString &text)
{
    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("error"));
    message.insert(QStringLiteral("text"), text);
    client->enqueueMessage(ChatProtocol::encode(message));
}

void ChatServer::finishStop()
{
    m_stopping = false;
    emit userListChanged(QStringList());
    emit stopped();
    emit logMessage(QStringLiteral("服务器已完全停止"));
}
