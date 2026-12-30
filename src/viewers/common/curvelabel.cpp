// Имя файла в подписи кривой — описание в curvelabel.h.
/// @file curvelabel.cpp
/// @brief Реализация `curvelabel.h`.
#include "curvelabel.h"

#include <algorithm>
#include <cctype>

namespace tmclabel {

namespace {

/// Строчные латинские буквы; остальные байты не меняются — кодировка строки неизвестна.
std::string lower(std::string s)
{
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}

/// Путь для сравнения.
std::string plain(const std::string &path)
{
    std::string s = lower(path);
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}

bool digit(char c)
{
    return c >= '0' && c <= '9';
}

/// Папка файла без пути к ней; пусто — в пути папки нет.
std::string folder(const std::string &path)
{
    const size_t end = path.find_last_of("\\/");
    if (end == std::string::npos || end == 0)
        return std::string();
    const size_t from = path.find_last_of("\\/", end - 1);
    return path.substr(from == std::string::npos ? 0 : from + 1, end - (from == std::string::npos ? 0 : from + 1));
}

} // namespace

std::string baseName(const std::string &path)
{
    const size_t slash = path.find_last_of("\\/");
    std::string s = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = s.rfind('.');
    if (dot != std::string::npos && dot > 0)
        s.resize(dot);
    const std::string low = lower(s);
    if (low.size() > 3 && low.compare(low.size() - 3, 3, "mhz") == 0) {
        size_t k = low.size() - 3;
        while (k > 0 && (digit(low[k - 1]) || low[k - 1] == '.'))
            --k;
        if (k > 1 && k < low.size() - 3 && low[k - 1] == '_')
            s.resize(k - 1);
    }
    return s;
}

std::string suffix(const std::vector<std::string> &files, const std::string &own, const std::string &label, int mode)
{
    if (mode == NEVER || own.empty())
        return std::string();
    const std::string base = baseName(own), low = lower(base);
    const auto calculation = [](const std::string &f) { return plain(folder(f)) + '/' + lower(baseName(f)); };
    bool several = false, twin = false;
    for (const std::string &f : files) {
        if (f.empty() || calculation(f) == calculation(own))
            continue;
        several = true;
        twin = twin || lower(baseName(f)) == low;
    }
    if (mode == SEVERAL && !several)
        return std::string();
    // Короткое имя случайно встречается внутри слов: считается, только если подпись из него и состоит.
    const std::string text = lower(label);
    if (!twin && (base.size() >= 3 ? text.find(low) != std::string::npos : text == low))
        return std::string();
    return " [" + (twin ? folder(own) + '/' : std::string()) + base + ']';
}

std::string taskSuffix(const std::vector<std::string> &files, const std::string &own, int mode)
{
    if (mode == NEVER || own.empty() || !g_taskField)
        return std::string();
    std::string out;
    for (int k = 0; k < FIELDS; ++k) {
        const std::string value = g_taskField(own, k);
        if (value.empty())
            continue;
        if (mode == SEVERAL) {
            // Имя задания, совпавшее с именем файла, уже сказано добавкой с именем.
            if (k == TASK && lower(baseName(value)) == lower(baseName(own)))
                continue;
            if (std::all_of(files.begin(), files.end(), [&](const std::string &f) { return f.empty() || g_taskField(f, k) == value; }))
                continue;
        }
        out += (out.empty() ? " {" : ", ") + value;
    }
    return out.empty() ? out : out + '}';
}

} // namespace tmclabel
