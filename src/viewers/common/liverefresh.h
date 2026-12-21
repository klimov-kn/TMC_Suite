// liverefresh.h — обновление графиков по ходу расчёта.
//
// Виды вьюверов сами проверяют файлы данных, но раз в 10 с. Пока ядро считает, этого мало:
// установление сигнала и фазы хочется видеть сразу. Здесь — более частая проверка тем же
// кодом вида; если чтение файла долгое, она сама становится реже.

/// @file liverefresh.h
/// @brief Слежение за расчётом: флажок и таймер частой проверки файлов данных.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#live
#pragma once

#include <QObject>

#include <functional>

QT_BEGIN_NAMESPACE
class QAction;
class QTimer;
QT_END_NAMESPACE

/// @brief Периодически вызывает проверку данных окон, пока включён флажок.
///
/// Пауза между проверками — 1 с, но не меньше десяти длительностей последней проверки и не
/// больше 10 с: чтение большого файла не занимает программу целиком. Пока нажата кнопка мыши
/// или открыто модальное окно, проверка откладывается.
class LiveRefresh : public QObject
{
    Q_OBJECT

public:
    /// @brief Создаёт флажок «Следить за расчётом» и запускает таймер.
    /// @param[in] on       начальное состояние
    /// @param[in] refresh  проверка данных всех окон документов
    /// @param[in] save     запись состояния флажка в настройки программы
    /// @param[in] parent   владелец
    LiveRefresh(bool on, std::function<void()> refresh, std::function<void(bool)> save, QObject *parent);

    /// @brief Возвращает флажок.
    /// @return Действие с состоянием «включено»; принадлежит объекту.
    QAction *action() const { return m_action; }
    /// @brief Вычисляет паузу до следующей проверки.
    /// @param[in] spentMs  длительность последней проверки, мс
    /// @return Пауза, мс: 1000 … 10000.
    static int pauseAfter(qint64 spentMs);

private:
    /// @brief Проверяет данные и назначает следующую проверку.
    void tick();

    /// Флажок.
    QAction *m_action;
    /// Таймер; однократный, заводится заново после каждой проверки.
    QTimer *m_timer;
    /// Проверка данных.
    std::function<void()> m_refresh;
};
