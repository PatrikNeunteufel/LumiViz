/**
 * @file SampleFrage.cpp
 * @brief Loop: die Rueckfrage zu einer gewaehlten Tondatei (Entscheid S2 a)
 */

#include "loop/SamplePrompt.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>

namespace lumi::loop
{

namespace
{

QString text(const char* source)
{
    return QCoreApplication::translate("lumi::loop::SamplePrompt", source);
}

}  // namespace

SampleCopy selectSampleCopy(QWidget* parent, const QString& filePath, const QString& withoutCopy, const QString& targetObjectName)
{
    // Liegt die Datei schon bei den eigenen Samples, ist nichts zu fragen.
    const bool alreadyOwn = QDir::cleanPath(QFileInfo(filePath).absolutePath())
                                .compare(QDir::cleanPath(ownSampleFolder()), Qt::CaseInsensitive) == 0;
    if (alreadyOwn) return SampleCopy::Copy;
    const SampleCopy remembered = sampleCopyChoice();
    if (remembered != SampleCopy::Ask) return remembered;

    QMessageBox prompt(parent);
    prompt.setObjectName(targetObjectName);
    prompt.setWindowTitle(text("Sample"));
    prompt.setIcon(QMessageBox::Question);
    prompt.setText(text("Where should %1 be kept?").arg(QFileInfo(filePath).fileName()));
    prompt.setInformativeText(text("A copy in My samples goes along with an export and stays when the original moves. "
                                  "%1\n%2")
                                 .arg(withoutCopy, QDir::toNativeSeparators(filePath)));
    QPushButton* copy = prompt.addButton(text("Copy the file to My samples (recommended)"), QMessageBox::AcceptRole);
    QPushButton* inPlace = prompt.addButton(text("Use it where it is"), QMessageBox::ActionRole);
    prompt.addButton(QMessageBox::Cancel);
    prompt.setDefaultButton(copy);
    auto* remember = new QCheckBox(text("Don't ask again (Settings → Panels changes it)"), &prompt);
    prompt.setCheckBox(remember);
    prompt.exec();
    if (prompt.clickedButton() != copy && prompt.clickedButton() != inPlace) return SampleCopy::Ask;
    const SampleCopy choice = prompt.clickedButton() == copy ? SampleCopy::Copy : SampleCopy::InPlace;
    if (remember->isChecked()) setSampleCopyChoice(choice);
    return choice;
}

}  // namespace lumi::loop
