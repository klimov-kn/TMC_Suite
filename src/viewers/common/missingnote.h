// missingnote.h — надпись на пустом графике: каких файлов нет и что сделать.

/// @file missingnote.h
/// @brief Пояснение поверх главного графика, когда данные кривых не прочитаны.
///
/// Документ графика хранит только имена файлов расчёта. Если задание ещё не посчитано, кривых нет, и раньше об этом
/// говорила лишь подпись `Error_when_read_…`. Надпись называет файлы и предлагает открыть готовый документ из соседней
/// папки `results`, если он там есть.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#missing
#pragma once

#include <QFileInfo>
#include <QLabel>
#include <QStringList>

#include <cstring>
#include <functional>

/// Непрочитанные файлы документа.
struct MissingData
{
    QStringList absent;     ///< файлов нет: имена без пути
    QStringList bad;        ///< файл есть, но нужных данных в нём нет
    bool operator==(const MissingData &o) const { return absent == o.absent && bad == o.bad; }
};

/// @brief Собирает файлы, из-за которых у кривых нет данных.
/// @tparam Doc  `TMC_GR_DOC` или его вариант в TMC_DN
/// @param[in] doc  графики документа
template <class Doc>
MissingData tmcMissingData(const Doc &doc)
{
    MissingData m;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const auto &g = doc.psGraph[i];
        // Подпись с ошибкой ставит чтение документа; до первого чтения её нет.
        if (g.nPoint > 0 || !g.szGrapPodp || std::strncmp(g.szGrapPodp, "Error_when_read", 15) != 0 || !g.szFileName || !*g.szFileName)
            continue;
        const QFileInfo file(QString::fromLocal8Bit(g.szFileName));
        QStringList &list = file.isFile() ? m.bad : m.absent;
        if (!list.contains(file.fileName(), Qt::CaseInsensitive))
            list << file.fileName();
    }
    return m;
}

/// Надпись вверху окна графика; сама появляется и исчезает вслед за данными.
class MissingNote : public QLabel
{
    Q_OBJECT
public:
    /// @param[in] area      область рисования графика
    /// @param[in] document  путь документа; пусто — документ ещё не записан
    /// @param[in] missing   отдаёт непрочитанные файлы
    /// @param[in] open      открывает другой документ
    MissingNote(QWidget *area, const QString &document, std::function<MissingData()> missing, std::function<void(const QString &)> open,
                std::function<QRect()> plot = {});
    /// @brief Проверяет данные и обновляет надпись.
    void refresh();

protected:
    /// @brief Держит надпись по ширине области рисования.
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void place();

    QString m_document;
    std::function<MissingData()> m_missing;
    MissingData m_shown;
    std::function<QRect()> m_plot;
    bool m_hidden = false;      ///< закрыта человеком: появится, только если список файлов изменится
};
