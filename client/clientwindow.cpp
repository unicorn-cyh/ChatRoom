#include "clientwindow.h"

#include "protocol.h"

#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QVBoxLayout>

ClientWindow::ClientWindow(QWidget *parent)
    : QMainWindow(parent),
      m_joined(false)
{
    buildInterface();

    connect(m_connectButton, &QPushButton::clicked, this, &ClientWindow::connectToServer);
    connect(m_disconnectButton, &QPushButton::clicked, this, &ClientWindow::disconnectFromServer);
    connect(m_sendButton, &QPushButton::clicked, this, &ClientWindow::sendBroadcast);
    connect(m_privateButton, &QPushButton::clicked, this, &ClientWindow::sendPrivate);
    connect(m_messageEdit, &QLineEdit::returnPressed, this, &ClientWindow::sendBroadcast);

    connect(&m_socket, &QTcpSocket::connected, this, &ClientWindow::handleConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &ClientWindow::handleDisconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &ClientWindow::handleReadyRead);
#if QT_VERSION < QT_VERSION_CHECK(5, 15, 0)
    connect(&m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
            this, &ClientWindow::handleSocketError);
#else
    connect(&m_socket, &QAbstractSocket::errorOccurred, this, &ClientWindow::handleSocketError);
#endif
    connect(&m_socket, &QAbstractSocket::stateChanged, this,
            [this](QAbstractSocket::SocketState state) {
                if (state == QAbstractSocket::UnconnectedState)
                    updateControls();
            });

    updateControls();
}

void ClientWindow::autoConnect(const QString &host, quint16 port, const QString &name)
{
    m_addressEdit->setText(host);
    m_portSpin->setValue(port);
    m_nameEdit->setText(name);
    connectToServer();
}

void ClientWindow::buildInterface()
{
    setWindowTitle(QStringLiteral("多线程聊天室 - 客户端"));
    resize(820, 560);

    QWidget *central = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(central);

    QGroupBox *connectionGroup = new QGroupBox(QStringLiteral("连接设置"), central);
    QHBoxLayout *connectionLayout = new QHBoxLayout(connectionGroup);
    m_addressEdit = new QLineEdit(QStringLiteral("127.0.0.1"), connectionGroup);
    m_addressEdit->setMaximumWidth(130);
    m_portSpin = new QSpinBox(connectionGroup);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(5000);
    m_nameEdit = new QLineEdit(QStringLiteral("User1"), connectionGroup);
    m_nameEdit->setMaxLength(ChatProtocol::MaxNameLength);
    m_nameEdit->setMaximumWidth(130);
    m_connectButton = new QPushButton(QStringLiteral("连接"), connectionGroup);
    m_disconnectButton = new QPushButton(QStringLiteral("断开"), connectionGroup);

    connectionLayout->addWidget(new QLabel(QStringLiteral("服务器："), connectionGroup));
    connectionLayout->addWidget(m_addressEdit);
    connectionLayout->addWidget(new QLabel(QStringLiteral("端口："), connectionGroup));
    connectionLayout->addWidget(m_portSpin);
    connectionLayout->addWidget(new QLabel(QStringLiteral("昵称："), connectionGroup));
    connectionLayout->addWidget(m_nameEdit);
    connectionLayout->addStretch();
    connectionLayout->addWidget(m_connectButton);
    connectionLayout->addWidget(m_disconnectButton);
    mainLayout->addWidget(connectionGroup);

    m_statusLabel = new QLabel(QStringLiteral("未连接"), central);
    mainLayout->addWidget(m_statusLabel);

    QSplitter *splitter = new QSplitter(central);
    QWidget *usersWidget = new QWidget(splitter);
    QVBoxLayout *usersLayout = new QVBoxLayout(usersWidget);
    usersLayout->setContentsMargins(0, 0, 0, 0);
    usersLayout->addWidget(new QLabel(QStringLiteral("在线用户"), usersWidget));
    m_userList = new QListWidget(usersWidget);
    usersLayout->addWidget(m_userList);

    QWidget *chatWidget = new QWidget(splitter);
    QVBoxLayout *chatLayout = new QVBoxLayout(chatWidget);
    chatLayout->setContentsMargins(0, 0, 0, 0);
    chatLayout->addWidget(new QLabel(QStringLiteral("聊天消息"), chatWidget));
    m_chatEdit = new QPlainTextEdit(chatWidget);
    m_chatEdit->setReadOnly(true);
    m_chatEdit->setMaximumBlockCount(2000);
    chatLayout->addWidget(m_chatEdit);

    QHBoxLayout *messageLayout = new QHBoxLayout();
    m_messageEdit = new QLineEdit(chatWidget);
    m_messageEdit->setPlaceholderText(QStringLiteral("输入消息，回车广播；选中用户后可私聊"));
    m_messageEdit->setMaxLength(ChatProtocol::MaxTextLength);
    m_sendButton = new QPushButton(QStringLiteral("发送广播"), chatWidget);
    m_privateButton = new QPushButton(QStringLiteral("私聊选中用户"), chatWidget);
    messageLayout->addWidget(m_messageEdit, 1);
    messageLayout->addWidget(m_sendButton);
    messageLayout->addWidget(m_privateButton);
    chatLayout->addLayout(messageLayout);

    splitter->addWidget(usersWidget);
    splitter->addWidget(chatWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 4);
    mainLayout->addWidget(splitter, 1);
    setCentralWidget(central);
}

void ClientWindow::connectToServer()
{
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("昵称错误"), QStringLiteral("请输入昵称。"));
        return;
    }
    if (m_addressEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("地址错误"), QStringLiteral("请输入服务器地址。"));
        return;
    }

    m_userName = name;
    m_joined = false;
    m_receiveBuffer.clear();
    m_statusLabel->setText(QStringLiteral("正在连接..."));
    m_socket.connectToHost(m_addressEdit->text().trimmed(),
                           static_cast<quint16>(m_portSpin->value()));
    updateControls();
}

void ClientWindow::disconnectFromServer()
{
    if (m_socket.state() == QAbstractSocket::UnconnectedState)
        return;

    if (m_socket.state() == QAbstractSocket::HostLookupState
        || m_socket.state() == QAbstractSocket::ConnectingState) {
        m_socket.abort();
        resetConnection(QStringLiteral("已取消连接"));
        return;
    }

    if (m_joined) {
        QJsonObject leave;
        leave.insert(QStringLiteral("type"), QStringLiteral("leave"));
        m_socket.write(ChatProtocol::encode(leave));
        m_socket.flush();
    }
    m_joined = false;
    m_socket.disconnectFromHost();
    m_statusLabel->setText(QStringLiteral("正在断开..."));
    updateControls();
}

void ClientWindow::sendBroadcast()
{
    if (!m_joined || m_socket.state() != QAbstractSocket::ConnectedState)
        return;

    const QString text = m_messageEdit->text();
    if (text.trimmed().isEmpty())
        return;

    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("chat"));
    message.insert(QStringLiteral("text"), text);
    const QByteArray data = ChatProtocol::encode(message);
    if (m_socket.write(data) != data.size()) {
        appendChat(QStringLiteral("消息发送失败，请检查连接后重试。"));
        return;
    }
    m_messageEdit->clear();
}

void ClientWindow::sendPrivate()
{
    if (!m_joined || m_socket.state() != QAbstractSocket::ConnectedState)
        return;

    QListWidgetItem *selected = m_userList->currentItem();
    if (!selected) {
        QMessageBox::information(this, QStringLiteral("私聊"), QStringLiteral("请先在左侧选择接收私聊的用户。"));
        return;
    }
    if (selected->text().compare(m_userName, Qt::CaseInsensitive) == 0) {
        QMessageBox::information(this, QStringLiteral("私聊"), QStringLiteral("不能私聊自己，请选择其他用户。"));
        return;
    }

    const QString text = m_messageEdit->text();
    if (text.trimmed().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("私聊"), QStringLiteral("请输入私聊内容。"));
        return;
    }

    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("private"));
    message.insert(QStringLiteral("to"), selected->text());
    message.insert(QStringLiteral("text"), text);
    const QByteArray data = ChatProtocol::encode(message);
    if (m_socket.write(data) != data.size()) {
        appendChat(QStringLiteral("私聊发送失败，请检查连接后重试。"));
        return;
    }
    m_messageEdit->clear();
}

void ClientWindow::handleReadyRead()
{
    m_receiveBuffer.append(m_socket.readAll());
    int newlineIndex = -1;
    while ((newlineIndex = m_receiveBuffer.indexOf('\n')) >= 0) {
        QByteArray line = m_receiveBuffer.left(newlineIndex);
        m_receiveBuffer.remove(0, newlineIndex + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.size() > ChatProtocol::MaxMessageBytes) {
            appendChat(QStringLiteral("收到超长消息，已断开连接。"));
            m_receiveBuffer.clear();
            m_socket.abort();
            return;
        }
        if (!line.isEmpty())
            handleMessage(line);
    }

    if (m_receiveBuffer.size() > ChatProtocol::MaxMessageBytes) {
        appendChat(QStringLiteral("收到超长消息，已断开连接。"));
        m_socket.abort();
    }
}

void ClientWindow::handleConnected()
{
    m_statusLabel->setText(QStringLiteral("已连接，正在登录..."));
    QJsonObject join;
    join.insert(QStringLiteral("type"), QStringLiteral("join"));
    join.insert(QStringLiteral("name"), m_userName);
    m_socket.write(ChatProtocol::encode(join));
    updateControls();
}

void ClientWindow::handleDisconnected()
{
    const bool wasJoined = m_joined;
    resetConnection(QStringLiteral("未连接"));
    if (wasJoined)
        appendChat(QStringLiteral("与服务器的连接已断开，请重新连接。"));
}

void ClientWindow::handleSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    const QString errorText = m_socket.errorString();
    appendChat(QStringLiteral("网络错误：%1").arg(errorText));
    if (m_socket.state() == QAbstractSocket::UnconnectedState)
        resetConnection(QStringLiteral("连接异常：%1").arg(errorText));
    else
        m_statusLabel->setText(QStringLiteral("连接异常：%1").arg(errorText));
    QMessageBox::warning(this, QStringLiteral("连接错误"), errorText);
}

void ClientWindow::handleMessage(const QByteArray &line)
{
    QString error;
    const QJsonObject message = ChatProtocol::decode(line, &error);
    if (!error.isEmpty()) {
        appendChat(QStringLiteral("无法解析服务器消息：%1").arg(error));
        return;
    }

    const QString type = message.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("join_ok")) {
        m_joined = true;
        m_userName = message.value(QStringLiteral("name")).toString();
        m_statusLabel->setText(QStringLiteral("已登录为 %1").arg(m_userName));
        appendChat(QStringLiteral("登录成功，可以开始聊天。"));
        updateControls();
    } else if (type == QStringLiteral("user_list")) {
        updateUserList(message.value(QStringLiteral("users")).toArray());
    } else if (type == QStringLiteral("chat")) {
        appendChat(QStringLiteral("[%1] %2：%3")
                       .arg(message.value(QStringLiteral("time")).toString(),
                            message.value(QStringLiteral("from")).toString(),
                            message.value(QStringLiteral("text")).toString()));
    } else if (type == QStringLiteral("private")) {
        appendChat(QStringLiteral("[%1][私聊] %2 -> %3：%4")
                       .arg(message.value(QStringLiteral("time")).toString(),
                            message.value(QStringLiteral("from")).toString(),
                            message.value(QStringLiteral("to")).toString(),
                            message.value(QStringLiteral("text")).toString()));
    } else if (type == QStringLiteral("system")) {
        appendChat(QStringLiteral("[%1][系统] %2")
                       .arg(message.value(QStringLiteral("time")).toString(),
                            message.value(QStringLiteral("text")).toString()));
    } else if (type == QStringLiteral("error")) {
        const QString text = message.value(QStringLiteral("text")).toString();
        appendChat(QStringLiteral("[服务器提示] %1").arg(text));
        QMessageBox::warning(this, QStringLiteral("服务器提示"), text);
    } else {
        appendChat(QStringLiteral("收到未知类型消息：%1").arg(type));
    }
}

void ClientWindow::appendChat(const QString &message)
{
    m_chatEdit->appendPlainText(message);
}

void ClientWindow::resetConnection(const QString &status)
{
    m_joined = false;
    m_receiveBuffer.clear();
    m_userList->clear();
    m_statusLabel->setText(status);
    updateControls();
}

void ClientWindow::updateControls()
{
    const bool disconnected = m_socket.state() == QAbstractSocket::UnconnectedState;
    m_connectButton->setEnabled(disconnected);
    m_disconnectButton->setEnabled(!disconnected);
    m_addressEdit->setEnabled(disconnected);
    m_portSpin->setEnabled(disconnected);
    m_nameEdit->setEnabled(disconnected);
    const bool canChat = m_joined && m_socket.state() == QAbstractSocket::ConnectedState;
    m_sendButton->setEnabled(canChat);
    m_privateButton->setEnabled(canChat);
    m_messageEdit->setEnabled(canChat);
}

void ClientWindow::updateUserList(const QJsonArray &users)
{
    const QString selectedName = m_userList->currentItem()
                                     ? m_userList->currentItem()->text() : QString();
    m_userList->clear();
    for (const QJsonValue &value : users)
        m_userList->addItem(value.toString());

    QList<QListWidgetItem *> matches = m_userList->findItems(selectedName, Qt::MatchExactly);
    if (!matches.isEmpty())
        m_userList->setCurrentItem(matches.first());
}
