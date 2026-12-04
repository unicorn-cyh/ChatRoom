#include "chatserver.h"
#include "protocol.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QTcpSocket>
#include <QtTest>

#include <functional>

class TestClient
{
public:
    bool connectToServer(quint16 port)
    {
        m_socket.connectToHost(QHostAddress::LocalHost, port);
        return m_socket.waitForConnected(1500);
    }

    void send(const QJsonObject &message)
    {
        m_socket.write(ChatProtocol::encode(message));
    }

    bool join(const QString &name)
    {
        QJsonObject message;
        message.insert(QStringLiteral("type"), QStringLiteral("join"));
        message.insert(QStringLiteral("name"), name);
        send(message);
        return waitForMessage(QStringLiteral("join_ok"), QString());
    }

    void sendChat(const QString &text)
    {
        QJsonObject message;
        message.insert(QStringLiteral("type"), QStringLiteral("chat"));
        message.insert(QStringLiteral("text"), text);
        send(message);
    }

    void sendPrivate(const QString &target, const QString &text)
    {
        QJsonObject message;
        message.insert(QStringLiteral("type"), QStringLiteral("private"));
        message.insert(QStringLiteral("to"), target);
        message.insert(QStringLiteral("text"), text);
        send(message);
    }

    bool waitForMessage(const QString &type, const QString &text, int timeout = 3000)
    {
        return waitUntil([this, type, text]() {
            const QList<QJsonObject> matching = messagesOfType(type);
            for (const QJsonObject &message : matching) {
                if (text.isEmpty() || message.value(QStringLiteral("text")).toString() == text)
                    return true;
            }
            return false;
        }, timeout);
    }

    bool waitForMessageCount(const QString &type, int count, int timeout = 4000)
    {
        return waitUntil([this, type, count]() {
            return messagesOfType(type).size() >= count;
        }, timeout);
    }

    bool waitForUsers(const QStringList &expected, int timeout = 3000)
    {
        return waitUntil([this, expected]() {
            const QList<QJsonObject> lists = messagesOfType(QStringLiteral("user_list"));
            for (auto it = lists.constEnd(); it != lists.constBegin();) {
                --it;
                QStringList actual;
                const QJsonArray users = it->value(QStringLiteral("users")).toArray();
                for (const QJsonValue &value : users)
                    actual.append(value.toString());
                if (actual == expected)
                    return true;
            }
            return false;
        }, timeout);
    }

    int countMessages(const QString &type, const QString &text = QString()) const
    {
        int count = 0;
        const QList<QJsonObject> matching = messagesOfType(type);
        for (const QJsonObject &message : matching) {
            if (text.isEmpty() || message.value(QStringLiteral("text")).toString() == text)
                ++count;
        }
        return count;
    }

    QList<QJsonObject> messagesOfType(const QString &type) const
    {
        QList<QJsonObject> result;
        for (const QJsonObject &message : m_messages) {
            if (message.value(QStringLiteral("type")).toString() == type)
                result.append(message);
        }
        return result;
    }

    void pump(int milliseconds)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < milliseconds) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            m_socket.waitForReadyRead(1);
            readMessages();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
    }

    bool waitForDisconnect(int timeout = 2000)
    {
        return waitUntil([this]() {
            return m_socket.state() == QAbstractSocket::UnconnectedState;
        }, timeout);
    }

    void abort()
    {
        m_socket.abort();
        readMessages();
    }

private:
    bool waitUntil(std::function<bool()> predicate, int timeout)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeout) {
            if (predicate())
                return true;
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            m_socket.waitForReadyRead(5);
            readMessages();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        return predicate();
    }

    void readMessages()
    {
        if (m_socket.isOpen())
            m_buffer.append(m_socket.readAll());
        int newlineIndex = -1;
        while ((newlineIndex = m_buffer.indexOf('\n')) >= 0) {
            QByteArray line = m_buffer.left(newlineIndex);
            m_buffer.remove(0, newlineIndex + 1);
            if (line.endsWith('\r'))
                line.chop(1);
            if (line.isEmpty())
                continue;

            QString error;
            const QJsonObject message = ChatProtocol::decode(line, &error);
            if (error.isEmpty())
                m_messages.append(message);
        }
    }

    QTcpSocket m_socket;
    QByteArray m_buffer;
    QList<QJsonObject> m_messages;
};

class ChatServerTest : public QObject
{
    Q_OBJECT

private slots:
    void multiClientBroadcastPrivateAndDisconnect();
    void rapidMessagesAndServerRestart();
    void duplicateNameIsRejected();
    void threadPoolSaturationIsReported();
};

void ChatServerTest::multiClientBroadcastPrivateAndDisconnect()
{
    ChatServer server;
    QString error;
    QVERIFY2(server.start(QHostAddress::AnyIPv4, 0, &error), qPrintable(error));

    TestClient alice;
    TestClient bob;
    TestClient carol;
    QVERIFY(alice.connectToServer(server.serverPort()));
    QVERIFY(bob.connectToServer(server.serverPort()));
    QVERIFY(carol.connectToServer(server.serverPort()));
    QVERIFY(alice.join(QStringLiteral("Alice")));
    QVERIFY(bob.join(QStringLiteral("Bob")));
    QVERIFY(carol.join(QStringLiteral("Carol")));

    const QStringList allUsers = QStringList() << QStringLiteral("Alice")
                                               << QStringLiteral("Bob")
                                               << QStringLiteral("Carol");
    QTRY_COMPARE(server.users(), allUsers);
    QVERIFY(alice.waitForUsers(allUsers));
    QVERIFY(bob.waitForUsers(allUsers));
    QVERIFY(carol.waitForUsers(allUsers));

    alice.sendChat(QStringLiteral("hello everyone"));
    QVERIFY(alice.waitForMessage(QStringLiteral("chat"), QStringLiteral("hello everyone")));
    QVERIFY(bob.waitForMessage(QStringLiteral("chat"), QStringLiteral("hello everyone")));
    QVERIFY(carol.waitForMessage(QStringLiteral("chat"), QStringLiteral("hello everyone")));
    alice.pump(80);
    bob.pump(80);
    carol.pump(80);
    QCOMPARE(alice.countMessages(QStringLiteral("chat"), QStringLiteral("hello everyone")), 1);
    QCOMPARE(bob.countMessages(QStringLiteral("chat"), QStringLiteral("hello everyone")), 1);
    QCOMPARE(carol.countMessages(QStringLiteral("chat"), QStringLiteral("hello everyone")), 1);

    bob.sendPrivate(QStringLiteral("Carol"), QStringLiteral("private hello"));
    QVERIFY(bob.waitForMessage(QStringLiteral("private"), QStringLiteral("private hello")));
    QVERIFY(carol.waitForMessage(QStringLiteral("private"), QStringLiteral("private hello")));
    bob.pump(80);
    carol.pump(80);
    QCOMPARE(bob.countMessages(QStringLiteral("private"), QStringLiteral("private hello")), 1);
    QCOMPARE(carol.countMessages(QStringLiteral("private"), QStringLiteral("private hello")), 1);
    alice.pump(100);
    QCOMPARE(alice.countMessages(QStringLiteral("private")), 0);

    bob.abort();
    const QStringList remainingUsers = QStringList() << QStringLiteral("Alice")
                                                     << QStringLiteral("Carol");
    QTRY_COMPARE(server.users(), remainingUsers);
    QVERIFY(alice.waitForUsers(remainingUsers));
    QVERIFY(carol.waitForUsers(remainingUsers));

    server.stop();
    QTRY_VERIFY(!server.isStopping());
    QVERIFY(alice.waitForDisconnect());
    QVERIFY(carol.waitForDisconnect());
}

void ChatServerTest::rapidMessagesAndServerRestart()
{
    ChatServer server;
    QString error;
    QVERIFY2(server.start(QHostAddress::AnyIPv4, 0, &error), qPrintable(error));
    const quint16 port = server.serverPort();

    TestClient sender;
    TestClient receiver;
    QVERIFY(sender.connectToServer(port));
    QVERIFY(receiver.connectToServer(port));
    QVERIFY(sender.join(QStringLiteral("Sender")));
    QVERIFY(receiver.join(QStringLiteral("Receiver")));

    const int messageCount = 25;
    for (int i = 0; i < messageCount; ++i)
        sender.sendChat(QStringLiteral("rapid-%1").arg(i));

    QVERIFY(receiver.waitForMessageCount(QStringLiteral("chat"), messageCount));
    QVERIFY(sender.waitForMessageCount(QStringLiteral("chat"), messageCount));
    const QList<QJsonObject> received = receiver.messagesOfType(QStringLiteral("chat"));
    QCOMPARE(received.size(), messageCount);
    for (int i = 0; i < messageCount; ++i) {
        QCOMPARE(received.at(i).value(QStringLiteral("text")).toString(),
                 QStringLiteral("rapid-%1").arg(i));
    }

    server.stop();
    QTRY_VERIFY(!server.isStopping());
    QVERIFY(sender.waitForDisconnect());
    QVERIFY(receiver.waitForDisconnect());

    QTcpSocket failedConnection;
    failedConnection.connectToHost(QHostAddress::LocalHost, port);
    QVERIFY(!failedConnection.waitForConnected(250));

    QVERIFY2(server.start(QHostAddress::AnyIPv4, port, &error), qPrintable(error));
    TestClient reconnected;
    QVERIFY(reconnected.connectToServer(port));
    QVERIFY(reconnected.join(QStringLiteral("Reconnected")));
    QTRY_COMPARE(server.users(), QStringList(QStringLiteral("Reconnected")));

    server.stop();
    QTRY_VERIFY(!server.isStopping());
    QVERIFY(reconnected.waitForDisconnect());
}

void ChatServerTest::duplicateNameIsRejected()
{
    ChatServer server;
    QString error;
    QVERIFY2(server.start(QHostAddress::AnyIPv4, 0, &error), qPrintable(error));

    TestClient first;
    TestClient duplicate;
    QVERIFY(first.connectToServer(server.serverPort()));
    QVERIFY(duplicate.connectToServer(server.serverPort()));
    QVERIFY(first.join(QStringLiteral("SameName")));

    QJsonObject join;
    join.insert(QStringLiteral("type"), QStringLiteral("join"));
    join.insert(QStringLiteral("name"), QStringLiteral("samename"));
    duplicate.send(join);
    QVERIFY(duplicate.waitForMessage(QStringLiteral("error"), QStringLiteral("昵称“samename”已被使用")));
    QVERIFY(duplicate.waitForDisconnect());
    QTRY_COMPARE(server.users(), QStringList(QStringLiteral("SameName")));

    server.stop();
    QTRY_VERIFY(!server.isStopping());
    QVERIFY(first.waitForDisconnect());
}

void ChatServerTest::threadPoolSaturationIsReported()
{
    ChatServer server;
    server.setMaxThreadCount(1);
    QString error;
    QVERIFY2(server.start(QHostAddress::AnyIPv4, 0, &error), qPrintable(error));

    TestClient first;
    TestClient second;
    QVERIFY(first.connectToServer(server.serverPort()));
    QVERIFY(first.join(QStringLiteral("First")));
    QVERIFY(second.connectToServer(server.serverPort()));

    QJsonObject join;
    join.insert(QStringLiteral("type"), QStringLiteral("join"));
    join.insert(QStringLiteral("name"), QStringLiteral("Second"));
    second.send(join);
    QVERIFY(second.waitForMessage(QStringLiteral("error"), QStringLiteral("服务器繁忙，请稍后重试")));
    QVERIFY(second.waitForDisconnect());
    QTRY_COMPARE(server.users(), QStringList(QStringLiteral("First")));

    server.stop();
    QTRY_VERIFY(!server.isStopping());
    QVERIFY(first.waitForDisconnect());
}

QTEST_GUILESS_MAIN(ChatServerTest)

#include "tst_chatserver.moc"
