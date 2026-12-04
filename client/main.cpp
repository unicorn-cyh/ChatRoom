#include "clientwindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室客户端"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("多线程聊天室客户端"));
    parser.addHelpOption();
    QCommandLineOption autoConnectOption(QStringLiteral("auto-connect"),
                                         QStringLiteral("程序启动后自动连接服务器"));
    QCommandLineOption hostOption(QStringLiteral("host"),
                                  QStringLiteral("服务器地址，默认 127.0.0.1"),
                                  QStringLiteral("host"), QStringLiteral("127.0.0.1"));
    QCommandLineOption portOption(QStringLiteral("port"),
                                  QStringLiteral("服务器端口，默认 5000"),
                                  QStringLiteral("port"), QStringLiteral("5000"));
    QCommandLineOption nameOption(QStringLiteral("name"),
                                  QStringLiteral("登录昵称，默认 User1"),
                                  QStringLiteral("name"), QStringLiteral("User1"));
    parser.addOption(autoConnectOption);
    parser.addOption(hostOption);
    parser.addOption(portOption);
    parser.addOption(nameOption);
    parser.process(application);

    bool portOk = false;
    const quint16 port = parser.value(portOption).toUShort(&portOk);
    const quint16 effectivePort = (portOk && port != 0) ? port : 5000;

    ClientWindow window;
    if (parser.isSet(autoConnectOption)) {
        window.autoConnect(parser.value(hostOption), effectivePort,
                           parser.value(nameOption));
    }
    window.show();
    return QApplication::exec();
}
