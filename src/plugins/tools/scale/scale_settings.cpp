/***************************************************************************
 *   Project TupiTube Desk                                                 *
 *   Project Contact: info@tupitube.com                                    *
 *   Project Website: http://www.tupitube.com                              * 
 *                                                                         *
 *   Developers:                                                           *
 *   2025:                                                                 *
 *    Utopian Lab Development Team                                         *
 *   2010:                                                                 *
 *    Gustav Gonzalez                                                      *
 *   ---                                                                   *
 *   KTooN's versions:                                                     *
 *   2006:                                                                 *
 *    David Cuadrado                                                       *
 *    Jorge Cuadrado                                                       *
 *   2003:                                                                 *
 *    Fernado Roldan                                                       *
 *    Simena Dinas                                                         *
 *                                                                         *
 *   License:                                                              *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "scale_settings.h"
#include "tuptweenerstep.h"
#include "tseparator.h"
#include "tosd.h"

#include <QDoubleSpinBox>
#include <QDir>

ScaleSettings::ScaleSettings(QWidget *parent) : QWidget(parent)
{
    scaleAxes = TupItemTweener::XY;
    selectionDone = false;
    stepsCounter = 0;
    mode = TupToolPlugin::View;

    layout = new QBoxLayout(QBoxLayout::TopToBottom, this);
    layout->setAlignment(Qt::AlignHCenter | Qt::AlignBottom);

    QLabel *nameLabel = new QLabel(tr("Name") + ": ");
    input = new QLineEdit;

    QHBoxLayout *nameLayout = new QHBoxLayout;
    nameLayout->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    nameLayout->setMargin(0);
    nameLayout->setSpacing(0);
    nameLayout->addWidget(nameLabel);
    nameLayout->addWidget(input);

    options = new TRadioButtonGroup(tr("Options"), Qt::Vertical);
    options->addItem(tr("Select object"), 0);
    options->addItem(tr("Set Properties"), 1);
    connect(options, SIGNAL(clicked(int)), this, SLOT(emitOptionChanged(int)));

    apply = new TImageButton(QPixmap(kAppProp->themeDir() + "icons/apply.png"), 22);
    connect(apply, SIGNAL(clicked()), this, SLOT(applyTween()));

    remove = new TImageButton(QPixmap(kAppProp->themeDir() + "icons/close.png"), 22);
    connect(remove, SIGNAL(clicked()), this, SIGNAL(clickedResetTween()));

    QHBoxLayout *buttonsLayout = new QHBoxLayout;
    buttonsLayout->setAlignment(Qt::AlignHCenter | Qt::AlignBottom);
    buttonsLayout->setMargin(0);
    buttonsLayout->setSpacing(10);
    buttonsLayout->addWidget(apply);
    buttonsLayout->addWidget(remove);

    layout->addLayout(nameLayout);
    layout->addWidget(options);

    setInnerForm();

    layout->addSpacing(10);
    layout->addLayout(buttonsLayout);
    layout->setSpacing(5);

    activateMode(TupToolPlugin::Selection);
}

ScaleSettings::~ScaleSettings()
{
}

void ScaleSettings::setInnerForm()
{
    innerPanel = new QWidget;

    QBoxLayout *innerLayout = new QBoxLayout(QBoxLayout::TopToBottom, innerPanel);
    innerLayout->setAlignment(Qt::AlignHCenter | Qt::AlignBottom);

    QLabel *startingLabel = new QLabel(tr("Starting at frame") + ": ");
    startingLabel->setAlignment(Qt::AlignVCenter);

    initFrameSpin = new QSpinBox();
    // Only committed text edits may change the tween duration.
    initFrameSpin->setKeyboardTracking(false);
    initFrameSpin->setEnabled(false);
    initFrameSpin->setMaximum(999);
    connect(initFrameSpin, SIGNAL(valueChanged(int)), this, SLOT(updateRangeFromInit(int)));

    QLabel *endingLabel = new QLabel(tr("Ending at frame") + ": ");
    endingLabel->setAlignment(Qt::AlignVCenter);

    endFrameSpin = new QSpinBox();
    // Only committed text edits may change the tween duration.
    endFrameSpin->setKeyboardTracking(false);
    endFrameSpin->setEnabled(true);
    endFrameSpin->setValue(1);
    endFrameSpin->setMaximum(999);
    connect(endFrameSpin, SIGNAL(valueChanged(int)), this, SLOT(updateRangeFromEnd(int)));

    QHBoxLayout *startLayout = new QHBoxLayout;
    startLayout->setAlignment(Qt::AlignHCenter);
    startLayout->setMargin(0);
    startLayout->setSpacing(0);
    startLayout->addWidget(startingLabel);
    startLayout->addWidget(initFrameSpin);

    QHBoxLayout *endLayout = new QHBoxLayout;
    endLayout->setAlignment(Qt::AlignHCenter);
    endLayout->setMargin(0);
    endLayout->setSpacing(0);
    endLayout->addWidget(endingLabel);
    endLayout->addWidget(endFrameSpin);

    totalLabel = new QLabel(tr("Frames Total") + ": 1");
    totalLabel->setAlignment(Qt::AlignHCenter | Qt::AlignBottom);
    QHBoxLayout *totalLayout = new QHBoxLayout;
    totalLayout->setAlignment(Qt::AlignHCenter);
    totalLayout->setMargin(0);
    totalLayout->setSpacing(0);
    totalLayout->addWidget(totalLabel);

    comboAxes = new QComboBox();
    comboAxes->addItem(tr("Width & Height"));
    comboAxes->addItem(tr("Only Width"));
    comboAxes->addItem(tr("Only Height"));
    QLabel *axesLabel = new QLabel(tr("Scale in") + ": ");
    axesLabel->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    QHBoxLayout *axesLayout = new QHBoxLayout;
    axesLayout->setAlignment(Qt::AlignHCenter);
    axesLayout->setMargin(0);
    axesLayout->setSpacing(0);
    axesLayout->addWidget(axesLabel);
    axesLayout->addWidget(comboAxes);

    comboFactor = new QDoubleSpinBox;
    comboFactor->setDecimals(3);
    comboFactor->setMinimum(0.1);
    comboFactor->setMaximum(10);
    comboFactor->setSingleStep(0.005);
    comboFactor->setValue(1.100);

    QLabel *speedLabel = new QLabel(tr("Scaling Factor") + ": ");
    speedLabel->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    QHBoxLayout *speedLayout = new QHBoxLayout;
    speedLayout->setAlignment(Qt::AlignHCenter);
    speedLayout->setMargin(0);
    speedLayout->setSpacing(0);
    speedLayout->addWidget(speedLabel);
    speedLayout->addWidget(comboFactor);

    iterationsField = new QSpinBox;
    iterationsField->setEnabled(true);
    iterationsField->setMinimum(1);
    iterationsField->setMaximum(999);

    QLabel *iterationsLabel = new QLabel(tr("Iterations") + ": ");
    iterationsLabel->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    QHBoxLayout *iterationsLayout = new QHBoxLayout;
    iterationsLayout->setAlignment(Qt::AlignHCenter);
    iterationsLayout->setMargin(0);
    iterationsLayout->setSpacing(0);
    iterationsLayout->addWidget(iterationsLabel);
    iterationsLayout->addWidget(iterationsField);

    loopBox = new QCheckBox(tr("Loop"), innerPanel);
    connect(loopBox, SIGNAL(stateChanged(int)), this, SLOT(updateReverseCheckbox(int)));

    QVBoxLayout *loopLayout = new QVBoxLayout;
    loopLayout->setAlignment(Qt::AlignHCenter);
    loopLayout->setMargin(0);
    loopLayout->setSpacing(0);
    loopLayout->addWidget(loopBox);

    reverseLoopBox = new QCheckBox(tr("Loop with Reverse"), innerPanel);
    connect(reverseLoopBox, SIGNAL(stateChanged(int)), this, SLOT(updateLoopCheckbox(int)));

    QVBoxLayout *reverseLayout = new QVBoxLayout;
    reverseLayout->setAlignment(Qt::AlignHCenter);
    reverseLayout->setMargin(0);
    reverseLayout->setSpacing(0);
    reverseLayout->addWidget(reverseLoopBox);

    innerLayout->addLayout(startLayout);
    innerLayout->addLayout(endLayout);
    innerLayout->addLayout(totalLayout);

    innerLayout->addSpacing(15);
    innerLayout->addWidget(new TSeparator(Qt::Horizontal));

    innerLayout->addLayout(axesLayout);
    innerLayout->addLayout(speedLayout);
    innerLayout->addLayout(iterationsLayout);
    innerLayout->addLayout(loopLayout);
    innerLayout->addLayout(reverseLayout);

    innerLayout->addWidget(new TSeparator(Qt::Horizontal));

    layout->addWidget(innerPanel);

    activeInnerForm(false);
}

void ScaleSettings::activeInnerForm(bool enable)
{
    propertiesDone = enable;
    if (enable)
        innerPanel->show();
    else
        innerPanel->hide();
}

// Adding new Tween
void ScaleSettings::setParameters(const QString &name, int framesCount, int initFrame)
{
    mode = TupToolPlugin::Add;
    input->setText(name);

    activateMode(TupToolPlugin::Selection);
    apply->setToolTip(tr("Save Tween"));
    remove->setIcon(QPixmap(kAppProp->themeDir() + "icons/close.png"));
    remove->setToolTip(tr("Cancel Tween"));

    initStartCombo(framesCount, initFrame);
    initFrameSpin->setEnabled(false);

    // Initialize Iterations exactly once, from the actual inclusive range.
    stepsCounter = totalSteps();
    iterationsField->setMaximum(qMax(1, stepsCounter));
    totalLabel->setText(tr("Frames Total") + ": " + QString::number(stepsCounter));
    iterationsField->setValue(qMax(1, stepsCounter));
}

// Editing new Tween
void ScaleSettings::setParameters(TupItemTweener *currentTween)
{
    setEditMode();
    activateMode(TupToolPlugin::Properties);

    input->setText(currentTween->getTweenName());

    // Preserve the authoritative tween duration while the start frame is
    // refreshed programmatically. updateRangeFromInit() keeps the end frame
    // aligned when the start frame moves.
    stepsCounter = currentTween->getFrames();

    initFrameSpin->setEnabled(true);
    initFrameSpin->setValue(currentTween->getInitFrame() + 1);

    const bool endSignalsBlocked = endFrameSpin->blockSignals(true);
    endFrameSpin->setValue(currentTween->getInitFrame() + currentTween->getFrames());
    endFrameSpin->blockSignals(endSignalsBlocked);

    int end = endFrameSpin->value();
    updateRangeFromEnd(end);

    comboAxes->setCurrentIndex(currentTween->tweenScaleAxes());
    comboFactor->setValue(currentTween->tweenScaleFactor());

    iterationsField->setValue(currentTween->tweenScaleIterations());

    loopBox->setChecked(currentTween->tweenScaleLoop());
    reverseLoopBox->setChecked(currentTween->tweenScaleReverseLoop());
}

void ScaleSettings::initStartCombo(int framesCount, int currentIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[ScaleSettings::initStartCombo()] - framesCount -> " << framesCount;
    #endif

    initFrameSpin->clear();
    endFrameSpin->clear();

    initFrameSpin->setMinimum(1);
    // The start frame is an editable tween property, not a selector limited
    // to frames that already exist in the project. RebaseTween is responsible
    // for creating any trailing frames required by the authoritative target.
    initFrameSpin->setMaximum(999);
    initFrameSpin->setValue(currentIndex + 1);

    endFrameSpin->setMinimum(1);
    endFrameSpin->setMaximum(999);
    endFrameSpin->setValue(framesCount);
}

void ScaleSettings::setStartFrame(int currentIndex)
{
    initFrameSpin->setValue(currentIndex + 1);
    int end = endFrameSpin->value();
    if (end < currentIndex+1)
        endFrameSpin->setValue(currentIndex + 1);
}

int ScaleSettings::startFrame()
{
    return initFrameSpin->value() - 1;
}

int ScaleSettings::totalSteps()
{
    return endFrameSpin->value() - (initFrameSpin->value() - 1);
}

void ScaleSettings::setEditMode()
{
    mode = TupToolPlugin::Edit;
    initFrameSpin->setEnabled(true);
    input->setReadOnly(false);
    input->setFocusPolicy(Qt::StrongFocus);
    apply->setToolTip(tr("Update Tween"));
    remove->setIcon(QPixmap(kAppProp->themeDir() + "icons/close_properties.png"));
    remove->setToolTip(tr("Close Tween Properties"));
}

void ScaleSettings::applyTween()
{
    if (!selectionDone) {
        TOsd::self()->display(TOsd::Warning, tr("You must select at least one object!"));
        return;
    }

    if (!propertiesDone) {
        TOsd::self()->display(TOsd::Warning, tr("You must set Tween properties first!"));
        return;
    }

    // SQA: Verify Tween is really well applied before call setEditMode!
    setEditMode();

    if (!initFrameSpin->isEnabled())
        initFrameSpin->setEnabled(true);

    checkFramesRange();

    emit clickedApplyTween();
}

void ScaleSettings::notifySelection(bool flag)
{
    selectionDone = flag;
}

QString ScaleSettings::currentTweenName() const
{
    QString tweenName = input->text();
    if (tweenName.length() > 0)
        input->setFocus();

    return tweenName;
}

void ScaleSettings::setTweenName(const QString &name)
{
    input->setText(name);
}

void ScaleSettings::focusTweenName()
{
    input->setFocus();
    input->selectAll();
}

void ScaleSettings::emitOptionChanged(int option)
{
    switch (option) {
        case 0:
        {
            activeInnerForm(false);
            emit clickedSelect();
        }
        break;
        case 1:
        {
            if (selectionDone) {
                activeInnerForm(true);
                emit clickedDefineProperties();
            } else {
                options->setCurrentIndex(0);
                TOsd::self()->display(TOsd::Warning, tr("Select objects for Tweening first!"));
            }
        }
    }
}

QString ScaleSettings::tweenToXml(int currentScene, int currentLayer, int currentFrame, const QString &tweenId, QPointF point,
                             double initialXScaleFactor, double initialYScaleFactor)
{
    QDomDocument doc;

    QDomElement root = doc.createElement("tweening");
    root.setAttribute(QStringLiteral("tween_id"), tweenId);
    root.setAttribute("name", currentTweenName());
    root.setAttribute("type", TupItemTweener::Scale);
    root.setAttribute("initFrame", currentFrame);
    root.setAttribute("initLayer", currentLayer);
    root.setAttribute("initScene", currentScene);

    root.setAttribute("frames", stepsCounter);
    root.setAttribute("initXScaleFactor", QString::number(initialXScaleFactor));
    root.setAttribute("initYScaleFactor", QString::number(initialYScaleFactor));
    root.setAttribute("origin", QString::number(point.x()) + "," + QString::number(point.y()));
    scaleAxes = TupItemTweener::TransformAxes(comboAxes->currentIndex());
    root.setAttribute("scaleAxes", scaleAxes);

    const double factor = qMax(0.1, comboFactor->value());
    root.setAttribute("scaleFactor", QString::number(factor));

    const int iterations = qBound(1, iterationsField->value(), qMax(1, stepsCounter));

    root.setAttribute("scaleIterations", iterations);

    bool loop = loopBox->isChecked();
    if (loop)
        root.setAttribute("scaleLoop", "1");
    else
        root.setAttribute("scaleLoop", "0");

    bool reverse = reverseLoopBox->isChecked();
    if (reverse)
        root.setAttribute("scaleReverseLoop", "1");
    else
        root.setAttribute("scaleReverseLoop", "0");

    double factorX = 1.0;
    double factorY = 1.0;
    double scaleX = 1.0;
    double scaleY = 1.0;
    double lastScaleX = initialXScaleFactor;
    double lastScaleY = initialYScaleFactor;

    if (scaleAxes == TupItemTweener::XY) {
        factorX = factor;
        factorY = factor;
    } else if (scaleAxes == TupItemTweener::X) {
        factorX = factor;
    } else {
        factorY = factor;
    }

    int cycle = 1;
    int reverseTop = (iterations * 2) - 2;

    for (int i=0; i < stepsCounter; i++) {
         if (iterations == 1) {
             // A one-step cycle is stationary in every looping mode.
             scaleX = initialXScaleFactor;
             scaleY = initialYScaleFactor;
         } else if (cycle <= iterations) {
             if (cycle == 1) {
                 scaleX = initialXScaleFactor;
                 scaleY = initialYScaleFactor;
             } else {
                 scaleX *= factorX;
                 scaleY *= factorY;
                 lastScaleX = scaleX;
                 lastScaleY = scaleY;
             }
             cycle++;
         } else {
             // if repeat option is enabled
             if (loop) {
                 cycle = 2;
                 scaleX = initialXScaleFactor;
                 scaleY = initialYScaleFactor;
                 lastScaleX = scaleX;
                 lastScaleY = scaleY;
             } else if (reverse) { // if reverse option is enabled
                 scaleX /= factorX;
                 scaleY /= factorY;
                 lastScaleX = scaleX;
                 lastScaleY = scaleY;
                 if (cycle < reverseTop)
                     cycle++;
                 else
                     cycle = 1;
             } else { // If cycle is done and no loop and no reverse
                 scaleX = lastScaleX;
                 scaleY = lastScaleY;
             }
         }

         TupTweenerStep *step = new TupTweenerStep(i);
         step->setScale(scaleX, scaleY);
         root.appendChild(step->toXml(doc));
    }

    doc.appendChild(root);

    return doc.toString();
}

void ScaleSettings::activateMode(TupToolPlugin::EditMode mode)
{
    options->setCurrentIndex(mode);
}

void ScaleSettings::showPropertiesForm()
{
    propertiesDone = true;
    innerPanel->show();
}

void ScaleSettings::checkFramesRange()
{
    const int previousIterations = iterationsField->value();
    int begin = initFrameSpin->value();
    int end = endFrameSpin->value();

    if (begin > end) {
        initFrameSpin->blockSignals(true);
        endFrameSpin->blockSignals(true);
        int tmp = end;
        end = begin;
        begin = tmp;
        initFrameSpin->setValue(begin);
        endFrameSpin->setValue(end);
        initFrameSpin->blockSignals(false);
        endFrameSpin->blockSignals(false);
    }

    stepsCounter = end - begin + 1;
    const int maximumIterations = qMax(1, stepsCounter);
    iterationsField->setMaximum(maximumIterations);
    iterationsField->setValue(qBound(1, previousIterations, maximumIterations));
    totalLabel->setText(tr("Frames Total") + ": " + QString::number(stepsCounter));
}

void ScaleSettings::updateLoopCheckbox(int state)
{
    Q_UNUSED(state)

    if (reverseLoopBox->isChecked() && loopBox->isChecked())
        loopBox->setChecked(false);
}

void ScaleSettings::updateReverseCheckbox(int state)
{
    Q_UNUSED(state)

    if (reverseLoopBox->isChecked() && loopBox->isChecked())
        reverseLoopBox->setChecked(false);
}

void ScaleSettings::updateRangeFromInit(int begin)
{
    const int previousIterations = iterationsField->value();
    emit startingPointChanged(begin - 1);

    if (mode == TupToolPlugin::Edit && stepsCounter > 0) {
        const int end = begin + stepsCounter - 1;
        endFrameSpin->blockSignals(true);
        endFrameSpin->setValue(end);
        endFrameSpin->blockSignals(false);
    } else if (endFrameSpin->value() < begin) {
        endFrameSpin->blockSignals(true);
        endFrameSpin->setValue(begin);
        endFrameSpin->blockSignals(false);
    }
    stepsCounter = endFrameSpin->value() - begin + 1;

    const int maximumIterations = qMax(1, stepsCounter);
    iterationsField->setMaximum(maximumIterations);
    iterationsField->setValue(qBound(1, previousIterations, maximumIterations));
    totalLabel->setText(tr("Frames Total") + ": " + QString::number(stepsCounter));
}

void ScaleSettings::updateRangeFromEnd(int end) 
{
    const int previousIterations = iterationsField->value();
    int begin = initFrameSpin->value();
    if (end < begin) {
        endFrameSpin->blockSignals(true);
        endFrameSpin->setValue(begin);
        endFrameSpin->blockSignals(false);
        end = begin;
    }
    stepsCounter = end - begin + 1;
    const int maximumIterations = qMax(1, stepsCounter);
    iterationsField->setMaximum(maximumIterations);
    iterationsField->setValue(qBound(1, previousIterations, maximumIterations));
    totalLabel->setText(tr("Frames Total") + ": " + QString::number(stepsCounter));
}
