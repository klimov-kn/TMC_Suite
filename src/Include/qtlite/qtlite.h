/// @file qtlite.h
/// @brief Строки, списки, регулярные выражения и файлы под именами Qt поверх стандартной библиотеки.
///
/// Общий код 5.2 (пояснения к ошибкам ядра, датчики, наборы файлов) написан для Qt6-версии. Этот слой позволяет собирать
/// его в MFC без изменений. Здесь только то, что этот код использует; от Qt в программе ничего нет.
/// Отличия: `^` и `$` — только начало и конец текста; сравнение имён файлов — без учёта регистра, как в Windows.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _AFX
#include <windows.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

typedef unsigned short ushort;
typedef long long qint64;
typedef unsigned char uchar;
typedef int qsizetype;        // у контейнеров этого слоя размер — int

namespace Qt {
enum CaseSensitivity { CaseInsensitive, CaseSensitive };
enum SplitBehavior { KeepEmptyParts, SkipEmptyParts };
}

template <class T> T qMin(T a, T b) { return b < a ? b : a; }
template <class T> T qMax(T a, T b) { return a < b ? b : a; }
template <class T> T qAbs(T a) { return a < 0 ? -a : a; }
template <class A, class B> using QPair = std::pair<A, B>;
template <class A, class B> auto qMakePair(A a, B b) { return std::pair<A, B>(a, b); }
inline int qstrcmp(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : ""); }
inline double qQNaN() { return std::numeric_limits<double>::quiet_NaN(); }

/// @brief Символ UTF-16.
class QChar
{
public:
    QChar(wchar_t c = 0) : m_c(c) {}
    ushort unicode() const { return ushort(m_c); }
    bool isSpace() const { return m_c == L' ' || (m_c >= 9 && m_c <= 13) || m_c == 0xA0; }
    bool isDigit() const { return m_c >= L'0' && m_c <= L'9'; }
    bool isLetter() const { return ::IsCharAlphaW(m_c) != 0; }
    bool operator==(QChar o) const { return m_c == o.m_c; }
    bool operator!=(QChar o) const { return m_c != o.m_c; }
    bool operator<(QChar o) const { return m_c < o.m_c; }
    wchar_t w() const { return m_c; }
private:
    wchar_t m_c;
};
inline QChar QLatin1Char(char c) { return QChar(wchar_t(uchar(c))); }

/// @brief Байты.
class QByteArray
{
public:
    QByteArray() {}
    QByteArray(const char *p) : m_s(p ? p : "") {}
    QByteArray(const char *p, int n) : m_s(n < 0 ? std::string(p ? p : "") : std::string(p, size_t(n))) {}
    QByteArray(const std::string &s) : m_s(s) {}
    static QByteArray number(qint64 v) { return std::to_string(v); }
    static QByteArray number(double v, char f, int prec) { const char form[] = { '%', '.', '*', f, 0 }; char sz[400]; sprintf_s(sz, form, prec, v); return QByteArray(sz); }
    const char *constData() const { return m_s.c_str(); }
    const char *data() const { return m_s.c_str(); }
    int size() const { return int(m_s.size()); }
    bool isEmpty() const { return m_s.empty(); }
    void clear() { m_s.clear(); }
    char operator[](int i) const { return m_s[size_t(i)]; }
    QByteArray right(int n) const { return n >= size() ? *this : QByteArray(m_s.substr(m_s.size() - size_t(n))); }
    QByteArray left(int n) const { return m_s.substr(0, size_t(qMax(0, n))); }
    QByteArray mid(int p, int n = -1) const { return p >= size() ? QByteArray() : QByteArray(m_s.substr(size_t(p), n < 0 ? std::string::npos : size_t(n))); }
    bool startsWith(const char *p) const { return m_s.compare(0, strlen(p), p) == 0; }
    int indexOf(const char *p, int from = 0) const { const size_t k = m_s.find(p, size_t(from)); return k == std::string::npos ? -1 : int(k); }
    QByteArray trimmed() const { size_t a = m_s.find_first_not_of(" \t\r\n\f\v"), b = m_s.find_last_not_of(" \t\r\n\f\v"); return a == std::string::npos ? QByteArray() : QByteArray(m_s.substr(a, b - a + 1)); }
    double toDouble(bool *ok = nullptr) const { const QByteArray t = trimmed(); char *e = nullptr; const double v = strtod(t.constData(), &e); const bool good = !t.isEmpty() && *e == 0; if (ok) *ok = good; return good ? v : 0; }
    std::string toStdString() const { return m_s; }
    QByteArray &operator+=(const QByteArray &o) { m_s += o.m_s; return *this; }
    QByteArray &operator+=(char c) { m_s += c; return *this; }
    friend QByteArray operator+(QByteArray a, const QByteArray &b) { a += b; return a; }
    friend QByteArray operator+(QByteArray a, char c) { a += c; return a; }
    int indexOf(char c) const { const size_t k = m_s.find(c); return k == std::string::npos ? -1 : int(k); }
    QByteArray toLower() const { std::string r = m_s; for (char &c : r) if (c >= 'A' && c <= 'Z') c += 32; return r; }
    int toInt(bool *ok = nullptr) const { char *end = nullptr; const long v = strtol(m_s.c_str(), &end, 10); if (ok) *ok = end != m_s.c_str() && !*end; return int(v); }
    QByteArray simplified() const { std::string r; bool gap = false; for (const char c : m_s) { if (isspace(uchar(c))) { gap = !r.empty(); continue; } if (gap) r += ' '; gap = false; r += c; } return r; }
    std::vector<QByteArray> split(char c) const { std::vector<QByteArray> r; for (size_t p = 0;;) { const size_t k = m_s.find(c, p); r.push_back(m_s.substr(p, k == std::string::npos ? k : k - p)); if (k == std::string::npos) return r; p = k + 1; } }
    bool operator==(const QByteArray &o) const { return m_s == o.m_s; }
    bool operator!=(const QByteArray &o) const { return m_s != o.m_s; }
    bool operator<(const QByteArray &o) const { return m_s < o.m_s; }
private:
    std::string m_s;
};

class QRegularExpression;
class QStringList;

/// @brief Строка UTF-16; узкий текст в конструкторе — UTF-8.
class QString
{
public:
    QString() {}
    QString(const char *utf8) : m_s(wide(utf8 ? std::string(utf8) : std::string(), CP_UTF8)) {}
    QString(const QByteArray &utf8) : m_s(wide(utf8.toStdString(), CP_UTF8)) {}
    QString(QChar c) : m_s(1, c.w()) {}
    QString(const std::wstring &s) : m_s(s) {}
    static QString fromUtf8(const char *p, int n = -1) { return wide(n < 0 ? std::string(p) : std::string(p, size_t(n)), CP_UTF8); }
    static QString fromUtf8(const QByteArray &b) { return wide(b.toStdString(), CP_UTF8); }
    static QString fromLocal8Bit(const char *p) { return wide(std::string(p ? p : ""), CP_ACP); }
    static QString fromLocal8Bit(const QByteArray &b) { return wide(b.toStdString(), CP_ACP); }
    static QString fromLatin1(const char *p, int n = -1) { return wide(n < 0 ? std::string(p) : std::string(p, size_t(n)), 28591); }
    static QString fromLatin1(const QByteArray &b) { return wide(b.toStdString(), 28591); }
    static QString fromStdString(const std::string &s) { return wide(s, CP_UTF8); }
    static QString number(int v) { return std::to_wstring(v); }
    static QString number(qint64 v) { return std::to_wstring(v); }
    static QString number(double v, char f = 'g', int prec = 6) { const char form[] = { '%', '.', '*', f, 0 }; char sz[400]; sprintf_s(sz, form, prec, v); return QString(sz); }

    QByteArray toUtf8() const { return narrow(CP_UTF8); }
    QByteArray toLocal8Bit() const { return narrow(CP_ACP); }
    std::string toStdString() const { return narrow(CP_UTF8); }
    const std::wstring &toStdWString() const { return m_s; }
    const wchar_t *w() const { return m_s.c_str(); }

    int size() const { return int(m_s.size()); }
    int length() const { return size(); }
    bool isEmpty() const { return m_s.empty(); }
    void clear() { m_s.clear(); }
    void reserve(int n) { m_s.reserve(size_t(n)); }
    void truncate(int n) { if (n < size()) m_s.resize(size_t(qMax(0, n))); }
    QChar operator[](int i) const { return m_s[size_t(i)]; }
    QChar at(int i) const { return m_s[size_t(i)]; }
    std::vector<QChar> chars() const { return std::vector<QChar>(m_s.begin(), m_s.end()); }
    const wchar_t *begin() const { return m_s.data(); }
    const wchar_t *end() const { return m_s.data() + m_s.size(); }

    QString mid(int p, int n = -1) const { return p >= size() ? QString() : QString(m_s.substr(size_t(qMax(0, p)), n < 0 ? std::wstring::npos : size_t(n))); }
    QString left(int n) const { return m_s.substr(0, size_t(qMax(0, n))); }
    QString right(int n) const { return n >= size() ? *this : mid(size() - n); }
    QString chopped(int n) const { return left(size() - n); }
    QString toLower() const { std::wstring s = m_s; if (!s.empty()) ::CharLowerBuffW(&s[0], DWORD(s.size())); return s; }
    QString trimmed() const
    {
        int a = 0, b = size();
        while (a < b && QChar(m_s[size_t(a)]).isSpace()) ++a;
        while (b > a && QChar(m_s[size_t(b) - 1]).isSpace()) --b;
        return mid(a, b - a);
    }
    QString simplified() const
    {
        std::wstring r;
        bool gap = false;
        for (wchar_t c : m_s) {
            if (QChar(c).isSpace()) { gap = !r.empty(); continue; }
            if (gap) r += L' ';
            gap = false;
            r += c;
        }
        return r;
    }
    int compare(const QString &o, Qt::CaseSensitivity cs = Qt::CaseSensitive) const
    {
        return cs == Qt::CaseSensitive ? m_s.compare(o.m_s) : ::CompareStringOrdinal(m_s.c_str(), size(), o.m_s.c_str(), o.size(), TRUE) - CSTR_EQUAL;
    }
    bool startsWith(const QString &o, Qt::CaseSensitivity cs = Qt::CaseSensitive) const { return size() >= o.size() && left(o.size()).compare(o, cs) == 0; }
    bool startsWith(QChar c) const { return !isEmpty() && at(0) == c; }
    bool endsWith(const QString &o, Qt::CaseSensitivity cs = Qt::CaseSensitive) const { return size() >= o.size() && right(o.size()).compare(o, cs) == 0; }
    bool endsWith(QChar c) const { return !isEmpty() && at(size() - 1) == c; }
    int indexOf(const QString &o, int from = 0) const { const size_t k = m_s.find(o.m_s, size_t(qMax(0, from))); return k == std::wstring::npos ? -1 : int(k); }
    int lastIndexOf(const QString &o) const { const size_t k = m_s.rfind(o.m_s); return k == std::wstring::npos ? -1 : int(k); }
    bool contains(const QString &o, Qt::CaseSensitivity cs = Qt::CaseSensitive) const { return cs == Qt::CaseSensitive ? indexOf(o) >= 0 : toLower().indexOf(o.toLower()) >= 0; }
    bool contains(const QRegularExpression &r) const;
    int count(const QString &o) const { int n = 0; for (int p = indexOf(o); p >= 0; p = indexOf(o, p + 1)) ++n; return n; }
    QString &replace(const QString &a, const QString &b)
    {
        if (!a.isEmpty()) for (size_t p = m_s.find(a.m_s); p != std::wstring::npos; p = m_s.find(a.m_s, p + b.m_s.size())) m_s.replace(p, a.m_s.size(), b.m_s);
        return *this;
    }
    QString &replace(const QRegularExpression &r, const QString &b);
    QString &remove(const QString &a) { return replace(a, QString()); }
    QString &remove(const QRegularExpression &r) { return replace(r, QString()); }
    inline QStringList split(QChar c, Qt::SplitBehavior b = Qt::KeepEmptyParts) const;
    inline QStringList split(const QRegularExpression &r, Qt::SplitBehavior b = Qt::KeepEmptyParts) const;
    inline QString section(QChar c, int a, int b) const;
    inline QString section(const QRegularExpression &r, int a, int b) const;

    int toInt(bool *ok = nullptr) const { const std::wstring t = trimmed().m_s; wchar_t *e = nullptr; const long v = wcstol(t.c_str(), &e, 10); const bool good = !t.empty() && *e == 0; if (ok) *ok = good; return good ? int(v) : 0; }
    double toDouble(bool *ok = nullptr) const { return toUtf8().toDouble(ok); }

    /// Подставляет значение на место метки с наименьшим номером.
    QString arg(double v, int, char f, int prec) const { return arg(number(v, f, prec)); }
    QString arg(const QString &a) const { const QString *p[] = { &a }; return put(p, 1); }
    QString arg(const QString &a, const QString &b) const { const QString *p[] = { &a, &b }; return put(p, 2); }
    QString arg(const QString &a, const QString &b, const QString &c) const { const QString *p[] = { &a, &b, &c }; return put(p, 3); }
    QString arg(const QString &a, const QString &b, const QString &c, const QString &d) const { const QString *p[] = { &a, &b, &c, &d }; return put(p, 4); }
    QString arg(const QString &a, const QString &b, const QString &c, const QString &d, const QString &e) const { const QString *p[] = { &a, &b, &c, &d, &e }; return put(p, 5); }
    QString arg(int v) const { return arg(number(v)); }
    QString arg(qint64 v) const { return arg(number(v)); }
    QString arg(size_t v) const { return arg(number(qint64(v))); }
    QString arg(double v) const { return arg(number(v)); }
    QString arg(QChar c) const { return arg(QString(c)); }

    QString &operator+=(const QString &o) { m_s += o.m_s; return *this; }
    QString &operator+=(QChar c) { m_s += c.w(); return *this; }
    friend QString operator+(QString a, const QString &b) { a += b; return a; }
    bool operator==(const QString &o) const { return m_s == o.m_s; }
    bool operator!=(const QString &o) const { return m_s != o.m_s; }
    bool operator<(const QString &o) const { return m_s < o.m_s; }

private:
    static std::wstring wide(const std::string &s, UINT cp)
    {
        std::wstring r(s.size(), L'\0');
        if (!s.empty()) r.resize(size_t(::MultiByteToWideChar(cp, 0, s.data(), int(s.size()), &r[0], int(r.size()))));
        return r;
    }
    std::string narrow(UINT cp) const
    {
        std::string r(m_s.size() * 4, '\0');
        if (!m_s.empty()) r.resize(size_t(::WideCharToMultiByte(cp, 0, m_s.data(), size(), &r[0], int(r.size()), nullptr, nullptr)));
        return r;
    }
    QString put(const QString *const *v, int n) const
    {
        std::set<int> have;
        for (size_t i = 0; i + 1 < m_s.size(); ++i)
            if (m_s[i] == L'%' && m_s[i + 1] >= L'1' && m_s[i + 1] <= L'9') have.insert(m_s[i + 1] - L'0');
        std::map<int, const QString *> to;
        int k = 0;
        for (int m : have) { if (k == n) break; to[m] = v[k++]; }
        std::wstring r;
        for (size_t i = 0; i < m_s.size(); ++i) {
            const auto it = m_s[i] == L'%' && i + 1 < m_s.size() ? to.find(m_s[i + 1] - L'0') : to.end();
            if (it == to.end()) r += m_s[i];
            else { r += it->second->m_s; ++i; }
        }
        return r;
    }
    std::wstring m_s;
};
#define QStringLiteral(s) QString(s)
inline QString QLatin1String(const char *p) { return QString::fromLatin1(p); }

/// @brief Список: `std::vector` с методами Qt.
template <class T> class QVector : public std::vector<T>
{
    using V = std::vector<T>;
public:
    QVector() {}
    QVector(std::initializer_list<T> l) : V(l) {}
    explicit QVector(int n) : V(size_t(n)) {}
    QVector(int n, const T &v) : V(size_t(n), v) {}
    template <class I> QVector(I a, I b) : V(a, b) {}
    int size() const { return int(V::size()); }
    bool isEmpty() const { return V::empty(); }
    void append(const T &v) { V::push_back(v); }
    QVector &operator<<(const T &v) { V::push_back(v); return *this; }
    QVector &operator<<(const QVector &o) { return *this += o; }
    QVector &operator+=(const QVector &o) { V::insert(V::end(), o.begin(), o.end()); return *this; }
    typename V::reference operator[](int i) { return V::operator[](size_t(i)); }
    typename V::const_reference operator[](int i) const { return V::operator[](size_t(i)); }
    typename V::const_reference at(int i) const { return V::operator[](size_t(i)); }
    T value(int i, const T &d = T()) const { return i >= 0 && i < size() ? at(i) : d; }
    typename V::reference first() { return V::front(); }
    typename V::const_reference first() const { return V::front(); }
    typename V::const_reference constFirst() const { return V::front(); }
    typename V::reference last() { return V::back(); }
    typename V::const_reference last() const { return V::back(); }
    void removeLast() { V::pop_back(); }
    const T *constData() const { return V::data(); }
    QVector mid(int p, int n = -1) const { p = qMin(p, size()); const int e = n < 0 ? size() : qMin(size(), p + n); return QVector(V::begin() + p, V::begin() + e); }
    int indexOf(const T &v) const { const auto i = std::find(V::begin(), V::end(), v); return i == V::end() ? -1 : int(i - V::begin()); }
    bool contains(const T &v) const { return indexOf(v) >= 0; }
    int removeAll(const T &v) { const int n = size(); V::erase(std::remove(V::begin(), V::end(), v), V::end()); return n - size(); }
};
template <class T> using QList = QVector<T>;

class QStringList : public QVector<QString>
{
public:
    QStringList() {}
    QStringList(std::initializer_list<QString> l) : QVector<QString>(l) {}
    QStringList(const QString &s) { append(s); }
    QStringList(const QVector<QString> &v) : QVector<QString>(v) {}
    QStringList &operator<<(const QString &s) { append(s); return *this; }
    QStringList &operator<<(const QStringList &l) { insert(end(), l.begin(), l.end()); return *this; }
    QStringList mid(int p, int n = -1) const { return QVector<QString>::mid(p, n); }
    QString join(const QString &sep) const { QString r; for (int i = 0; i < size(); ++i) { if (i) r += sep; r += at(i); } return r; }
};

template <class T> class QSet : public std::set<T>
{
public:
    using std::set<T>::set;
    bool contains(const T &v) const { return this->count(v) > 0; }
    QSet &operator<<(const T &v) { this->insert(v); return *this; }
    int size() const { return int(std::set<T>::size()); }
    bool isEmpty() const { return this->empty(); }
};

template <class K, class T> class QMap : public std::map<K, T>
{
    using M = std::map<K, T>;
public:
    struct const_iterator : M::const_iterator {
        const_iterator(typename M::const_iterator i) : M::const_iterator(i) {}
        const K &key() const { return M::const_iterator::operator->()->first; }
        const T &value() const { return M::const_iterator::operator->()->second; }
        const T &operator*() const { return value(); }
        const T *operator->() const { return &value(); }
    };
    struct iterator : M::iterator {
        iterator(typename M::iterator i) : M::iterator(i) {}
        const K &key() const { return M::iterator::operator->()->first; }
        T &value() const { return M::iterator::operator->()->second; }
        T &operator*() const { return value(); }
        T *operator->() const { return &value(); }
    };
    iterator find(const K &k) { return M::find(k); }
    iterator end() { return M::end(); }
    const_iterator end() const { return M::end(); }
    const_iterator constBegin() const { return M::begin(); }
    const_iterator constEnd() const { return M::end(); }
    const_iterator cbegin() const { return M::begin(); }
    const_iterator cend() const { return M::end(); }
    const_iterator constFind(const K &k) const { return M::find(k); }
    bool contains(const K &k) const { return M::count(k) > 0; }
    T value(const K &k, const T &d = T()) const { const auto i = M::find(k); return i == M::end() ? d : i->second; }
    iterator insert(const K &k, const T &v) { (*this)[k] = v; return M::find(k); }
    int size() const { return int(M::size()); }
    bool isEmpty() const { return M::empty(); }
    QVector<K> keys() const { QVector<K> r; for (const auto &p : static_cast<const M &>(*this)) r << p.first; return r; }
    QVector<T> values() const { QVector<T> r; for (const auto &p : static_cast<const M &>(*this)) r << p.second; return r; }
};
template <class K, class T> using QHash = QMap<K, T>;

class QRegularExpressionMatch
{
public:
    bool hasMatch() const { return !m_at.empty(); }
    int lastCapturedIndex() const { for (int i = int(m_at.size()) - 1; i >= 0; --i) if (m_at[size_t(i)].first >= 0) return i; return -1; }
    int capturedStart(int n = 0) const { return n < int(m_at.size()) ? m_at[size_t(n)].first : -1; }
    int capturedLength(int n = 0) const { return n < int(m_at.size()) ? m_at[size_t(n)].second : 0; }
    int capturedEnd(int n = 0) const { return capturedStart(n) + capturedLength(n); }
    QString captured(int n = 0) const { return capturedStart(n) < 0 ? QString() : m_text.mid(capturedStart(n), capturedLength(n)); }
    QString captured(const QString &name) const { const auto i = m_names.find(name); return i == m_names.end() ? QString() : captured(i->second); }
private:
    friend class QRegularExpression;
    QString m_text;
    std::vector<std::pair<int, int>> m_at;
    std::map<QString, int> m_names;
};

/// @brief Регулярное выражение поверх `std::wregex`.
///
/// `std::wregex` считает `^` и `$` границами строк, не знает `\G` и именованных групп. Поэтому переводы строк в тексте
/// заменяются служебными знаками, а образец переписывается: `.` и `\s` о них знают, `\G` — поиск с места, имена групп — номера.
class QRegularExpression
{
public:
    enum PatternOption { NoPatternOption = 0, CaseInsensitiveOption = 1, DotMatchesEverythingOption = 2 };
    QRegularExpression() {}
    explicit QRegularExpression(const QString &pattern, int options = NoPatternOption)
    {
        const std::wstring p = pattern.toStdWString();
        std::wstring r;
        bool cls = false;
        int group = 0;
        for (size_t i = 0; i < p.size(); ++i) {
            const wchar_t c = p[i], d = i + 1 < p.size() ? p[i + 1] : 0;
            if (c == L'\\') {
                ++i;
                if (d == L'G') m_here = true;
                else if (d == L's') r += cls ? L"\\s\xE000\xE001" : L"[\\s\xE000\xE001]";
                else if (d == L'S') r += cls ? L"\\S" : L"[^\\s\xE000\xE001]";
                else if (d == L'n') r += L'\xE000';
                else if (d == L'r') r += L'\xE001';
                else { r += c; r += d; }
            } else if (cls) {
                r += c;
                cls = c != L']';
            } else if (c == L'[') {
                r += c;
                cls = true;
                if (d == L'^') { r += d; ++i; }
            } else if (c == L'.') {
                r += options & DotMatchesEverythingOption ? L"[\\s\\S]" : L"[^\xE000]";
            } else if (c == L'(' && d != L'?') {
                ++group;
                r += c;
            } else if (c == L'(' && p.compare(i, 3, L"(?<") == 0 && p.compare(i, 4, L"(?<=") != 0 && p.compare(i, 4, L"(?<!") != 0) {
                const size_t e = p.find(L'>', i);
                m_names[QString(p.substr(i + 3, e - i - 3))] = ++group;
                r += L'(';
                i = e;
            } else {
                r += c;
            }
        }
        try { m_re.assign(r, options & CaseInsensitiveOption ? std::regex::ECMAScript | std::regex::icase : std::regex::ECMAScript); m_ok = true; }
        catch (const std::regex_error &) { m_ok = false; }
    }
    bool isValid() const { return m_ok; }
    static QString escape(const QString &s) { std::wstring r; for (wchar_t c : s) { if (c < 128 && !iswalnum(c) && c != L'_') r += L'\\'; r += c; } return r; }
    QRegularExpressionMatch match(const QString &text, int from = 0) const
    {
        QRegularExpressionMatch m;
        if (!m_ok || from > text.size()) return m;
        std::wstring s = text.toStdWString();
        for (wchar_t &c : s) c = c == L'\n' ? L'\xE000' : c == L'\r' ? L'\xE001' : c;
        std::wsmatch w;
        auto flags = from ? std::regex_constants::match_prev_avail : std::regex_constants::match_default;
        if (m_here) flags |= std::regex_constants::match_continuous;
        try { if (!std::regex_search(s.cbegin() + from, s.cend(), w, m_re, flags)) return m; }
        catch (const std::regex_error &) { return m; }          // слишком длинный текст: места ошибки не будет
        m.m_text = text;
        m.m_names = m_names;
        for (size_t i = 0; i < w.size(); ++i)
            m.m_at.push_back(w[i].matched ? std::make_pair(int(w[i].first - s.cbegin()), int(w[i].length())) : std::make_pair(-1, 0));
        return m;
    }
private:
    std::wregex m_re;
    std::map<QString, int> m_names;
    bool m_here = false, m_ok = false;
};

inline bool QString::contains(const QRegularExpression &r) const { return r.match(*this).hasMatch(); }
inline QString &QString::replace(const QRegularExpression &r, const QString &b)
{
    QString out;
    int p = 0;
    for (QRegularExpressionMatch m = r.match(*this); m.hasMatch(); m = r.match(*this, p)) {
        out += mid(p, m.capturedStart() - p) + b;
        p = m.capturedEnd();
        if (m.capturedLength() == 0) { if (p >= size()) break; out += at(p++); }
    }
    return *this = out + mid(p);
}
inline QStringList QString::split(QChar c, Qt::SplitBehavior b) const
{
    QStringList r;
    for (int p = 0; ; ) {
        const size_t k = m_s.find(c.w(), size_t(p));
        const int e = k == std::wstring::npos ? size() : int(k);
        if (b == Qt::KeepEmptyParts || e > p) r << mid(p, e - p);
        if (k == std::wstring::npos) return r;
        p = e + 1;
    }
}
inline QStringList QString::split(const QRegularExpression &x, Qt::SplitBehavior b) const
{
    QStringList r;
    for (int p = 0; ; ) {
        const QRegularExpressionMatch m = x.match(*this, p);
        const int e = m.hasMatch() ? m.capturedStart() : size();
        if (b == Qt::KeepEmptyParts || e > p) r << mid(p, e - p);
        if (!m.hasMatch() || m.capturedLength() == 0) return r;
        p = m.capturedEnd();
    }
}
inline QString QString::section(QChar c, int a, int b) const { const QStringList l = split(c); return QStringList(l.mid(a, b - a + 1)).join(QString(c)); }
inline QString QString::section(const QRegularExpression &r, int a, int) const { return split(r).value(a); }

/// Отпечаток набора байтов (FNV-1a).
inline size_t qHashBits(const void *p, size_t n, size_t seed = 0)
{
    unsigned long long h = 14695981039346656037ull ^ seed;
    for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uchar *>(p)[i]) * 1099511628211ull;
    return size_t(h);
}
inline size_t qHashOne(size_t h, const QString &v) { return qHashBits(v.w(), size_t(v.size()) * sizeof(wchar_t), h); }
template <class T> size_t qHashOne(size_t h, const T &v) { return qHashBits(&v, sizeof v, h); }
template <class... T> size_t qHashMulti(size_t h, const T &...v) { ((h = qHashOne(h, v)), ...); return h; }

struct QPointF {
    QPointF(double x = 0, double y = 0) : m_x(x), m_y(y) {}
    double x() const { return m_x; }
    double y() const { return m_y; }
private:
    double m_x, m_y;
};
struct QRectF {
    QRectF() {}
    QRectF(const QPointF &p, const QPointF &q) : a(p), b(q) {}
    QRectF normalized() const { return QRectF(QPointF(qMin(a.x(), b.x()), qMin(a.y(), b.y())), QPointF(qMax(a.x(), b.x()), qMax(a.y(), b.y()))); }
    bool contains(const QPointF &p) const { return p.x() >= a.x() && p.x() <= b.x() && p.y() >= a.y() && p.y() <= b.y(); }
private:
    QPointF a, b;
};

class QMutex { public: void lock() { m.lock(); } void unlock() { m.unlock(); } private: std::recursive_mutex m; };
class QMutexLocker { public: explicit QMutexLocker(QMutex *p) : m(p) { m->lock(); } ~QMutexLocker() { m->unlock(); } private: QMutex *m; };

class QDateTime
{
public:
    QDateTime(qint64 ms = -1) : m(ms) {}
    bool isValid() const { return m >= 0; }
    qint64 toMSecsSinceEpoch() const { return m; }
    bool operator==(const QDateTime &o) const { return m == o.m; }
    bool operator!=(const QDateTime &o) const { return m != o.m; }
    bool operator<(const QDateTime &o) const { return m < o.m; }
private:
    qint64 m;
};

class QDir;
class QFileInfo
{
public:
    QFileInfo() {}
    QFileInfo(const QString &p) : m_p(p) { m_p.replace(QString("\\"), QString("/")); }
    static bool exists(const QString &p) { return QFileInfo(p).attr() != INVALID_FILE_ATTRIBUTES; }
    bool exists() const { return attr() != INVALID_FILE_ATTRIBUTES; }
    bool isFile() const { const DWORD a = attr(); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
    bool isDir() const { const DWORD a = attr(); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
    QString filePath() const { return m_p; }
    QString fileName() const { return m_p.mid(m_p.lastIndexOf("/") + 1); }
    QString completeBaseName() const { const QString n = fileName(); const int k = n.lastIndexOf("."); return k < 0 ? n : n.left(k); }
    QString suffix() const { const QString n = fileName(); const int k = n.lastIndexOf("."); return k < 0 ? QString() : n.mid(k + 1); }
    QString path() const { const int k = m_p.lastIndexOf("/"); return k < 0 ? QString(".") : m_p.left(k); }
    QString absoluteFilePath() const
    {
        std::vector<wchar_t> b(32768);
        const DWORD n = m_p.isEmpty() ? 0 : ::GetFullPathNameW(m_p.w(), DWORD(b.size()), b.data(), nullptr);
        QString r(std::wstring(b.data(), n));
        return r.replace(QString("\\"), QString("/"));
    }
    QString absolutePath() const { return QFileInfo(absoluteFilePath()).path(); }
    inline QDir dir() const;
    inline QDir absoluteDir() const;
    qint64 size() const { WIN32_FILE_ATTRIBUTE_DATA d; return ::GetFileAttributesExW(m_p.w(), GetFileExInfoStandard, &d) ? (qint64(d.nFileSizeHigh) << 32) + d.nFileSizeLow : 0; }
    QDateTime lastModified() const
    {
        WIN32_FILE_ATTRIBUTE_DATA d;
        if (!::GetFileAttributesExW(m_p.w(), GetFileExInfoStandard, &d)) return {};
        return ((qint64(d.ftLastWriteTime.dwHighDateTime) << 32) + d.ftLastWriteTime.dwLowDateTime) / 10000 - 11644473600000LL;
    }
private:
    DWORD attr() const { return m_p.isEmpty() ? INVALID_FILE_ATTRIBUTES : ::GetFileAttributesW(m_p.w()); }
    QString m_p;
};

class QDir
{
public:
    enum Filter { Files = 1 };
    enum SortFlag { Name = 0, IgnoreCase = 4 };
    QDir(const QString &p = QString(".")) : m_p(QFileInfo(p).filePath()) { while (m_p.size() > 1 && m_p.endsWith(QChar(L'/'))) m_p.truncate(m_p.size() - 1); }
    QString path() const { return m_p; }
    QString absolutePath() const { return QFileInfo(m_p).absoluteFilePath(); }
    QString filePath(const QString &n) const { return n.contains(QString(":")) || n.startsWith(QChar(L'/')) || n.startsWith(QChar(L'\\')) ? n : m_p + QString("/") + n; }
    QString absoluteFilePath(const QString &n) const { return QFileInfo(filePath(n)).absoluteFilePath(); }
    bool exists() const { return QFileInfo(m_p).isDir(); }
    QStringList entryList(int = Files) const { return list(QString("*")); }
    QStringList entryList(const QStringList &masks, int = Files, int = Name) const
    {
        QStringList r;
        for (const QString &m : masks) for (const QString &n : list(m)) if (!r.contains(n)) r << n;
        std::sort(r.begin(), r.end(), [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
        return r;
    }
    QVector<QFileInfo> entryInfoList(const QStringList &masks, int f = Files, int s = Name) const { QVector<QFileInfo> r; for (const QString &n : entryList(masks, f, s)) r << QFileInfo(filePath(n)); return r; }
    static QString cleanPath(const QString &p) { QString r = p; return r.replace(QString("\\"), QString("/")); }
    static QString fromNativeSeparators(const QString &p) { return cleanPath(p); }
    static QString toNativeSeparators(const QString &p) { QString r = p; return r.replace(QString("/"), QString("\\")); }
    bool operator==(const QDir &o) const { return absolutePath().compare(o.absolutePath(), Qt::CaseInsensitive) == 0; }
private:
    QStringList list(const QString &mask) const
    {
        QStringList r;
        WIN32_FIND_DATAW d;
        const HANDLE h = ::FindFirstFileW((m_p + QString("/") + mask).w(), &d);
        if (h == INVALID_HANDLE_VALUE) return r;
        do { if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) r << QString(std::wstring(d.cFileName)); } while (::FindNextFileW(h, &d));
        ::FindClose(h);
        return r;
    }
    QString m_p;
};
inline QDir QFileInfo::dir() const { return QDir(path()); }
inline QDir QFileInfo::absoluteDir() const { return QDir(absolutePath()); }

struct QIODevice { enum { ReadOnly = 1, WriteOnly = 2, Text = 16, Unbuffered = 0 }; };

class QFile
{
public:
    explicit QFile(const QString &p) : m_p(p) {}
    ~QFile() { close(); }
    QFile(const QFile &) = delete;
    static bool exists(const QString &p) { return QFileInfo::exists(p); }
    bool exists() const { return QFileInfo::exists(m_p); }
    static bool remove(const QString &p) { return ::DeleteFileW(p.w()) != 0; }
    bool open(int mode)
    {
        m_text = (mode & QIODevice::Text) != 0;
        m_f = _wfsopen(m_p.w(), mode & QIODevice::WriteOnly ? L"wb" : L"rb", _SH_DENYNO);
        return m_f != nullptr;
    }
    void close() { if (m_f) fclose(m_f); m_f = nullptr; }
    qint64 size() const { return QFileInfo(m_p).size(); }
    bool seek(qint64 p) { return _fseeki64(m_f, p, SEEK_SET) == 0; }
    qint64 read(char *to, qint64 n) { return qint64(fread(to, 1, size_t(n), m_f)); }
    QByteArray read(qint64 n) { std::string s(size_t(n), '\0'); s.resize(fread(&s[0], 1, s.size(), m_f)); return s; }
    QByteArray readAll()
    {
        std::string s, part(1 << 16, '\0');
        for (size_t n; (n = fread(&part[0], 1, part.size(), m_f)) > 0; ) s.append(part, 0, n);
        if (m_text) s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
        return s;
    }
    qint64 write(const QByteArray &b) { return qint64(fwrite(b.constData(), 1, size_t(b.size()), m_f)); }
    bool flush() { return fflush(m_f) == 0; }
private:
    QString m_p;
    FILE *m_f = nullptr;
    bool m_text = false;
};
