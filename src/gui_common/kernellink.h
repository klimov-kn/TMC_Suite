/// @file kernellink.h
/// @brief Связь счётного ядра с TPL Designer, запущенным из него: «рассчитать в том же ядре».
///
/// Часть модуля «Общий слой интерфейса» (библиотека `tmc_kernel_link`, Qt Network).
///
/// Ядро H или X по команде «New task (TPL Designer)» открывает локальный канал
/// (`QLocalServer`) и запускает TPL Designer с ключами `--kernel-link <имя канала>` и
/// `--kernel H|X`. Кнопка «Рассчитать в ядре» TPL Designer сохраняет задание и посылает
/// по каналу одну строку `RUN <путь к .tpl>`; ядро открывает задание у себя и начинает
/// расчёт. Ответ — одна строка: `OK`, `BUSY` (идёт другой расчёт) или `ERROR <текст>`.
/// Строки — UTF-8, конец — `\n`. Нет канала (ядро закрыли) — TPL Designer запускает
/// новое ядро, как при самостоятельном запуске.
/// @see https://www.tamic.ru/docs/code/gui-common.html#kernel-link
#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QLocalServer;

/// @brief Связь ядра и TPL Designer: имена ключей, канал ядра, отправка задания.
namespace kernellink {

/// Ключ TPL Designer: имя канала ядра, из которого он запущен.
inline constexpr const char *kLinkOption = "--kernel-link";
/// Ключ TPL Designer: ядро, из которого он запущен, — `H` или `X`.
inline constexpr const char *kKernelOption = "--kernel";
/// Ключ ядра: открыть задание и сразу начать расчёт; окно после расчёта не закрывается
/// (в отличие от `/Ar`, после которого окно закрывается при удачном расчёте).
inline constexpr const char *kRunOption = "--run";
/// Ключ ядра `--step=N`: открыть задание, перейти к шагу N и посчитать только его с выводом топологии и полей и с
/// синхронизацией. Так TPL Designer показывает поле для выбранного датчика.
inline constexpr const char *kStepOption = "--step=";

/// @brief Имя канала ядра.
/// @param[in] kernel  `'H'` или `'X'`.
/// @param[in] pid     номер процесса ядра (`QCoreApplication::applicationPid()`).
/// @return Например, `tmc-kernel-h-1234`: у каждого запущенного ядра свой канал.
QString serverName(char kernel, qint64 pid);

/// @brief Канал на стороне ядра: принимает `RUN <путь>` и отвечает.
///
/// Открывается по первому вызову `name()`; живёт, пока жив объект. Не потокобезопасен
/// (поток интерфейса ядра).
class Server : public QObject
{
    Q_OBJECT
public:
    /// @brief Что сделать с заданием: вернуть `OK`, `BUSY` или `ERROR <текст>`.
    using Handler = std::function<QString(const QString &tplPath)>;

    /// @param[in] kernel   `'H'` или `'X'` — для имени канала.
    /// @param[in] handler  обработчик запроса; вызывается в потоке интерфейса.
    /// @param[in] parent   владелец.
    Server(char kernel, Handler handler, QObject *parent = nullptr);

    /// @brief Канал с готовым именем и своим словом запроса.
    /// @param[in] name  имя канала
    /// @param[in] verb  слово запроса с пробелом, например `"NEXT "`
    Server(const QString &name, const QString &verb, Handler handler, QObject *parent = nullptr);

    /// @brief Имя канала; канал открывается при первом вызове.
    /// @return Имя для ключа `--kernel-link`; пусто — канал открыть не удалось.
    QString name();

private:
    void onConnection();

    QString m_name;
    QString m_verb = QStringLiteral("RUN ");
    Handler m_handler;
    QLocalServer *m_server = nullptr;
};

/// @brief Итог передачи задания ядру.
enum class SendResult {
    Ok,      ///< ядро приняло задание и начало расчёт
    Busy,    ///< ядро занято другим расчётом
    NoKernel,///< канала нет: ядро закрыто
    Failed   ///< ядро ответило ошибкой или не ответило
};

/// @brief Передаёт задание ядру по каналу и ждёт ответа.
/// @param[in]  server   имя канала (значение ключа `--kernel-link`).
/// @param[in]  tplPath  полный путь к сохранённому `.tpl`.
/// @param[out] detail   текст ошибки ядра (при `Failed`); может быть `nullptr`.
/// @param[in]  timeoutMs  сколько ждать соединения и ответа, мс.
/// @return Итог передачи.
SendResult sendTask(const QString &server, const QString &tplPath, QString *detail = nullptr,
                    int timeoutMs = 5000);

/// @brief Имя канала окна FieldView, в котором открыт файл поля `path`.
QString fieldServerName(const QString &path);

/// @brief Просит FieldView, показывающий поле `shown`, открыть файл следующего шага `next`.
/// @return false — такого окна нет
bool showNextField(const QString &shown, const QString &next);

} // namespace kernellink
