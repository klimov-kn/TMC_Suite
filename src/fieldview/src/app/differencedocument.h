// Разность двух расчётов как документ: те же окно, шкалы, такты и топология, что у файла поля.
/// @file differencedocument.h
/// @brief Документ «A - B»: такты с одинаковыми номерами двух открытых файлов поля, вычтенные узел за узлом.
///
/// Часть модуля FieldView (слой `app`). На диск ничего не пишет.
/// @see https://www.tamic.ru/docs/code/fieldview.html#difference
#pragma once

#include "fielddocument.h"

#include <utility>
#include <vector>

namespace fieldview {

/// @brief Разность полей двух файлов на одной сетке.
///
/// Вычитаются такты с одинаковыми номером и временем; у `.AMP` и `.FAZ` (итог расчёта, а не такт) — последние
/// кадры. Оба файла остаются обычными документами и следят за своими расчётами: новый такт любого из них сразу
/// появляется в разности. Создаёт и удаляет `MainWindow`; только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/fieldview.html#difference
class DifferenceDocument : public FieldDocument
{
    Q_OBJECT
public:
    /// @brief Строит разность и подписывается на изменения обоих файлов.
    /// @param[in] a  уменьшаемое (открытый документ)
    /// @param[in] b  вычитаемое (открытый документ)
    DifferenceDocument(std::shared_ptr<FieldDocument> a, std::shared_ptr<FieldDocument> b);
    /// @brief Уничтожает разность; файлы A и B остаются у своих окон.
    ~DifferenceDocument() override;

    /// @brief Возвращает уменьшаемое.
    /// @return Документ файла A.
    std::shared_ptr<FieldDocument> first() const { return m_a; }
    /// @brief Возвращает вычитаемое.
    /// @return Документ файла B.
    std::shared_ptr<FieldDocument> second() const { return m_b; }

    /// @brief Возвращает имя «A - B»; у файлов с одинаковыми именами добавлены папки.
    /// @return Имя для заголовка окна и сведений.
    QString fileName() const override;
    /// @copydoc FieldDocument::isDifference
    bool isDifference() const override { return true; }
    /// @brief Объясняет, почему вычитать нечего: разные сетки или нет общих тактов.
    /// @return Текст на языке интерфейса; пусто — общие такты есть.
    QString emptyReason() const override;
    /// @brief Возвращает оборот фазы исходных файлов: по самой разности его не определить.
    /// @return 360, 2*pi; 0 — файлы не фазовые.
    double knownTurn() const override;
    /// @brief Задаёт единицы фазы исходных файлов; при смене разность вычисляется заново.
    /// @param[in] units  0 — определить по размаху, 1 — градусы, 2 — радианы
    void setPhaseUnits(int units) override;
    /// @brief Возвращает наибольшее и среднеквадратичное расхождение такта.
    /// @param[in] i  номер такта
    /// @return Текст; пусто — такт ещё не вычислен.
    QString frameNote(int i) const override;
    /// @copydoc FieldDocument::nodeHistory
    std::vector<double> nodeHistory(size_t node) const override;
    /// @brief Включает или выключает слежение обоих файлов.
    /// @param[in] on  `true` — следить
    void setSyncEnabled(bool on) override;
    /// @brief Включает или выключает запоминание тактов обоих файлов.
    /// @param[in] on  `true` — запоминать
    void setRecordHistory(bool on) override;
    /// @brief Перечитывает оба файла.
    void reload() override;
    /// @brief Забывает такты обоих файлов, кроме последних.
    void clearHistory() override;

protected:
    /// @copydoc FieldDocument::loadFrame
    bool loadFrame(int i, FieldFrame *out, QString *error) override;
    /// @brief Топология берётся у файла A.
    /// @return Путь к файлу A.
    QString topologySource() const override { return m_a->path(); }

private:
    /// @brief Пара тактов и итог их вычитания.
    struct Pair
    {
        /// @name Номера тактов
        ///@{
        /// Такт файла A и такт файла B.
        int a = 0, b = 0;
        ///@}
        /// Наибольший модуль поля A в этом такте, единицы файла; отрицательный — такт ещё не вычислен.
        double reference = -1;
        /// Среднеквадратичная разность по узлам, единицы файла.
        double rms = 0;
    };
    /// @brief Подбирает пары тактов заново и сообщает об изменении.
    void rebuild();
    /// @brief Вычисляет размах ещё одного такта: шкала «по всем тактам» не зависит от порядка просмотра.
    void measureNext();
    /// Уменьшаемое.
    std::shared_ptr<FieldDocument> m_a;
    /// Вычитаемое.
    std::shared_ptr<FieldDocument> m_b;
    /// Пары тактов; номер пары — номер такта разности.
    std::vector<Pair> m_pairs;
    /// Единицы фазы: 0 — по размаху, 1 — градусы, 2 — радианы.
    int m_units = 0;
    /// Таймер подсчёта размаха в паузах между событиями.
    QTimer m_measure;
};

} // namespace fieldview
