#include "serverwindow.h"

#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QVBoxLayout>

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
{
    buildInterface();

    connect(m_startButton, &QPushButton::clicked, this, &ServerWindow::startServer);
    connect(m_stopButton, &QPushButton::clicked, this, &ServerWindow::stopServer);
    connect(&m_server, &ChatServer::started, this, [this](const QString &, quint16 port) {
        m_statusLabel->setText(QStringLiteral("运行中，端口 %1").arg(port));
        m_startButton->setEnabled(false);
        m_stopButton->setEnabled(true);
        m_addressEdit->setEnabled(false);
        m_portSpin->setEnabled(false);
        m_threadSpin->setEnabled(false);
    });
    connect(&m_server, &ChatServer::stopped, this, [this]() {
        m_statusLabel->setText(QStringLiteral("已停止"));
        m_startButton->setEnabled(true);
        m_stopButton->setEnabled(false);
        m_addressEdit->setEnabled(true);
        m_portSpin->setEnabled(true);
        m_threadSpin->setEnabled(true);
        updateUsers(QStringList());
    });
    connect(&m_server, &ChatServer::userListChanged, this, &ServerWindow::updateUsers);
    connect(&m_server, &ChatServer::logMessage, this, &ServerWindow::appendLog);
    connect(&m_statusTimer, &QTimer::timeout, this, &ServerWindow::refreshThreadStatus);
    m_statusTimer.start(500);

    refreshThreadStatus();
}

void ServerWindow::autoStart(quint16 port)
{
    m_portSpin->setValue(port);
    startServer();
}

void ServerWindow::buildInterface()
{
    setWindowTitle(QStringLiteral("多线程聊天室 - 服务器"));
    resize(860, 580);

    QWidget *central = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(central);

    QGroupBox *settingsGroup = new QGroupBox(QStringLiteral("监听设置"), central);
    QHBoxLayout *settingsLayout = new QHBoxLayout(settingsGroup);
    m_addressEdit = new QLineEdit(QStringLiteral("0.0.0.0"), settingsGroup);
    m_addressEdit->setMaximumWidth(140);
    m_portSpin = new QSpinBox(settingsGroup);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(5000);
    m_threadSpin = new QSpinBox(settingsGroup);
    m_threadSpin->setRange(1, 64);
    m_threadSpin->setValue(m_server.maxThreadCount());
    m_startButton = new QPushButton(QStringLiteral("启动服务器"), settingsGroup);
    m_stopButton = new QPushButton(QStringLiteral("停止服务器"), settingsGroup);
    m_stopButton->setEnabled(false);

    settingsLayout->addWidget(new QLabel(QStringLiteral("地址："), settingsGroup));
    settingsLayout->addWidget(m_addressEdit);
    settingsLayout->addWidget(new QLabel(QStringLiteral("端口："), settingsGroup));
    settingsLayout->addWidget(m_portSpin);
    settingsLayout->addWidget(new QLabel(QStringLiteral("最大线程："), settingsGroup));
    settingsLayout->addWidget(m_threadSpin);
    settingsLayout->addStretch();
    settingsLayout->addWidget(m_startButton);
    settingsLayout->addWidget(m_stopButton);
    mainLayout->addWidget(settingsGroup);

    QHBoxLayout *statusLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(QStringLiteral("未启动"), central);
    m_threadStatusLabel = new QLabel(central);
    statusLayout->addWidget(m_statusLabel);
    statusLayout->addStretch();
    statusLayout->addWidget(m_threadStatusLabel);
    mainLayout->addLayout(statusLayout);

    QSplitter *splitter = new QSplitter(central);
    QWidget *usersWidget = new QWidget(splitter);
    QVBoxLayout *usersLayout = new QVBoxLayout(usersWidget);
    usersLayout->setContentsMargins(0, 0, 0, 0);
    m_userCountLabel = new QLabel(QStringLiteral("在线用户（0）"), usersWidget);
    m_userList = new QListWidget(usersWidget);
    usersLayout->addWidget(m_userCountLabel);
    usersLayout->addWidget(m_userList);

    QWidget *logWidget = new QWidget(splitter);
    QVBoxLayout *logLayout = new QVBoxLayout(logWidget);
    logLayout->setContentsMargins(0, 0, 0, 0);
    m_logEdit = new QPlainTextEdit(logWidget);
    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumBlockCount(2000);
    logLayout->addWidget(new QLabel(QStringLiteral("运行日志"), logWidget));
    logLayout->addWidget(m_logEdit);

    splitter->addWidget(usersWidget);
    splitter->addWidget(logWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    mainLayout->addWidget(splitter, 1);
    setCentralWidget(central);
}

void ServerWindow::startServer()
{
    QHostAddress address;
    if (!address.setAddress(m_addressEdit->text().trimmed())) {
        QMessageBox::warning(this, QStringLiteral("地址错误"), QStringLiteral("请输入有效的 IPv4 地址。"));
        return;
    }

    m_server.setMaxThreadCount(m_threadSpin->value());
    QString error;
    if (!m_server.start(address, static_cast<quint16>(m_portSpin->value()), &error)) {
        appendLog(QStringLiteral("启动失败：%1").arg(error));
        QMessageBox::critical(this, QStringLiteral("启动失败"), error);
    }
}

void ServerWindow::stopServer()
{
    m_stopButton->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("正在停止..."));
    m_server.stop();
}

void ServerWindow::updateUsers(const QStringList &users)
{
    m_userList->clear();
    m_userList->addItems(users);
    m_userCountLabel->setText(QStringLiteral("在线用户（%1）").arg(users.size()));
}

void ServerWindow::appendLog(const QString &message)
{
    appendLogLine(QStringLiteral("[%1] %2")
                      .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), message));
}

void ServerWindow::refreshThreadStatus()
{
    m_threadStatusLabel->setText(QStringLiteral("线程池：活跃 %1 / 上限 %2")
                                     .arg(m_server.activeThreadCount())
                                     .arg(m_server.maxThreadCount()));
}

void ServerWindow::appendLogLine(const QString &line)
{
    m_logEdit->appendPlainText(line);
}
