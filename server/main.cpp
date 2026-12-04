#include "serverwindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室服务器"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("多线程聊天室服务器"));
    parser.addHelpOption();
    QCommandLineOption autoStartOption(QStringLiteral("auto-start"),
                                       QStringLiteral("程序启动后立即开始监听"));
    QCommandLineOption portOption(QStringLiteral("port"),
                                  QStringLiteral("监听端口，默认 5000"),
                                  QStringLiteral("port"), QStringLiteral("5000"));
    parser.addOption(autoStartOption);
    parser.addOption(portOption);
    parser.process(application);

    bool portOk = false;
    const quint16 port = parser.value(portOption).toUShort(&portOk);
    const quint16 effectivePort = (portOk && port != 0) ? port : 5000;

    ServerWindow window;
    if (parser.isSet(autoStartOption))
        window.autoStart(effectivePort);
    window.show();
    return QApplication::exec();
}
