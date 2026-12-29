/// @file numberinput.h
/// @brief Поля для чисел: дробная часть — только через точку, неверный ввод виден и значения не меняет.
///
/// Обычные `QDoubleSpinBox` и `QSpinBox` молча пропускают знак, который им не подходит:
/// «2,5» становится 25, «1e3» — 13, а при немецких и русских настройках Windows и «2.5» — 25.
/// Здесь такой текст остаётся в поле красным, а после выхода из поля возвращается прежнее число.
/// Правило для всего пакета — раздел «Числа» в docs/standart-kodirovok-i-chisel.md.
#pragma once

#include <QDoubleSpinBox>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSpinBox>
#include <QStyledItemDelegate>

#include <type_traits>

namespace tmcui {

/// @brief Локаль чисел пакета: точка, без разделителей тысяч. От настроек Windows не зависит.
QLocale numberLocale();

/// @brief Читает число: точка, допустим порядок («1e18»); запятая — ошибка.
/// @param[in]  text   текст поля; пробелы по краям не мешают
/// @param[out] value  число; при ошибке не меняется
/// @return false — это не конечное число.
bool readNumber(const QString &text, double *value);

/// @brief Делает из строки поле числа: неверный текст красный, после выхода из поля — прежнее число.
/// @param[in,out] edit  поле; пустая строка допустима
void watchNumber(QLineEdit *edit);

/// @brief Красит текст поля как ошибку или возвращает обычный вид.
void markNumber(QLineEdit *edit, bool good);

/// @brief Клавиша «.» цифрового блока: при русской и немецкой раскладке она даёт запятую, в поле числа нужна точка.
/// @return true — точка вставлена, нажатие обработано.
bool keypadPoint(QKeyEvent *event, QLineEdit *edit);

/// @brief Подсказка у поля о неверном числе.
/// @param[in] field  поле
/// @param[in] text   что введено
/// @param[in] kept   true — уже возвращено прежнее значение
void explainNumber(QWidget *field, const QString &text, bool kept);

/// @brief Правка ячеек таблицы с числами: неверное число в таблицу не попадает.
class NumberDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override;
};

/// @brief Счётчик с проверкой ввода. Основа — `QDoubleSpinBox` или `QSpinBox`.
template <class Base>
class NumberField : public Base
{
public:
    explicit NumberField(QWidget *parent = nullptr) : Base(parent)
    {
        this->setLocale(numberLocale());
        QObject::connect(this->lineEdit(), &QLineEdit::textChanged, this, [this](const QString &text) {
            const bool bad = foreign(text);
            markNumber(this->lineEdit(), !bad);
            if (bad)
                explainNumber(this, bare(text), false);
        });
        // Прежнее число возвращает сама основа и сигнала textChanged при этом не даёт.
        const auto settled = [this] { markNumber(this->lineEdit(), !foreign(this->lineEdit()->text())); };
        QObject::connect(this, &Base::valueChanged, this, settled);
        QObject::connect(this, &QAbstractSpinBox::editingFinished, this, [this, settled] {
            m_before = this->value();
            settled();
        });
    }

    void stepBy(int steps) override
    {
        Base::stepBy(steps);
        m_before = this->value();
    }

protected:
    QValidator::State validate(QString &text, int &pos) const override
    {
        // Пробел основа молча выбрасывает («1 000» → 1000): он остаётся в поле до конца правки.
        return foreign(text) || padded(text) ? QValidator::Intermediate : Base::validate(text, pos);
    }

    void fixup(QString &text) const override
    {
        if (!foreign(text)) {
            if (padded(text))
                text = this->prefix() + bare(text) + this->suffix();
            Base::fixup(text);
            return;
        }
        explainNumber(const_cast<NumberField *>(this), bare(text), true);
        text = this->prefix() + this->textFromValue(m_before) + this->suffix();
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (!keypadPoint(event, this->lineEdit()))
            Base::keyPressEvent(event);
    }

    void focusInEvent(QFocusEvent *event) override
    {
        m_before = this->value();
        Base::focusInEvent(event);
    }

private:
    /// Текст без подписей до и после числа.
    QString bare(const QString &text) const
    {
        return text.mid(this->prefix().size(), text.size() - this->prefix().size() - this->suffix().size()).trimmed();
    }

    /// Целы ли подписи; повреждённые разбирает основа.
    bool whole(const QString &text) const
    {
        return text.startsWith(this->prefix()) && text.endsWith(this->suffix())
            && text.size() >= this->prefix().size() + this->suffix().size() && text != this->specialValueText();
    }

    /// Есть ли пробелы по краям числа.
    bool padded(const QString &text) const
    {
        return whole(text) && !bare(text).isEmpty()
            && bare(text).size() != text.size() - this->prefix().size() - this->suffix().size();
    }

    /// Есть ли в числе посторонний знак.
    bool foreign(const QString &text) const
    {
        if (!whole(text))
            return false;
        const QString number = bare(text);
        for (const QChar c : number)
            if (!(c >= QLatin1Char('0') && c <= QLatin1Char('9')) && c != QLatin1Char('-') && c != QLatin1Char('+')
                && !(c == QLatin1Char('.') && std::is_base_of_v<QDoubleSpinBox, Base>))
                return true;
        return false;
    }

    /// Значение до начала правки: к нему возвращается поле с неверным текстом.
    decltype(std::declval<Base>().value()) m_before{};
};

using NumberBox = NumberField<QDoubleSpinBox>;  ///< дробное число
using CountBox = NumberField<QSpinBox>;         ///< целое число

} // namespace tmcui
