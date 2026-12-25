/**
 ****************************************************************************************
 * @file   FileList.hpp
 * @brief  List of a file browser as a drag source (S84)
 *
 * @details
 * Shared list of Effect Browser and Audio Browser: dragged entries
 * travel as file URLs (`FileDrag.hpp`). Which entry is which file is
 * told by `pathToDrag` (empty = not draggable, such as folders and ".."; such
 * entries should additionally be created without `Qt::ItemIsDragEnabled`).
 *
 * COPY only: a drag into Explorer must never move the file. The
 * list itself accepts nothing.
 ****************************************************************************************
 */

#pragma once

#include "UI/widgets/FileDrag.hpp"

#include <QListWidget>
#include <QMimeData>
#include <QString>
#include <QStringList>

#include <functional>

namespace lumi::ui
{

class FileList : public QListWidget
{
public:
    explicit FileList(QWidget* parent = nullptr) : QListWidget(parent)
    {
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
    }

    /// File of an entry, empty = not draggable.
    std::function<QString(const QListWidgetItem*)> pathToDrag;

protected:
    [[nodiscard]] QStringList mimeTypes() const override
    {
        return {QStringLiteral("text/uri-list")};
    }

    [[nodiscard]] QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override
    {
        QStringList paths;
        for (const QListWidgetItem* item : items)
        {
            const QString filePath = pathToDrag ? pathToDrag(item) : QString();
            if (!filePath.isEmpty()) paths.append(filePath);
        }
        return fileMime(paths);
    }

    [[nodiscard]] Qt::DropActions supportedDropActions() const override
    {
        return Qt::CopyAction;
    }
};

}  // namespace lumi::ui
