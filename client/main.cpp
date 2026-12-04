#include "clientwindow.h"

#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室客户端"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    ClientWindow window;
    window.show();
    return QApplication::exec();
}
