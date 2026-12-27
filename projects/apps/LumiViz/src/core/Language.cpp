/**
 * @file Language.cpp
 * @brief The language of the interface, see Language.hpp
 */

#include "core/Language.hpp"

#include <BasicLogger.h>

#include <QCoreApplication>
#include <QSet>
#include <QSettings>
#include <QTranslator>

#include <array>
#include <memory>

/// The resource lies in a static library: without this call the linker drops it.
/// The macro must not stand in a namespace.
static void initLanguageResource() { Q_INIT_RESOURCE(LumiViz_Core_i18n); }

namespace
{
constexpr const char* kTableContext = "Table";

struct State
{
    lumi::core::language::Language current{lumi::core::language::Language::English};
    std::array<std::unique_ptr<QTranslator>, 2> translators;
    QStringList missing;
    QSet<QString> seen;
};

State& state()
{
    static State s;
    return s;
}
/// The texts of the docking library (Qt-ADS), which brings no German file: named here so that lupdate finds them.
[[maybe_unused]] constexpr const char* kDockingTexts[] = {
    QT_TRANSLATE_NOOP("QObject", "List All Tabs"),
    QT_TRANSLATE_NOOP("QObject", "Detach Group"),
    QT_TRANSLATE_NOOP("QObject", "Minimize"),
    QT_TRANSLATE_NOOP("QObject", "Close Tab"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Detach"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Detach Group"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Unpin (Dock)"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Pin Group"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Pin Group To..."),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Top"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Left"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Right"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Bottom"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Minimize"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Close"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Close Group"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Close Other Groups"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Pin Active Tab (Press Ctrl to Pin Group)"),
    QT_TRANSLATE_NOOP("ads::CDockAreaTitleBar", "Close Active Tab"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Detach"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Pin"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Pin To..."),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Top"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Left"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Right"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Bottom"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Close"),
    QT_TRANSLATE_NOOP("ads::CDockWidgetTab", "Close Others"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Detach"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Pin To..."),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Top"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Left"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Right"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Bottom"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Unpin (Dock)"),
    QT_TRANSLATE_NOOP("ads::CAutoHideTab", "Close"),
    QT_TRANSLATE_NOOP("ads::CDockManager", "Show View"),
};
}  // namespace

namespace lumi::core::language
{

QString codeOf(Language language) { return language == Language::German ? QStringLiteral("de") : QStringLiteral("en"); }

Language fromCode(const QString& code)
{
    if (code == QLatin1String("de")) return Language::German;
    if (code == QLatin1String("en")) return Language::English;
    return kDefault;
}

Language stored() { return fromCode(QSettings().value(QLatin1String(kSettingKey)).toString()); }

void store(Language language) { QSettings().setValue(QLatin1String(kSettingKey), codeOf(language)); }

bool load(QCoreApplication& app, Language language)
{
    State& s = state();
    for (auto& t : s.translators)
    {
        if (t) app.removeTranslator(t.get());
        t.reset();
    }
    s.current = Language::English;
    if (language == Language::English) return true;

    initLanguageResource();
    // Qt first: the translator installed last is asked first.
    const std::array<QString, 2> files{QStringLiteral(":/i18n/qtbase_de.qm"), QStringLiteral(":/i18n/lumiviz_de.qm")};
    for (std::size_t i = 0; i < files.size(); ++i)
    {
        auto t = std::make_unique<QTranslator>();
        if (!t->load(files[i]))
        {
            BasicLogger::logError("Language: " + files[i].toStdString() + " is missing, the interface stays English");
            return load(app, Language::English), false;
        }
        app.installTranslator(t.get());
        s.translators[i] = std::move(t);
    }
    s.current = Language::German;
    BasicLogger::logInfo("Language: German");
    return true;
}

Language current() { return state().current; }

QString trTable(const QString& text)
{
    State& s = state();
    if (s.current == Language::English || text.isEmpty()) return text;
    const QByteArray source = text.toUtf8();
    const QString german = s.translators[1]->translate(kTableContext, source.constData());
    if (!german.isNull()) return german;
    if (!s.seen.contains(text))
    {
        s.seen.insert(text);
        s.missing << text;
    }
    return text;
}

QString trTable(const char* text) { return trTable(QString::fromUtf8(text)); }

QString trTable(const std::string& text) { return trTable(QString::fromStdString(text)); }

QStringList trTable(const QStringList& texts)
{
    QStringList out;
    out.reserve(texts.size());
    for (const QString& t : texts) out << trTable(t);
    return out;
}

QStringList withoutTranslation() { return state().missing; }

void forgetWithoutTranslation()
{
    state().missing.clear();
    state().seen.clear();
}

}  // namespace lumi::core::language
