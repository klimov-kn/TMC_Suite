/// @file kernellink.cpp
/// @brief Реализация связи ядра с TPL Designer: канал ядра и отправка задания.
/// @see https://www.tamic.ru/docs/code/gui-common.html#kernel-link
#include "kernellink.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>

namespace kernellink {

namespace {
/// Самая длинная строка запроса или ответа, байт: защита от мусора в канале.
constexpr qint64 kMaxLine = 64 * 1024;
} // namespace

QString serverName(char kernel, qint64 pid)
{
    return QStringLiteral("tmc-kernel-%1-%2").arg(QChar::fromLatin1(kernel).toLower()).arg(pid);
}

Server::Server(char kernel, Handler handler, QObject *parent)
    : QObject(parent), m_name(serverName(kernel, QCoreApplication::applicationPid())), m_handler(std::move(handler))
{
}

Server::Server(const QString &name, const QString &verb, Handler handler, QObject *parent)
    : QObject(parent), m_name(name), m_verb(verb), m_handler(std::move(handler))
{
}

QString Server::name()
{
    if (m_server)
        return m_server->serverName();
    auto *server = new QLocalServer(this);
    // Только этот пользователь: задание чужому процессу передать нельзя.
    server->setSocketOptions(QLocalServer::UserAccessOption);
    const QString n = m_name;
    if (!server->listen(n)) {
        // Канал с тем же именем мог остаться от упавшего ядра с тем же номером процесса.
        QLocalServer::removeServer(n);
        if (!server->listen(n)) {
            delete server;
            return QString();
        }
    }
    connect(server, &QLocalServer::newConnection, this, &Server::onConnection);
    m_server = server;
    return n;
}

void Server::onConnection()
{
    while (QLocalSocket *s = m_server->nextPendingConnection()) {
        connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        // Строка может прийти частями: ответ — когда пришёл её конец.
        connect(s, &QLocalSocket::readyRead, this, [this, s] {
            if (!s->canReadLine()) {
                if (s->bytesAvailable() > kMaxLine)
                    s->abort();
                return;
            }
            const QString line = QString::fromUtf8(s->readLine()).trimmed();
            QString reply;
            if (line.startsWith(m_verb))
                reply = m_handler ? m_handler(line.mid(m_verb.size()).trimmed()) : QStringLiteral("ERROR no handler");
            else
                reply = QStringLiteral("ERROR unknown request");
            s->write(reply.toUtf8() + '\n');
            s->flush();     // канал закрывает спросивший: при закрытии отсюда Windows выбрасывает непрочитанный ответ
        });
    }
}

static SendResult send(const QString &server, const QString &request, QString *detail, int timeoutMs)
{
    if (server.isEmpty())
        return SendResult::NoKernel;
    QLocalSocket s;
    s.connectToServer(server);
    if (!s.waitForConnected(timeoutMs))
        return SendResult::NoKernel;
    s.write(request.toUtf8() + '\n');
    s.waitForBytesWritten(timeoutMs);   // false бывает и тогда, когда ответ уже пришёл
    while (!s.canReadLine()) {
        if (!s.waitForReadyRead(timeoutMs) && !s.canReadLine())
            return SendResult::Failed;
    }
    const QString reply = QString::fromUtf8(s.readLine()).trimmed();
    if (reply == QLatin1String("OK"))
        return SendResult::Ok;
    if (reply == QLatin1String("BUSY"))
        return SendResult::Busy;
    if (detail)
        *detail = reply.startsWith(QLatin1String("ERROR ")) ? reply.mid(6) : reply;
    return SendResult::Failed;
}

SendResult sendTask(const QString &server, const QString &tplPath, QString *detail, int timeoutMs)
{
    return send(server, QStringLiteral("RUN ") + tplPath, detail, timeoutMs);
}

QString fieldServerName(const QString &path)
{
    const QString full = QDir::cleanPath(QFileInfo(path).absoluteFilePath()).toLower();
    return QStringLiteral("tmc-field-") + QString::fromLatin1(QCryptographicHash::hash(full.toUtf8(), QCryptographicHash::Md5).toHex());
}

bool showNextField(const QString &shown, const QString &next)
{
    return send(fieldServerName(shown), QStringLiteral("NEXT ") + QFileInfo(next).absoluteFilePath(), nullptr, 1000) == SendResult::Ok;
}

} // namespace kernellink
