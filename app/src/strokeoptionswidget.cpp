#include "strokeoptionswidget.h"
#include "ui_strokeoptionswidget.h"

#include "editor.h"
#include "pencilsettings.h"
#include "basetool.h"
#include "stroketool.h"
#include "polylinetool.h"
#include "util.h"

#include "toolmanager.h"
#include "layermanager.h"

namespace {
// The hardness slider shows the inverse of the feather value:
// high hardness == low feather. The mapping is its own inverse.
qreal invertFeather(const StrokeTool* tool, qreal value)
{
    const PropertyInfo info = tool->strokeToolProperties().getInfo(StrokeToolProperties::FEATHER_VALUE);
    return info.minReal() + info.maxReal() - value;
}
}

StrokeOptionsWidget::StrokeOptionsWidget(Editor* editor, QWidget *parent) :
    BaseWidget(parent),
    ui(new Ui::StrokeOptionsWidget)
{
    ui->setupUi(this);

    mEditor = editor;

    initUI();

    setContentsMargins(0,0,0,0);
}

StrokeOptionsWidget::~StrokeOptionsWidget()
{
    delete ui;
}

void StrokeOptionsWidget::initUI()
{
    StrokeTool* strokeTool = mEditor->tools()->currentStrokeTool();
    if (strokeTool == nullptr) { return; }

    const StrokeToolProperties p = strokeTool->strokeToolProperties();

    auto widthInfo = p.getInfo(StrokeToolProperties::WIDTH_VALUE);
    ui->sizeSlider->init(tr("Size"), SpinSlider::EXPONENT, widthInfo.minReal(), widthInfo.maxReal());

    auto opacityInfo = p.getInfo(StrokeToolProperties::OPACITY_VALUE);
    ui->opacitySlider->init(tr("Opacity"), SpinSlider::LOG, opacityInfo.minReal(), opacityInfo.maxReal());

    auto spacingInfo = p.getInfo(StrokeToolProperties::SPACING_VALUE);
    ui->spacingSlider->init(tr("Spacing"), SpinSlider::LINEAR, spacingInfo.minReal(), spacingInfo.maxReal());

    auto featherInfo = p.getInfo(StrokeToolProperties::FEATHER_VALUE);
    ui->featherSlider->init(tr("Hardness"), SpinSlider::LOG, featherInfo.minReal(), featherInfo.maxReal());

    mCurrentTool = strokeTool;

    makeConnectionFromUIToModel();
}

void StrokeOptionsWidget::updateUI()
{
    StrokeTool* strokeTool = mEditor->tools()->currentStrokeTool();
    if (strokeTool == nullptr) { return; }

    Q_ASSERT(strokeTool);

    updateToolConnections(strokeTool);

    setVisibility(strokeTool);

    const StrokeToolProperties& p = strokeTool->strokeToolProperties();

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::WIDTH_VALUE))
    {
        PropertyInfo info = p.getInfo(StrokeToolProperties::WIDTH_VALUE);
        QSignalBlocker b(ui->sizeSlider);
        ui->sizeSlider->setRange(info.minReal(), info.maxReal());
        QSignalBlocker b2(ui->sizeSpinBox);
        ui->sizeSpinBox->setRange(info.minReal(), info.maxReal());

        setWidthValue(info.realValue());
    }
    if (strokeTool->isPropertyEnabled(StrokeToolProperties::OPACITY_VALUE))
    {
        PropertyInfo info = p.getInfo(StrokeToolProperties::OPACITY_VALUE);
        QSignalBlocker b(ui->opacitySlider);
        ui->opacitySlider->setRange(info.minReal(), info.maxReal());
        QSignalBlocker b2(ui->opacitySpinBox);
        ui->opacitySpinBox->setRange(info.minReal(), info.maxReal());

        setOpacityValue(info.realValue());
    }
    if (strokeTool->isPropertyEnabled(StrokeToolProperties::FEATHER_VALUE))
    {
        auto info = p.getInfo(StrokeToolProperties::FEATHER_VALUE);
        QSignalBlocker b3(ui->featherSlider);
        ui->featherSlider->setRange(info.minReal(), info.maxReal());
        QSignalBlocker b4(ui->featherSpinBox);
        ui->featherSpinBox->setRange(info.minReal(), info.maxReal());

        setFeatherValue(info.realValue());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::SPACING_VALUE))
    {
        PropertyInfo info = p.getInfo(StrokeToolProperties::SPACING_VALUE);
        QSignalBlocker b(ui->spacingSlider);
        ui->spacingSlider->setRange(info.minReal(), info.maxReal());
        QSignalBlocker b2(ui->spacingSpinBox);
        ui->spacingSpinBox->setRange(info.minReal(), info.maxReal());

        setSpacingValue(info.realValue());
    }
    if (strokeTool->isPropertyEnabled(StrokeToolProperties::SPACING_PRESSURE_ENABLED)) {
        setSpacingPressureEnabled(p.spacingPressureEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::FEATHER_ENABLED)) {
        setFeatherEnabled(p.featherEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::PRESSURE_ENABLED)) {
        setPressureEnabled(p.pressureEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::INVISIBILITY_ENABLED)) {
        setPenInvisibilityEnabled(p.invisibilityEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::ANTI_ALIASING_ENABLED)) {
        setAntiAliasingEnabled(p.AntiAliasingEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::STABILIZATION_VALUE)) {
        setStabilizerLevel(p.stabilizerLevel());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::FILLCONTOUR_ENABLED)) {
        setFillContourEnabled(p.fillContourEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::PRESSURE_OPACITY_ENABLED)) {
        setPressureOpacityEnabled(p.pressureOpacityEnabled());
    }

    if (strokeTool->isPropertyEnabled(StrokeToolProperties::ALWAYS_FEATHER_ENABLED)) {
        setAlwaysFeatherEnabled(p.alwaysFeatherEnabled());
    }

    if (strokeTool->type() == POLYLINE) {
        const PolylineToolProperties polyP = static_cast<const PolylineTool*>(strokeTool)->settings();
        setClosedPathEnabled(polyP.closedPathEnabled());
        setBezierPathEnabled(polyP.bezierPathEnabled());
    }
}

void StrokeOptionsWidget::updateToolConnections(BaseTool* tool)
{
    if (mCurrentTool) {
        disconnect(mCurrentTool, nullptr, this, nullptr);
    }

    StrokeTool* strokeTool = static_cast<StrokeTool*>(tool);
    mCurrentTool = strokeTool;

    makeConnectionFromModelToUI(strokeTool);
}

void StrokeOptionsWidget::makeConnectionFromModelToUI(StrokeTool* strokeTool)
{
    connect(strokeTool, &StrokeTool::widthChanged, this, &StrokeOptionsWidget::setWidthValue);
    connect(strokeTool, &StrokeTool::opacityChanged, this, &StrokeOptionsWidget::setOpacityValue);
    connect(strokeTool, &StrokeTool::spacingChanged, this, &StrokeOptionsWidget::setSpacingValue);
    connect(strokeTool, &StrokeTool::spacingPressureEnabledChanged, this, &StrokeOptionsWidget::setSpacingPressureEnabled);
    connect(strokeTool, &StrokeTool::featherChanged, this, &StrokeOptionsWidget::setFeatherValue);
    connect(strokeTool, &StrokeTool::featherEnabledChanged, this, &StrokeOptionsWidget::setFeatherEnabled);
    connect(strokeTool, &StrokeTool::pressureEnabledChanged, this, &StrokeOptionsWidget::setPressureEnabled);
    connect(strokeTool, &StrokeTool::stabilizationLevelChanged, this, &StrokeOptionsWidget::setStabilizerLevel);
    connect(strokeTool, &StrokeTool::antiAliasingEnabledChanged, this, &StrokeOptionsWidget::setAntiAliasingEnabled);
    connect(strokeTool, &StrokeTool::fillContourEnabledChanged, this, &StrokeOptionsWidget::setFillContourEnabled);
    connect(strokeTool, &StrokeTool::invisibleStrokeEnabledChanged, this, &StrokeOptionsWidget::setPenInvisibilityEnabled);
    connect(strokeTool, &StrokeTool::pressureOpacityEnabledChanged, this, &StrokeOptionsWidget::setPressureOpacityEnabled);
    connect(strokeTool, &StrokeTool::alwaysFeatherEnabledChanged, this, &StrokeOptionsWidget::setAlwaysFeatherEnabled);

    if (strokeTool->type() == POLYLINE) {
        PolylineTool* polyline = static_cast<PolylineTool*>(strokeTool);
        connect(polyline, &PolylineTool::bezierPathEnabledChanged, this, &StrokeOptionsWidget::setBezierPathEnabled);
        connect(polyline, &PolylineTool::closePathChanged, this, &StrokeOptionsWidget::setClosedPathEnabled);
    }
}

void StrokeOptionsWidget::makeConnectionFromUIToModel()
{
    auto spinboxValueChanged = static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged);

    connect(ui->useBezierBox, &QCheckBox::clicked, [=](bool enabled) {
        PolylineTool* tool = static_cast<PolylineTool*>(mCurrentTool);
        tool->setUseBezier(enabled);
    });

    connect(ui->useClosedPathBox, &QCheckBox::clicked, [=](bool enabled) {
        PolylineTool* tool = static_cast<PolylineTool*>(mCurrentTool);
        tool->setClosePath(enabled);
    });
    connect(ui->usePressureBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setPressureEnabled(enabled);
    });

    connect(ui->makeInvisibleBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setStrokeInvisibleEnabled(enabled);
    });

    connect(ui->useFeatherBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setFeatherEnabled(enabled);
    });

    connect(ui->useAABox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setAntiAliasingEnabled(enabled);
    });

    connect(ui->fillContourBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setFillContourEnabled(enabled);
    });

    connect(ui->sizeSlider, &SpinSlider::valueChanged, [=](qreal value) {
        mCurrentTool->setWidth(value);
    });

    connect(ui->sizeSpinBox, spinboxValueChanged, [=](qreal value) {
        mCurrentTool->setWidth(value);
    });

    connect(ui->opacitySlider, &SpinSlider::valueChanged, [=](qreal value) {
        mCurrentTool->setOpacity(value);
    });

    connect(ui->opacitySpinBox, spinboxValueChanged, [=](qreal value) {
        mCurrentTool->setOpacity(value);
    });

    // Hardness is shown inverted: the UI value is converted back to feather.
    connect(ui->featherSlider, &SpinSlider::valueChanged, [=](qreal value) {
        mCurrentTool->setFeather(invertFeather(mCurrentTool, value));
    });

    connect(ui->featherSpinBox, spinboxValueChanged, [=](qreal value) {
        mCurrentTool->setFeather(invertFeather(mCurrentTool, value));
    });

    clearFocusOnFinished(ui->sizeSpinBox);
    connect(ui->spacingSlider, &SpinSlider::valueChanged, [=](qreal value) {
        mCurrentTool->setSpacing(value);
    });

    connect(ui->spacingSpinBox, spinboxValueChanged, [=](qreal value) {
        mCurrentTool->setSpacing(value);
    });

    connect(ui->spacingPressureBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setSpacingPressureEnabled(enabled);
    });

    clearFocusOnFinished(ui->opacitySpinBox);
    clearFocusOnFinished(ui->spacingSpinBox);
    clearFocusOnFinished(ui->featherSpinBox);

    connect(ui->inpolLevelsCombo, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), [=](int value) {
        mCurrentTool->setStablizationLevel(value);
    });

    connect(ui->enginePressureOpacityBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setPressureOpacityEnabled(enabled);
    });

    connect(ui->engineAlwaysFeatherBox, &QCheckBox::clicked, [=](bool enabled) {
        mCurrentTool->setAlwaysFeatherEnabled(enabled);
    });
}

void StrokeOptionsWidget::setVisibility(BaseTool* tool)
{
    ui->sizeSlider->setVisible(tool->isPropertyEnabled(StrokeToolProperties::WIDTH_VALUE));
    ui->sizeSpinBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::WIDTH_VALUE));
    ui->opacitySlider->setVisible(tool->isPropertyEnabled(StrokeToolProperties::OPACITY_VALUE));
    ui->opacitySpinBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::OPACITY_VALUE));
    ui->spacingSlider->setVisible(tool->isPropertyEnabled(StrokeToolProperties::SPACING_VALUE));
    ui->spacingSpinBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::SPACING_VALUE));
    ui->spacingPressureBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::SPACING_PRESSURE_ENABLED));
    ui->featherSlider->setVisible(tool->isPropertyEnabled(StrokeToolProperties::FEATHER_VALUE));
    ui->featherSpinBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::FEATHER_VALUE));
    ui->useFeatherBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::FEATHER_ENABLED));
    ui->usePressureBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::PRESSURE_ENABLED));
    ui->enginePressureOpacityBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::PRESSURE_OPACITY_ENABLED));
    ui->engineAlwaysFeatherBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::ALWAYS_FEATHER_ENABLED));
    ui->makeInvisibleBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::INVISIBILITY_ENABLED));
    ui->useAABox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::ANTI_ALIASING_ENABLED));
    ui->stabilizerLabel->setVisible(tool->isPropertyEnabled(StrokeToolProperties::STABILIZATION_VALUE));
    ui->inpolLevelsCombo->setVisible(tool->isPropertyEnabled(StrokeToolProperties::STABILIZATION_VALUE));
    ui->fillContourBox->setVisible(tool->isPropertyEnabled(StrokeToolProperties::FILLCONTOUR_ENABLED));
    ui->useBezierBox->setVisible(tool->isPropertyEnabled(PolylineToolProperties::BEZIERPATH_ENABLED));
    ui->useClosedPathBox->setVisible(tool->isPropertyEnabled(PolylineToolProperties::CLOSEDPATH_ENABLED));
}

void StrokeOptionsWidget::setWidthValue(qreal width)
{
    QSignalBlocker b(ui->sizeSlider);
    ui->sizeSlider->setValue(width);

    QSignalBlocker b2(ui->sizeSpinBox);
    ui->sizeSpinBox->setValue(width);
}

void StrokeOptionsWidget::setOpacityValue(qreal opacity)
{
    QSignalBlocker b(ui->opacitySlider);
    ui->opacitySlider->setValue(opacity);

    QSignalBlocker b2(ui->opacitySpinBox);
    ui->opacitySpinBox->setValue(opacity);
}

void StrokeOptionsWidget::setSpacingValue(qreal spacing)
{
    QSignalBlocker b(ui->spacingSlider);
    ui->spacingSlider->setValue(spacing);

    QSignalBlocker b2(ui->spacingSpinBox);
    ui->spacingSpinBox->setValue(spacing);
}

void StrokeOptionsWidget::setSpacingPressureEnabled(bool enabled)
{
    QSignalBlocker b(ui->spacingPressureBox);
    ui->spacingPressureBox->setChecked(enabled);
}

void StrokeOptionsWidget::setFeatherValue(qreal featherValue)
{
    const qreal hardness = mCurrentTool ? invertFeather(mCurrentTool, featherValue) : featherValue;

    QSignalBlocker b(ui->featherSlider);
    ui->featherSlider->setValue(hardness);

    QSignalBlocker b2(ui->featherSpinBox);
    ui->featherSpinBox->setValue(hardness);
}

void StrokeOptionsWidget::setFeatherEnabled(bool enabled)
{
    QSignalBlocker b(ui->useFeatherBox);
    ui->useFeatherBox->setChecked(enabled);
}

void StrokeOptionsWidget::setPenInvisibilityEnabled(bool enabled)
{
    QSignalBlocker b(ui->makeInvisibleBox);
    ui->makeInvisibleBox->setChecked(enabled);
}

void StrokeOptionsWidget::setPressureEnabled(bool enabled)
{
    QSignalBlocker b(ui->usePressureBox);
    ui->usePressureBox->setChecked(enabled);
}

void StrokeOptionsWidget::setAntiAliasingEnabled(bool enabled)
{
    QSignalBlocker b(ui->useAABox);
    ui->useAABox->setChecked(enabled);
}

void StrokeOptionsWidget::setStabilizerLevel(int level)
{
    QSignalBlocker b(ui->inpolLevelsCombo);
    ui->inpolLevelsCombo->setCurrentIndex(level);
}

void StrokeOptionsWidget::setFillContourEnabled(bool enabled)
{
    QSignalBlocker b(ui->fillContourBox);
    ui->fillContourBox->setChecked(enabled);
}

void StrokeOptionsWidget::setBezierPathEnabled(bool enabled)
{
    QSignalBlocker b(ui->useBezierBox);
    ui->useBezierBox->setChecked(enabled);
}

void StrokeOptionsWidget::setClosedPathEnabled(bool enabled)
{
    QSignalBlocker b(ui->useClosedPathBox);
    ui->useClosedPathBox->setChecked(enabled);
}

void StrokeOptionsWidget::setPressureOpacityEnabled(bool enabled)
{
    QSignalBlocker b(ui->enginePressureOpacityBox);
    ui->enginePressureOpacityBox->setChecked(enabled);
}

void StrokeOptionsWidget::setAlwaysFeatherEnabled(bool enabled)
{
    QSignalBlocker b(ui->engineAlwaysFeatherBox);
    ui->engineAlwaysFeatherBox->setChecked(enabled);
}
