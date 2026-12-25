/*

Vibe2D - Traditional Animation Software

Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#ifndef OPACITYBOX_H
#define OPACITYBOX_H

#include <QContextMenuEvent>
#include <QInputDialog>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSpinBox>

// Opacity bar shared by the layer and onion skin panels. The text is only drawn:
// it never takes clicks or keyboard focus. Left button drags the value like a slider;
// right button opens a dialog to type a number manually.
class OpacityBox : public QSpinBox
{
public:
    explicit OpacityBox(const QString& prefix, QWidget* parent = nullptr) : QSpinBox(parent)
    {
        setRange(0, 100);
        setPrefix(prefix);
        setSuffix(QStringLiteral("%"));
        setAlignment(Qt::AlignCenter);
        setButtonSymbols(QAbstractSpinBox::NoButtons);
        setReadOnly(true);
        setFocusPolicy(Qt::NoFocus);
        lineEdit()->setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::RightButton)
        {
            bool ok = false;
            const int typed = QInputDialog::getInt(this, QObject::tr("Opacity"),
                                                   QObject::tr("Opacity (%):"),
                                                   value(), 0, 100, 1, &ok);
            if (ok) setValue(typed);
            event->accept();
            return;
        }
        if (event->button() == Qt::LeftButton)
        {
            setValueFromX(event->pos().x());
            mDragging = true;
            event->accept();
            return;
        }
        QSpinBox::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (mDragging)
        {
            setValueFromX(event->pos().x());
            event->accept();
            return;
        }
        QSpinBox::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (mDragging && event->button() == Qt::LeftButton)
        {
            mDragging = false;
            event->accept();
            return;
        }
        QSpinBox::mouseReleaseEvent(event);
    }

    // Suppress the default text context menu (copy/paste); right click is handled above.
    void contextMenuEvent(QContextMenuEvent* event) override
    {
        event->accept();
    }

private:
    void setValueFromX(int x)
    {
        const int usable = qMax(1, width() - 1);
        setValue(qBound(0, qRound(static_cast<qreal>(x) * 100.0 / usable), 100));
    }

    bool mDragging = false;
};

#endif // OPACITYBOX_H
