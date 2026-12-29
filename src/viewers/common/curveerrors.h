// curveerrors.h — ошибка в подписи кривой открывается щелчком.

/// @file curveerrors.h
/// @brief Щелчок по ошибке в подписях графика: рука вместо стрелки и окно с пояснением.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Подписи рисует вид
/// (`TMCGROUTView.cpp`), пояснения составляет `curveerror.h`. Только поток интерфейса.
#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QRectF>

#include <functional>

#include "curveerror.h"
#include "detailsdialog.h"

QT_BEGIN_NAMESPACE
class QAbstractScrollArea;
QT_END_NAMESPACE

/// Ошибка в подписи и её место на рисунке.
struct CurveFault
{
    tmcerr::Fault fault;
    QRectF        row;      ///< строка подписи, пиксели от угла рисунка
};

/// @brief Окно с пояснением: по странице на каждую кривую с ошибкой.
class CurveErrorDialog : public DetailsDialog
{
    Q_OBJECT
public:
    explicit CurveErrorDialog(QWidget *parent) : DetailsDialog(parent) { setObjectName(QStringLiteral("errorDialog")); }
    /// @brief Показывает ошибки.
    /// @param[in] faults   кривые с ошибками, не пусто
    /// @param[in] current  номер показываемой, с 0
    void setFaults(const QList<tmcerr::Fault> &faults, int current);

protected:
    Page page(int index) const override;

private:
    QList<tmcerr::Fault> m_faults;
};

/// @brief Следит за мышью над графиком. Принадлежит виджету графика.
class CurveErrors : public QObject
{
    Q_OBJECT
public:
    /// Читает ошибки документа; пусто — их нет.
    using Source = std::function<QList<CurveFault>()>;
    /// @brief Подключается к виджету графика.
    /// @param[in] area    виджет графика (владелец)
    /// @param[in] source  источник ошибок
    CurveErrors(QAbstractScrollArea *area, Source source);
    /// @brief Открывает окно с пояснением или поднимает уже открытое.
    /// @param[in] curve  номер кривой документа
    void show(int curve);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// @brief Кривая с ошибкой под указателем.
    /// @param[in] p  точка области рисования
    /// @return Номер кривой; -1 — под указателем ошибки нет.
    int faultAt(const QPointF &p) const;

    QAbstractScrollArea *m_area;
    Source m_source;
    QPointer<CurveErrorDialog> m_dialog;
    int  m_pressed = -1;    ///< кривая, на которой нажата кнопка
    bool m_hand = false;    ///< показан указатель-рука
};
