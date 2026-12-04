#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QByteArray>
#include <QMainWindow>
#include <QTcpSocket>

class QLabel;
class QJsonArray;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class ClientWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientWindow(QWidget *parent = nullptr);
    void autoConnect(const QString &host, quint16 port, const QString &name);

private slots:
    void connectToServer();
    void disconnectFromServer();
    void sendBroadcast();
    void sendPrivate();
    void handleReadyRead();
    void handleConnected();
    void handleDisconnected();
    void handleSocketError(QAbstractSocket::SocketError error);

private:
    void buildInterface();
    void handleMessage(const QByteArray &line);
    void appendChat(const QString &message);
    void resetConnection(const QString &status);
    void updateControls();
    void updateUserList(const QJsonArray &users);

    QTcpSocket m_socket;
    QByteArray m_receiveBuffer;
    QString m_userName;
    bool m_joined;

    QLineEdit *m_addressEdit;
    QSpinBox *m_portSpin;
    QLineEdit *m_nameEdit;
    QPushButton *m_connectButton;
    QPushButton *m_disconnectButton;
    QLabel *m_statusLabel;
    QListWidget *m_userList;
    QPlainTextEdit *m_chatEdit;
    QLineEdit *m_messageEdit;
    QPushButton *m_sendButton;
    QPushButton *m_privateButton;
};

#endif // CLIENTWINDOW_H
