/**
 ****************************************************************************************
 * @file   ParameterTree.hpp
 * @brief  Generic parameter tree: `ParamGroup` as an operable tree with
 *         type-safe editors per row (filter strand stage 3, S72)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * **Design by Patrik:** structured like the effect chain (tree), but with a
 * **value column on the right** and **type-safe editors** per row — the type
 * is in `ParamValue::type`, the widget is chosen from it.
 *
 * **The component knows NOTHING about node types.** It works only on
 * `ParamGroup` — which is exactly why it can later carry the parameters of any
 * module (Patrik's decision, S72: REPLACEMENT of the previous panel creation,
 * staggered; first the scriptable nodes, then the color/transform class,
 * finally the mega nodes).
 *
 * **One callback, not many:** every change delivers the COMPLETE
 * new `ParamGroup`. The caller writes it into the node in one go
 * (renderMutex + recompileChain, undoable) — the same pattern as the
 * preset row. A return channel per field would have forced the tree
 * to know paths into the node.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QWidget>

#include <functional>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace lumi::paramtree {

/// Called on EVERY change with the complete new tree.
using ChangeHook = std::function<void(const lumi::multieffect::ParamGroup&)>;

namespace detail {

/// A value in the tree is addressed by its PATH: index of the subgroup
/// per level, finally the index of the value. This is how the editor reaches
/// its target without holding a pointer into a tree that may be rebuilt in
/// the meantime.
struct Path
{
    std::vector<int> groups;
    int value = -1;
};

[[nodiscard]] inline lumi::multieffect::ParamValue* find(
    lumi::multieffect::ParamGroup& root, const Path& p)
{
    lumi::multieffect::ParamGroup* g = &root;
    for (int i : p.groups)
    {
        if (i < 0 || i >= static_cast<int>(g->groups.size())) return nullptr;
        g = &g->groups[static_cast<std::size_t>(i)];
    }
    if (p.value < 0 || p.value >= static_cast<int>(g->values.size())) return nullptr;
    return &g->values[static_cast<std::size_t>(p.value)];
}

/// 0..1 channels as QColor (the store works in 0..1, Qt in 0..255).
[[nodiscard]] inline QColor asQColor(const std::array<double, 4>& v)
{
    const auto k = [](double x) {
        return static_cast<int>(std::clamp(x, 0.0, 1.0) * 255.0 + 0.5);
    };
    return QColor(k(v[0]), k(v[1]), k(v[2]), k(v[3]));
}

}  // namespace detail

/**
 * @brief Builds the tree into a fresh `QTreeWidget`
 * @param parent  parent widget
 * @param root  the tree to be shown (is copied — the tree works
 *                on its own version and returns it completely)
 * @param at     callback: receives the whole tree on every change
 * @return the finished widget (ownership with the caller/Qt parenting)
 */
[[nodiscard]] inline QTreeWidget* buildParameterTree(
    QWidget* parent, const lumi::multieffect::ParamGroup& root,
    ChangeHook at)
{
    using namespace lumi::multieffect;

    auto* tree = new QTreeWidget(parent);
    tree->setColumnCount(2);
    tree->setHeaderLabels({QObject::tr("Parameter"), QObject::tr("Value")});
    tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree->header()->setStretchLastSection(true);
    tree->setRootIsDecorated(true);
    tree->setAlternatingRowColors(true);
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    tree->setFocusPolicy(Qt::NoFocus);  // the editors get the focus

    // The state lives in a shared_ptr: every editor callback holds it,
    // and all of them write to the SAME version — otherwise the second change
    // would overwrite the first (each would have its own copy).
    auto status = std::make_shared<ParamGroup>(root);
    auto notify = [status, at]() {
        if (at) at(*status);
    };

    // Recursive, because the tree is. `std::function` instead of lambda recursion:
    // a lambda cannot name itself.
    std::function<void(QTreeWidgetItem*, const ParamGroup&, detail::Path)> add =
        [&](QTreeWidgetItem* parent, const ParamGroup& g, detail::Path filePath) {
            for (std::size_t i = 0; i < g.values.size(); ++i)
            {
                const ParamValue& w = g.values[i];
                detail::Path p = filePath;
                p.value = static_cast<int>(i);

                auto* row = new QTreeWidgetItem(parent);
                row->setText(0, QString::fromStdString(
                                      w.label.empty() ? w.key : w.label));
                row->setToolTip(0, QString::fromStdString(w.key));

                switch (w.type)
                {
                    case ParamType::Bool:
                    {
                        auto* box = new QCheckBox(tree);
                        box->setChecked(w.ja);
                        QObject::connect(box, &QCheckBox::toggled, tree,
                                         [status, p, notify](bool on) {
                                             if (auto* z = detail::find(*status, p))
                                                 z->ja = on;
                                             notify();
                                         });
                        tree->setItemWidget(row, 1, box);
                        break;
                    }
                    case ParamType::Selection:
                    {
                        // Plain-text dropdown: ISF supplies LABELS + VALUES, the
                        // user sees "Fine" instead of "2".
                        auto* combo = new QComboBox(tree);
                        for (std::size_t k = 0; k < w.selectionLabels.size(); ++k)
                        {
                            const int value =
                                k < w.selectionValues.size()
                                    ? w.selectionValues[k]
                                    : static_cast<int>(k);
                            combo->addItem(
                                QString::fromStdString(w.selectionLabels[k]), value);
                        }
                        const int idx = combo->findData(static_cast<int>(w.number));
                        combo->setCurrentIndex(idx >= 0 ? idx : 0);
                        QObject::connect(
                            combo, &QComboBox::currentIndexChanged, tree,
                            [status, p, notify, combo](int) {
                                if (auto* z = detail::find(*status, p))
                                    z->number = combo->currentData().toDouble();
                                notify();
                            });
                        tree->setItemWidget(row, 1, combo);
                        break;
                    }
                    case ParamType::Integer:
                    {
                        auto* spin = new QSpinBox(tree);
                        // Without a declared range Qt's default would be 0..99 —
                        // which silently CLAMPS every larger value.
                        spin->setRange(w.hasRange ? static_cast<int>(w.min)
                                                    : -1000000,
                                       w.hasRange ? static_cast<int>(w.max)
                                                    : 1000000);
                        spin->setValue(static_cast<int>(w.number));
                        QObject::connect(spin, &QSpinBox::valueChanged, tree,
                                         [status, p, notify](int v) {
                                             if (auto* z = detail::find(*status, p))
                                                 z->number = v;
                                             notify();
                                         });
                        tree->setItemWidget(row, 1, spin);
                        break;
                    }
                    case ParamType::Text:
                    {
                        auto* edit = new QLineEdit(
                            QString::fromStdString(w.text), tree);
                        QObject::connect(edit, &QLineEdit::textChanged, tree,
                                         [status, p, notify](const QString& t) {
                                             if (auto* z = detail::find(*status, p))
                                                 z->text = t.toStdString();
                                             notify();
                                         });
                        tree->setItemWidget(row, 1, edit);
                        break;
                    }
                    case ParamType::Color:
                    {
                        auto* button = new QPushButton(tree);
                        const auto paint = [button](const QColor& c) {
                            button->setText(c.name(QColor::HexRgb));
                            button->setStyleSheet(
                                QStringLiteral("background:%1; color:%2")
                                    .arg(c.name(QColor::HexRgb),
                                         c.lightness() > 128
                                             ? QStringLiteral("#000")
                                             : QStringLiteral("#fff")));
                        };
                        paint(detail::asQColor(w.vector));
                        QObject::connect(
                            button, &QPushButton::clicked, tree,
                            [status, p, notify, paint, tree]() {
                                auto* z = detail::find(*status, p);
                                if (z == nullptr) return;
                                const QColor old = detail::asQColor(z->vector);
                                const QColor fresh = QColorDialog::getColor(
                                    old, tree, QObject::tr("Choose Colour"),
                                    QColorDialog::ShowAlphaChannel);
                                if (!fresh.isValid()) return;
                                z->vector = {{fresh.redF(), fresh.greenF(),
                                              fresh.blueF(), fresh.alphaF()}};
                                paint(fresh);
                                notify();
                            });
                        tree->setItemWidget(row, 1, button);
                        break;
                    }
                    case ParamType::Point2D:
                    {
                        auto* wrap = new QWidget(tree);
                        auto* hl = new QHBoxLayout(wrap);
                        hl->setContentsMargins(0, 0, 0, 0);
                        for (int axis = 0; axis < 2; ++axis)
                        {
                            auto* spin = new QDoubleSpinBox(wrap);
                            spin->setDecimals(4);
                            spin->setSingleStep(0.01);
                            spin->setRange(w.hasRange ? w.min : -1e6,
                                           w.hasRange ? w.max : 1e6);
                            spin->setValue(w.vector[static_cast<std::size_t>(axis)]);
                            spin->setPrefix(axis == 0 ? QStringLiteral("x ")
                                                       : QStringLiteral("y "));
                            QObject::connect(
                                spin, &QDoubleSpinBox::valueChanged, tree,
                                [status, p, notify, axis](double v) {
                                    if (auto* z = detail::find(*status, p))
                                        z->vector[static_cast<std::size_t>(axis)] = v;
                                    notify();
                                });
                            hl->addWidget(spin);
                        }
                        tree->setItemWidget(row, 1, wrap);
                        break;
                    }
                    default:  // ParamType::Number
                    {
                        auto* spin = new QDoubleSpinBox(tree);
                        spin->setDecimals(4);
                        spin->setRange(w.hasRange ? w.min : -1e6,
                                       w.hasRange ? w.max : 1e6);
                        // Step size from the range, not 1.0 across the board —
                        // with 0..1 one click would otherwise be the whole way.
                        spin->setSingleStep(w.hasRange
                                                ? std::max((w.max - w.min) / 100.0,
                                                           1e-4)
                                                : 0.01);
                        spin->setValue(w.number);
                        QObject::connect(spin, &QDoubleSpinBox::valueChanged, tree,
                                         [status, p, notify](double v) {
                                             if (auto* z = detail::find(*status, p))
                                                 z->number = v;
                                             notify();
                                         });
                        tree->setItemWidget(row, 1, spin);
                        break;
                    }
                }
            }

            for (std::size_t i = 0; i < g.groups.size(); ++i)
            {
                const ParamGroup& u = g.groups[i];
                auto* header = new QTreeWidgetItem(parent);
                header->setText(0, QString::fromStdString(
                                     u.label.empty() ? u.key : u.label));
                header->setFirstColumnSpanned(true);
                detail::Path p = filePath;
                p.groups.push_back(static_cast<int>(i));
                add(header, u, p);
                header->setExpanded(true);
            }
        };

    // The root itself does NOT get a row of its own — its values hang
    // directly below the invisible root item.
    add(tree->invisibleRootItem(), *status, detail::Path{});
    tree->expandAll();
    return tree;
}

}  // namespace lumi::paramtree
