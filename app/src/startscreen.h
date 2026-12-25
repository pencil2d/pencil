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
#ifndef STARTSCREEN_H
#define STARTSCREEN_H

#include <QWidget>
#include <QStringList>

class QListWidget;
class QPushButton;
class QLabel;
class Object;

/**
 * Start page shown inside the main window when no document is open.
 * Lists recent projects (with thumbnails) and project templates.
 */
class StartScreen : public QWidget
{
    Q_OBJECT

public:
    explicit StartScreen(QWidget* parent = nullptr);

    /// Rebuild the recent-projects grid and the templates list.
    void refresh(const QStringList& recentFiles);

    /// Thumbnail location for a project file (may not exist yet).
    static QString thumbnailPathFor(const QString& projectPath);

    /// Render the first frame of the object and store it as the project thumbnail.
    static void saveThumbnail(const Object* object, const QString& projectPath);

signals:
    void newProjectRequested();
    void openProjectRequested();
    void templateRequested(const QString& name);
    void recentProjectRequested(const QString& path);
    void clearRecentRequested();

private:
    void populateTemplates();
    void renameSelectedTemplate();
    void deleteSelectedTemplate();
    void updateTemplateButtons();
    QString selectedTemplateName() const;

    QPushButton* mRenameButton = nullptr;
    QPushButton* mDeleteButton = nullptr;
    void populateRecents(const QStringList& recentFiles);

    QListWidget* mPresetList = nullptr;
    QListWidget* mRecentList = nullptr;
    QLabel* mEmptyLabel = nullptr;
};

#endif // STARTSCREEN_H
