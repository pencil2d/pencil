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

#ifndef TEMPLATELISTDIALOG_H
#define TEMPLATELISTDIALOG_H

#include <QDialog>

#include "documenttemplates.h"

class QLabel;
class QListWidget;
class QPushButton;

/// Lists the saved templates. Rename and Delete change the saved list at once.
/// OK picks the selected template, to be applied to the new-document form.
class TemplateListDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TemplateListDialog(QWidget* parent = nullptr);

    /// The template picked with OK. Its name is empty when nothing was picked.
    DocumentTemplate selectedTemplate() const;

private slots:
    void renameSelected();
    void deleteSelected();

private:
    void refresh();
    void reload();
    void updateButtons();
    int indexOf(const QString& name) const;
    int selectedRow() const;

    QList<DocumentTemplate> mTemplates;
    QListWidget* mList = nullptr;
    QPushButton* mRenameButton = nullptr;
    QPushButton* mDeleteButton = nullptr;
    QPushButton* mOkButton = nullptr;
    QLabel* mEmptyLabel = nullptr;
};

#endif // TEMPLATELISTDIALOG_H
