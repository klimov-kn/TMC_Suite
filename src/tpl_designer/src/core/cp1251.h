/// @file cp1251.h
/// @brief Кодировка файлов задания: чтение UTF-8 и прежней CP1251, запись UTF-8.
///
/// Часть ядра TPL Designer. Все файлы для ядер (`.tpl`, `_step.h`, `.sig`, пакетные
/// файлы) пишутся в UTF-8 без метки в начале, переводы строк CRLF; задания прежних версий
/// в CP1251 читаются через `readTplFileText`. Правило — docs/standart-kodirovok-i-chisel.md.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#encoding
#pragma once

#include <QByteArray>
#include <QString>

namespace tpl {

/// Декодирует байты из CP1251 в строку.
///
/// Своя таблица: Qt кодировку windows-1251 не знает, а на Linux и macOS системной нет. Байту 0x98, которому в CP1251 не сопоставлен символ,
/// отдаём U+FFFD (так же поступает Windows) — потерей это не считаем:
/// файл всё равно надо показать пользователю, а не молча отвергнуть.
/// @brief Декодирует байты CP1251 в строку Unicode.
/// @param[in] bytes  байты в CP1251.
/// @return Строка той же длины; байт 0x98 -> U+FFFD.
QString fromCp1251(const QByteArray &bytes);

/// Декодирует содержимое файла задания, САМ определяя кодировку.
///
/// Новые файлы — UTF-8, написанные до версии 5.2 — CP1251.
/// Правило: BOM -> UTF-8; иначе текст, целиком проходящий проверку UTF-8 и
/// содержащий хотя бы один байт >= 0x80, считаем UTF-8; всё остальное — CP1251.
/// Чистый ASCII в обеих кодировках один и тот же, так что выбор на нём не важен.
/// \p wasUtf8 (если передан) сообщает, какая ветка сработала.
/// @brief Декодирует байты файла задания, выбирая между UTF-8 и CP1251.
/// @param[in]  bytes    содержимое файла.
/// @param[out] wasUtf8  если не `nullptr` — true, когда текст разобран как UTF-8 (по BOM или проверке).
/// @return Декодированный текст (переводы строк не меняются).
QString decodeTplBytes(const QByteArray &bytes, bool *wasUtf8 = nullptr);

/// Читает файл задания (или включаемый .h) с автоопределением кодировки.
/// Возвращает false, если файл не открылся; текст нормализуется к переводам '\n'.
/// @brief Читает текстовый файл задания с автоопределением кодировки.
/// @param[in]  path     путь к файлу.
/// @param[out] text     если не `nullptr` — текст с переводами строк LF.
/// @param[out] error    если не `nullptr` — причина отказа (по-русски).
/// @param[out] wasUtf8  если не `nullptr` — true, когда файл был в UTF-8.
/// @return true — файл прочитан; false — не открылся.
bool readTplFileText(const QString &path, QString *text, QString *error = nullptr,
                     bool *wasUtf8 = nullptr);

/// @brief Байты файла задания: UTF-8 без метки, переводы строк CRLF на любой системе.
///
/// CRLF — чтобы задание, сделанное на macOS, было тем же файлом, что и на Windows.
QByteArray taskBytes(const QString &text);

/// @brief Записывает текст в файл (`taskBytes`), через `QSaveFile`: обрезанного файла не остаётся.
/// @param[in]  path   путь к файлу (перезаписывается).
/// @param[in]  text   текст; переводы строк любые.
/// @param[out] error  если не `nullptr` — причина отказа.
/// @return true — файл записан целиком.
bool writeTaskText(const QString &path, const QString &text, QString *error = nullptr);

} // namespace tpl
