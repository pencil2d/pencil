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

#include "templatelistdialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "templatenamedialog.h"

TemplateListDialog::TemplateListDialog(QWidget* parent) :
    QDialog(parent),
    mTemplates(DocumentTemplates::load())
{
    setWindowTitle(tr("Templates"));
    setMinimumWidth(360);

    mList = new QListWidget(this);

    QPushButton* renameButton = new QPushButton(tr("Rename"), this);
    QPushButton* deleteButton = new QPushButton(tr("Delete"), this);
    QVBoxLayout* sideLayout = new QVBoxLayout;
    sideLayout->addWidget(renameButton);
    sideLayout->addWidget(deleteButton);
    sideLayout->addStretch();

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    QPushButton* okButton = buttons->button(QDialogButtonBox::Ok);

    mEmptyLabel = new QLabel(tr("No templates saved yet."), this);
    mEmptyLabel->setAlignment(Qt::AlignCenter);

    QHBoxLayout* middle = new QHBoxLayout;
    middle->addWidget(mList, 1);
    middle->addLayout(sideLayout);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addLayout(middle);
    layout->addWidget(mEmptyLabel);
    layout->addWidget(buttons);

    mRenameButton = renameButton;
    mDeleteButton = deleteButton;
    mOkButton = okButton;
    connect(mList, &QListWidget::currentRowChanged, this, [this] { updateButtons(); });

    connect(renameButton, &QPushButton::clicked, this, &TemplateListDialog::renameSelected);
    connect(deleteButton, &QPushButton::clicked, this, &TemplateListDialog::deleteSelected);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (selectedRow() >= 0) {
            accept();
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(mList, &QListWidget::itemDoubleClicked, this, [this] {
        if (selectedRow() >= 0) {
            accept();
        }
    });

    refresh();
}

void TemplateListDialog::updateButtons()
{
    // Rename, Delete and OK only make sense with a template selected.
    const bool hasSelection = selectedRow() >= 0;
    mRenameButton->setEnabled(hasSelection);
    mDeleteButton->setEnabled(hasSelection);
    mOkButton->setEnabled(hasSelection);
    mEmptyLabel->setVisible(mList->count() == 0);
}

DocumentTemplate TemplateListDialog::selectedTemplate() const
{
    const int row = selectedRow();
    return row >= 0 ? mTemplates.at(row) : DocumentTemplate();
}

int TemplateListDialog::selectedRow() const
{
    return mList->currentRow();
}

void TemplateListDialog::refresh()
{
    mList->clear();
    for (const DocumentTemplate& t : mTemplates) {
        mList->addItem(t.name);
    }
    updateButtons();
}

void TemplateListDialog::renameSelected()
{
    const int row = selectedRow();
    if (row < 0) {
        return;
    }

    TemplateNameDialog dialog(mTemplates.at(row).name, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString oldName = mTemplates.at(row).name;
    const QString newName = dialog.name();
    if (newName == oldName) {
        return;
    }
    if (!DocumentTemplates::rename(oldName, newName)) {
        QMessageBox::warning(this, tr("Templates"), tr("A template with this name already exists."));
        return;
    }

    reload();
    mList->setCurrentRow(indexOf(newName));
}

void TemplateListDialog::deleteSelected()
{
    const int row = selectedRow();
    if (row < 0) {
        return;
    }

    const QString name = mTemplates.at(row).name;
    if (QMessageBox::question(this, tr("Templates"),
                              tr("Delete the template \"%1\"?").arg(name)) != QMessageBox::Yes) {
        return;
    }

    DocumentTemplates::remove(name);
    reload();
}

void TemplateListDialog::reload()
{
    mTemplates = DocumentTemplates::load();
    refresh();
}

int TemplateListDialog::indexOf(const QString& name) const
{
    for (int i = 0; i < mTemplates.size(); ++i) {
        if (mTemplates.at(i).name == name) {
            return i;
        }
    }
    return -1;
}
