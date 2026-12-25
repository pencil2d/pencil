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

#ifndef CREATENEWDOCUMENTDIALOG_H
#define CREATENEWDOCUMENTDIALOG_H

#include <QColor>
#include <QDialog>
#include <QList>
#include <QVector>

#include "documenttemplates.h"

namespace Ui
{
class CreateNewDocumentDialog;
}

class CreateNewDocumentDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CreateNewDocumentDialog(QWidget* parent = nullptr);
    ~CreateNewDocumentDialog() override;

    int imageWidth() const;
    int imageHeight() const;
    /// The background is always the canvas color.
    QColor backgroundColor() const;
    /// Layers from the top of the list to the bottom. Always contains one camera.
    QList<TemplateLayer> layers() const;

private slots:
    void chooseBackgroundColor();
    void updateColorButton();
    void widthUnitChanged(int index);
    void heightUnitChanged(int index);
    void addLayer(int type);
    void removeSelectedLayers();
    void saveTemplate();
    void openTemplateList();

private:
    struct UnitInfo
    {
        QString label;
        double pixelsPerUnit;
        int decimals;
        double step;
    };

    void initUnits();
    void initLayers();
    void applyUnitFormat(class QDoubleSpinBox* spin, int unitIndex);
    void applyTemplate(const DocumentTemplate& applied);
    DocumentTemplate currentTemplate(const QString& name) const;
    QString defaultLayerName(int type) const;
    bool hasCameraLayer() const;
    void updateLayerButtons();
    void moveLayers(const QList<int>& sourceIds, int targetId, bool intoGroup, bool above);
    bool isGroupId(int id) const;

    Ui::CreateNewDocumentDialog* ui;
    QColor mBackgroundColor = QColor(Qt::white);
    QVector<UnitInfo> mUnits;
    int mWidthUnit = 0;
    int mHeightUnit = 0;
    int mNextLayerId = 1;
};

#endif // CREATENEWDOCUMENTDIALOG_H
