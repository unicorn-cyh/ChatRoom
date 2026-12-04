#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include "chatserver.h"

#include <QMainWindow>
#include <QTimer>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(QWidget *parent = nullptr);
    void autoStart(quint16 port);

private slots:
    void startServer();
    void stopServer();
    void updateUsers(const QStringList &users);
    void appendLog(const QString &message);
    void refreshThreadStatus();

private:
    void buildInterface();
    void appendLogLine(const QString &line);

    ChatServer m_server;
    QTimer m_statusTimer;

    QLineEdit *m_addressEdit;
    QSpinBox *m_portSpin;
    QSpinBox *m_threadSpin;
    QPushButton *m_startButton;
    QPushButton *m_stopButton;
    QLabel *m_statusLabel;
    QLabel *m_userCountLabel;
    QLabel *m_threadStatusLabel;
    QListWidget *m_userList;
    QPlainTextEdit *m_logEdit;
};

#endif // SERVERWINDOW_H
