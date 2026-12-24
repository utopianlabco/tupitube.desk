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

#include "tupexposuresheet.h"
#include "tupscenenamedialog.h"
#include "talgorithm.h"
#include "tuivalues.h"

#include <QHBoxLayout>
#include <QButtonGroup>
#include <QGroupBox>
#include <QPushButton>
#include <QActionGroup>
#include <QPixmap>
#include <QScopedValueRollback>

namespace {
class ExposureSelectionSignalGuard
{
    public:
        explicit ExposureSelectionSignalGuard(TupExposureTable *table) : m_table(table), m_previous(false)
        {
            if (m_table) {
                m_previous = m_table->selectionSignalSuppressed();
                m_table->setSelectionSignalSuppressed(true);
            }
        }

        ~ExposureSelectionSignalGuard()
        {
            if (m_table)
                m_table->setSelectionSignalSuppressed(m_previous);
        }

    private:
        TupExposureTable *m_table;
        bool m_previous;
};
}

TupExposureSheet::TupExposureSheet(QWidget *parent, TupProject *work) : TupModuleWidgetBase(parent, "Exposure Sheet")
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet()]";
    #endif

    project = work;
    currentExposureTable = nullptr;
    localRequest = false;
    previousScene = 0;
    previousLayer = 0;
    copiedSceneIndex = -1;
    handlingFrameResponse = false;
    hasLastSelectRequest = false;
    lastSelectScene = -1;
    lastSelectLayer = -1;
    lastSelectFrame = -1;
    localSceneMove = false;
    audioScrubbingEnabled = false;
    scrubFrame = -1;

    setWindowTitle(tr("Exposure Sheet"));
    setWindowIcon(QPixmap(ICONS_DIR + "exposure_sheet.png"));

    QList<TupProjectActionBar::Action> generalActions;
    generalActions << TupProjectActionBar::InsertLayer << TupProjectActionBar::DuplicateLayer
                   << TupProjectActionBar::RemoveLayer;
    generalActions << TupProjectActionBar::MoveLayerLeft << TupProjectActionBar::MoveLayerRight;
    generalActions << TupProjectActionBar::Separator;
    generalActions << TupProjectActionBar::InsertScene << TupProjectActionBar::DuplicateScene
                   << TupProjectActionBar::RemoveScene;
    generalActions << TupProjectActionBar::MoveSceneLeft << TupProjectActionBar::MoveSceneRight;

    topActionBar = new TupProjectActionBar(QString("Exposure"), generalActions);

    connect(topActionBar, SIGNAL(actionSelected(int)), this, SLOT(applyAction(int)));
    addChild(topActionBar, Qt::AlignHCenter);

    QList<TupProjectActionBar::Action> frameActions;
    frameActions << TupProjectActionBar::InsertFrame
                 << TupProjectActionBar::DuplicateFrame
                 << TupProjectActionBar::RemoveFrame;

    frameActions << TupProjectActionBar::Separator;

    frameActions << TupProjectActionBar::MoveFrameBackward
                 << TupProjectActionBar::MoveFrameForward
                 << TupProjectActionBar::ReverseFrameSelection;

    frameActions << TupProjectActionBar::Separator;

    frameActions << TupProjectActionBar::CopyFrame;
    frameActions << TupProjectActionBar::PasteFrame;

    bottomActionBar = new TupProjectActionBar(QString("Exposure"), frameActions);

    connect(bottomActionBar, SIGNAL(actionSelected(int)), this, SLOT(applyAction(int)));
    addChild(bottomActionBar, Qt::AlignHCenter);

    scenesContainer = new TupExposureSceneTabWidget(this);
    connect(scenesContainer, SIGNAL(currentChanged(int)), this, SLOT(requestChangeScene(int)));
    connect(scenesContainer, SIGNAL(layerOpacityChanged(double)), this, SLOT(requestUpdateLayerOpacity(double)));
    connect(scenesContainer, SIGNAL(sceneRenameRequested(int)), this, SLOT(showRenameSceneDialog(int)));
    connect(scenesContainer, SIGNAL(sceneMoved(int,int)), this, SLOT(requestSceneMove(int,int)));
    connect(scenesContainer, SIGNAL(audioScrubbingToggled(bool)), this, SLOT(setAudioScrubbing(bool)));

    addChild(scenesContainer);
    createMenuForAFrame();
    // createMenuForSelection();

    QPair<int, int> dimension = TAlgorithm::screenDimension();
    int screenWidth = dimension.first;
    if (screenWidth > HD_WIDTH)
        setMinimumWidth(FIT_EXPOSURESHEET_WIDTH(screenWidth));
}

TupExposureSheet::~TupExposureSheet()
{
    #ifdef TUP_DEBUG
        qDebug() << "[~TupExposureSheet()]";
    #endif

    delete project;
    delete scenesContainer;
    delete currentExposureTable;
    delete topActionBar;
    delete bottomActionBar;
    delete singleMenu;

    framesList.clear();
    statesList.clear();
    frameSelection.clear();
}

void TupExposureSheet::createMenuForAFrame()
{
    singleMenu = new QMenu(tr("actions"));
    QMenu *insertMenu = new QMenu(tr("Insert"));

    QAction *insertOne = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("1 frame"), this); 
    insertOne->setIconVisibleInMenu(true);
    insertMenu->addAction(insertOne);

    QAction *insertFive = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("5 frames"), this);                        
    insertFive->setIconVisibleInMenu(true);
    insertMenu->addAction(insertFive);

    QAction *insertTen = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("10 frames"), this);
    insertTen->setIconVisibleInMenu(true);
    insertMenu->addAction(insertTen);

    QAction *insertTwenty = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("20 frames"), this);
    insertTwenty->setIconVisibleInMenu(true);
    insertMenu->addAction(insertTwenty);

    QAction *insertFifty = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("50 frames"), this);
    insertFifty->setIconVisibleInMenu(true);
    insertMenu->addAction(insertFifty);

    QAction *insertHundred = new QAction(QIcon(THEME_DIR + "icons/add_frame.png"), tr("100 frames"), this);
    insertHundred->setIconVisibleInMenu(true);
    insertMenu->addAction(insertHundred);

    connect(insertMenu, SIGNAL(triggered(QAction*)), this, SLOT(insertFramesFromMenu(QAction*)));

    singleMenu->addMenu(insertMenu);

    QAction *removeAction = new QAction(QIcon(THEME_DIR + "icons/remove_frame.png"), tr("Remove frame"), this);
    removeAction->setIconVisibleInMenu(true);
    singleMenu->addAction(removeAction);
    connect(removeAction, SIGNAL(triggered()), this, SLOT(removeFrame()));

    QAction *clearAction = new QAction(QIcon(THEME_DIR + "icons/new.png"), tr("Clear frame"), this);
    clearAction->setIconVisibleInMenu(true);
    singleMenu->addAction(clearAction);
    connect(clearAction, SIGNAL(triggered()), this, SLOT(clearFrame()));

    QAction *copyAction = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("Copy frame"), this);
    copyAction->setIconVisibleInMenu(true);
    singleMenu->addAction(copyAction);
    connect(copyAction, SIGNAL(triggered()), this, SLOT(requestCopyFrameSelection()));

    QAction *pasteAction = new QAction(QIcon(THEME_DIR + "icons/paste.png"), tr("Paste frame"), this);
    pasteAction->setIconVisibleInMenu(true);
    singleMenu->addAction(pasteAction);
    connect(pasteAction, SIGNAL(triggered()), this, SLOT(requestPasteSelectionInCurrentFrame()));

    /* SQA: Feature temporarily disabled
    QMenu *timeLineMenu = new QMenu(tr("Copy TL forward"));

    QAction *copyTLOnce = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("1 time"), this);
    copyTLOnce->setIconVisibleInMenu(true);
    timeLineMenu->addAction(copyTLOnce);

    QAction *copyTLTwice = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("2 times"), this);
    copyTLTwice->setIconVisibleInMenu(true);
    timeLineMenu->addAction(copyTLTwice);

    QAction *copyTLThird = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("3 times"), this);
    copyTLThird->setIconVisibleInMenu(true);
    timeLineMenu->addAction(copyTLThird);

    QAction *copyTLFourth = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("4 times"), this);
    copyTLFourth->setIconVisibleInMenu(true);
    timeLineMenu->addAction(copyTLFourth);

    QAction *copyTLFifth = new QAction(QIcon(THEME_DIR + "icons/copy.png"), tr("5 times"), this);
    copyTLFifth->setIconVisibleInMenu(true);
    timeLineMenu->addAction(copyTLFifth);
    connect(timeLineMenu, SIGNAL(triggered(QAction *)), this, SLOT(copyTimeLineFromMenu(QAction*)));

    singleMenu->addMenu(timeLineMenu);
    */

    connect(singleMenu, SIGNAL(triggered(QAction *)), this, SLOT(actionTriggered(QAction*)));
}

/* SQA:: Check if it's possible to use a pop up menu for multiple frames selection
void TupExposureSheet::createMenuForSelection()
{
    multipleMenu = new QMenu(tr("actions"));

    QAction *removeAction = new QAction(QIcon(THEME_DIR + "icons/remove_frame.png"), tr("Remove frames"), this);
    removeAction->setIconVisibleInMenu(true);
    multipleMenu->addAction(removeAction);
    connect(removeAction, SIGNAL(triggered()), this, SLOT(removeFrame()));
}
*/

void TupExposureSheet::addScene(int sceneIndex, const QString &name, bool preserveSelection)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::addScene()] - index ->"
                 << sceneIndex << " - name ->" << name;
    #endif

    TupScene *tupScene = project->sceneAt(sceneIndex);
    int fps = tupScene->getFPS();
    TupExposureTable *scene = new TupExposureTable(fps);
    scene->setSinglePopUpMenu(singleMenu);

    connect(scene, SIGNAL(frameUsed(int,int)), this, SLOT(insertFrame(int,int)));
    connect(scene, SIGNAL(frameRenamed(int, int, const QString &)), this, SLOT(renameFrame(int, int, const QString &)));
    connect(scene, SIGNAL(frameSelected(int,int)), SLOT(selectFrame(int,int)));
    connect(scene, SIGNAL(selectionCopied()), SLOT(requestCopyFrameSelection())); 
    connect(scene, SIGNAL(selectionPasted()), SLOT(requestPasteSelectionInCurrentFrame()));
    connect(scene, SIGNAL(selectionRemoved()), SLOT(removeFrame()));
    connect(scene, SIGNAL(frameExtended(int,int)), SLOT(extendFrameForward(int,int)));

    connect(scene, SIGNAL(layerNameChanged(int, const QString &)), this, SLOT(requestRenameLayer(int, const QString &)));
    connect(scene, SIGNAL(layerMoved(int,int)), this, SLOT(moveLayer(int,int)));
    connect(scene, SIGNAL(layerVisibilityChanged(int,bool)), this, SLOT(changeLayerVisibility(int,bool)));
    connect(scene, SIGNAL(newPerspective(UIView)), this, SIGNAL(newPerspective(UIView)));

    scenesContainer->addScene(sceneIndex, name, scene, preserveSelection);
}

void TupExposureSheet::renameScene(int sceneIndex, const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::renameScene()] - sceneIndex ->" << sceneIndex;
        qDebug() << "[TupExposureSheet::renameScene()] - name ->" << name;
    #endif

    scenesContainer->renameScene(sceneIndex, name);
}

void TupExposureSheet::applyAction(int action)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::applyAction()] - action ->" << action;
    #endif

    currentExposureTable = scenesContainer->getCurrentExposureTable();
    if (!currentExposureTable) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::applyAction()] - No layer view!";
        #endif

        return;
    }

    // SQA: Refactor scene, layer and frame index variables. Set them before the switch
    // i.e. int sceneIndex = scenesContainer->currentIndex();

    switch (action) {
        case TupProjectActionBar::InsertFrame:
        {
            insertFrames(1);
        }
        break;

        case TupProjectActionBar::DuplicateFrame:
        {
            extendFrameForward(currentExposureTable->currentLayer(), currentExposureTable->currentFrame());
        }
        break;

        case TupProjectActionBar::RemoveFrame:
        {
            localRequest = true;
            QList<int> coords = currentExposureTable->currentSelection();

            if (coords.count() == 4) {
                int scene = scenesContainer->currentSceneIndex();
                int layers = coords.at(1) - coords.at(0) + 1;
                int frames = coords.at(3) - coords.at(2) + 1;

                QString flags = "";
                for (int i=coords.at(0); i<=coords.at(1); i++) {
                    if (currentExposureTable->framesCountAtLayer(i) > frames)
                        flags += "0,";
                    else
                        flags += "1,";
                }
                flags.chop(1);

                QString selection = QString::number(layers) + "," + QString::number(frames) + ":" + flags;
                TupProjectRequest request = TupRequestBuilder::createFrameRequest(scene, coords.at(0), coords.at(2),
                                                                                  TupProjectRequest::RemoveSelection, selection);
                emit requestTriggered(&request);
            }
        }
        break;

        case TupProjectActionBar::MoveFrameBackward:
            {
                int frameIndex = currentExposureTable->currentFrame();
                if (frameIndex > 0) {
                    TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                currentExposureTable->currentLayer(),  frameIndex,
                                                TupProjectRequest::Exchange, currentExposureTable->currentFrame()-1);
                    emit requestTriggered(&request);
                 }
            }
        break;

        case TupProjectActionBar::MoveFrameForward:
            {
                int origin = currentExposureTable->currentFrame();
                int destination = currentExposureTable->currentFrame() + 1;
                if (destination == currentExposureTable->framesCountAtCurrentLayer())
                    insertFrames(1);

                TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                            currentExposureTable->currentLayer(), origin,
                                            TupProjectRequest::Exchange, destination);
                emit requestTriggered(&request);
            }
        break;

        case TupProjectActionBar::ReverseFrameSelection:
            {
                QList<int> coords = currentExposureTable->currentSelection();
                if (coords.count() == 4) {
                    if (coords.at(1) != coords.at(3)) {
                        QString selection = QString::number(coords.at(0)) + "," + QString::number(coords.at(1)) + ","
                                            + QString::number(coords.at(2)) + "," + QString::number(coords.at(3));
                        TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                                       currentExposureTable->currentLayer(),
                                                                       currentExposureTable->currentFrame(),
                                                                       TupProjectRequest::ReverseSelection, selection);
                        emit requestTriggered(&request);
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupExposureSheet::applyAction()] - Selection must include at least 2 frames of the same layer";
                        #endif
                    }
                }
            }
        break;

        case TupProjectActionBar::CopyFrame:
            {
                requestCopyFrameSelection();
            }
        break;

        case TupProjectActionBar::PasteFrame:
            {
                requestPasteSelectionInCurrentFrame();
            }
        break;

        case TupProjectActionBar::InsertLayer:
            {
                int layer = currentExposureTable->columnCount();
                TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(),
                                                                                   layer, TupProjectRequest::Add, tr("Layer %1").arg(layer + 1));
                emit requestTriggered(&request);

                int framesNum = currentExposureTable->usedFrames(currentExposureTable->currentColumn());
                for (int i=0;i < framesNum;i++) {
                     request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(), layer, i,
                                                                     TupProjectRequest::Add, tr("Frame"));
                     emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::DuplicateLayer:
            {
                int sceneIndex = scenesContainer->currentSceneIndex();
                int layerIndex = currentExposureTable->currentLayer();
                TupProjectRequest request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex,
                                                                                  TupProjectRequest::Duplicate);
                emit requestTriggered(&request);
            }
        break;

        case TupProjectActionBar::RemoveLayer:
            {
                TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(),
                                                                                  currentExposureTable->currentLayer(),
                                                                                  TupProjectRequest::Remove);
                emit requestTriggered(&request);
            }
        break;

        case TupProjectActionBar::MoveLayerLeft:
            {
                int currentLayer = currentExposureTable->currentLayer();
                if (currentLayer > 0) {
                    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(),
                                                                                      currentLayer,
                                                                                      TupProjectRequest::Move, currentLayer - 1);
                    emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::MoveLayerRight:
            {
                int currentLayer = currentExposureTable->currentLayer();
                int totalLayers = currentExposureTable->columnCount();
                if (currentLayer < totalLayers - 1) {
                    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(),
                                                                                      currentLayer,
                                                                                      TupProjectRequest::Move, currentLayer + 1);
                    emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::InsertScene:
            {
                int sceneTarget = scenesContainer->count();
                QString sceneName = tr("Scene %1").arg(sceneTarget + 1);
                TupSceneNameDialog *dialog = new TupSceneNameDialog(TupSceneNameDialog::Add, sceneName);
                if (dialog->exec() == QDialog::Accepted) {
                    sceneName = dialog->getSceneName();
                    TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneTarget, TupProjectRequest::Add, sceneName);
                    emit requestTriggered(&request);

                    request = TupRequestBuilder::createLayerRequest(sceneTarget, 0, TupProjectRequest::Add, tr("Layer 1"));
                    emit requestTriggered(&request);

                    request = TupRequestBuilder::createFrameRequest(sceneTarget, 0, 0, TupProjectRequest::Add, tr("Frame"));
                    emit requestTriggered(&request);

                    request = TupRequestBuilder::createSceneRequest(sceneTarget, TupProjectRequest::Select);
                    emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::DuplicateScene:
            {
                TupProjectRequest request = TupRequestBuilder::createSceneRequest(scenesContainer->currentSceneIndex(),
                                                                                  TupProjectRequest::Duplicate,
                                                                                  TAlgorithm::refactorDuplicatedSceneName(scenesContainer->currentSceneName()));
                emit requestTriggered(&request);
            }
        break;

        case TupProjectActionBar::RemoveScene:
            {
                int scenesTotal = scenesContainer->count();
                int sceneIndex = scenesContainer->currentSceneIndex();

                TupProjectRequest request;
                if (scenesTotal > 1) {
                    request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Remove);
                    emit requestTriggered(&request);

                    QString selection = "0,0,0,0";
                    request = TupRequestBuilder::createFrameRequest(qMax(0, sceneIndex - 1), 0, 0, TupProjectRequest::Select, selection);
                    emit requestTriggered(&request);
                } else {
                    request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Reset, tr("Scene 1"));
                    emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::MoveSceneLeft:
            {
                int sceneIndex = scenesContainer->currentSceneIndex();
                if (sceneIndex > 0 && scenesContainer->count() > 1) {
                    TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Move, sceneIndex - 1);
                    emit requestTriggered(&request);
                }
            }
        break;

        case TupProjectActionBar::MoveSceneRight:
            {
                int sceneIndex = scenesContainer->currentSceneIndex();
                int scenesTotal = scenesContainer->count();
                if (sceneIndex < scenesTotal - 1 && scenesTotal > 1) {
                    TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Move, sceneIndex + 1);
                    emit requestTriggered(&request);
                }
            }
        break;
    }
}

void TupExposureSheet::setCurrentScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::setCurrentScene()] - sceneIndex ->" << sceneIndex;
    #endif

    if (scenesContainer->isExposureTableIndexValid(sceneIndex)) {
        scenesContainer->blockSignals(true);
            scenesContainer->setCurrentSceneIndex(sceneIndex);
            currentExposureTable = scenesContainer->getExposureTable(sceneIndex);
        scenesContainer->blockSignals(false);
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::setCurrentScene()] - Invalid scene index ->" << sceneIndex;
            qDebug() << "[TupExposureSheet::setCurrentScene()] - Scenes total ->" << scenesContainer->count();
        #endif
    }
}

void TupExposureSheet::restoreRecoverySelection(int sceneIndex, int layerIndex, int frameIndex)
{
    if (!scenesContainer || !scenesContainer->isExposureTableIndexValid(sceneIndex))
        return;

    setCurrentScene(sceneIndex);
    TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex);
    if (!table || layerIndex < 0 || layerIndex >= table->layersCount())
        return;

    const int lastFrame = table->framesCountAtLayer(layerIndex) - 1;
    if (lastFrame < 0)
        return;

    frameIndex = qBound(0, frameIndex, lastFrame);
    const QString selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + ","
                              + QString::number(frameIndex) + "," + QString::number(frameIndex);

    table->blockSignals(true);
    table->selectFrame(layerIndex, frameIndex, selection);
    table->blockSignals(false);
    table->updateSceneView(layerIndex, frameIndex);

    previousScene = sceneIndex;
    previousLayer = layerIndex;
    updateLayerOpacity(sceneIndex, layerIndex);
}

void TupExposureSheet::requestChangeScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::requestChangeScene()] - sceneIndex ->"
                 << sceneIndex;
    #endif

    // if (!movingTab) {
        if (scenesContainer->count() > 1) {
            TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Select);
            emit localRequestTriggered(&request);
            emit sceneChanged(sceneIndex);
        }
    // }
}

void TupExposureSheet::requestSceneMove(int from, int to)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::requestSceneMove()] - from ->" << from;
        qDebug() << "[TupExposureSheet::requestSceneMove()] - to ->" << to;
    #endif

    if (scenesContainer->count() > 1) {
        localSceneMove = true;
        TupProjectRequest request = TupRequestBuilder::createSceneRequest(to, TupProjectRequest::Move, from);
        emit requestTriggered(&request);
    }
}

void TupExposureSheet::requestCopyFrameSelection()
{
    QList<int> coords = currentExposureTable->currentSelection();
    if (coords.count() == 4) {
        QString selection = QString::number(coords.at(0)) + "," + QString::number(coords.at(1)) + ","
                            + QString::number(coords.at(2)) + "," + QString::number(coords.at(3));
        frameSelection = selection;
        copiedSceneIndex = scenesContainer->currentSceneIndex();

        TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                       currentExposureTable->currentLayer(),
                                                       currentExposureTable->currentFrame(),
                                                       TupProjectRequest::CopySelection, selection);
        emit requestTriggered(&request);
    }
}

void TupExposureSheet::requestPasteSelectionInCurrentFrame()
{
    if (!framesList.isEmpty() && !frameSelection.isEmpty()) {
        int sourceScene = copiedSceneIndex;
        if (sourceScene < 0)
            sourceScene = scenesContainer->currentSceneIndex();
        QString pasteSelection = QString::number(sourceScene) + "," + frameSelection;
        TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                       currentExposureTable->currentLayer(),
                                                       currentExposureTable->currentFrame(),
                                                       TupProjectRequest::PasteSelection,
                                                       pasteSelection);
        emit requestTriggered(&request);
    }
}

void TupExposureSheet::requestExtendCurrentFrame(int times)
{
    int sceneIndex = scenesContainer->currentSceneIndex();
    
    // Check if multiple layers are selected at the same frame index
    QList<int> coords = currentExposureTable->currentSelection();
    if (coords.count() == 4) {
        int firstLayer = coords.at(0);
        int lastLayer = coords.at(1);
        int firstFrame = coords.at(2);
        int lastFrame = coords.at(3);
        
        // Only extend multiple layers if they're all at the same frame index
        if (firstFrame == lastFrame && firstLayer != lastLayer) {
            // Extend frame for each selected layer (iterate in reverse to maintain indices)
            for (int layer = lastLayer; layer >= firstLayer; layer--) {
                TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layer, firstFrame,
                                                                                  TupProjectRequest::Extend, times);
                emit requestTriggered(&request);
            }
            return;
        }
    }
    
    // Single layer case
    TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex,
                                                   currentExposureTable->currentLayer(),
                                                   currentExposureTable->currentFrame(),
                                                   TupProjectRequest::Extend, times);
    emit requestTriggered(&request);
}

void TupExposureSheet::insertFrame(int layerIndex, int frameIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::insertFrame()] - frameIndex ->" << frameIndex << " - layerIndex ->" << layerIndex;
    #endif

    TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                   layerIndex, frameIndex, TupProjectRequest::Add, tr("Frame"));
    emit requestTriggered(&request);
}

void TupExposureSheet::renameFrame(int layerIndex, int frameIndex, const QString &name)
{
    TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(), layerIndex, frameIndex,
                                                   TupProjectRequest::Rename, name);
    emit requestTriggered(&request);
}

void TupExposureSheet::selectFrame(int layerIndex, int frameIndex)
{
    if (handlingFrameResponse)
        return;

    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::selectFrame()] - sceneIndex, layerIndex, frameIndex ->"
                 << scenesContainer->currentSceneIndex() << layerIndex << "," << frameIndex;
        qDebug() << "[TupExposureSheet::selectFrame()] - scene name ->"
                 << scenesContainer->currentSceneName();
    #endif

    QString selection = "";
    QList<int> coords = currentExposureTable->currentSelection();

    if (coords.count() == 4) {
        if ((layerIndex >= coords.at(0) && layerIndex <= coords.at(1)) && 
            (frameIndex >= coords.at(2) && frameIndex <= coords.at(3))) {
            selection = QString::number(coords.at(0)) + "," + QString::number(coords.at(1)) + "," 
                        + QString::number(coords.at(2)) + "," + QString::number(coords.at(3));
        } else {
            selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + "," 
                        + QString::number(frameIndex) + "," + QString::number(frameIndex);  
        }
    } else {
        selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + ","
                    + QString::number(frameIndex) + "," + QString::number(frameIndex);
    }

    const int sceneIndex = scenesContainer->currentSceneIndex();

    TupProjectRequest request = TupRequestBuilder::createFrameRequest(scenesContainer->currentSceneIndex(),
                                                   layerIndex, frameIndex, TupProjectRequest::Select,
                                                   selection);

    // Drop response echoes that keep re-sending the same selection block.
    if (hasLastSelectRequest
            && lastSelectScene == sceneIndex
            && lastSelectLayer == layerIndex
            && lastSelectSelection == selection) {
        if (frameIndex == lastSelectFrame)
            return;

        if (coords.count() == 4) {
            const int first = coords.at(2);
            const int last = coords.at(3);
            const bool currentInside = frameIndex >= first && frameIndex <= last;
            const bool previousInside = lastSelectFrame >= first && lastSelectFrame <= last;
            if (currentInside && previousInside)
                return;
        }
    }

    emit localRequestTriggered(&request);

    hasLastSelectRequest = true;
    lastSelectScene = sceneIndex;
    lastSelectLayer = layerIndex;
    lastSelectFrame = frameIndex;
    lastSelectSelection = selection;

    // Audio scrubbing: play sound at frame when enabled
    if (audioScrubbingEnabled && frameIndex != scrubFrame) {
        scrubFrame = frameIndex;
        emit playSoundAt(sceneIndex, frameIndex);
    }
}

void TupExposureSheet::removeFrame()
{
    topActionBar->emitActionSelected(TupProjectActionBar::RemoveFrame);
}

void TupExposureSheet::extendFrameForward(int layerIndex, int frameIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::extendFrameForward()]";
    #endif

    int sceneIndex = scenesContainer->currentSceneIndex();
    
    // Check if multiple layers are selected at the same frame index
    QList<int> coords = currentExposureTable->currentSelection();
    if (coords.count() == 4) {
        int firstLayer = coords.at(0);
        int lastLayer = coords.at(1);
        int firstFrame = coords.at(2);
        int lastFrame = coords.at(3);
        
        // Only extend multiple layers if they're all at the same frame index
        if (firstFrame == lastFrame && firstLayer != lastLayer) {
            #ifdef TUP_DEBUG
                qDebug() << "[TupExposureSheet::extendFrameForward()] - Extending frame" 
                         << firstFrame << "across layers" << firstLayer << "to" << lastLayer;
            #endif
            
            // Extend frame for each selected layer (iterate in reverse to maintain indices)
            for (int layer = lastLayer; layer >= firstLayer; layer--) {
                TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layer, firstFrame,
                                                                                  TupProjectRequest::Extend, 1);
                emit requestTriggered(&request);
            }
            return;
        }
    }
    
    // Single layer case - use provided indices
    TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, frameIndex,
                                                                      TupProjectRequest::Extend, 1);
    emit requestTriggered(&request);
}

void TupExposureSheet::changeLayerVisibility(int layerIndex, bool visibility)
{
    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(), layerIndex,
                                                   TupProjectRequest::View, visibility);
    emit localRequestTriggered(&request);
}

void TupExposureSheet::requestRenameLayer(int layerIndex, const QString & name)
{
    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(), layerIndex,
                                                   TupProjectRequest::Rename, name);
    emit requestTriggered(&request);
}

void TupExposureSheet::moveLayer(int oldIndex, int newIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::moveLayer()] - oldIndex ->"
                 << oldIndex << " - newIndex ->" << newIndex;
    #endif

    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(), oldIndex,
                                                   TupProjectRequest::Move, newIndex);
    emit requestTriggered(&request);
}

void TupExposureSheet::actionTriggered(QAction *action)
{
    bool ok;
    int id = action->data().toInt(&ok);

    if (ok)
        applyAction(id);
}

void TupExposureSheet::closeAllScenes()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::closeAllScenes()]";
    #endif

    blockSignals(true);
        currentExposureTable = nullptr;
        scenesContainer->removeAllTabs();
    blockSignals(false);
}

void TupExposureSheet::sceneResponse(TupSceneResponse *response)
{
    int sceneIndex = response->getSceneIndex();

    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::sceneResponse()] - action ->" << response->getAction();
        qDebug() << "[TupExposureSheet::sceneResponse()] - sceneIndex ->" << sceneIndex;
    #endif

    switch(response->getAction()) {
        case TupProjectRequest::Add:
            {
                if (response->getMode() == TupProjectResponse::Do) {
                    // Pass external flag to preserve selection when scene is added by remote user
                    addScene(sceneIndex, response->getArg().toString(), response->external());

                    return;
                }

                if (response->getMode() == TupProjectResponse::Redo || response->getMode() == TupProjectResponse::Undo) {
                    TupScene *scene = project->sceneAt(sceneIndex);
                    if (scene)
                        scenesContainer->restoreScene(sceneIndex, scene->getSceneName());

                    return;
                }
            }
        break;
        case TupProjectRequest::Duplicate:
        {
            if (response->getMode() == TupProjectResponse::Do) {
                TupScene *scene = project->sceneAt(sceneIndex + 1);
                if (scene) {
                    TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex + 1);
                    QList<TupLayer *> layers = scene->getLayers();
                    int i = 0;
                    foreach(TupLayer *layer, layers) {
                        QList<TupFrame *> frames = layer->getFrames();
                        int j = 0;
                        foreach(TupFrame *frame, frames) {
                            if (!frame->isEmpty())
                                table->updateFrameState(i, j, TupExposureTable::Used);
                            j++;
                        }
                        i++;
                    }
                }

                return;
            }

            if (response->getMode() == TupProjectResponse::Redo) {
                scenesContainer->restoreScene(sceneIndex + 1, response->getArg().toString());

                return;
            }

            if (response->getMode() == TupProjectResponse::Undo) {
                scenesContainer->removeScene(sceneIndex + 1, true);

                return;
            }
        }
        break;
        case TupProjectRequest::Remove:
            {
                scenesContainer->removeScene(sceneIndex, true);

                const int scenesTotal = scenesContainer->count();
                if (scenesTotal > 0)
                    setCurrentScene(qBound(0, sceneIndex, scenesTotal - 1));

                return;
            }
        break;
        case TupProjectRequest::Reset:
            {
                if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                    scenesContainer->removeScene(sceneIndex, true);
                    addScene(sceneIndex, tr("Scene %1").arg(sceneIndex + 1));

                    setCurrentScene(sceneIndex);
                    currentExposureTable->insertLayer(0, tr("Layer 1"));
                    currentExposureTable->insertFrame(0, 0, tr("Frame"), false);

                    currentExposureTable->blockSignals(true);
                        currentExposureTable->selectFrame(0, 0);
                    currentExposureTable->blockSignals(false);

                    return;
                }

                if (response->getMode() == TupProjectResponse::Undo) {
                    scenesContainer->removeScene(sceneIndex, false);
                    scenesContainer->restoreScene(sceneIndex, response->getArg().toString());

                    setCurrentScene(sceneIndex);

                    currentExposureTable->blockSignals(true);
                        currentExposureTable->selectFrame(0, 0);
                    currentExposureTable->blockSignals(false);

                    return;
                }
            }
        break;
        case TupProjectRequest::Move:
            {
                int newIndex = response->getArg().toInt();
                if (!localSceneMove) {
                    scenesContainer->moveScene(sceneIndex, newIndex);
                    currentExposureTable = scenesContainer->getExposureTable(newIndex);
                } else {
                    localSceneMove = false;
                    scenesContainer->swapExposureTables(sceneIndex, newIndex);
                }

                return;
            }
        break;
        /*
        case TupProjectRequest::Lock:
            {
            }
        break;
        */
        case TupProjectRequest::Rename:
            {
                renameScene(sceneIndex, response->getArg().toString());

                return;
            }
        break;
        case TupProjectRequest::Select:
            {
                // Skip view change if this request came from another user
                if (response->external())
                    return;

                setCurrentScene(sceneIndex);
                if (currentExposureTable && scenesContainer) {
                    scenesContainer->blockSignals(true);
                        currentExposureTable->selectFrame(0, 0);
                    scenesContainer->blockSignals(false);
                    if (previousScene != sceneIndex) {
                        previousScene = sceneIndex;
                        previousLayer = 0;
                        updateLayerOpacity(sceneIndex, 0);
                    }
                }

                return;
            }
        break;
        default:
            #ifdef TUP_DEBUG
                qDebug() << "[TupExposureSheet::sceneResponse()] - Unknown action ->" << response->getAction();
            #endif
        break;
    }
}

void TupExposureSheet::layerResponse(TupLayerResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::layerResponse()] - action ->" << response->getAction();
    #endif

    int sceneIndex = response->getSceneIndex();
    TupExposureTable *framesTable = scenesContainer->getExposureTable(sceneIndex);

    if (framesTable) {
        int layerIndex = response->getLayerIndex();
        switch (response->getAction()) {
            case TupProjectRequest::Add:
                {
                    if (response->getMode() == TupProjectResponse::Do) {
                        framesTable->insertLayer(layerIndex, response->getArg().toString());
                        return;
                    }

                    if (response->getMode() == TupProjectResponse::Redo || response->getMode() == TupProjectResponse::Undo) {
                        TupScene *scene = project->sceneAt(sceneIndex);
                        if (scene) {
                            TupLayer *layer = scene->layerAt(layerIndex);
                            if (layer) {
                                framesTable->insertLayer(layerIndex, layer->getLayerName());
                                QList<TupFrame *> frames = layer->getFrames();
                                int total = frames.count();
                                for(int i=0; i<total; i++) {
                                    TupFrame *frame = frames.at(i);
                                    framesTable->insertFrame(layerIndex, i, frame->getFrameName(), response->external());
                                    if (!frame->isEmpty())
                                        framesTable->updateFrameState(layerIndex, i, TupExposureTable::Used);
                                }
                            }
                        }

                        return;
                    }
                }
            break;
            case TupProjectRequest::Remove:
                {
                    framesTable->removeLayer(layerIndex);
                    TupScene *scene = project->sceneAt(sceneIndex);
                    if (scene) {
                        int index = layerIndex;
                        if (layerIndex == scene->layersCount())
                            index--;
                        updateLayerOpacity(sceneIndex, index);
                    }
                }
            break;
            case TupProjectRequest::Duplicate:
                {
                    TupScene *scene = project->sceneAt(sceneIndex);
                    if (scene) {
                        int newLayerIndex = layerIndex + 1;
                        TupLayer *layer = scene->layerAt(newLayerIndex);
                        if (layer) {
                            framesTable->insertLayer(newLayerIndex, layer->getLayerName());
                            QList<TupFrame *> frames = layer->getFrames();
                            int total = frames.count();
                            for (int i = 0; i < total; i++) {
                                TupFrame *frame = frames.at(i);
                                framesTable->insertFrame(newLayerIndex, i, frame->getFrameName(), response->external());
                                if (!frame->isEmpty())
                                    framesTable->updateFrameState(newLayerIndex, i, TupExposureTable::Used);
                            }
                        }
                    }
                }
            break;
            case TupProjectRequest::Move:
                {
                    int newLayerIndex = response->getArg().toInt();
                    framesTable->moveLayer(layerIndex, newLayerIndex);
                    previousLayer = newLayerIndex;
                }
            break;
            case TupProjectRequest::Rename:
                {
                    framesTable->setLayerName(layerIndex, response->getArg().toString());
                }
            break;
            /*
            case TupProjectRequest::Lock:
                {
                    framesTable->setLockLayer(layerIndex, response->arg().toBool());
                }
            */
            case TupProjectRequest::Select:
                {
                    setCurrentScene(sceneIndex);
                    framesTable->blockSignals(true);
                    framesTable->selectFrame(layerIndex, 0);
                    framesTable->blockSignals(false);

                    if ((previousScene != sceneIndex) || (previousLayer != layerIndex)) {
                        previousScene = sceneIndex;
                        previousLayer = layerIndex;
                        updateLayerOpacity(sceneIndex, layerIndex);
                    }
                }
            break;
            case TupProjectRequest::View:
                {
                    framesTable->setLayerVisibility(layerIndex, response->getArg().toBool());
                }
            break;
            case TupProjectRequest::UpdateOpacity:
                {
                    updateLayerOpacity(sceneIndex, layerIndex);
                    if (response->getMode() == TupProjectResponse::Undo || response->getMode() == TupProjectResponse::Redo) {
                        QString layer = QString::number(layerIndex);
                        framesTable->selectFrame(layerIndex, 0, layer + "," + layer + ",0,0");
                    }
                }
            break;
            case TupProjectRequest::RemoveLipSync:
                {
                    TupScene *scene = project->sceneAt(sceneIndex);
                    if (scene) {
                        TupLayer *layer = scene->layerAt(layerIndex);
                        if (layer) {
                            int total = layer->framesCount();
                            for (int i=0; i<total; i++) {
                                 TupFrame *frame = layer->frameAt(i);
                                 if (frame->isEmpty()) 
                                     currentExposureTable->updateFrameState(layerIndex, i, TupExposureTable::Empty);
                            }
                        }
                    }
                }
            break;
            default:
                #ifdef TUP_DEBUG
                    qDebug() << "[TupExposureSheet::layerResponse()] - Layer option undefined! ->"
                             << response->getAction();
                #endif
            break;
        }
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::layerResponse()] - Scene index invalid ->"
                     << sceneIndex;
        #endif
    }
}

void TupExposureSheet::frameResponse(TupFrameResponse *response)
{
    int sceneIndex = response->getSceneIndex();

    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::frameResponse()] - action ->" << response->getAction();
        // qDebug() << "[TupExposureSheet::frameResponse()] - sceneIndex ->" << sceneIndex;
    #endif

    TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex);
    if (table) {
        ExposureSelectionSignalGuard selectionGuard(table);
        QScopedValueRollback<bool> frameResponseGuard(handlingFrameResponse, true);

        int layerIndex = response->getLayerIndex();
        int frameIndex = response->getFrameIndex();

        /*
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::frameResponse()] - sceneIndex ->" << sceneIndex;
            qDebug() << "[TupExposureSheet::frameResponse()] - layerIndex ->" << layerIndex;
            qDebug() << "[TupExposureSheet::frameResponse()] - frameIndex ->" << frameIndex;
        #endif
        */

        switch (response->getAction()) {
                case TupProjectRequest::Add:
                  {
                      if (response->getMode() == TupProjectResponse::Do) {
                          table->insertFrame(layerIndex, frameIndex, response->getArg().toString(), response->external());
                          // Only switch scene for local requests (first frame of new scene)
                          if (layerIndex == 0 && frameIndex == 0 && !response->external()) {
                              setCurrentScene(sceneIndex);
                              table->blockSignals(true);
                              table->selectFrame(0, 0);
                              table->blockSignals(false);
                          }

                          return;
                      }

                      if (response->getMode() == TupProjectResponse::Redo || response->getMode() == TupProjectResponse::Undo) {
                          TupScene *scene = project->sceneAt(sceneIndex);
                          if (scene) {
                              TupLayer *layer = scene->layerAt(layerIndex);
                              if (layer) {
                                  TupFrame *frame = layer->frameAt(frameIndex);
                                  if (frame) {
                                      table->insertFrame(layerIndex, frameIndex, frame->getFrameName(), response->external());
                                      if (!frame->isEmpty())
                                          table->updateFrameState(layerIndex, frameIndex, TupExposureTable::Used);
                                  }
                              }
                          }

                          return;
                      }
                  }
                break;
                case TupProjectRequest::Remove:
                  {
                     if (response->getMode() == TupProjectResponse::Do) {
                         // Handle external request - another user removed a frame
                         if (response->external()) {
                             int currentLayerIndex = table->currentLayer();
                             int currentFrameIndex = table->currentFrame();
                             int lastFrame = table->framesCountAtCurrentLayer() - 1;
                             int target = frameIndex;

                             if (target == lastFrame) { // Removing last frame from layer
                                 table->removeFrame(layerIndex, target);
                                 if (target <= 0)
                                     table->clearSelection();
                             } else {
                                 // When the item deleted is not the last one
                                 TupScene *scene = project->sceneAt(sceneIndex);
                                 if (scene) {
                                     TupLayer *layer = scene->layerAt(layerIndex);
                                     if (layer) {
                                         for (int index=target+1; index <= lastFrame; index++) {
                                              TupFrame *frame = layer->frameAt(index-1);
                                              TupExposureTable::FrameType type = TupExposureTable::Empty;
                                              if (!frame->isEmpty())
                                                  type = TupExposureTable::Used;
                                              table->updateFrameState(layerIndex, index - 1, type);
                                              QString label = currentExposureTable->frameName(layerIndex, index);
                                              renameFrame(layerIndex, index - 1, label);
                                         }
                                         table->removeFrame(layerIndex, lastFrame);
                                     }
                                 }
                             }

                             // Check if local user's selection needs adjustment - only if same layer
                             if (layerIndex == currentLayerIndex) {
                                 int newLastFrame = table->framesCountAtLayer(layerIndex) - 1;
                                 // If current frame index is now invalid (> newLastFrame), adjust
                                 if (currentFrameIndex > newLastFrame && newLastFrame >= 0)
                                     table->selectFrame(layerIndex, newLastFrame);
                             }
                             return;
                         }

                         if (localRequest) {
                             localRequest = false;
                             table->removeFrame(layerIndex, frameIndex);
                         } else {
                             int lastFrame = table->framesCountAtCurrentLayer() - 1;
                             int target = frameIndex;
                             if (target == lastFrame) { // Removing last frame from layer
                                 table->removeFrame(layerIndex, target);
                                 if (target <= 0)
                                     table->clearSelection();
                             } else {
                                 // When the item deleted is not the last one
                                 TupScene *scene = project->sceneAt(sceneIndex);
                                 if (scene) {
                                     TupLayer *layer = scene->layerAt(layerIndex);
                                     if (layer) {
                                         for (int index=target+1; index <= lastFrame; index++) {
                                              TupFrame *frame = layer->frameAt(index-1);
                                              TupExposureTable::FrameType type = TupExposureTable::Empty;
                                              if (!frame->isEmpty())
                                                  type = TupExposureTable::Used;
                                              table->updateFrameState(layerIndex, index - 1, type);
                                              QString label = currentExposureTable->frameName(layerIndex, index);
                                              renameFrame(layerIndex, index - 1, label);
                                         }
                                         table->removeFrame(layerIndex, lastFrame);
                                     }
                                 }
                             }
                         }

                         return;
                     }

                     if (response->getMode() == TupProjectResponse::Redo || response->getMode() == TupProjectResponse::Undo) {
                         int lastFrame = table->framesCountAtCurrentLayer() - 1;
                         int target = frameIndex;
                         if (target == lastFrame) { // Removing last frame
                             if (frameIndex > 0) {
                                 table->removeFrame(layerIndex, frameIndex);
                                 frameIndex--;
                             }
                             table->selectFrame(layerIndex, frameIndex);
                         } else {
                             table->removeFrame(layerIndex, frameIndex);
                         }

                         return;
                     }
                  }
                break;
                case TupProjectRequest::RemoveSelection: 
                  {
                      QString selection = response->getArg().toString();
                      QStringList blocks = selection.split(":");

                      QStringList params = blocks.at(0).split(",");
                      int layers = params.at(0).toInt();
                      int frames = params.at(1).toInt();
                      QStringList flags = blocks.at(1).split(","); 

                      if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                          removeBlock(table, layerIndex, frameIndex, layers, frames);
                          if (frameIndex <= (table->framesCountAtLayer(layerIndex)-1))
                              table->updateSelection(layerIndex, frameIndex);
                      } else {
                          TupScene *scene = project->sceneAt(sceneIndex);
                          if (scene) {
                              int layersTotal = layerIndex + layers;
                              for (int i=layerIndex,index=0; i<layersTotal; i++,index++) {
                                  TupLayer *layer = scene->layerAt(i);
                                  if (layer) {
                                      bool remove = flags.at(index).toInt();
                                      if (remove)
                                          table->removeFrame(i, 0);
                                      int framesTotal = frameIndex + frames;
                                      for (int j=frameIndex; j<framesTotal; j++) {
                                          TupFrame *frame = layer->frameAt(j);
                                          if (frame) {
                                              table->insertFrame(i, j, tr("Frame"), response->external());
                                              if (!frame->isEmpty())
                                                  table->updateFrameState(i, j, TupExposureTable::Used);
                                          }
                                      }
                                  }
                              }

                              table->selectFrame(layerIndex, frameIndex);
                          }
                      }

                      return;
                  }
                case TupProjectRequest::Reset:
                  {
                      if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                          table->updateFrameState(layerIndex, frameIndex, TupExposureTable::Empty);
                          table->setFrameName(layerIndex, frameIndex, tr("Frame"));
                      } else {
                          TupScene *scene = project->sceneAt(sceneIndex);
                          if (scene) {
                              TupLayer *layer = scene->layerAt(layerIndex);
                              if (layer) {
                                  TupFrame *frame = layer->frameAt(frameIndex);
                                  if (frame) {
                                      TupExposureTable::FrameType state = TupExposureTable::Used;
                                      if (frame->isEmpty())
                                          state = TupExposureTable::Empty;
                                      table->updateFrameState(layerIndex, frameIndex, state);
                                      table->setFrameName(layerIndex, frameIndex, frame->getFrameName());
                                  }
                              }
                          }
                      } 

                      return;
                  }
                case TupProjectRequest::Exchange:
                  {
                      table->exchangeFrame(layerIndex, frameIndex, layerIndex, response->getArg().toInt(), response->external());
                  }
                break;
                /*
                case TupProjectRequest::Move:
                  {
                      // No action required for this specific request
                      return;
                  }
                break;
                */
                case TupProjectRequest::Rename:
                  {
                      table->setFrameName(layerIndex, frameIndex, response->getArg().toString());
                  }
                break;
                case TupProjectRequest::Select:
                  {
                      // Skip selection change if this request came from another user
                      if (response->external())
                          return;

                      table->blockSignals(true);
                      table->selectFrame(layerIndex, frameIndex, response->getArg().toString());
                      table->blockSignals(false);

                      table->updateSceneView(layerIndex, frameIndex);

                      if (previousScene != sceneIndex || previousLayer != layerIndex) {
                          previousScene = sceneIndex;
                          previousLayer = layerIndex;
                          updateLayerOpacity(sceneIndex, layerIndex);
                      }
                  }
                break;
                case TupProjectRequest::Extend:
                  {
                      int times = response->getArg().toInt();
                      if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                          QString frameName = currentExposureTable->frameName(layerIndex, frameIndex);
                          TupExposureTable::FrameType state = currentExposureTable->frameState(layerIndex, frameIndex);

                          for (int i=1; i<=times; i++) {
                              table->insertFrame(layerIndex, frameIndex + i, frameName, response->external());
                              table->updateFrameState(layerIndex, frameIndex + i, state);
                          }

                          table->clearSelection();

                          table->blockSignals(true);
                          table->selectFrame(layerIndex, frameIndex + times);
                          table->blockSignals(false);

                          selectFrame(layerIndex, frameIndex + times);
                      } else {
                          removeBlock(table, layerIndex, frameIndex, 1, times);
                      }
                  }
                break;
                case TupProjectRequest::CopySelection:
                  {
                      if (response->getMode() == TupProjectResponse::Do) {
                          QString selection = response->getArg().toString();
                                                    frameSelection = selection;
                          copiedSceneIndex = sceneIndex;
                          QStringList params = selection.split(",");

                          if (params.count() == 4) {
                              QList<int> coords;
                              foreach(QString item, params) 
                                  coords << item.toInt();

                              framesList.clear();
                              statesList.clear();
                              for (int i=coords.at(0); i<=coords.at(1); i++) {
                                  for (int j=coords.at(2); j<=coords.at(3); j++) {
                                      framesList << table->frameName(i, j);
                                      statesList << table->frameState(i, j);
                                  }
                              }
                          }
                      }
                  }
                break;
                case TupProjectRequest::PasteSelection:
                  {
                      QString selection = response->getArg().toString();
                      QStringList params = selection.split(",");
                      if (params.count() == 5)
                          params = params.mid(1, 4);

                      if (params.count() == 4) {
                          QList<int> coords;
                          foreach(QString item, params) 
                              coords << item.toInt();

                          int layersTotal = (coords.at(1) - coords.at(0)) + 1;
                          int framesTotal = (coords.at(3) - coords.at(2)) + 1; 
                          int layerLimit = layerIndex + layersTotal;
                          int frameLimit = frameIndex + framesTotal;

                          if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                              table->blockSignals(true);
                              int index = 0;
                              for (int i=layerIndex; i<layerLimit; i++) {
                                  if (i < table->layersCount()) {
                                      for (int j=frameIndex; j<frameLimit; j++) {
                                          table->insertFrame(i, j, framesList.at(index), response->external());
                                          table->updateFrameState(i, j, statesList.at(index));
                                          index++;
                                      }
                                  }
                              }

                              table->clearSelection();
                              table->selectFrame(layerIndex, frameLimit-1);
                              table->blockSignals(false);

                              hasLastSelectRequest = false;
                              lastSelectScene = -1;
                              lastSelectLayer = -1;
                              lastSelectFrame = -1;
                              lastSelectSelection.clear();
                          } else {
                              removeBlock(table, layerIndex, frameIndex, layersTotal, framesTotal);
                          }
                      }
                  }
                break;
                case TupProjectRequest::ReverseSelection:
                  {
                      QString selection = response->getArg().toString();
                      QStringList params = selection.split(",");
                      if (params.count() == 4) {
                          int initLayer = params.at(0).toInt();
                          int endLayer = params.at(1).toInt();
                          int initFrame = params.at(2).toInt();
                          int endFrame = params.at(3).toInt();
                          int segment = endFrame - initFrame;
                          int iterations = 1;
                          if (segment > 1)
                              iterations = (segment + 1) / 2;

                          for (int i=initLayer; i<=endLayer; i++) {
                              int indexA = initFrame;
                              int indexB = endFrame;
                              for (int j=0; j<iterations; j++) {
                                  QString cellA = currentExposureTable->frameName(i, indexA);
                                  QString cellB = currentExposureTable->frameName(i, indexB);
                                  TupExposureTable::FrameType stateA = currentExposureTable->frameState(i, indexA);
                                  TupExposureTable::FrameType stateB = currentExposureTable->frameState(i, indexB);
                                  if (cellA.compare(cellB) != 0) {
                                      currentExposureTable->setFrameName(i, indexA, cellB);
                                      currentExposureTable->setFrameName(i, indexB, cellA);
                                  }
                                  if (stateA != stateB) {
                                      currentExposureTable->updateFrameState(i, indexA, stateB);
                                      currentExposureTable->updateFrameState(i, indexB, stateA);
                                  }
                                  indexA++;
                                  indexB--;
                              }
                          }
                      }
                  }
                break;
        }
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::frameResponse()] - Fatal Error: Scene index is invalid ->" << sceneIndex;
        #endif
    }
}

void TupExposureSheet::reconcileLayerFramesFromProject(int sceneIndex, int layerIndex, bool external)
{
    TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex);
    TupScene *scene = project->sceneAt(sceneIndex);
    TupLayer *layer = scene ? scene->layerAt(layerIndex) : nullptr;
    if (!table || !layer)
        return;

    const int modelFrames = layer->framesCount();
    int uiFrames = table->framesCountAtLayer(layerIndex);

    while (uiFrames < modelFrames) {
        TupFrame *frame = layer->frameAt(uiFrames);
        const QString frameName = frame ? frame->getFrameName() : tr("Frame");
        table->insertFrame(layerIndex, uiFrames, frameName, external);
        uiFrames++;
    }

    while (uiFrames > modelFrames && uiFrames > 0) {
        table->removeFrame(layerIndex, uiFrames - 1);
        uiFrames--;
    }

    for (int frameIndex = 0; frameIndex < modelFrames; frameIndex++) {
        TupFrame *frame = layer->frameAt(frameIndex);
        if (!frame)
            continue;

        const TupExposureTable::FrameType state = frame->isEmpty()
                ? TupExposureTable::Empty : TupExposureTable::Used;
        table->updateFrameState(layerIndex, frameIndex, state);
        table->setFrameName(layerIndex, frameIndex, frame->getFrameName());
    }

    if (modelFrames > 0 && table->currentLayer() == layerIndex
            && table->currentFrame() >= modelFrames) {
        table->blockSignals(true);
        table->selectFrame(layerIndex, modelFrames - 1);
        table->blockSignals(false);
    }
}

void TupExposureSheet::itemResponse(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::itemResponse()] - action ->" << response->getAction();
    #endif

    if (response->spaceMode() != TupProject::FRAMES_MODE)
        return;

    switch (response->getAction()) {
        case TupProjectRequest::Add:
        case TupProjectRequest::Remove:
            {
                int sceneIndex = response->getSceneIndex();
                TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex);
                TupScene *scene = project->sceneAt(sceneIndex);
                if (table && scene) {
                    TupExposureTable::FrameType state = TupExposureTable::Used;
                    if (scene->frameIsEmpty(response->getLayerIndex(), response->getFrameIndex()))
                        state = TupExposureTable::Empty;

                    table->updateFrameState(response->getLayerIndex(), response->getFrameIndex(), state);
                }
            }
        break;
        case TupProjectRequest::ApplyMotionTween:
        case TupProjectRequest::RebaseTween:
            {
                const int sceneIndex = response->getSceneIndex();
                const int layerIndex = response->getLayerIndex();
                const int frameIndex = response->getFrameIndex();

                reconcileLayerFramesFromProject(sceneIndex, layerIndex, response->external());

                // The tween operation already changed the project model frames.
                // Mirror that result locally without emitting a Select request, so
                // frame navigation does not create another command or re-enter the
                // project manager while the response is still being delivered.
                if (!response->external()) {
                    TupExposureTable *table = scenesContainer->getExposureTable(sceneIndex);
                    if (table && frameIndex >= 0 && frameIndex < table->framesCountAtLayer(layerIndex)) {
                        const QString selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + ","
                                                  + QString::number(frameIndex) + "," + QString::number(frameIndex);
                        table->blockSignals(true);
                        table->selectFrame(layerIndex, frameIndex, selection);
                        table->blockSignals(false);
                        table->updateSceneView(layerIndex, frameIndex);

                        if (previousScene != sceneIndex || previousLayer != layerIndex) {
                            previousScene = sceneIndex;
                            previousLayer = layerIndex;
                            updateLayerOpacity(sceneIndex, layerIndex);
                        }
                    }
                }
            }
        break;
        case TupProjectRequest::SetTween:
            {
                const int sceneIndex = response->getSceneIndex();
                const int layerIndex = response->getLayerIndex();

                // SetTween can move tween ownership across frames (e.g. SVG
                // start-frame edits). Keep Exposure Sheet marks in sync with
                // the authoritative project model.
                reconcileLayerFramesFromProject(sceneIndex, layerIndex, response->external());
            }
        break;
        default:
        break;
    }
}

void TupExposureSheet::libraryResponse(TupLibraryResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::libraryResponse()] - action ->" << response->getAction();
        // qDebug() << "[TupExposureSheet::libraryResponse()] - arg ->" << response->getArg().toString();
        // qDebug() << "[TupExposureSheet::libraryResponse()] - symbol type ->" << response->symbolType();
    #endif

    if (response->symbolType() == TupLibraryObject::Folder || response->symbolType() == TupLibraryObject::Audio)
        return;

    switch (response->getAction()) {
        case TupProjectRequest::Add:
        case TupProjectRequest::InsertSymbolIntoFrame:
            {
                if (response->getSpaceMode() == TupProject::FRAMES_MODE)
                    currentExposureTable->updateFrameState(response->getLayerIndex(), response->getFrameIndex(), TupExposureTable::Used);
            }
        break;
        case TupProjectRequest::Remove:
            {
                updateFramesState();
            }
        break;
        default:
        break;
    }
}

void TupExposureSheet::insertFrames(int times)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::insertFrames()]";
    #endif

    int scene = scenesContainer->currentSceneIndex();
    int layer = currentExposureTable->currentLayer();
    int target = currentExposureTable->currentFrame() + 1;
    int lastFrame = currentExposureTable->framesCountAtCurrentLayer() - 1;

    if (target > lastFrame) {
        for (int i=0; i<times; i++)
             insertFrame(layer, currentExposureTable->framesCountAtCurrentLayer());
        selectFrame(layer, currentExposureTable->currentFrame() + 1);
    } else {
        int frame = currentExposureTable->currentFrame() + 1;
        for (int i=0; i<times; i++)
             insertFrame(layer, currentExposureTable->framesCountAtCurrentLayer());

        for (int index=lastFrame; index >= target; index--) {
             TupProjectRequest event = TupRequestBuilder::createFrameRequest(scene, layer, index, 
                                                                             TupProjectRequest::Exchange, index + times);
             emit requestTriggered(&event);
        }
        selectFrame(layer, frame);
    }
}

void TupExposureSheet::clearFrame()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::clearFrame()]";
    #endif

    int scene = scenesContainer->currentSceneIndex();
    int layer = currentExposureTable->currentLayer();
    int frame = currentExposureTable->currentFrame();

    TupProjectRequest event = TupRequestBuilder::createFrameRequest(scene, layer, frame, TupProjectRequest::Reset);
    emit requestTriggered(&event);

    currentExposureTable->updateFrameState(layer, frame, TupExposureTable::Empty);
}

void TupExposureSheet::updateFramesState()
{
    for (int i=0; i < project->scenesCount(); i++)
        updateSceneFramesState(i);
}

void TupExposureSheet::updateSceneFramesState(int sceneIndex)
{
     TupScene *scene = project->sceneAt(sceneIndex);
     TupExposureTable *tab = scenesContainer->getExposureTable(sceneIndex);
     for (int j=0; j < scene->layersCount(); j++) {
          TupLayer *layer = scene->layerAt(j);
          for (int k=0; k < layer->framesCount(); k++) {
               TupFrame *frame = layer->frameAt(k);
               TupExposureTable::FrameType state = TupExposureTable::Used;
               if (frame->isEmpty())
                   state = TupExposureTable::Empty;
               tab->updateFrameState(j, k, state);
          }
     }
}

void TupExposureSheet::insertFramesFromMenu(QAction *action)
{
    QString actionName = action->text();

    if (actionName.compare(tr("1 frame")) == 0) {
        insertFrames(1);
        return;
    }

    if (actionName.compare(tr("5 frames")) == 0) {
        insertFrames(5);
        return;
    }

    if (actionName.compare(tr("10 frames")) == 0) {
        insertFrames(10);
        return;
    }

    if (actionName.compare(tr("20 frames")) == 0) {
        insertFrames(20);
        return;
    }

    if (actionName.compare(tr("50 frames")) == 0) {
        insertFrames(50);
        return;
    }

    if (actionName.compare(tr("100 frames")) == 0)
        insertFrames(100);
}

void TupExposureSheet::requestUpdateLayerOpacity(double opacity)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::requestUpdateLayerOpacity()] - opacity ->" << opacity;
    #endif

    int layerIndex = currentExposureTable->currentLayer();
    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentSceneIndex(),
                                                                      layerIndex, TupProjectRequest::UpdateOpacity, opacity);
    emit requestTriggered(&request);
}

void TupExposureSheet::updateLayerOpacity(int sceneIndex, int layerIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::updateLayerOpacity()] - sceneIndex/layerIndex ->"
                 << sceneIndex << "," << layerIndex;
    #endif

    if (scenesContainer) {
        double opacity = getLayerOpacity(sceneIndex, layerIndex);
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::updateLayerOpacity()] - layer opacity ->" << opacity;
        #endif
        scenesContainer->setLayerOpacity(sceneIndex, opacity);
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::updateLayerOpacity()] - scenesContainer is NULL!";
        #endif
    }
}

double TupExposureSheet::getLayerOpacity(int sceneIndex, int layerIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::getLayerOpacity()] - sceneIndex/layerIndex ->"
                 << sceneIndex << "," << layerIndex;
    #endif

    double opacity = 1.0;
    TupScene *scene = project->sceneAt(sceneIndex);
    if (scene) {
        TupLayer *layer = scene->layerAt(layerIndex);
        if (layer) {
            opacity = layer->getOpacity();
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[TupExposureSheet::getLayerOpacity()] - Fatal Error: No layer at index ->"
                         << layerIndex;
            #endif
        }
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupExposureSheet::getLayerOpacity()] - Fatal Error: No scene at index ->"
                     << sceneIndex;
            #endif
    }

    return opacity;
}

void TupExposureSheet::initLayerVisibility()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::initLayerVisibility()]";
    #endif

    int scenes = project->scenesCount();
    for (int sceneIndex=0; sceneIndex < scenes; sceneIndex++) {
         TupScene *scene = project->sceneAt(sceneIndex);
         if (scene) {
             int layers = scene->layersCount();
             for (int layerIndex=0; layerIndex < layers; layerIndex++) {
                  TupLayer *layer = scene->layerAt(layerIndex);
                  scenesContainer->setLayerVisibility(sceneIndex, layerIndex, layer->isLayerVisible());
             }
         }
    }
}

void TupExposureSheet::removeBlock(TupExposureTable *table, int layerIndex, int frameIndex, 
                                   int layersTotal, int framesTotal)
{
    int layerPos = layerIndex;
    int framePos;
    for (int i=0; i<layersTotal; i++) {
        framePos = frameIndex;
        for (int j=0; j<framesTotal; j++) {
            table->removeFrame(layerPos, framePos);
            framePos++;
        }
        layerPos++;
    }

    int init = frameIndex + framesTotal;
    int lastIndex = table->framesCountAtCurrentLayer() + framesTotal;
    layerPos = layerIndex;
    for (int i=0; i<layersTotal; i++) {
        framePos = frameIndex;
        for (int j=init; j<lastIndex; j++) {
            QTableWidgetItem *item = table->takeItem(j, layerPos);
            table->setItem(framePos, layerPos, item);
            framePos++;
        }
        layerPos++;
    }

    layerPos = layerIndex;
    for (int i=0; i<layersTotal; i++) {
        if (table->framesCountAtLayer(layerPos) == 0)
            table->insertFrame(layerPos, 0, tr("Frame"), false);
        layerPos++;
    }

    lastIndex = table->framesCountAtLayer(layerIndex) - 1;
    if (lastIndex < frameIndex)
        table->selectFrame(layerIndex, lastIndex);
    else
        table->selectFrame(layerIndex, frameIndex);
}

void TupExposureSheet::updateFPS(int fps)
{
    currentExposureTable->updateFPS(fps);
}

void TupExposureSheet::requestSceneRename(const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::requestSceneRename()] - name ->" << name;
    #endif

    TupProjectRequest event = TupRequestBuilder::createSceneRequest(scenesContainer->currentSceneIndex(),
                                                                    TupProjectRequest::Rename, name);
    emit requestTriggered(&event);
}

void TupExposureSheet::showRenameSceneDialog(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::showRenameSceneDialog()] - sceneIndex ->" << sceneIndex;
    #endif

    TupScene *scene = project->sceneAt(sceneIndex);
    QString name = scene->getSceneName();

    TupSceneNameDialog *dialog = new TupSceneNameDialog(TupSceneNameDialog::Rename, name);
    if (dialog->exec() == QDialog::Accepted)
        requestSceneRename(dialog->getSceneName());
}

void TupExposureSheet::setAudioScrubbing(bool enabled)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::setAudioScrubbing()] - enabled ->" << enabled;
    #endif

    audioScrubbingEnabled = enabled;
    scrubFrame = -1;
}

void TupExposureSheet::updateSceneAudioButtons()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExposureSheet::updateSceneAudioButtons()]";
    #endif

    for (int i = 0; i < project->scenesCount(); i++) {
        bool hasAudio = project->sceneHasAudio(i);
        scenesContainer->setSceneAudioEnabled(i, hasAudio);
    }
}
