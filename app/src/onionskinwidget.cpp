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

#include "onionskinwidget.h"
#include "ui_onionskin.h"

#include <functional>

#include <QCheckBox>
#include <QColorDialog>
#include <QMouseEvent>
#include <QPainter>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>

#include "opacitybox.h"
#include "preferencemanager.h"
#include "editor.h"
#include "util.h"

namespace
{
const int kFrameRange = 10; // frames shown on each side of the current one
const int kNumberRowH = 18; // height of the row with the frame numbers
const int kAreaTop = kNumberRowH + 2;
const int kDefaultOpacity = 50;

// Index in the 20 value lists: 0..9 are the previous frames (nearest first), 10..19 the next frames
int indexOfFrame(int i)
{
    return i < 0 ? -i - 1 : i + kFrameRange - 1;
}

QList<int> parseValues(const QString& text, int fallback)
{
    const QStringList parts = text.split(',');
    QList<int> values;
    for (int i = 0; i < 20; ++i)
    {
        bool ok = false;
        int v = (i < parts.size()) ? parts[i].trimmed().toInt(&ok) : fallback;
        if (!ok) v = fallback;
        values << qBound(0, v, 100);
    }
    return values;
}

QString joinValues(const QList<int>& values)
{
    QStringList parts;
    for (int v : values) parts << QString::number(v);
    return parts.join(QLatin1Char(','));
}
}

// Strip of frame numbers -10..10, one vertical bar per frame.
// The bar height is the opacity of that frame. The number switches the frame on or off,
// which does not change its opacity. The 0 switches all onion skins on or off.
class OnionFrameStrip : public QWidget
{
public:
    // Called with the 20 opacities and the 20 on/off values after every change
    std::function<void(const QList<int>& opacity, const QList<int>& enabled)> onChanged;
    // Called when the 0 is clicked
    std::function<void()> onEnabledToggled;
    // Called when the bar of the current frame (0) is dragged: the global opacity in percent
    std::function<void(int)> onGlobalChanged;

    explicit OnionFrameStrip(QWidget* parent) : QWidget(parent)
    {
        setMinimumHeight(74);
        setToolTip(tr("Click a number to show or hide that frame, 0 switches all onion skins on or off. Drag a bar to set its opacity."));
        mOpacity.fill(0, 20);
        mOnOff.fill(1, 20);
    }

    void setState(const QList<int>& opacity, const QList<int>& enabled, bool globalOn, int globalOpacity)
    {
        mOpacity = opacity;
        mOnOff = enabled;
        mGlobalOn = globalOn;
        mGlobalOpacity = globalOpacity;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#1e2227"));

        const int cols = 2 * kFrameRange + 1;
        const qreal colW = width() / static_cast<qreal>(cols);
        const qreal areaH = height() - kAreaTop - 3;

        for (int i = -kFrameRange; i <= kFrameRange; ++i)
        {
            const qreal cx = (i + kFrameRange + 0.5) * colW;
            const bool frameOn = (i == 0) ? mGlobalOn : (mGlobalOn && enabledOf(i));
            const int value = (i == 0) ? mGlobalOpacity : opacityOf(i);
            const qreal fraction = qMax(0.06, value / 100.0);

            const qreal barW = (i == 0) ? colW * 1.6 : colW * 0.6;
            const QRectF bar(cx - barW / 2, kAreaTop + areaH * (1.0 - fraction), barW, areaH * fraction);
            p.setPen(Qt::NoPen);
            p.setBrush(frameOn ? QColor("#9aa3ad") : QColor("#3a4048"));
            p.drawRoundedRect(bar, 1.5, 1.5);

            const QRectF numRect(cx - colW / 2, 1, colW, kNumberRowH);
            const bool highlight = (qAbs(i) == 1) && frameOn;
            if (highlight)
            {
                p.setBrush(QColor("#4f6f93"));
                p.setPen(Qt::NoPen);
                p.drawRoundedRect(numRect.adjusted(1, 1, -1, -1), 3, 3);
            }
            p.setPen(highlight ? QColor(Qt::white) : palette().color(QPalette::WindowText));
            p.setBrush(Qt::NoBrush);
            p.drawText(numRect, Qt::AlignCenter, QString::number(i));
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) return;

        const int i = frameAt(event->pos().x());
        if (qAbs(i) > kFrameRange) return;

        if (i == 0)
        {
            if (event->pos().y() < kAreaTop)
            {
                // The 0 switches all onion skins on or off
                if (onEnabledToggled) onEnabledToggled();
            }
            else
            {
                // The bar of the 0 sets the global opacity of all onion skins
                mGlobalDragging = true;
                setGlobalFrom(event->pos().y());
            }
            event->accept();
            return;
        }

        if (event->pos().y() < kAreaTop)
        {
            // Dragging over the numbers applies the mode of the first one pressed:
            // a hidden number turns the dragged ones on, a shown number turns them off.
            mNumberDragging = true;
            mNumberTurnOn = !enabledOf(i);
            applyNumberMode(i);
        }
        else
        {
            // Dragging a bar only changes its opacity
            mDragFrame = i;
            setOpacityOf(i, valueFromY(event->pos().y()));
            notify();
        }
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (mNumberDragging)
        {
            const int i = frameAt(event->pos().x());
            if (event->pos().y() < kAreaTop && i != 0 && qAbs(i) <= kFrameRange)
            {
                applyNumberMode(i);
            }
            event->accept();
            return;
        }
        if (mGlobalDragging)
        {
            setGlobalFrom(event->pos().y());
            event->accept();
            return;
        }
        if (mDragFrame == 0) return;
        setOpacityOf(mDragFrame, valueFromY(event->pos().y()));
        notify();
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton)
        {
            mDragFrame = 0;
            mNumberDragging = false;
            mGlobalDragging = false;
        }
    }

private:
    void setGlobalFrom(int y)
    {
        mGlobalOpacity = valueFromY(y);
        update();
        if (onGlobalChanged) onGlobalChanged(mGlobalOpacity);
    }

    // Switches the frame to the drag mode, the opacity stays as it is
    void applyNumberMode(int i)
    {
        if (enabledOf(i) == mNumberTurnOn) return;
        mOnOff[indexOfFrame(i)] = mNumberTurnOn ? 1 : 0;
        notify();
    }

    int frameAt(int x) const
    {
        const int cols = 2 * kFrameRange + 1;
        const int col = static_cast<int>(x / (width() / static_cast<qreal>(cols)));
        return col - kFrameRange;
    }

    int valueFromY(int y) const
    {
        const qreal areaH = qMax(1, height() - kAreaTop - 3);
        const qreal pct = (kAreaTop + areaH - y) / areaH * 100.0;
        return qBound(0, qRound(pct), 100);
    }

    int opacityOf(int i) const
    {
        return mOpacity.value(indexOfFrame(i), 0);
    }

    bool enabledOf(int i) const
    {
        return mOnOff.value(indexOfFrame(i), 1) != 0;
    }

    void setOpacityOf(int i, int value)
    {
        mOpacity[indexOfFrame(i)] = qBound(0, value, 100);
        update();
    }

    void notify()
    {
        update();
        if (onChanged) onChanged(mOpacity, mOnOff);
    }

    QList<int> mOpacity;
    QList<int> mOnOff;
    bool mGlobalOn = true;
    int mGlobalOpacity = 100;
    bool mGlobalDragging = false;
    int mDragFrame = 0;
    bool mNumberDragging = false;
    bool mNumberTurnOn = false;
};

OnionSkinWidget::OnionSkinWidget(QWidget *parent) :
    BaseDockWidget(parent),
    ui(new Ui::OnionSkin)
{
    ui->setupUi(this);

    clearFocusOnFinished(ui->onionTintBox);
}

OnionSkinWidget::~OnionSkinWidget()
{
    delete ui;
}

void OnionSkinWidget::initUI()
{
    mStrip = new OnionFrameStrip(ui->stripHolder);
    // The strip goes above the reset button
    ui->stripLayout->insertWidget(0, mStrip);

    // Every start uses the gaussian distribution, ignoring the saved bars
    applyGaussianOpacities();

    // Replace the Tint spinbox with the opacity bar (drag to set, right-click to type).
    QSpinBox* oldTint = ui->onionTintBox;
    OpacityBox* tint = new OpacityBox(tr("Tint: "), ui->dockWidgetContents);
    tint->setMinimumHeight(24);
    tint->setToolTip(tr("Tint of the onion skins: 100% is the selected color, 0% is black. Right-click to type a value."));
    ui->tintRow->replaceWidget(oldTint, tint);
    delete oldTint;
    ui->onionTintBox = tint;

    mSaveTimer = new QTimer(this);
    mSaveTimer->setSingleShot(true);
    mSaveTimer->setInterval(50);
    connect(mSaveTimer, &QTimer::timeout, this, &OnionSkinWidget::flushPendingSettings);

    updateUI();
    makeConnections();

#ifdef __APPLE__

    ui->scrollAreaWidgetContents->layout()->setSpacing(8);

    // Mac only style. ToolButtons are naturally borderless on Win/Linux.
    QString stylesheet =
        "QToolButton { border: 0px; } "
        "QToolButton:pressed{ border: 1px solid #FFADAD; border-radius: 2px; background-color: #D5D5D5; }"
        "QToolButton:checked{ border: 1px solid #ADADAD; border-radius: 2px; background-color: #D5D5D5; }";
    setStyleSheet(this->styleSheet().append(stylesheet));
#endif
}

void OnionSkinWidget::makeConnections()
{
    connect(ui->onionTintBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &OnionSkinWidget::onionTintChange);
    connect(ui->onionRedButton, &QToolButton::clicked, this, &OnionSkinWidget::choosePrevColor);
    connect(ui->onionBlueButton, &QToolButton::clicked, this, &OnionSkinWidget::chooseNextColor);
    connect(ui->advancedToggle, &QToolButton::toggled, ui->advancedPanel, &QWidget::setVisible);
    connect(ui->resetOpacityButton, &QPushButton::clicked, this, &OnionSkinWidget::resetOnionOpacity);

    connect(ui->onionSkinMode, &QCheckBox::stateChanged, this, &OnionSkinWidget::onionSkinModeChange);
    connect(ui->onionWhilePlayback, &QCheckBox::stateChanged, this, &OnionSkinWidget::playbackStateChanged);
    connect(ui->onionSkinMultiLayer, &QCheckBox::stateChanged, this, &OnionSkinWidget::onionSkinMultipleLayersEnabled);

    // Changes of the bars and the numbers are batched and saved shortly after
    mStrip->onChanged = [this](const QList<int>& opacity, const QList<int>& enabled) {
        mPendingOpacities = joinValues(opacity);
        mPendingEnabled = joinValues(enabled);
        scheduleSave();
    };

    mStrip->onGlobalChanged = [this](int value) {
        mPendingGlobal = value;
        mGlobalDirty = true;
        scheduleSave();
    };

    mStrip->onEnabledToggled = [this] {
        PreferenceManager* prefs = editor()->preference();
        const bool on = !(prefs->isOn(SETTING::PREV_ONION) || prefs->isOn(SETTING::NEXT_ONION));
        prefs->set(SETTING::PREV_ONION, on);
        prefs->set(SETTING::NEXT_ONION, on);
    };

    PreferenceManager* prefs = editor()->preference();
    connect(prefs, &PreferenceManager::optionChanged, this, &OnionSkinWidget::updateUI);
}

void OnionSkinWidget::updateUI()
{
    PreferenceManager* prefs = editor()->preference();

    {
        QSignalBlocker b1(ui->onionTintBox);
        ui->onionTintBox->setValue(prefs->getInt(SETTING::ONION_TINT));
    }
    styleTint(prefs->getInt(SETTING::ONION_TINT));

    styleColorButton(ui->onionRedButton, prefs->getString(SETTING::ONION_PREV_COLOR));
    styleColorButton(ui->onionBlueButton, prefs->getString(SETTING::ONION_NEXT_COLOR));

    QSignalBlocker b5(ui->onionSkinMode);
    ui->onionSkinMode->setChecked(prefs->getString(SETTING::ONION_TYPE) == "absolute");

    QSignalBlocker b6(ui->onionWhilePlayback);
    ui->onionWhilePlayback->setChecked(prefs->isOn(SETTING::ONION_WHILE_PLAYBACK));

    QSignalBlocker b7(ui->onionSkinMultiLayer);
    ui->onionSkinMultiLayer->setChecked(prefs->isOn(SETTING::ONION_MUTLIPLE_LAYERS));

    updateStrip();
}

void OnionSkinWidget::updateStrip()
{
    if (mStrip == nullptr) return;
    PreferenceManager* prefs = editor()->preference();
    const bool globalOn = prefs->isOn(SETTING::PREV_ONION) || prefs->isOn(SETTING::NEXT_ONION);
    mStrip->setState(parseValues(prefs->getString(SETTING::ONION_FRAME_OPACITY), 0),
                     parseValues(prefs->getString(SETTING::ONION_FRAME_ENABLED), 1),
                     globalOn,
                     prefs->getInt(SETTING::ONION_GLOBAL_OPACITY));
}

// Paints the Tint box as a bar: the filled part is the value, the rest is the track.
void OnionSkinWidget::styleTint(int percent)
{
    const QString fill = QStringLiteral("#4f6f93");
    const QString track = QStringLiteral("#3a4450");
    const QString stop = QString::number(qBound(0, percent, 100) / 100.0, 'f', 3);
    ui->onionTintBox->setStyleSheet(QStringLiteral(
        "QSpinBox { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, "
        "stop:0 %1, stop:%2 %1, stop:%2 %3, stop:1 %3); }")
                                        .arg(fill, stop, track));
}

void OnionSkinWidget::styleColorButton(QToolButton* button, const QString& color)
{
    button->setStyleSheet(QStringLiteral(
        "QToolButton { background: %1; border: 1px solid #222; border-radius: 3px; }").arg(color));
}

void OnionSkinWidget::choosePrevColor()
{
    chooseColor(true);
}

void OnionSkinWidget::chooseNextColor()
{
    chooseColor(false);
}

void OnionSkinWidget::chooseColor(bool previous)
{
    PreferenceManager* prefs = editor()->preference();
    const SETTING key = previous ? SETTING::ONION_PREV_COLOR : SETTING::ONION_NEXT_COLOR;
    const QColor color = QColorDialog::getColor(QColor(prefs->getString(key)), this,
                                                previous ? tr("Previous frames color") : tr("Next frames color"));
    if (color.isValid())
    {
        prefs->set(key, color.name());
    }
}

void OnionSkinWidget::onionTintChange(int value)
{
    mPendingTint = value;
    mTintDirty = true;
    styleTint(value);
    scheduleSave();
}

void OnionSkinWidget::resetOnionOpacity()
{
    // Drop any batched drag change so it cannot overwrite the reset
    mSaveTimer->stop();
    mPendingOpacities.clear();
    mGlobalDirty = false;
    applyGaussianOpacities();
    editor()->preference()->set(SETTING::ONION_GLOBAL_OPACITY, 100);
}

// Gaussian bell over the distance from the current frame: 100% next to it, fading out.
// Sigma is 2 frames, so the frames far away end up at 0% (not shown).
// Only the opacities change; the on/off switches are kept.
void OnionSkinWidget::applyGaussianOpacities()
{
    const qreal sigma = 2.0;
    QList<int> values;
    for (int side = 0; side < 2; ++side)
    {
        for (int d = 1; d <= 10; ++d)
        {
            const qreal v = 100.0 * qExp(-(d * d) / (2.0 * sigma * sigma));
            values << qBound(0, qRound(v), 100);
        }
    }
    editor()->preference()->set(SETTING::ONION_FRAME_OPACITY, joinValues(values));
}

void OnionSkinWidget::scheduleSave()
{
    // Restarting the timer on every change means a drag only saves once it pauses
    // (or at most every 50 ms), instead of rebuilding the canvas on every mouse move.
    mSaveTimer->start();
}

void OnionSkinWidget::flushPendingSettings()
{
    PreferenceManager* prefs = editor()->preference();
    if (!mPendingOpacities.isEmpty())
    {
        prefs->set(SETTING::ONION_FRAME_OPACITY, mPendingOpacities);
        prefs->set(SETTING::ONION_FRAME_ENABLED, mPendingEnabled);
        mPendingOpacities.clear();
        mPendingEnabled.clear();
    }
    if (mGlobalDirty)
    {
        prefs->set(SETTING::ONION_GLOBAL_OPACITY, mPendingGlobal);
        mGlobalDirty = false;
    }
    if (mTintDirty)
    {
        prefs->set(SETTING::ONION_TINT, mPendingTint);
        mTintDirty = false;
    }
}

void OnionSkinWidget::onionSkinModeChange(int value)
{
    PreferenceManager* prefs = editor()->preference();
    if (value == Qt::Checked)
    {
        prefs->set(SETTING::ONION_TYPE, QString("absolute"));
    }
    else
    {
        prefs->set(SETTING::ONION_TYPE, QString("relative"));
    }
}

void OnionSkinWidget::playbackStateChanged(int value)
{
    PreferenceManager* prefs = editor()->preference();
    prefs->set(SETTING::ONION_WHILE_PLAYBACK, value);
}

void OnionSkinWidget::onionSkinMultipleLayersEnabled(bool value)
{
    PreferenceManager* prefs = editor()->preference();
    prefs->set(SETTING::ONION_MUTLIPLE_LAYERS, value);
}
