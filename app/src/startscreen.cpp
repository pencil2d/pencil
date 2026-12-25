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
#include "startscreen.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QVBoxLayout>
#include <QFrame>
#include <QFont>
#include <QPixmap>
#include <QTransform>

#include "documenttemplates.h"
#include "templatenamedialog.h"
#include "object.h"
#include "layer.h"
#include "layercamera.h"

namespace {
    const int THUMB_MAX = 256;
    const QSize THUMB_ICON(160, 160);
    const QSize GRID_CELL(184, 212);
}

StartScreen::StartScreen(QWidget* parent) :
    QWidget(parent)
{
    QHBoxLayout* root = new QHBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(24);

    // ---- Left column: actions and templates ----
    QFrame* left = new QFrame(this);
    left->setFixedWidth(230);
    QVBoxLayout* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);

    QLabel* title = new QLabel(tr("Start"), left);
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
    title->setFont(titleFont);
    leftLayout->addWidget(title);

    QPushButton* newBtn = new QPushButton(tr("New Project") + "  (Ctrl+N)", left);
    newBtn->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
    QPushButton* openBtn = new QPushButton(tr("Open Project") + "  (Ctrl+O)", left);
    openBtn->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    leftLayout->addWidget(newBtn);
    leftLayout->addWidget(openBtn);
    leftLayout->addSpacing(16);

    leftLayout->addWidget(new QLabel(tr("Templates"), left));
    mPresetList = new QListWidget(left);
    leftLayout->addWidget(mPresetList, 1);

    mRenameButton = new QPushButton(tr("Rename"), left);
    mDeleteButton = new QPushButton(tr("Delete"), left);
    QHBoxLayout* templateButtons = new QHBoxLayout();
    templateButtons->addWidget(mRenameButton);
    templateButtons->addWidget(mDeleteButton);
    leftLayout->addLayout(templateButtons);
    connect(mRenameButton, &QPushButton::clicked, this, &StartScreen::renameSelectedTemplate);
    connect(mDeleteButton, &QPushButton::clicked, this, &StartScreen::deleteSelectedTemplate);
    connect(mPresetList, &QListWidget::currentItemChanged, this, [this] { updateTemplateButtons(); });
    updateTemplateButtons();

    root->addWidget(left);

    // ---- Right column: recent projects ----
    QVBoxLayout* rightLayout = new QVBoxLayout();
    rightLayout->setContentsMargins(0, 0, 0, 0);

    QHBoxLayout* header = new QHBoxLayout();
    QLabel* recentTitle = new QLabel(tr("Recent Projects"), this);
    QFont headFont = recentTitle->font();
    headFont.setPointSizeF(headFont.pointSizeF() * 1.3);
    recentTitle->setFont(headFont);
    QPushButton* clearBtn = new QPushButton(tr("Clear"), this);
    clearBtn->setFlat(true);
    header->addWidget(recentTitle);
    header->addStretch();
    header->addWidget(clearBtn);
    rightLayout->addLayout(header);

    mRecentList = new QListWidget(this);
    mRecentList->setViewMode(QListView::IconMode);
    mRecentList->setIconSize(THUMB_ICON);
    mRecentList->setGridSize(GRID_CELL);
    mRecentList->setResizeMode(QListView::Adjust);
    mRecentList->setMovement(QListView::Static);
    mRecentList->setWordWrap(true);
    mRecentList->setSpacing(8);
    mRecentList->setUniformItemSizes(true);
    rightLayout->addWidget(mRecentList, 1);

    mEmptyLabel = new QLabel(tr("No recent projects yet. Save a project to see it here."), this);
    mEmptyLabel->setAlignment(Qt::AlignCenter);
    rightLayout->addWidget(mEmptyLabel);

    root->addLayout(rightLayout, 1);

    connect(newBtn, &QPushButton::clicked, this, &StartScreen::newProjectRequested);
    connect(openBtn, &QPushButton::clicked, this, &StartScreen::openProjectRequested);
    connect(clearBtn, &QPushButton::clicked, this, &StartScreen::clearRecentRequested);
    connect(mPresetList, &QListWidget::itemActivated, this, [this](QListWidgetItem* item)
    {
        emit templateRequested(item->data(Qt::UserRole).toString());
    });
    connect(mRecentList, &QListWidget::itemActivated, this, [this](QListWidgetItem* item)
    {
        emit recentProjectRequested(item->data(Qt::UserRole).toString());
    });
}

void StartScreen::refresh(const QStringList& recentFiles)
{
    populateTemplates();
    populateRecents(recentFiles);
}

void StartScreen::populateTemplates()
{
    mPresetList->clear();

    // Same list as the Template List dialog of the new-document dialog.
    for (const DocumentTemplate& t : DocumentTemplates::load())
    {
        QListWidgetItem* item = new QListWidgetItem(t.name, mPresetList);
        item->setData(Qt::UserRole, t.name);
    }
    updateTemplateButtons();
}

QString StartScreen::selectedTemplateName() const
{
    const QListWidgetItem* item = mPresetList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void StartScreen::updateTemplateButtons()
{
    // The "Default" entry has an empty name and cannot be renamed or deleted.
    const bool enabled = !selectedTemplateName().isEmpty();
    mRenameButton->setEnabled(enabled);
    mDeleteButton->setEnabled(enabled);
}

void StartScreen::renameSelectedTemplate()
{
    const QString oldName = selectedTemplateName();
    if (oldName.isEmpty())
    {
        return;
    }

    TemplateNameDialog dialog(oldName, this);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QString newName = dialog.name();
    if (newName == oldName)
    {
        return;
    }
    if (!DocumentTemplates::rename(oldName, newName))
    {
        QMessageBox::warning(this, tr("Templates"), tr("A template with this name already exists."));
        return;
    }
    populateTemplates();

    const QList<QListWidgetItem*> found = mPresetList->findItems(newName, Qt::MatchExactly);
    if (!found.isEmpty())
    {
        mPresetList->setCurrentItem(found.first());
    }
}

void StartScreen::deleteSelectedTemplate()
{
    const QString name = selectedTemplateName();
    if (name.isEmpty())
    {
        return;
    }

    if (QMessageBox::question(this, tr("Templates"),
                              tr("Delete the template \"%1\"?").arg(name)) != QMessageBox::Yes)
    {
        return;
    }

    DocumentTemplates::remove(name);
    populateTemplates();
}

void StartScreen::populateRecents(const QStringList& recentFiles)
{
    mRecentList->clear();

    const QIcon placeholder = style()->standardIcon(QStyle::SP_FileIcon);
    int count = 0;
    for (const QString& path : recentFiles)
    {
        if (!QFileInfo::exists(path))
        {
            continue;
        }

        QIcon icon = placeholder;
        const QString thumb = thumbnailPathFor(path);
        if (QFileInfo::exists(thumb))
        {
            QPixmap pix(thumb);
            if (!pix.isNull())
            {
                icon = QIcon(pix);
            }
        }

        QListWidgetItem* item = new QListWidgetItem(icon, QFileInfo(path).fileName(), mRecentList);
        item->setToolTip(path);
        item->setData(Qt::UserRole, path);
        ++count;
    }

    mEmptyLabel->setVisible(count == 0);
    mRecentList->setVisible(count > 0);
}

QString StartScreen::thumbnailPathFor(const QString& projectPath)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbnails";
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(projectPath.toUtf8(), QCryptographicHash::Sha1).toHex());
    return QDir(dir).filePath(hash + ".png");
}

void StartScreen::saveThumbnail(const Object* object, const QString& projectPath)
{
    if (object == nullptr)
    {
        return;
    }

    LayerCamera* camera = nullptr;
    for (int i = 0; i < object->getLayerCount(); ++i)
    {
        Layer* layer = object->getLayer(i);
        if (layer != nullptr && layer->type() == Layer::CAMERA)
        {
            camera = static_cast<LayerCamera*>(layer);
            break;
        }
    }
    if (camera == nullptr)
    {
        return;
    }

    const QSize camSize = camera->getViewSize();
    if (camSize.isEmpty())
    {
        return;
    }

    QSize thumbSize = camSize;
    thumbSize.scale(THUMB_MAX, THUMB_MAX, Qt::KeepAspectRatio);

    QImage image(thumbSize, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);

    QTransform centralize;
    centralize.translate(camSize.width() / 2.0, camSize.height() / 2.0);

    QPainter painter(&image);
    painter.setWorldTransform(camera->getViewAtFrame(1) * centralize);
    painter.setWindow(QRect(0, 0, camSize.width(), camSize.height()));
    object->paintImage(painter, 1, false, true);
    painter.end();

    const QString dir = QFileInfo(thumbnailPathFor(projectPath)).absolutePath();
    QDir().mkpath(dir);
    image.save(thumbnailPathFor(projectPath), "PNG");
}
