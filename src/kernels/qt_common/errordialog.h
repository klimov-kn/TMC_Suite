/// @file errordialog.h
/// @brief Окно «Ошибка» ядра и щёлкаемая надпись строки состояния.
///
/// Тексты и место ошибки готовит errorhelp.h, здесь только показ.
#pragma once

#include "detailsdialog.h"
#include "errorhelp.h"

#include <QLabel>
#include <QVector>

/// Сообщение расчёта и задание, к которому оно относится.
struct KernelProblem {
    errorhelp::Message message;
    QString            task;        ///< путь к файлу `.tpl`
    errorhelp::Place   place = {};  ///< место, если его уже нашла проверка задания
    bool               placed = false; ///< true — место искать не надо
};

/// @brief Надпись строки состояния: с сообщением об ошибке выглядит как ссылка и нажимается.
///
/// Щелчок, Enter и пробел подают `clicked`. Длинный текст сокращается многоточием и не
/// расширяет окно программы.
class ProblemLabel : public QLabel
{
    Q_OBJECT
public:
    explicit ProblemLabel(const QString &text, QWidget *parent = nullptr);
    /// @brief Включает вид ссылки.
    /// @param[in] kind  Kind::None — обычная надпись; ошибка — красная, предупреждение — жёлтая
    void setProblem(errorhelp::Kind kind);
    QSize minimumSizeHint() const override;

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    errorhelp::Kind m_kind = errorhelp::Kind::None;
};

/// @brief Окно с сообщением: исходный текст, описание, что сделать, место в задании.
class ErrorDialog : public DetailsDialog
{
    Q_OBJECT
public:
    explicit ErrorDialog(QWidget *parent = nullptr);
    /// @brief Показывает список сообщений одного расчёта.
    /// @param[in] problems  сообщения; пустой список — ничего не меняется
    /// @param[in] current   номер показываемого сообщения, с 0
    void setProblems(const QVector<KernelProblem> &problems, int current);

protected:
    Page page(int index) const override;

private:
    QVector<KernelProblem> m_problems;
};
