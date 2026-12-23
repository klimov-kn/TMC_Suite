/// @file settings.cpp
/// @brief Чтение и запись настроек редактора, палитры заливки eps.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-settings
#include "settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStringList>

#include <algorithm>
#include <array>
#include "lang.h"

namespace settings {
namespace {

#ifdef Q_OS_WIN
/// Один INI для всех настроек программы (см. installStorage в settings.h).
/// @brief Возвращает путь INI-файла настроек.
/// @return `%APPDATA%/TMC_Suite_Qt/TPL Designer.ini`.
QString iniPath()
{
    return QDir(qEnvironmentVariable("APPDATA")).filePath(QStringLiteral("TMC_Suite_Qt/TPL Designer.ini"));
}
#endif

/// @brief Открывает хранилище настроек редактора.
/// @return INI-файл `iniPath()` на Windows, иначе `QSettings("TMC", "TplDesigner")`.
QSettings store()
{
    // Файл задаётся здесь, а не в main: настройки должны читаться и из служебных
    // утилит, где QApplication настраивают иначе.
#ifdef Q_OS_WIN
    return QSettings(iniPath(), QSettings::IniFormat);
#else
    return QSettings(QStringLiteral("TMC"), QStringLiteral("TplDesigner"));
#endif
}

/// @brief Читает настройки из хранилища; отсутствующие ключи берутся по умолчанию.
/// @return Прочитанные значения; шкала прежних версий переводится в общий список.
Values load()
{
    QSettings s = store();
    Values v;
    s.beginGroup(QStringLiteral("view"));
    v.epsColorBar = s.value(QStringLiteral("epsColorBar"), v.epsColorBar).toBool();
    v.epsTooltip = s.value(QStringLiteral("epsTooltip"), v.epsTooltip).toBool();
    v.epsGradient = s.value(QStringLiteral("epsGradient"), v.epsGradient).toBool();
    // До 23.12.2026 хранился номер одной из трёх палитр.
    static const char *const old[] = {"viridis", "heat", "gray"};
    v.scale.id = QLatin1String(old[std::clamp(s.value(QStringLiteral("palette"), 0).toInt(), 0, 2)]);
    v.scale = colorscale::fromText(s.value(QStringLiteral("scale")).toString(), v.scale);
    v.gridVisible = s.value(QStringLiteral("grid"), v.gridVisible).toBool();
    v.snapEnabled = s.value(QStringLiteral("snap"), v.snapEnabled).toBool();
    v.showDimensions = s.value(QStringLiteral("dimensions"), v.showDimensions).toBool();
    s.endGroup();
    s.beginGroup(QStringLiteral("behaviour"));
    v.confirmOverwrite = s.value(QStringLiteral("confirmOverwrite"), v.confirmOverwrite).toBool();
    s.endGroup();
    return v;
}

/// Значения настроек процесса (кэш хранилища).
Values g_values;
/// true — `g_values` уже прочитаны или заданы.
bool g_loaded = false;

} // namespace

const Values &values()
{
    if (!g_loaded) {
        g_values = load();
        g_loaded = true;
    }
    return g_values;
}

void setValues(const Values &v)
{
    g_values = v;
    g_loaded = true;

    QSettings s = store();
    s.beginGroup(QStringLiteral("view"));
    s.setValue(QStringLiteral("epsColorBar"), v.epsColorBar);
    s.setValue(QStringLiteral("epsTooltip"), v.epsTooltip);
    s.setValue(QStringLiteral("epsGradient"), v.epsGradient);
    s.setValue(QStringLiteral("scale"), colorscale::toText(v.scale));
    s.setValue(QStringLiteral("grid"), v.gridVisible);
    s.setValue(QStringLiteral("snap"), v.snapEnabled);
    s.setValue(QStringLiteral("dimensions"), v.showDimensions);
    s.endGroup();
    s.beginGroup(QStringLiteral("behaviour"));
    s.setValue(QStringLiteral("confirmOverwrite"), v.confirmOverwrite);
    s.endGroup();
}

void installStorage()
{
#ifdef Q_OS_WIN
    // QSettings() без доводов -> <APPDATA>/<организация>/<программа>.ini, то есть
    // %APPDATA%\TMC_Suite_Qt\TPL Designer.ini — тот же файл, что у store().
    QCoreApplication::setOrganizationName(QStringLiteral("TMC_Suite_Qt"));
    QCoreApplication::setApplicationName(QStringLiteral("TPL Designer"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, qEnvironmentVariable("APPDATA"));
    QSettings ini(iniPath(), QSettings::IniFormat);
    if (!ini.allKeys().isEmpty())
        return;
    // Однократный перенос из реестра прежних версий (два ключа, Т-27).
    for (const char *key : {"HKEY_CURRENT_USER\\Software\\TMC\\TplDesigner",
                            "HKEY_CURRENT_USER\\Software\\TMC\\TPL Designer"}) {
        QSettings reg(QString::fromLatin1(key), QSettings::NativeFormat);
        const QStringList keys = reg.allKeys();
        for (const QString &k : keys)
            if (!ini.contains(k))
                ini.setValue(k, reg.value(k));
    }
#endif
}

} // namespace settings
