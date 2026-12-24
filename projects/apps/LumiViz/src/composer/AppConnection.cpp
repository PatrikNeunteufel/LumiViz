/**
 * @file AppConnection.cpp
 * @brief Composer: switch a composition on and off in the app (stage C2a)
 */

#include "composer/AppConnection.hpp"

#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/ImageSource.hpp"
#include "composer/Mute.hpp"
#include "composer/MuteButton.hpp"
#include "composer/Session.hpp"
#include "loop/ComposerQueries.hpp"

#include "UI/PresetSaving.hpp"
#include "composer/ComposerPanel.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QMutexLocker>
#include <QObject>
#include <QSettings>

namespace lumi::composer
{

namespace
{
const char* const kLastFolder = "composer/lastDir";
}

QStringList measurementOfComposition(VisualizerWidget& widget)
{
    QMutexLocker support(&widget.renderMutex());
    const auto* source = dynamic_cast<const ImageSource*>(widget.imageSource());
    return source != nullptr ? source->measurement().alsText() : QStringList{};
}

bool isCompositionRunning(const VisualizerWidget& widget)
{
    return dynamic_cast<const ImageSource*>(widget.imageSource()) != nullptr;
}

// Since C2b the session of the window manages the composition (loaded does not mean
// on); the functions here are the way of the menu and of the startup to it.

bool startComposition(VisualizerWidget& widget, const QString& filePath, QStringList* report)
{
    return Session::forWidget(widget).openFile(filePath, report);
}

void closeComposition(VisualizerWidget& widget)
{
    Session* session = Session::find(widget);
    if (session == nullptr) return;
    if (!mayReplaceComposition(widget, widget.window(), QObject::tr("Close Composition"))) return;
    session->unload();
}

bool mayReplaceComposition(VisualizerWidget& widget, QWidget* parent, const QString& title)
{
    Session* session = Session::find(widget);
    if (session == nullptr || !session->unsaved()) return true;
    const QMessageBox::StandardButton choice = QMessageBox::question(
        parent, title,
        QObject::tr("The composition '%1' has unsaved changes.")
            .arg(session->file().isEmpty() ? QObject::tr("untitled")
                                            : QFileInfo(session->file()).fileName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (choice == QMessageBox::Cancel) return false;
    if (choice == QMessageBox::Discard) return true;
    return saveWithDialog(widget, parent, false);
}

bool saveWithDialog(VisualizerWidget& widget, QWidget* parent, bool alwaysAsk)
{
    Session* session = Session::find(widget);
    if (session == nullptr || !session->loaded()) return false;
    QString filePath = session->file();
    const QString title = alwaysAsk || filePath.isEmpty() ? QObject::tr("Save Composition As")
                                                        : QObject::tr("Save Composition");
    if (alwaysAsk || filePath.isEmpty())
    {
        QSettings settings;
        const QString suggestion =
            !filePath.isEmpty() ? filePath
                            : settings.value(QLatin1String(kLastFolder)).toString() +
                                  QStringLiteral("/untitled.lvcomp");
        filePath = QFileDialog::getSaveFileName(parent, title, suggestion,
                                            QObject::tr("LumiViz Composition (*.lvcomp)"));
        if (filePath.isEmpty()) return false;
        if (!filePath.endsWith(QStringLiteral(".lvcomp"), Qt::CaseInsensitive))
            filePath += QStringLiteral(".lvcomp");
        settings.setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
    }
    if (session->saveTo(filePath)) return true;
    QMessageBox::warning(parent, title,
                         QObject::tr("Could not save the composition:\n%1")
                             .arg(QDir::toNativeSeparators(filePath)));
    return false;
}

bool isClipChainBound(const VisualizerWidget& widget)
{
    const Session* session = Session::find(widget);
    return session != nullptr && session->slur() == Session::Slur::Clip;
}

bool saveClipChain(VisualizerWidget& widget, QWidget* parent)
{
    Session* session = Session::find(widget);
    const QString title = QObject::tr("Save Clip Preset As");
    if (session == nullptr) return false;
    const QString old = session->boundFile();
    if (old.isEmpty())
    {
        QMessageBox::information(parent, title,
                                 QObject::tr("The Effect Chain panel is just switching to another "
                                             "clip. Please try again."));
        return false;
    }

    // --- the new name: never the original (Patrik's decision, S95)
    const QString extension = lumi::ui::chainExtension(session->boundChainHasHostGroup());
    const QFileInfo original(old);
    QString filePath = original.absolutePath() + QLatin1Char('/') + original.completeBaseName() +
                   QStringLiteral("_comp") + extension;
    for (;;)
    {
        filePath = QFileDialog::getSaveFileName(parent, title, filePath,
                                            QObject::tr("LumiViz Effect Chain (*.lvfx *.lvfx2)"));
        if (filePath.isEmpty()) return false;
        if (filePath.endsWith(QStringLiteral(".lvfx2"), Qt::CaseInsensitive))
            filePath.chop(6);
        else if (filePath.endsWith(QStringLiteral(".lvfx"), Qt::CaseInsensitive))
            filePath.chop(5);
        filePath += extension;
        if (QFileInfo(filePath) != original) break;
        QMessageBox::information(
            parent, title,
            QObject::tr("The preset of a clip is always saved under a new name, so the original "
                        "'%1' stays as it is. Please choose another name.")
                .arg(original.fileName()));
    }

    // --- do further clips use the old preset? Which ones change along?
    std::vector<std::pair<int, int>> alsoThese;
    const std::vector<std::pair<int, int>> other = session->otherClipsWithFile();
    if (!other.empty())
    {
        QDialog prompt(parent);
        prompt.setWindowTitle(title);
        auto* boxLayout = new QVBoxLayout(&prompt);
        boxLayout->addWidget(new QLabel(
            QObject::tr("%n other clip(s) of this composition use '%1'.\n"
                        "Tick the ones that should switch to the new preset as well.",
                        nullptr, static_cast<int>(other.size()))
                .arg(original.fileName()),
            &prompt));
        auto* list = new QListWidget(&prompt);
        for (const auto& [k, c] : other)
        {
            const Channel& channel = session->composition().channels[static_cast<std::size_t>(k)];
            const VisualClip& clip = channel.clips[static_cast<std::size_t>(c)];
            auto* row = new QListWidgetItem(
                QStringLiteral("%1 · %2 – %3")
                    .arg(channel.name, ComposerPanel::timeText(clip.startMs),
                         ComposerPanel::timeText(clip.endMs)),
                list);
            row->setFlags(row->flags() | Qt::ItemIsUserCheckable);
            row->setCheckState(Qt::Checked);
        }
        boxLayout->addWidget(list);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &prompt);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &prompt, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &prompt, &QDialog::reject);
        boxLayout->addWidget(buttons);
        if (prompt.exec() != QDialog::Accepted) return false;  // nothing written
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->checkState() == Qt::Checked)
                alsoThese.push_back(other[static_cast<std::size_t>(i)]);
    }

    if (session->saveClipChain(filePath, alsoThese)) return true;
    QMessageBox::warning(parent, title,
                         QObject::tr("Could not save:\n%1").arg(QDir::toNativeSeparators(filePath)));
    return false;
}

bool beginComposition(VisualizerWidget& widget, QWidget* parent)
{
    if (!mayReplaceComposition(widget, parent, QObject::tr("New Composition"))) return false;
    Session::forWidget(widget).fresh();
    return true;
}

bool restoreComposition(VisualizerWidget& widget)
{
    return Session::forWidget(widget).redo();
}

bool transport(TransportCommandEvent::Action action)
{
    Session* session = Session::leadingSession();
    if (session == nullptr) return false;  // no audio channel leads: the player as always
    using Action = TransportCommandEvent::Action;
    switch (action)
    {
        case Action::PlayPause:
            if (session->running())
                session->pause();
            else
                session->play();
            return true;
        case Action::Stop:
            session->stop();
            return true;
        case Action::Next:
            (void)session->jumpToSong(true);  // after the last song everything stays where it is
            return true;
        case Action::Previous:
            (void)session->jumpToSong(false);
            return true;
        case Action::VolumeUp:
        case Action::VolumeDown:
        case Action::ToggleMute:
            break;  // Volume and mute stay with the player
    }
    return false;
}

AudioStreamHandle audioMixer()
{
    const Session* session = Session::leadingSession();
    return session != nullptr ? static_cast<AudioStreamHandle>(session->audioMixer()) : INVALID_STREAM;
}

bool leadsAudio()
{
    return Session::leadingSession() != nullptr;
}

std::vector<double> loopPositionsMs(const QString& file)
{
    const Session* session = Session::leadingSession();
    return session != nullptr ? session->loopPositionsMs(file) : std::vector<double>{};
}

bool followPlayheadPageWise()
{
    return Session::followPlayheadPageWise();
}

void registerLoopQueries()
{
    loop::setComposerQueries({[] { return leadsAudio(); },
                                 [](const QString& file) { return loopPositionsMs(file); },
                                 [] { return followPlayheadPageWise(); }});
}

bool isReportingBinding()
{
    return Session::isReportingBinding();
}

QWidget* createMuteButton(ServiceContainer& services, QWidget* parent)
{
    return new MuteButton(services, parent);
}

float muteFactorForVisuals()
{
    const MuteSwitch* flags = MuteSwitch::present();
    return flags != nullptr ? static_cast<float>(flags->factorForVisuals()) : 1.0f;
}

AudioState audioState()
{
    AudioState status;
    const Session* session = Session::leadingSession();
    if (session == nullptr) return status;
    const Session::AudioState s = session->audioState();
    status.isLeading = true;
    status.running = session->running();
    status.hasSong = s.hasSong;
    status.song = s.song;
    status.positionMs = s.positionMs;
    status.hasDisabled = s.hasDisabled;
    status.out = s.out;
    status.disabledPositionMs = s.disabledPositionMs;
    return status;
}

bool seekInSong(double share)
{
    Session* session = Session::leadingSession();
    if (session == nullptr) return false;
    (void)session->seekInSong(share);  // without a running song everything stays where it is
    return true;
}

bool openComposition(VisualizerWidget& widget, QWidget* parent, const QString& filePath)
{
    const QString title = QObject::tr("Open Composition");
    if (!mayReplaceComposition(widget, parent, title)) return false;
    QString file = filePath;
    if (file.isEmpty())
    {
        QSettings settings;
        file = QFileDialog::getOpenFileName(
            parent, title, settings.value(QLatin1String(kLastFolder)).toString(),
            QObject::tr("LumiViz Composition (*.lvcomp);;All Files (*)"));
        if (file.isEmpty()) return false;
        settings.setValue(QLatin1String(kLastFolder), QFileInfo(file).absolutePath());
    }

    QStringList report;
    if (!startComposition(widget, file, &report))
    {
        QMessageBox::warning(parent, title,
                             QObject::tr("Could not load the composition:\n%1")
                                 .arg(QDir::toNativeSeparators(file)));
        return false;
    }
    if (!report.isEmpty())
    {
        QMessageBox::information(parent, title,
                                 QObject::tr("The composition was loaded with remarks:\n%1")
                                     .arg(report.join(QLatin1Char('\n'))));
    }
    return true;
}

}  // namespace lumi::composer
