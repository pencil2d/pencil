/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "layerpanel.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QInputDialog>
#include <QShortcut>
#include <QLineEdit>
#include "opacitybox.h"
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QFrame>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QPainter>
#include <QPen>
#include <QSet>
#include <QHBoxLayout>
#include <functional>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QToolBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "editor.h"
#include "undoredomanager.h"
#include "undoredocommand.h"
#include "scribblearea.h"
#include "layermanager.h"
#include "layergroup.h"
#include "object.h"
#include "layer.h"
#include "keyframe.h"
#include "bitmapimage.h"
#include "vectorimage.h"

namespace
{
    constexpr int ROW_INDEX_ROLE = Qt::UserRole + 1;
    constexpr int LAYER_ID_ROLE = Qt::UserRole + 2;
    const char* const kLayerMime = "application/x-pencil2d-layer-id";
    constexpr int kIndentPerLevel = 14;

    // Layer indices in the order the panel shows them, top first. Each group is followed
    // by its children, so they appear below the group row.
    QList<int> displayOrder(Object* object)
    {
        const QList<Layer*>& layers = object->layerList();
        QList<int> order;
        std::function<void(int)> visit = [&](int parentId) {
            for (int i = layers.size() - 1; i >= 0; --i)
            {
                if (layers.at(i)->parentId() != parentId) { continue; }
                order << i;
                if (layers.at(i)->type() == Layer::GROUP)
                {
                    visit(layers.at(i)->id());
                }
            }
        };
        visit(0);
        return order;
    }

    // Colour for a top-level group. The same group always gets the same colour.
    QColor groupColor(int groupId)
    {
        return QColor::fromHsv((groupId * 67) % 360, 170, 230);
    }

    // Id of the top-level group that contains the layer (the layer itself if it is a
    // top-level group), or 0 for layers that are not in any group.
    int owningRootGroupId(const QList<Layer*>& layers, const Layer* layer)
    {
        int rootId = 0;
        int parentId = layer->parentId();
        while (parentId != 0)
        {
            rootId = parentId;
            const Layer* parent = LayerHierarchy::findById(layers, parentId);
            if (parent == nullptr) { break; }
            parentId = parent->parentId();
        }
        if (rootId == 0 && layer->type() == Layer::GROUP)
        {
            return layer->id();
        }
        return rootId;
    }

    // List widget that supports dragging layers onto other layers or groups.
    // Rows are rebuilt on every change, so drops are reported as layer ids and the
    // model is never reordered by Qt itself.
    class LayerListWidget : public QListWidget
    {
    public:
        // (sourceIds, targetId, intoGroup, aboveTarget)
        std::function<void(const QList<int>&, int, bool, bool)> onDrop;
        std::function<bool(int)> isGroupId;

        explicit LayerListWidget(QWidget* parent) : QListWidget(parent)
        {
            setDragEnabled(true);
            setAcceptDrops(true);
            setDragDropMode(QAbstractItemView::DragDrop);
            mMark = new DropMarkOverlay(viewport());
        }

    protected:
        QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override
        {
            if (items.isEmpty()) { return nullptr; }
            QStringList ids;
            for (const QListWidgetItem* item : items)
            {
                ids << QString::number(item->data(LAYER_ID_ROLE).toInt());
            }
            auto* data = new QMimeData;
            data->setData(kLayerMime, ids.join(QLatin1Char(',')).toUtf8());
            return data;
        }

        QStringList mimeTypes() const override { return {QString::fromLatin1(kLayerMime)}; }

        void startDrag(Qt::DropActions) override
        {
            // Own the drag so Qt does not remove the source row from the model after a move.
            QList<QListWidgetItem*> selected = selectedItems();
            if (selected.isEmpty()) { return; }
            auto* drag = new QDrag(this);
            drag->setMimeData(mimeData(selected));
            drag->exec(Qt::MoveAction);
            mMark->hide();
        }

        void dragEnterEvent(QDragEnterEvent* event) override
        {
            if (event->mimeData()->hasFormat(kLayerMime)) { event->acceptProposedAction(); }
        }

        void dragMoveEvent(QDragMoveEvent* event) override
        {
            if (!event->mimeData()->hasFormat(kLayerMime)) { return; }
            event->acceptProposedAction();

            int targetId = 0;
            bool intoGroup = false;
            bool above = false;
            QRect rect;
            if (zoneAt(event->position().toPoint(), targetId, intoGroup, above, rect))
            {
                mMark->showMark(rect, intoGroup, above);
            }
            else
            {
                mMark->hide();
            }
        }

        void dragLeaveEvent(QDragLeaveEvent*) override { mMark->hide(); }

        void dropEvent(QDropEvent* event) override
        {
            mMark->hide();
            if (!event->mimeData()->hasFormat(kLayerMime) || !onDrop) { return; }

            QList<int> sourceIds;
            for (const QString& part : QString::fromUtf8(event->mimeData()->data(kLayerMime)).split(QLatin1Char(',')))
            {
                sourceIds << part.toInt();
            }

            int targetId = 0;
            bool intoGroup = false;
            bool above = false;
            QRect rect;
            if (!zoneAt(event->position().toPoint(), targetId, intoGroup, above, rect)) { return; }

            event->acceptProposedAction();
            onDrop(sourceIds, targetId, intoGroup, above);
        }

    private:
        // Where a drop at pos would land. The middle of a group row means "inside";
        // the upper or lower half of any row means "beside it".
        bool zoneAt(const QPoint& pos, int& targetId, bool& intoGroup, bool& above, QRect& rect) const
        {
            QListWidgetItem* item = itemAt(pos);
            if (item == nullptr) { return false; }

            targetId = item->data(LAYER_ID_ROLE).toInt();
            rect = visualItemRect(item);
            const int y = pos.y() - rect.top();
            const bool middle = y > rect.height() / 4 && y < rect.height() * 3 / 4;
            intoGroup = middle && isGroupId && isGroupId(targetId);
            above = y < rect.height() / 2;
            return true;
        }

        // Transparent layer drawn over the rows, showing where a drag will land:
        // a thick bar between rows, or a highlight over a group.
        class DropMarkOverlay : public QWidget
        {
        public:
            explicit DropMarkOverlay(QWidget* parent) : QWidget(parent)
            {
                setAttribute(Qt::WA_TransparentForMouseEvents);
                setAttribute(Qt::WA_TranslucentBackground);
                hide();
            }

            void showMark(const QRect& row, bool intoGroup, bool above)
            {
                mRow = row;
                mIntoGroup = intoGroup;
                mAbove = above;
                setGeometry(parentWidget()->rect());
                show();
                raise();
                update();
            }

        protected:
            void paintEvent(QPaintEvent*) override
            {
                QPainter painter(this);
                painter.setRenderHint(QPainter::Antialiasing, true);
                const QColor accent = palette().color(QPalette::Highlight);

                if (mIntoGroup)
                {
                    QColor fill = accent;
                    fill.setAlpha(55);
                    painter.setPen(QPen(accent, 2));
                    painter.setBrush(fill);
                    painter.drawRoundedRect(mRow.adjusted(2, 2, -2, -2), 4, 4);
                }
                else
                {
                    const int y = mAbove ? mRow.top() : mRow.bottom();
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(accent);
                    painter.drawRoundedRect(QRect(mRow.left() + 4, y - 3, mRow.width() - 8, 6), 3, 3);
                }
            }

        private:
            QRect mRow;
            bool mIntoGroup = false;
            bool mAbove = false;
        };

        DropMarkOverlay* mMark = nullptr;
    };
  

    // Icon shown for each layer type in the layer list. Types without an icon fall back to a letter.
    QString typeIconPath(Layer::LAYER_TYPE type)
    {
        switch (type)
        {
        case Layer::BITMAP: return QStringLiteral(":icons/themes/playful/timeline/cell-bitmap.png");
        case Layer::VECTOR: return QStringLiteral(":icons/themes/playful/timeline/cell-vector.png");
        case Layer::SOUND:  return QStringLiteral(":icons/themes/playful/timeline/cell-sound.png");
        case Layer::CAMERA: return QStringLiteral(":icons/themes/playful/timeline/cell-camera.png");
        case Layer::GROUP:  return QStringLiteral(":icons/themes/playful/timeline/cell-group.png");
        default:            return QString();
        }
    }

    QString typeLetter(Layer::LAYER_TYPE type)
    {
        switch (type)
        {
        case Layer::BITMAP: return "B";
        case Layer::VECTOR: return "V";
        case Layer::SOUND:  return "S";
        case Layer::CAMERA: return "C";
        case Layer::MOVIE:  return "M";
        case Layer::GROUP:  return "G";
        default:            return "?";
        }
    }

    QString typeName(Layer::LAYER_TYPE type)
    {
        switch (type)
        {
        case Layer::BITMAP: return QObject::tr("Bitmap");
        case Layer::VECTOR: return QObject::tr("Vector");
        case Layer::SOUND:  return QObject::tr("Sound");
        case Layer::CAMERA: return QObject::tr("Camera");
        case Layer::MOVIE:  return QObject::tr("Movie");
        case Layer::GROUP:  return QObject::tr("Group");
        default:            return QObject::tr("Undefined");
        }
    }

    bool supportsOpacity(const Layer* layer)
    {
        return layer != nullptr && (layer->type() == Layer::BITMAP || layer->type() == Layer::VECTOR);
    }

    // Paints the opacity box as a bar: the filled part is the value, the rest is the track.
    void styleOpacityFill(QSpinBox* box, int percent)
    {
        const QString fill = QStringLiteral("#4f6f93");
        const QString track = QStringLiteral("#3a4450");
        const QString stop = QString::number(qBound(0, percent, 100) / 100.0, 'f', 3);
        box->setStyleSheet(QStringLiteral(
            "QSpinBox { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, "
            "stop:0 %1, stop:%2 %1, stop:%2 %3, stop:1 %3); }")
                               .arg(fill, stop, track));
    }


}

LayerPanel::LayerPanel(QWidget* parent) : BaseDockWidget(parent)
{
    setWindowTitle(tr("Layers"));
}

void LayerPanel::initUI()
{
    QWidget* container = new QWidget(this);
    QVBoxLayout* vLayout = new QVBoxLayout(container);
    vLayout->setContentsMargins(0, 0, 0, 0);
    vLayout->setSpacing(2);

    // Layer buttons (moved here from the timeline)
    // Icon row sits below the list. Buttons have visible gaps, and an invisible slot
    // separates Delete from the rest, as in the design.
    QWidget* layerButtons = new QWidget(container);
    QHBoxLayout* buttonLayout = new QHBoxLayout(layerButtons);
    buttonLayout->setContentsMargins(4, 2, 4, 2);
    buttonLayout->setSpacing(6);

    // Order: Add | Up | Down | Duplicate | Group | (gap) | Delete
    QToolButton* addLayerButton = new QToolButton(layerButtons);
    addLayerButton->setIcon(QIcon(":icons/themes/playful/timeline/layer-add.png"));
    addLayerButton->setToolTip(tr("Add Layer"));

    mMoveUpButton = new QToolButton(layerButtons);
    mMoveUpButton->setIcon(style()->standardIcon(QStyle::SP_ArrowUp));
    mMoveUpButton->setToolTip(tr("Move Layer Up"));

    mMoveDownButton = new QToolButton(layerButtons);
    mMoveDownButton->setIcon(style()->standardIcon(QStyle::SP_ArrowDown));
    mMoveDownButton->setToolTip(tr("Move Layer Down"));

    QToolButton* groupButton = new QToolButton(layerButtons);
    groupButton->setIcon(QIcon(":icons/themes/playful/timeline/cell-group.png"));
    groupButton->setToolTip(tr("Group"));

    QToolButton* duplicateLayerButton = new QToolButton(layerButtons);
    duplicateLayerButton->setIcon(QIcon(":icons/themes/playful/timeline/layer-duplicate.png"));
    duplicateLayerButton->setToolTip(tr("Duplicate Layer"));

    mLayerDeleteButton = new QToolButton(layerButtons);
    mLayerDeleteButton->setIcon(QIcon(":icons/themes/playful/timeline/layer-remove.png"));
    mLayerDeleteButton->setToolTip(tr("Delete Layer"));

    QAction* newBitmapLayerAct = new QAction(QIcon(":icons/themes/playful/timeline/cell-bitmap.png"), tr("New Bitmap Layer"), this);
    QAction* newVectorLayerAct = new QAction(QIcon(":icons/themes/playful/timeline/cell-vector.png"), tr("New Vector Layer"), this);
    QAction* newGroupLayerAct = new QAction(QIcon(":icons/themes/playful/timeline/cell-group.png"), tr("New Group"), this);
    QAction* newSoundLayerAct = new QAction(QIcon(":icons/themes/playful/timeline/cell-sound.png"), tr("New Sound Layer"), this);
    QAction* newCameraLayerAct = new QAction(QIcon(":icons/themes/playful/timeline/cell-camera.png"), tr("New Camera Layer"), this);

    QMenu* layerMenu = new QMenu(tr("Layer", "Timeline add-layer menu"), this);
    layerMenu->addAction(newBitmapLayerAct);
    layerMenu->addAction(newVectorLayerAct);
    layerMenu->addAction(newGroupLayerAct);
    layerMenu->addAction(newSoundLayerAct);
    layerMenu->addAction(newCameraLayerAct);
    addLayerButton->setMenu(layerMenu);
    addLayerButton->setPopupMode(QToolButton::InstantPopup);

    QAction* groupLayerAct = new QAction(tr("Group Current Layer"), this);
    QAction* ungroupLayerAct = new QAction(tr("Ungroup"), this);
    mGroupMenu = new QMenu(tr("Group"), this);
    mGroupMenu->addAction(groupLayerAct);
    mGroupMenu->addAction(ungroupLayerAct);
    groupButton->setMenu(mGroupMenu);
    groupButton->setPopupMode(QToolButton::InstantPopup);

    buttonLayout->addWidget(addLayerButton);
    buttonLayout->addWidget(mMoveUpButton);
    buttonLayout->addWidget(mMoveDownButton);
    buttonLayout->addWidget(duplicateLayerButton);
    buttonLayout->addWidget(groupButton);
    buttonLayout->addSpacing(30);
    buttonLayout->addWidget(mLayerDeleteButton);
    buttonLayout->addStretch(1);
    for (QToolButton* button : layerButtons->findChildren<QToolButton*>())
    {
        button->setIconSize(QSize(22, 22));
    }

    connect(newBitmapLayerAct, &QAction::triggered, this, &LayerPanel::newBitmapLayer);
    connect(newGroupLayerAct, &QAction::triggered, this, &LayerPanel::newGroupLayer);
    connect(groupLayerAct, &QAction::triggered, this, &LayerPanel::groupLayerClick);
    connect(ungroupLayerAct, &QAction::triggered, this, &LayerPanel::ungroupLayerClick);
    connect(newVectorLayerAct, &QAction::triggered, this, &LayerPanel::newVectorLayer);
    connect(newSoundLayerAct, &QAction::triggered, this, &LayerPanel::newSoundLayer);
    connect(newCameraLayerAct, &QAction::triggered, this, &LayerPanel::newCameraLayer);
    connect(mLayerDeleteButton, &QToolButton::clicked, this, &LayerPanel::deleteCurrentLayerClick);
    connect(duplicateLayerButton, &QToolButton::clicked, this, &LayerPanel::duplicateLayerClick);
    connect(mMoveUpButton, &QToolButton::clicked, this, &LayerPanel::moveLayerUpClick);
    connect(mMoveDownButton, &QToolButton::clicked, this, &LayerPanel::moveLayerDownClick);

    // Type filter bar. "Types" filters this list (always). "Isolate" only affects the canvas.
    QWidget* filterBar = new QWidget(container);
    QHBoxLayout* filterLayout = new QHBoxLayout(filterBar);
    filterLayout->setContentsMargins(4, 2, 4, 2);
    filterLayout->setSpacing(6);

    mTypeFilter = new QComboBox(filterBar);
    mTypeFilter->addItem(tr("All Layers"), LayerHierarchy::kFilterAll);
    mTypeFilter->addItem(tr("Bitmap Layers"), static_cast<int>(Layer::BITMAP));
    mTypeFilter->addItem(tr("Vector Layers"), static_cast<int>(Layer::VECTOR));
    mTypeFilter->addItem(tr("Sound Layers"), static_cast<int>(Layer::SOUND));
    mTypeFilter->addItem(tr("Camera Layers"), static_cast<int>(Layer::CAMERA));
    mTypeFilter->addItem(tr("Selected Group"), LayerHierarchy::kFilterSelectedGroup);
    mTypeFilter->setToolTip(tr("Show only this layer type in the list. Nothing is hidden or deleted."));

    mIsolateCheck = new QCheckBox(tr("Isolate"), filterBar);
    mIsolateCheck->setToolTip(tr("Hide non-matching layers on the canvas only. The list is not changed."));

    filterLayout->addWidget(new QLabel(tr("Types:"), filterBar));
    filterLayout->addWidget(mTypeFilter, 1);
    filterLayout->addWidget(mIsolateCheck);

    connect(mTypeFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        pushIsolateToCanvas();
        scheduleRebuild();
    });
    connect(mIsolateCheck, &QCheckBox::toggled, this, [this] { pushIsolateToCanvas(); });

    // Horizontal opacity bar
    QWidget* opacityBar = new QWidget(container);
    QHBoxLayout* hLayout = new QHBoxLayout(opacityBar);
    hLayout->setContentsMargins(4, 2, 4, 2);
    hLayout->setSpacing(6);

    // Blend mode of the current layer, on the left. Layers are blended in the order of the list.
    QLabel* blendLabel = new QLabel(tr("Blend"), opacityBar);
    mBlendCombo = new QComboBox(opacityBar);
    for (int mode = 0; mode < Layer::BLEND_MODE_COUNT; ++mode)
    {
        mBlendCombo->addItem(blendModeName(static_cast<Layer::BlendMode>(mode)), mode);
    }
    mBlendCombo->setToolTip(tr("How the current layer is blended with the layers below it"));

    // Opacity on the right. The fill behind the text shows the value, like a slider.
    mOpacitySpin = new OpacityBox(tr("Opacity: "), opacityBar);
    mOpacitySpin->setToolTip(tr("Drag to change the opacity of the current layer at the current frame. Right-click to type a value."));

    hLayout->addWidget(blendLabel);
    hLayout->addWidget(mBlendCombo);
    hLayout->addWidget(mOpacitySpin, 1);

    connect(mOpacitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &LayerPanel::onOpacitySpinChanged);
    connect(mBlendCombo, QOverload<int>::of(&QComboBox::activated), this, &LayerPanel::onBlendModeChanged);

    // Layer list
    auto* layerList = new LayerListWidget(container);
    layerList->onDrop = [this](const QList<int>& sourceIds, int targetId, bool intoGroup, bool aboveTarget) {
        editor()->layers()->dropLayers(sourceIds, targetId, intoGroup, aboveTarget);
    };
    layerList->isGroupId = [this](int layerId) {
        const Layer* layer = editor()->object() ? editor()->object()->findLayerById(layerId) : nullptr;
        return layer != nullptr && layer->type() == Layer::GROUP;
    };
    mList = layerList;
    mList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // The current layer stays highlighted even when the list does not have focus
    // (e.g. after pressing a button below it), so the inactive colours match the active ones.
    QPalette listPalette = mList->palette();
    listPalette.setColor(QPalette::Inactive, QPalette::Highlight, listPalette.color(QPalette::Active, QPalette::Highlight));
    listPalette.setColor(QPalette::Inactive, QPalette::HighlightedText, listPalette.color(QPalette::Active, QPalette::HighlightedText));
    mList->setPalette(listPalette);
    // Keep the manager's selection in sync, so grouping and dragging act on all of it.
    connect(mList, &QListWidget::itemSelectionChanged, this, [this] {
        QList<int> ids;
        for (const QListWidgetItem* item : mList->selectedItems())
        {
            ids << item->data(LAYER_ID_ROLE).toInt();
        }
        editor()->layers()->setSelectedLayerIds(ids);
        updateBlendControls(); // blend mode is disabled while several layers are selected
    });
    mList->setFocusPolicy(Qt::NoFocus);
    mList->setUniformItemSizes(false);

    // Right-click on a layer selects it (unless it is already part of the selection)
    // and opens the group menu, the same one as the Group button.
    mList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(mList, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (mGroupMenu == nullptr) return;
        QListWidgetItem* item = mList->itemAt(pos);
        if (item != nullptr && !item->isSelected())
        {
            mList->setCurrentItem(item);
            onItemClicked(item);
        }
        mGroupMenu->exec(mList->viewport()->mapToGlobal(pos));
    });

    // Separator between the layer buttons and the type/isolate filters below them.
    QFrame* separator = new QFrame(container);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);

    vLayout->addWidget(opacityBar);
    vLayout->addWidget(mList, 1);
    vLayout->addWidget(layerButtons);
    vLayout->addWidget(separator);
    vLayout->addWidget(filterBar);
    setWidget(container);

    connect(mList, &QListWidget::itemClicked, this, &LayerPanel::onItemClicked);
    connect(mList, &QListWidget::itemDoubleClicked, this, &LayerPanel::onItemDoubleClicked);

    // F2 renames the current layer. The list never takes focus, so this is a window-level shortcut.
    auto* renameShortcut = new QShortcut(QKeySequence(Qt::Key_F2), this);
    renameShortcut->setContext(Qt::WindowShortcut);
    connect(renameShortcut, &QShortcut::activated, this, &LayerPanel::renameCurrentLayer);

    connect(editor(), &Editor::objectLoaded, this, &LayerPanel::updateUI);
    connect(editor(), &Editor::scrubbed, this, &LayerPanel::updateUI);
    connect(editor(), &Editor::updateTimeLine, this, &LayerPanel::updateUI);
    connect(editor(), &Editor::framesModified, this, &LayerPanel::updateUI);
    connect(editor()->layers(), &LayerManager::layerCountChanged, this, &LayerPanel::updateUI);
    connect(editor()->layers(), &LayerManager::currentLayerChanged, this, &LayerPanel::onCurrentLayerChanged);

    updateUI();
}

void LayerPanel::updateUI()
{
    updateOpacityControls();
    updateBlendControls();
    scheduleRebuild();
}

QString LayerPanel::blendModeName(Layer::BlendMode mode)
{
    switch (mode)
    {
    case Layer::BLEND_NORMAL:      return tr("Normal");
    case Layer::BLEND_MULTIPLY:    return tr("Multiply");
    case Layer::BLEND_SCREEN:      return tr("Screen");
    case Layer::BLEND_OVERLAY:     return tr("Overlay");
    case Layer::BLEND_SOFT_LIGHT:  return tr("Soft Light");
    case Layer::BLEND_ADD:         return tr("Add");
    case Layer::BLEND_COLOR_DODGE: return tr("Color Dodge");
    case Layer::BLEND_COLOR:       return tr("Color");
    case Layer::BLEND_LUMINOSITY:  return tr("Luminosity");
    default:                       return tr("Normal");
    }
}

void LayerPanel::updateBlendControls()
{
    if (mBlendCombo == nullptr || editor() == nullptr) return;

    const Layer* layer = editor()->layers()->currentLayer();
    // Cameras are guides and sound layers are not painted, so neither takes a blend mode.
    const bool supported = layer != nullptr && layer->type() != Layer::CAMERA && layer->type() != Layer::SOUND;
    const bool multiSelect = mList != nullptr && mList->selectedItems().count() > 1;

    {
        QSignalBlocker blocker(mBlendCombo);
        mBlendCombo->setCurrentIndex(layer != nullptr ? static_cast<int>(layer->blendMode()) : 0);
    }
    mBlendCombo->setEnabled(supported && !multiSelect);
}

void LayerPanel::onBlendModeChanged(int index)
{
    if (editor() == nullptr) return;

    Layer* layer = editor()->layers()->currentLayer();
    if (layer == nullptr) return;

    const auto mode = static_cast<Layer::BlendMode>(mBlendCombo->itemData(index).toInt());
    if (mode == layer->blendMode()) return;

    // The command applies the mode on the first push, and keeps it for undo and redo.
    editor()->undoRedo()->pushCommand(new LayerBlendModeCommand(layer->id(), layer->blendMode(), mode, editor()));
    scheduleRebuild(); // refresh the indicator in the layer row
}

void LayerPanel::pushIsolateToCanvas()
{
    if (editor() == nullptr || mIsolateCheck == nullptr || mTypeFilter == nullptr) return;
    const int mode = mTypeFilter->currentData().toInt();
    // The type filter also hides rows in the timeline; Isolate affects the canvas.
    editor()->setTypeFilter(mode);
    editor()->setIsolateFilter(mIsolateCheck->isChecked(), mode);
}

void LayerPanel::scheduleRebuild()
{
    // Deferred so that rows are never destroyed while one of their own
    // widgets (e.g. the visibility button) is still emitting a signal.
    if (mRebuildPending) return;
    mRebuildPending = true;
    QTimer::singleShot(0, this, &LayerPanel::rebuild);
}

void LayerPanel::rebuild()
{
    mRebuildPending = false;
    if (mList == nullptr || editor() == nullptr || editor()->object() == nullptr) return;

    Object* object = editor()->object();

    mList->blockSignals(true);
    mList->clear();

    const int filterMode = mTypeFilter != nullptr ? mTypeFilter->currentData().toInt() : LayerHierarchy::kFilterAll;
    const Layer* current = editor()->layers()->currentLayer();
    QSet<int> shownIds;

    // Top to bottom: a group is followed by its children, which sit below it.
    for (int i : displayOrder(object))
    {
        Layer* layer = object->getLayer(i);
        if (layer == nullptr) continue;
        if (!LayerHierarchy::passesFilter(object->layerList(), layer, filterMode, current)) continue;
        shownIds << layer->id();

        QListWidgetItem* item = new QListWidgetItem(mList);
        item->setData(ROW_INDEX_ROLE, i);
        item->setData(LAYER_ID_ROLE, layer->id());
        item->setSizeHint(QSize(0, 28));

        QWidget* row = new QWidget(mList);
        QHBoxLayout* layout = new QHBoxLayout(row);
        layout->setContentsMargins(4, 0, 4, 0);
        layout->setSpacing(6);

        // Hierarchy cues: indentation per nesting level, and a coloured bar
        // showing which top-level group the row belongs to.
        const int depth = qMax(0, LayerHierarchy::depthOf(object->layerList(), layer->id()));
        if (depth > 0)
        {
            QWidget* indent = new QWidget(row);
            indent->setFixedWidth(depth * kIndentPerLevel);
            layout->addWidget(indent);
        }
        const int groupId = owningRootGroupId(object->layerList(), layer);
        if (groupId != 0)
        {
            QFrame* bar = new QFrame(row);
            bar->setFixedWidth(3);
            bar->setStyleSheet(QStringLiteral("background-color: %1; border: none;")
                                   .arg(groupColor(groupId).name()));
            bar->setToolTip(tr("Belongs to a group"));
            layout->addWidget(bar);
        }

        // Visibility toggle
        QToolButton* visibility = new QToolButton(row);
        visibility->setText(layer->visible() ? QStringLiteral("\u25CF") : QStringLiteral("\u25CB"));
        visibility->setToolTip(tr("Toggle visibility"));
        visibility->setAutoRaise(true);
        connect(visibility, &QToolButton::clicked, this, [this, i] { toggleVisibility(i); });

        // Layer type indicator
        QLabel* type = new QLabel(row);
        const QString typeIcon = typeIconPath(layer->type());
        if (typeIcon.isEmpty())
            type->setText(typeLetter(layer->type()));
        else
            type->setPixmap(QIcon(typeIcon).pixmap(16, 16));
        type->setToolTip(typeName(layer->type()));
        type->setFixedWidth(16);
        type->setAlignment(Qt::AlignCenter);

        // Name
        // Non-Normal layers show their blend mode next to the name.
        const QString rowText = layer->blendMode() == Layer::BLEND_NORMAL
                                    ? layer->name()
                                    : QStringLiteral("%1 (%2)").arg(layer->name(), blendModeName(layer->blendMode()));
        QLabel* name = new QLabel(rowText, row);
        name->setToolTip(rowText);
        name->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        // Opacity at the current frame
        QLabel* opacity = new QLabel(opacityText(i), row);
        opacity->setToolTip(tr("Opacity at current frame"));
        opacity->setMinimumWidth(40);
        opacity->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        layout->addWidget(visibility);
        layout->addWidget(type);
        layout->addWidget(name, 1);
        layout->addWidget(opacity);

        mList->setItemWidget(item, row);
    }

    mList->blockSignals(false);

    // Restore the multi-selection that was on screen before the rebuild.
    // Drop ids of layers that no longer exist or are hidden by Isolate, then restore.
    QList<int> selected;
    for (int id : editor()->layers()->selectedLayerIds())
    {
        if (shownIds.contains(id)) { selected << id; }
    }
    editor()->layers()->setSelectedLayerIds(selected);
    if (!selected.isEmpty())
    {
        QSignalBlocker blocker(mList);
        for (int row = 0; row < mList->count(); ++row)
        {
            QListWidgetItem* item = mList->item(row);
            item->setSelected(selected.contains(item->data(LAYER_ID_ROLE).toInt()));
        }
    }
    selectCurrentLayerRow();
}

void LayerPanel::selectCurrentLayerRow()
{
    if (mList == nullptr || editor() == nullptr) return;

    const int current = editor()->currentLayerIndex();
    for (int row = 0; row < mList->count(); ++row)
    {
        QListWidgetItem* item = mList->item(row);
        if (item->data(ROW_INDEX_ROLE).toInt() == current)
        {
            // Keep a multi-selection that already contains the current layer. Otherwise the
            // current layer becomes the only selection, so it is always highlighted, including
            // when the change came from the timeline or a button.
            mList->blockSignals(true);
            mList->selectionModel()->setCurrentIndex(mList->indexFromItem(item), QItemSelectionModel::NoUpdate);
            if (!item->isSelected())
            {
                mList->clearSelection();
                item->setSelected(true);
                editor()->layers()->setSelectedLayerIds(QList<int>{item->data(LAYER_ID_ROLE).toInt()});
            }
            mList->blockSignals(false);
            mList->scrollToItem(item);
            return;
        }
    }
}

void LayerPanel::onCurrentLayerChanged()
{
    // Only the highlight and the opacity bar change; the rows stay intact.
    selectCurrentLayerRow();
    updateOpacityControls();
    updateBlendControls();
    // In "Selected Group" mode the visible rows follow the current layer.
    if (mTypeFilter != nullptr && mTypeFilter->currentData().toInt() == LayerHierarchy::kFilterSelectedGroup)
    {
        scheduleRebuild();
    }
    if (mLayerDeleteButton != nullptr && editor() != nullptr)
    {
        mLayerDeleteButton->setEnabled(editor()->layers()->canDeleteLayer(editor()->currentLayerIndex()));
    }
    updateMoveButtons();
}

void LayerPanel::updateMoveButtons()
{
    if (mMoveUpButton == nullptr || mMoveDownButton == nullptr || editor() == nullptr) return;

    // Only plain layers swap with a plain neighbour in the same group.
    // Moving a group or a layer past a block of children would break the
    // contiguous-subtree layout, so those buttons stay disabled.
    const Layer* layer = editor()->layers()->currentLayer();
    const int id = layer != nullptr ? layer->id() : -1;
    mMoveUpButton->setEnabled(id >= 0 && editor()->layers()->canMoveLayerBlock(id, 1));
    mMoveDownButton->setEnabled(id >= 0 && editor()->layers()->canMoveLayerBlock(id, -1));
}

void LayerPanel::onItemClicked(QListWidgetItem* item)
{
    if (item == nullptr || editor() == nullptr) return;

    const int index = item->data(ROW_INDEX_ROLE).toInt();
    editor()->layers()->setCurrentLayer(index);
}

void LayerPanel::onItemDoubleClicked(QListWidgetItem* item)
{
    if (item == nullptr || editor() == nullptr) return;
    renameLayerWithDialog(item->data(LAYER_ID_ROLE).toInt());
}

void LayerPanel::renameCurrentLayer()
{
    if (editor() == nullptr) return;
    const Layer* current = editor()->layers()->currentLayer();
    if (current != nullptr) { renameLayerWithDialog(current->id()); }
}

void LayerPanel::renameLayerWithDialog(int layerId)
{
    Layer* layer = editor()->object() ? editor()->object()->findLayerById(layerId) : nullptr;
    if (layer == nullptr) return;

    bool ok = false;
    const QString newName = QInputDialog::getText(this, tr("Rename Layer"), tr("Layer name:"),
                                                  QLineEdit::Normal, layer->name(), &ok).trimmed();
    if (!ok || newName.isEmpty() || newName == layer->name()) return;

    editor()->layers()->renameLayer(layer, newName);
    scheduleRebuild();
}

void LayerPanel::toggleVisibility(int layerIndex)
{
    if (editor() == nullptr) return;
    // Editor::switchVisibilityOfLayer emits updateTimeLine, which schedules a rebuild.
    editor()->switchVisibilityOfLayer(layerIndex);
}

KeyFrame* LayerPanel::currentKeyFrame() const
{
    if (editor() == nullptr) return nullptr;

    Layer* layer = editor()->layers()->currentLayer();
    if (!supportsOpacity(layer)) return nullptr;

    return layer->getLastKeyFrameAtPosition(editor()->currentFrame());
}

void LayerPanel::updateOpacityControls()
{
    if (mOpacitySpin == nullptr) return;

    // A group has its own opacity, which applies to everything inside it.
    Layer* current = editor()->layers()->currentLayer(0);
    if (current != nullptr && current->type() == Layer::GROUP)
    {
        const int groupValue = qRound(static_cast<LayerGroup*>(current)->opacity() * 100);
        {
            QSignalBlocker blocker(mOpacitySpin);
            mOpacitySpin->setValue(groupValue);
        }
        styleOpacityFill(mOpacitySpin, groupValue);
        mOpacitySpin->setEnabled(true);
        return;
    }

    KeyFrame* key = currentKeyFrame();
    const bool enabled = key != nullptr;

    qreal opacity = 1.0;
    if (key != nullptr)
    {
        Layer* layer = editor()->layers()->currentLayer();
        if (layer->type() == Layer::BITMAP)
        {
            opacity = static_cast<BitmapImage*>(key)->getOpacity();
        }
        else
        {
            opacity = static_cast<VectorImage*>(key)->getOpacity();
        }
    }

    const int value = qRound(opacity * 100);
    {
        QSignalBlocker blocker(mOpacitySpin);
        mOpacitySpin->setValue(value);
    }
    styleOpacityFill(mOpacitySpin, value);
    mOpacitySpin->setEnabled(enabled);
}

void LayerPanel::onOpacitySpinChanged(int value)
{
    styleOpacityFill(mOpacitySpin, value);
    applyOpacity(value);
}

void LayerPanel::applyOpacity(int percent)
{
    Layer* current = editor()->layers()->currentLayer(0);
    if (current != nullptr && current->type() == Layer::GROUP)
    {
        static_cast<LayerGroup*>(current)->setOpacity(percent / 100.0);
        // Group opacity is not tied to a keyframe, so the cached layer images must be dropped.
        if (editor()->getScribbleArea() != nullptr)
        {
            editor()->getScribbleArea()->invalidateAllCache();
        }
        emit editor()->framesModified(); // repaints the canvas
        return;
    }

    KeyFrame* key = currentKeyFrame();
    if (key == nullptr) return;

    Layer* layer = editor()->layers()->currentLayer();
    const qreal opacity = percent / 100.0;

    if (layer->type() == Layer::BITMAP)
    {
        BitmapImage* bitmap = static_cast<BitmapImage*>(key);
        bitmap->setOpacity(opacity);
        layer->markFrameAsDirty(bitmap->pos());
    }
    else
    {
        VectorImage* vector = static_cast<VectorImage*>(key);
        vector->setOpacity(opacity);
        layer->markFrameAsDirty(vector->pos());
    }

    emit editor()->framesModified();
}

QString LayerPanel::opacityText(int layerIndex) const
{
    if (editor() == nullptr || editor()->object() == nullptr) return QString();

    Layer* layer = editor()->object()->getLayer(layerIndex);
    if (layer == nullptr) return QString();

    if (!supportsOpacity(layer))
    {
        return QStringLiteral("-");
    }

    const KeyFrame* key = layer->getKeyFrameWhichCovers(editor()->currentFrame());
    if (key == nullptr) return QStringLiteral("-");

    qreal opacity = 1.0;
    if (layer->type() == Layer::BITMAP)
    {
        opacity = static_cast<const BitmapImage*>(key)->getOpacity();
    }
    else
    {
        opacity = static_cast<const VectorImage*>(key)->getOpacity();
    }

    return QStringLiteral("%1%").arg(qRound(opacity * 100));
}
