/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "createnewdocumentdialog.h"
#include "ui_createnewdocumentdialog.h"

#include <QApplication>
#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QtMath>

#include "app_util.h"
#include "layer.h"
#include "layerlistwidget.h"
#include "templatelistdialog.h"
#include "templatenamedialog.h"

namespace
{
constexpr int MAX_PIXEL_SIZE = 100000;
constexpr int kLayerTypeRole = Qt::UserRole + 1;
constexpr int kParentIdRole = Qt::UserRole + 3;
constexpr int kIndentPixels = 18;

QString colorContrastText(const QColor& color)
{
    const double luminance = (0.299 * color.red() + 0.587 * color.green() + 0.114 * color.blue()) / 255.0;
    return luminance > 0.55 ? QStringLiteral("#000000") : QStringLiteral("#FFFFFF");
}

// Icon of each layer type, the same set used in the layer panel and the timeline.
QIcon layerTypeIcon(int type)
{
    switch (type)
    {
    case Layer::BITMAP: return QIcon(QStringLiteral(":icons/themes/playful/timeline/cell-bitmap.png"));
    case Layer::VECTOR: return QIcon(QStringLiteral(":icons/themes/playful/timeline/cell-vector.png"));
    case Layer::SOUND:  return QIcon(QStringLiteral(":icons/themes/playful/timeline/cell-sound.png"));
    case Layer::CAMERA: return QIcon(QStringLiteral(":icons/themes/playful/timeline/cell-camera.png"));
    case Layer::GROUP:  return QIcon(QStringLiteral(":icons/themes/playful/timeline/cell-group.png"));
    default:            return QIcon();
    }
}

// Draws each layer row, shifting the content of the layers that belong to a group.
class GroupIndentDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        if (index.data(kParentIdRole).toInt() != 0) {
            opt.rect.adjust(kIndentPixels, 0, 0, 0);
        }
        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
    }
};

// One row of the list, read in display order.
struct LayerRow
{
    int id = 0;
    int parent = 0;
    int type = 0;
    QString name;
};

QList<LayerRow> readRows(const QListWidget* list)
{
    QList<LayerRow> rows;
    for (int row = 0; row < list->count(); ++row) {
        const QListWidgetItem* item = list->item(row);
        LayerRow r;
        r.id = item->data(kLayerIdRole).toInt();
        r.parent = item->data(kParentIdRole).toInt();
        r.type = item->data(kLayerTypeRole).toInt();
        r.name = item->text();
        rows << r;
    }
    return rows;
}

// A layer and its children. A group owns the rows that follow it with its id as parent.
QList<LayerRow> blockOf(const QList<LayerRow>& rows, int index)
{
    QList<LayerRow> block{ rows.at(index) };
    if (rows.at(index).type == Layer::GROUP) {
        for (int i = index + 1; i < rows.size() && rows.at(i).parent == rows.at(index).id; ++i) {
            block << rows.at(i);
        }
    }
    return block;
}

int indexOfId(const QList<LayerRow>& rows, int id)
{
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

// Rows right after a group that belong to it.
int endOfGroupBlock(const QList<LayerRow>& rows, int groupIndex)
{
    int i = groupIndex + 1;
    while (i < rows.size() && rows.at(i).parent == rows.at(groupIndex).id) {
        ++i;
    }
    return i;
}

// The camera is the bottom layer: nothing is placed below it.
QList<TemplateLayer> withSingleCamera(const QList<TemplateLayer>& layers)
{
    QList<TemplateLayer> result;
    QList<int> origin; // index in `layers` of every result row, -1 for an added camera
    bool hasCamera = false;
    for (int i = 0; i < layers.size(); ++i) {
        if (layers.at(i).type == Layer::CAMERA) {
            if (hasCamera) {
                continue;
            }
            hasCamera = true;
        }
        result << layers.at(i);
        origin << i;
    }
    if (!hasCamera) {
        result << TemplateLayer{ Layer::CAMERA, QObject::tr("Camera"), -1 };
        origin << -1;
    }

    // Move the camera to the end, keeping the origin of each row.
    for (int i = 0; i < result.size(); ++i) {
        if (result.at(i).type == Layer::CAMERA) {
            result << result.takeAt(i);
            origin << origin.takeAt(i);
            break;
        }
    }

    // Parents still refer to the original indexes: point them at the new positions.
    QHash<int, int> newIndex;
    for (int r = 0; r < result.size(); ++r) {
        if (origin.at(r) >= 0) {
            newIndex.insert(origin.at(r), r);
        }
    }
    for (TemplateLayer& layer : result) {
        layer.parent = newIndex.value(layer.parent, -1);
    }
    return result;
}
}

CreateNewDocumentDialog::CreateNewDocumentDialog(QWidget* parent) :
    QDialog(parent),
    ui(new Ui::CreateNewDocumentDialog)
{
    ui->setupUi(this);

    makeDialogStayOnTop(*this);

    initUnits();
    initLayers();

    connect(ui->backgroundColorButton, &QPushButton::clicked, this, &CreateNewDocumentDialog::chooseBackgroundColor);
    connect(ui->widthUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CreateNewDocumentDialog::widthUnitChanged);
    connect(ui->heightUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CreateNewDocumentDialog::heightUnitChanged);
    connect(ui->removeLayerButton, &QToolButton::clicked, this, &CreateNewDocumentDialog::removeSelectedLayers);
    connect(ui->layerList, &QListWidget::itemSelectionChanged, this, &CreateNewDocumentDialog::updateLayerButtons);
    connect(ui->saveTemplateButton, &QPushButton::clicked, this, &CreateNewDocumentDialog::saveTemplate);
    connect(ui->templateListButton, &QPushButton::clicked, this, &CreateNewDocumentDialog::openTemplateList);

    updateColorButton();
}

CreateNewDocumentDialog::~CreateNewDocumentDialog()
{
    delete ui;
}

void CreateNewDocumentDialog::initUnits()
{
    mUnits = {
        { tr("Pixels (px)"), 1.0, 0, 1.0 },
        { tr("Inches (in)"), 96.0, 2, 0.1 },
        { tr("Centimeters (cm)"), 96.0 / 2.54, 2, 0.1 },
        { tr("Millimeters (mm)"), 96.0 / 25.4, 2, 0.5 }
    };

    for (int i = 0; i < mUnits.size(); ++i)
    {
        ui->widthUnitCombo->addItem(mUnits.at(i).label, mUnits.at(i).pixelsPerUnit);
        ui->heightUnitCombo->addItem(mUnits.at(i).label, mUnits.at(i).pixelsPerUnit);
    }

    applyUnitFormat(ui->widthSpin, 0);
    applyUnitFormat(ui->heightSpin, 0);
}

void CreateNewDocumentDialog::initLayers()
{
    // The "+" button opens a menu with the layer types. There is no camera entry: every project has one.
    QMenu* addMenu = new QMenu(this);
    addMenu->addAction(layerTypeIcon(Layer::BITMAP), tr("New Bitmap Layer"), this, [this] { addLayer(Layer::BITMAP); });
    addMenu->addAction(layerTypeIcon(Layer::VECTOR), tr("New Vector Layer"), this, [this] { addLayer(Layer::VECTOR); });
    addMenu->addAction(layerTypeIcon(Layer::GROUP), tr("New Group"), this, [this] { addLayer(Layer::GROUP); });
    addMenu->addAction(layerTypeIcon(Layer::SOUND), tr("New Sound Layer"), this, [this] { addLayer(Layer::SOUND); });
    ui->addLayerButton->setMenu(addMenu);

    ui->layerList->setItemDelegate(new GroupIndentDelegate(ui->layerList));
    ui->layerList->onDrop = [this](const QList<int>& sourceIds, int targetId, bool intoGroup, bool above) {
        moveLayers(sourceIds, targetId, intoGroup, above);
    };
    ui->layerList->isGroupId = [this](int id) { return isGroupId(id); };
    // The camera is fixed at the bottom: nothing can be dropped below it.
    ui->layerList->canDrop = [this](int targetId, bool intoGroup, bool above) {
        const QList<LayerRow> rows = readRows(ui->layerList);
        const int index = indexOfId(rows, targetId);
        if (index < 0) {
            return false;
        }
        return !(rows.at(index).type == Layer::CAMERA && !above && !intoGroup);
    };
    // Double-click renames the layer.
    connect(ui->layerList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Rename Layer"), tr("Layer name:"),
                                                   QLineEdit::Normal, item->text(), &ok).trimmed();
        if (ok && !name.isEmpty()) {
            item->setText(name);
        }
    });

    // A new document starts with one bitmap layer above the camera.
    addLayer(Layer::CAMERA);
    addLayer(Layer::BITMAP);
    ui->layerList->setCurrentRow(0);
}

void CreateNewDocumentDialog::applyUnitFormat(QDoubleSpinBox* spin, int unitIndex)
{
    if (unitIndex < 0 || unitIndex >= mUnits.size())
    {
        return;
    }

    const UnitInfo& unit = mUnits.at(unitIndex);
    QSignalBlocker blocker(spin);
    spin->setDecimals(unit.decimals);
    spin->setSingleStep(unit.step);
}

void CreateNewDocumentDialog::widthUnitChanged(int index)
{
    if (index < 0 || index >= mUnits.size() || mWidthUnit < 0 || mWidthUnit >= mUnits.size())
    {
        return;
    }

    const double pixels = ui->widthSpin->value() * mUnits.at(mWidthUnit).pixelsPerUnit;
    mWidthUnit = index;
    applyUnitFormat(ui->widthSpin, index);
    QSignalBlocker blocker(ui->widthSpin);
    ui->widthSpin->setValue(pixels / mUnits.at(index).pixelsPerUnit);
}

void CreateNewDocumentDialog::heightUnitChanged(int index)
{
    if (index < 0 || index >= mUnits.size() || mHeightUnit < 0 || mHeightUnit >= mUnits.size())
    {
        return;
    }

    const double pixels = ui->heightSpin->value() * mUnits.at(mHeightUnit).pixelsPerUnit;
    mHeightUnit = index;
    applyUnitFormat(ui->heightSpin, index);
    QSignalBlocker blocker(ui->heightSpin);
    ui->heightSpin->setValue(pixels / mUnits.at(index).pixelsPerUnit);
}

void CreateNewDocumentDialog::chooseBackgroundColor()
{
    QColor color = QColorDialog::getColor(mBackgroundColor, this,
                                          tr("Select Background Color"),
                                          QColorDialog::ShowAlphaChannel);
    if (!color.isValid())
    {
        return;
    }

    mBackgroundColor = color;
    updateColorButton();
}

void CreateNewDocumentDialog::updateColorButton()
{
    const QString rgba = QString("rgba(%1, %2, %3, %4)")
            .arg(mBackgroundColor.red())
            .arg(mBackgroundColor.green())
            .arg(mBackgroundColor.blue())
            .arg(mBackgroundColor.alpha());
    const QString text = mBackgroundColor.alpha() == 255
            ? mBackgroundColor.name(QColor::HexRgb).toUpper()
            : mBackgroundColor.name(QColor::HexArgb).toUpper();

    ui->backgroundColorButton->setText(text);
    ui->backgroundColorButton->setStyleSheet(
                QString("QPushButton { background-color: %1; color: %2; border: 1px solid palette(mid); padding: 4px; }")
                .arg(rgba, colorContrastText(mBackgroundColor)));
}

int CreateNewDocumentDialog::imageWidth() const
{
    const double pixels = ui->widthSpin->value() * mUnits.at(ui->widthUnitCombo->currentIndex()).pixelsPerUnit;
    return qBound(1, qRound(pixels), MAX_PIXEL_SIZE);
}

int CreateNewDocumentDialog::imageHeight() const
{
    const double pixels = ui->heightSpin->value() * mUnits.at(ui->heightUnitCombo->currentIndex()).pixelsPerUnit;
    return qBound(1, qRound(pixels), MAX_PIXEL_SIZE);
}

QColor CreateNewDocumentDialog::backgroundColor() const
{
    return mBackgroundColor;
}

QList<TemplateLayer> CreateNewDocumentDialog::layers() const
{
    const QList<LayerRow> rows = readRows(ui->layerList);
    QList<TemplateLayer> result;
    for (const LayerRow& row : rows)
    {
        TemplateLayer layer;
        layer.type = row.type;
        layer.name = row.name;
        layer.parent = row.parent == 0 ? -1 : indexOfId(rows, row.parent);
        result << layer;
    }
    return result;
}

bool CreateNewDocumentDialog::isGroupId(int id) const
{
    const QList<LayerRow> rows = readRows(ui->layerList);
    const int index = indexOfId(rows, id);
    return index >= 0 && rows.at(index).type == Layer::GROUP;
}

bool CreateNewDocumentDialog::hasCameraLayer() const
{
    for (int row = 0; row < ui->layerList->count(); ++row)
    {
        if (ui->layerList->item(row)->data(kLayerTypeRole).toInt() == Layer::CAMERA)
        {
            return true;
        }
    }
    return false;
}

QString CreateNewDocumentDialog::defaultLayerName(int type) const
{
    int count = 1;
    for (int row = 0; row < ui->layerList->count(); ++row)
    {
        if (ui->layerList->item(row)->data(kLayerTypeRole).toInt() == type)
        {
            count++;
        }
    }

    switch (type)
    {
    case Layer::VECTOR: return tr("Vector Layer %1").arg(count);
    case Layer::GROUP:  return tr("Group %1").arg(count);
    case Layer::SOUND:  return tr("Sound Layer %1").arg(count);
    case Layer::CAMERA: return tr("Camera");
    default:            return tr("Bitmap Layer %1").arg(count);
    }
}

void CreateNewDocumentDialog::addLayer(int type)
{
    if (type == Layer::CAMERA && hasCameraLayer())
    {
        return; // only one camera per project
    }

    QList<LayerRow> rows = readRows(ui->layerList);

    // The new layer goes above the selected row and joins its group, if it has one.
    // Without a selection it goes above the camera.
    const int selected = ui->layerList->currentRow();
    int at = selected >= 0 ? selected : rows.size();
    int parent = selected >= 0 ? rows.at(selected).parent : 0;
    const int camIndex = [&rows] {
        for (int i = 0; i < rows.size(); ++i) {
            if (rows.at(i).type == Layer::CAMERA) {
                return i;
            }
        }
        return -1;
    }();
    if (camIndex >= 0 && at > camIndex) {
        at = camIndex;
        parent = 0;
    }
    if (type == Layer::GROUP) {
        parent = 0; // groups are never nested
    }

    LayerRow row;
    row.id = mNextLayerId++;
    row.parent = parent;
    row.type = type;
    row.name = defaultLayerName(type);

    QListWidgetItem* item = new QListWidgetItem(layerTypeIcon(type), row.name);
    item->setData(kLayerIdRole, row.id);
    item->setData(kParentIdRole, row.parent);
    item->setData(kLayerTypeRole, row.type);
    if (type == Layer::CAMERA) {
        item->setFlags(item->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
    }
    ui->layerList->insertItem(at, item);
    ui->layerList->setCurrentItem(item);
    updateLayerButtons();
}

void CreateNewDocumentDialog::removeSelectedLayers()
{
    QList<LayerRow> rows = readRows(ui->layerList);
    QList<int> removedIds;
    for (QListWidgetItem* item : ui->layerList->selectedItems())
    {
        // The camera is part of every project and cannot be removed.
        if (item->data(kLayerTypeRole).toInt() != Layer::CAMERA)
        {
            removedIds << item->data(kLayerIdRole).toInt();
        }
    }

    // Layers left inside a removed group go to the top level.
    QList<LayerRow> kept;
    for (LayerRow row : rows)
    {
        if (removedIds.contains(row.id))
        {
            continue;
        }
        if (removedIds.contains(row.parent))
        {
            row.parent = 0;
        }
        kept << row;
    }

    ui->layerList->clear();
    for (const LayerRow& row : kept)
    {
        QListWidgetItem* item = new QListWidgetItem(layerTypeIcon(row.type), row.name);
        item->setData(kLayerIdRole, row.id);
        item->setData(kParentIdRole, row.parent);
        item->setData(kLayerTypeRole, row.type);
        if (row.type == Layer::CAMERA) {
            item->setFlags(item->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
        }
        ui->layerList->addItem(item);
    }
    updateLayerButtons();
}

void CreateNewDocumentDialog::moveLayers(const QList<int>& sourceIds, int targetId, bool intoGroup, bool above)
{
    const QList<LayerRow> all = readRows(ui->layerList);

    // Collect the dragged blocks in list order. The camera never moves.
    QList<LayerRow> moving;
    QList<int> movingIds;
    for (int i = 0; i < all.size(); ++i)
    {
        const LayerRow& row = all.at(i);
        if (!sourceIds.contains(row.id) || row.type == Layer::CAMERA || movingIds.contains(row.id))
        {
            continue;
        }
        for (const LayerRow& part : blockOf(all, i))
        {
            movingIds << part.id;
            moving << part;
        }
    }
    if (moving.isEmpty() || movingIds.contains(targetId))
    {
        return;
    }

    // Layers that stay, in order. The target is one of them.
    QList<LayerRow> rest;
    for (const LayerRow& row : all)
    {
        if (!movingIds.contains(row.id))
        {
            rest << row;
        }
    }
    const int t = indexOfId(rest, targetId);
    if (t < 0)
    {
        return;
    }
    const LayerRow target = rest.at(t);

    bool blockHasGroup = false;
    for (const LayerRow& row : moving)
    {
        blockHasGroup = blockHasGroup || row.type == Layer::GROUP;
    }

    int newParent = 0;
    int at = 0;
    if (intoGroup && !blockHasGroup && target.type == Layer::GROUP)
    {
        // Last child of the target group.
        newParent = target.id;
        at = endOfGroupBlock(rest, t);
    }
    else if (target.type == Layer::GROUP && target.parent == 0)
    {
        // Beside a top-level group: above it, or after its children.
        newParent = 0;
        at = above ? t : endOfGroupBlock(rest, t);
    }
    else
    {
        // Beside a layer: the dragged layers take its place in its group, if any.
        newParent = target.parent;
        at = above ? t : t + 1;
    }

    if (blockHasGroup)
    {
        // A group is always at the top level, so it cannot land between the children of another group.
        newParent = 0;
        while (at < rest.size() && rest.at(at).parent != 0)
        {
            ++at;
        }
    }

    // The camera stays the bottom layer.
    for (int i = 0; i < rest.size(); ++i)
    {
        if (rest.at(i).type == Layer::CAMERA && at > i)
        {
            at = i;
            break;
        }
    }

    // Children of a dragged group keep their parent; every other dragged row takes the new one.
    QList<LayerRow> insert;
    for (LayerRow row : moving)
    {
        if (!movingIds.contains(row.parent))
        {
            row.parent = newParent;
        }
        insert << row;
    }

    QList<LayerRow> result = rest.mid(0, at);
    result << insert << rest.mid(at);

    ui->layerList->clear();
    QListWidgetItem* selectedItem = nullptr;
    for (const LayerRow& row : result)
    {
        QListWidgetItem* item = new QListWidgetItem(layerTypeIcon(row.type), row.name);
        item->setData(kLayerIdRole, row.id);
        item->setData(kParentIdRole, row.parent);
        item->setData(kLayerTypeRole, row.type);
        if (row.type == Layer::CAMERA) {
            item->setFlags(item->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
        }
        ui->layerList->addItem(item);
        if (movingIds.first() == row.id) {
            selectedItem = item;
        }
    }
    if (selectedItem != nullptr) {
        ui->layerList->setCurrentItem(selectedItem);
    }
    updateLayerButtons();
}

void CreateNewDocumentDialog::updateLayerButtons()
{
    const QList<QListWidgetItem*> selected = ui->layerList->selectedItems();
    bool removable = false;
    for (const QListWidgetItem* item : selected)
    {
        if (item->data(kLayerTypeRole).toInt() != Layer::CAMERA)
        {
            removable = true;
        }
    }
    ui->removeLayerButton->setEnabled(removable);
}

DocumentTemplate CreateNewDocumentDialog::currentTemplate(const QString& name) const
{
    DocumentTemplate t;
    t.name = name;
    t.width = imageWidth();
    t.height = imageHeight();
    t.background = mBackgroundColor;
    t.layers = layers();
    return t;
}

void CreateNewDocumentDialog::applyTemplate(const DocumentTemplate& applied)
{
    // Templates store pixels, so the size fields switch back to pixels.
    {
        QSignalBlocker blocker(ui->widthUnitCombo);
        ui->widthUnitCombo->setCurrentIndex(0);
    }
    {
        QSignalBlocker blocker(ui->heightUnitCombo);
        ui->heightUnitCombo->setCurrentIndex(0);
    }
    mWidthUnit = 0;
    mHeightUnit = 0;
    applyUnitFormat(ui->widthSpin, 0);
    applyUnitFormat(ui->heightSpin, 0);
    ui->widthSpin->setValue(applied.width);
    ui->heightSpin->setValue(applied.height);

    mBackgroundColor = applied.background;
    updateColorButton();

    const QList<TemplateLayer> layerList = withSingleCamera(applied.layers);
    QList<int> ids;
    for (int i = 0; i < layerList.size(); ++i)
    {
        ids << mNextLayerId++;
    }

    ui->layerList->clear();
    for (int i = 0; i < layerList.size(); ++i)
    {
        const TemplateLayer& layer = layerList.at(i);
        const int parentId = layer.parent >= 0 && layer.parent < ids.size() ? ids.at(layer.parent) : 0;
        QListWidgetItem* item = new QListWidgetItem(layerTypeIcon(layer.type), layer.name);
        item->setData(kLayerIdRole, ids.at(i));
        item->setData(kParentIdRole, parentId);
        item->setData(kLayerTypeRole, layer.type);
        if (layer.type == Layer::CAMERA) {
            item->setFlags(item->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
        }
        ui->layerList->addItem(item);
    }
    updateLayerButtons();
}

void CreateNewDocumentDialog::saveTemplate()
{
    TemplateNameDialog nameDialog(tr("Template %1").arg(DocumentTemplates::load().size() + 1), this);
    if (nameDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QString name = nameDialog.name();
    QList<DocumentTemplate> templates = DocumentTemplates::load();
    int existing = -1;
    for (int i = 0; i < templates.size(); ++i)
    {
        if (templates.at(i).name == name)
        {
            existing = i;
            break;
        }
    }

    if (existing >= 0)
    {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("Save Template"),
            tr("A template named \"%1\" already exists. Do you want to replace it?").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
        {
            return;
        }
        templates[existing] = currentTemplate(name);
    }
    else
    {
        templates << currentTemplate(name);
    }
    DocumentTemplates::save(templates);
}

void CreateNewDocumentDialog::openTemplateList()
{
    TemplateListDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const DocumentTemplate picked = dialog.selectedTemplate();
    if (!picked.name.isEmpty())
    {
        applyTemplate(picked);
    }
}
