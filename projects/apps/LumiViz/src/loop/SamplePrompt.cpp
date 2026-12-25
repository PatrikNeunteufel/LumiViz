/**
 * @file SamplePrompt.cpp
 * @brief Loop: the prompt for a chosen audio file (decision S2 a)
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

SampleCopy selectSampleCopy(QWidget* parent, const QString& filePath, const QString& withoutCopy, const QString& targetObjectName)
{
    // If the file is already among the user samples, there is nothing to ask.
    const bool alreadyOwn = QDir::cleanPath(QFileInfo(filePath).absolutePath())
                                .compare(QDir::cleanPath(ownSampleFolder()), Qt::CaseInsensitive) == 0;
    if (alreadyOwn) return SampleCopy::Copy;
    const SampleCopy remembered = sampleCopyChoice();
    if (remembered != SampleCopy::Ask) return remembered;

    QMessageBox prompt(parent);
    prompt.setObjectName(targetObjectName);
    prompt.setWindowTitle(QCoreApplication::translate("lumi::loop::SamplePrompt", "Sample"));
    prompt.setIcon(QMessageBox::Question);
    prompt.setText(QCoreApplication::translate("lumi::loop::SamplePrompt", "Where should %1 be kept?").arg(QFileInfo(filePath).fileName()));
    prompt.setInformativeText(QCoreApplication::translate("lumi::loop::SamplePrompt", "A copy in My samples goes along with an export and stays when the original moves. "
                                  "%1\n%2")
                                 .arg(withoutCopy, QDir::toNativeSeparators(filePath)));
    QPushButton* copy = prompt.addButton(QCoreApplication::translate("lumi::loop::SamplePrompt", "Copy the file to My samples (recommended)"), QMessageBox::AcceptRole);
    QPushButton* inPlace = prompt.addButton(QCoreApplication::translate("lumi::loop::SamplePrompt", "Use it where it is"), QMessageBox::ActionRole);
    prompt.addButton(QMessageBox::Cancel);
    prompt.setDefaultButton(copy);
    auto* remember = new QCheckBox(QCoreApplication::translate("lumi::loop::SamplePrompt", "Don't ask again (Settings → Panels changes it)"), &prompt);
    prompt.setCheckBox(remember);
    prompt.exec();
    if (prompt.clickedButton() != copy && prompt.clickedButton() != inPlace) return SampleCopy::Ask;
    const SampleCopy choice = prompt.clickedButton() == copy ? SampleCopy::Copy : SampleCopy::InPlace;
    if (remember->isChecked()) setSampleCopyChoice(choice);
    return choice;
}

}  // namespace lumi::loop
