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

#include "tuptimeline.h"
#include "tupprojectactionbar.h"
#include "tupprojectrequest.h"

#include "tuplibraryobject.h"
#include "tuplayer.h"
#include "tuplibrary.h"
#include "tupscenenamedialog.h"
#include "talgorithm.h"
#include "tseparator.h"
#include "tresponsiveui.h"
#include "tapplicationproperties.h"

#include <QList>
#include <QScopedValueRollback>

#define RETURN_IF_NOT_LIBRARY if (!library) return;

namespace {
class TimelineSelectionSignalGuard
{
    public:
        explicit TimelineSelectionSignalGuard(TupTimeLineTable *table) : m_table(table), m_previous(false)
        {
            if (m_table) {
                m_previous = m_table->selectionSignalSuppressed();
                m_table->setSelectionSignalSuppressed(true);
            }
        }

        ~TimelineSelectionSignalGuard()
        {
            if (m_table)
                m_table->setSelectionSignalSuppressed(m_previous);
        }

    private:
        TupTimeLineTable *m_table;
        bool m_previous;
};

bool parseSelectionDimensions(const QString &selection, int *layers, int *frames)
{
    if (!layers || !frames)
        return false;

    const QStringList blocks = selection.split(":");
    if (blocks.isEmpty())
        return false;

    const QStringList params = blocks.first().split(",");
    if (params.count() < 2)
        return false;

    bool layersOk = false;
    bool framesOk = false;
    const int parsedLayers = params.at(0).toInt(&layersOk);
    const int parsedFrames = params.at(1).toInt(&framesOk);
    if (!layersOk || !framesOk || parsedLayers <= 0 || parsedFrames < 0)
        return false;

    *layers = parsedLayers;
    *frames = parsedFrames;
    return true;
}
}

TupTimeLine::TupTimeLine(TupProject *projectData, QWidget *parent) : TupModuleWidgetBase(parent, "TupTimeLine")
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine()]";
    #endif
    
    setWindowTitle(tr("Time Line"));
    setWindowIcon(QPixmap(ICONS_DIR + "time_line.png"));

    project = projectData;
    library = project->getLibrary();
    currentTable = nullptr;
    copiedSceneIndex = -1;
    handlingFrameResponse = false;
    hasLastSelectRequest = false;
    lastSelectScene = -1;
    lastSelectLayer = -1;
    lastSelectFrame = -1;
    doSelection = false;
    localSceneMove = false;
    audioScrubbingEnabled = false;
    scrubFrame = -1;

    // SQA: Pending to add the feature "Layer Opacity" as part of this action bar

    QList<TupProjectActionBar::Action> actions;
    actions << TupProjectActionBar::InsertFrame << TupProjectActionBar::DuplicateFrame << TupProjectActionBar::RemoveFrame; 

    actions << TupProjectActionBar::MoveFrameBackward
            << TupProjectActionBar::MoveFrameForward
            << TupProjectActionBar::ReverseFrameSelection;

    actions << TupProjectActionBar::Separator;
    actions << TupProjectActionBar::CopyFrame << TupProjectActionBar::PasteFrame;
    actions << TupProjectActionBar::Separator;
    actions << TupProjectActionBar::InsertLayer << TupProjectActionBar::DuplicateLayer
            << TupProjectActionBar::RemoveLayer;
    actions << TupProjectActionBar::MoveLayerUp << TupProjectActionBar::MoveLayerDown;
    actions << TupProjectActionBar::Separator;
    actions << TupProjectActionBar::InsertScene
            << TupProjectActionBar::DuplicateScene
            << TupProjectActionBar::RemoveScene;
    actions << TupProjectActionBar::MoveSceneUp << TupProjectActionBar::MoveSceneDown;

    actionBar = new TupProjectActionBar(QString("TimeLine"), actions);

    // Opacity Component

    QHBoxLayout *toolsLayout = new QHBoxLayout;
    toolsLayout->setContentsMargins(0, 0, 0, 0);
    toolsLayout->setSpacing(2);
    toolsLayout->setAlignment(Qt::AlignHCenter);

    QLabel *header = new QLabel();
    QPixmap pix(THEME_DIR + "icons/layer_opacity.png");
    header->setToolTip(tr("Current Layer Opacity"));
    header->setPixmap(pix);

    opacitySpinBox = new QDoubleSpinBox(this);
    opacitySpinBox->setRange(0.1, 1.0);
    opacitySpinBox->setSingleStep(0.1);
    opacitySpinBox->setValue(1.0);
    opacitySpinBox->setToolTip(tr("Current Layer Opacity"));
    connect(opacitySpinBox, SIGNAL(valueChanged(double)), this, SLOT(requestUpdateLayerOpacity(double)));

    // Audio Scrubbing Button
    audioScrubbingButton = new QPushButton(this);
    QPixmap speakerPix(ICONS_DIR + "speaker.png");
    audioScrubbingButton->setIcon(speakerPix.scaledToWidth(TResponsiveUI::fitSmallIconSize()));
    audioScrubbingButton->setCheckable(true);
    audioScrubbingButton->setChecked(false);
    audioScrubbingButton->setEnabled(false);
    audioScrubbingButton->setToolTip(tr("Audio Scrubbing"));
    connect(audioScrubbingButton, SIGNAL(toggled(bool)), this, SLOT(toggleAudioScrubbing(bool)));

    toolsLayout->addWidget(header);
    toolsLayout->addWidget(opacitySpinBox);
    toolsLayout->addWidget(new TSeparator(Qt::Vertical));
    toolsLayout->addWidget(audioScrubbingButton);

    // ---

    QWidget *toolBar = new QWidget;
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolBar);
    toolbarLayout->setContentsMargins(2, 0, 2, 0);
    toolbarLayout->setSpacing(2);
    toolbarLayout->addWidget(actionBar);
    toolbarLayout->addSpacing(8);
    toolbarLayout->addWidget(new TSeparator(Qt::Vertical));
    toolbarLayout->addSpacing(8);
    toolbarLayout->addLayout(toolsLayout);

    addChild(toolBar, Qt::AlignHCenter);

    scenesContainer = new TupTimelineSceneContainer;
    addChild(scenesContainer);
    
    connect(actionBar, SIGNAL(actionSelected(int)), this, SLOT(requestCommand(int)));
    connect(scenesContainer, SIGNAL(currentChanged(int)), this, SLOT(requestSceneSelection(int)));
    connect(scenesContainer, SIGNAL(sceneRenameRequested(int)), this, SLOT(showRenameSceneDialog(int)));
    connect(scenesContainer, SIGNAL(sceneMoved(int,int)), this, SLOT(requestSceneMove(int,int)));
}

TupTimeLine::~TupTimeLine()
{
    #ifdef TUP_DEBUG
        qDebug() << "[~TupTimeLine()]";
    #endif
}

TupTimeLineTable *TupTimeLine::framesTable(int sceneIndex)
{
    TupTimeLineTable *framesTable = qobject_cast<TupTimeLineTable *>(scenesContainer->widget(sceneIndex));
    if (framesTable)
        return framesTable;
 
    return nullptr;
}

void TupTimeLine::addScene(int sceneIndex, const QString &name, bool preserveSelection)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::addScene()] - sceneIndex ->" << sceneIndex << " - name ->" << name;
    #endif

    if (sceneIndex < 0 || sceneIndex > scenesContainer->count()) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::addScene()] - Fatal Error: invalid scene index ->" << sceneIndex;
        #endif

        return;
    }

    TupScene *tupScene = project->sceneAt(sceneIndex);
    int fps = tupScene->getFPS();
    TupTimeLineTable *framesTable = new TupTimeLineTable(sceneIndex, fps, scenesContainer);
    connect(framesTable, SIGNAL(frameSelected(int,int)), this, SLOT(requestFrameSelection(int,int)));
    connect(framesTable, SIGNAL(selectionCopied()), SLOT(requestCopyFrameSelection()));
    connect(framesTable, SIGNAL(selectionPasted()), SLOT(requestPasteSelectionInCurrentFrame()));
    connect(framesTable, SIGNAL(selectionRemoved()), SLOT(removeFrameSelection()));
    connect(framesTable, SIGNAL(frameExtended(int, int)), SLOT(extendFrameForward(int, int)));
    connect(framesTable, SIGNAL(visibilityChanged(int, bool)), this, SLOT(requestLayerVisibilityAction(int, bool)));

    connect(framesTable, SIGNAL(layerNameChanged(int, const QString &)), this, SLOT(requestLayerRenameAction(int, const QString &))); 
    connect(framesTable, SIGNAL(layerMoved(int, int)), this, SLOT(requestLayerMove(int, int)));
    connect(framesTable, SIGNAL(newPerspective(UIView)), this, SIGNAL(newPerspective(UIView)));

    scenesContainer->addScene(sceneIndex, framesTable, name, preserveSelection);
}

void TupTimeLine::removeScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::removeScene()] - sceneIndex ->" << sceneIndex;
    #endif

    if (sceneIndex >= 0 && sceneIndex < scenesContainer->count())
        scenesContainer->removeScene(sceneIndex, true);
}

void TupTimeLine::closeAllScenes()
{
    scenesContainer->removeAllScenes();
}

void TupTimeLine::restoreRecoverySelection(int sceneIndex, int layerIndex, int frameIndex)
{
    if (!scenesContainer || sceneIndex < 0 || sceneIndex >= scenesContainer->count())
        return;

    TupTimeLineTable *table = framesTable(sceneIndex);
    if (!table || layerIndex < 0 || layerIndex >= table->layersCount())
        return;

    const int lastFrame = table->lastFrameByLayer(layerIndex);
    if (lastFrame < 0)
        return;

    frameIndex = qBound(0, frameIndex, lastFrame);
    const QString selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + ","
                              + QString::number(frameIndex) + "," + QString::number(frameIndex);

    scenesContainer->blockSignals(true);
    scenesContainer->setCurrentIndex(sceneIndex);
    scenesContainer->blockSignals(false);

    currentTable = table;
    table->blockSignals(true);
    table->selectFrame(layerIndex, frameIndex, selection);
    table->blockSignals(false);

    selectedLayer = layerIndex;
    updateLayerOpacity(sceneIndex, layerIndex);
}

void TupTimeLine::sceneResponse(TupSceneResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::sceneResponse()] - action ->" << response->getAction();
    #endif

    int sceneIndex = response->getSceneIndex();

    switch (response->getAction()) {
        case TupProjectRequest::Add:
        {
            if (response->getMode() == TupProjectResponse::Do) {
                // Pass external flag to preserve selection when scene is added by remote user
                addScene(sceneIndex, response->getArg().toString(), response->external());
            } else { 
                scenesContainer->restoreScene(sceneIndex, response->getArg().toString());
                TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Select);
                emit requestTriggered(&request);
            }

            return;
        }
        case TupProjectRequest::Duplicate:
        {
            if (response->getMode() == TupProjectResponse::Do) {
                TupScene *scene = project->sceneAt(sceneIndex + 1);
                if (scene) {
                    TupTimeLineTable *table = scenesContainer->getTable(sceneIndex + 1);
                    QList<TupLayer *> layers = scene->getLayers();
                    int i = 0;
                    foreach(TupLayer *layer, layers) {
                        QList<TupFrame *> frames = layer->getFrames();
                        int j = 0;
                        foreach(TupFrame *frame, frames) {
                            if (!frame->isEmpty())
                                table->updateFrameState(i, j, false);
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
                removeScene(sceneIndex + 1);

                return;
            }
        }
        break;
        case TupProjectRequest::Remove:
        {
            removeScene(sceneIndex);

            return;
        }
        break;
        case TupProjectRequest::Reset:
        {
            if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                scenesContainer->removeScene(sceneIndex, true);
                addScene(sceneIndex, tr("Scene %1").arg(sceneIndex + 1));

                currentTable = scenesContainer->getTable(sceneIndex);
                currentTable->insertLayer(0, tr("Layer 1"));
                currentTable->insertFrame(0);

                currentTable->blockSignals(true);
                currentTable->selectFrame(0, 0);
                currentTable->blockSignals(false);
            } else {
                scenesContainer->removeScene(sceneIndex, false);
                scenesContainer->restoreScene(sceneIndex, response->getArg().toString());

                currentTable = scenesContainer->getTable(sceneIndex);
                currentTable->blockSignals(true);
                currentTable->selectFrame(0, 0);
                currentTable->blockSignals(false);
            }

            return;
        }
        break;        
        case TupProjectRequest::Move:
        {
            int newIndex = response->getArg().toInt();
            if (!localSceneMove) {
                scenesContainer->moveScene(sceneIndex, newIndex);
            } else {
                localSceneMove = false;
                scenesContainer->swapTables(sceneIndex, newIndex);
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
            scenesContainer->renameScene(sceneIndex, response->getArg().toString());

            return;
        }
        break;
        case TupProjectRequest::Select:
        {
            // Skip view change if this request came from another user
            if (response->external())
                return;

            scenesContainer->setCurrentIndex(sceneIndex);
            updateLayerOpacity(sceneIndex, 0);

            return;
        }
        break;
        default:
            #ifdef TUP_DEBUG
                qWarning() << "[TupTimeLine::sceneResponse()] : Unknown action ->" << response->getAction();
            #endif
        break;
    }
}

void TupTimeLine::layerResponse(TupLayerResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::layerResponse()] - action ->" << response->getAction();
    #endif

    int sceneIndex = response->getSceneIndex();
    TupTimeLineTable *framesTable = this->framesTable(sceneIndex);
    if (framesTable) {
        int layerIndex = response->getLayerIndex();
        switch (response->getAction()) {
            case TupProjectRequest::Add:
            {
                TupScene *scene = project->sceneAt(sceneIndex);
                if (scene) {
                    TupLayer *layer = scene->layerAt(layerIndex);
                    if (layer) {
                        if (response->getMode() == TupProjectResponse::Do) {
                            framesTable->insertLayer(layerIndex, response->getArg().toString());

                            return;
                        } else {
                            framesTable->insertLayer(layerIndex, layer->getLayerName());
                            QList<TupFrame *> frames = layer->getFrames();
                            int total = frames.count();
                            for (int i=0; i<total; i++)
                                framesTable->insertFrame(layerIndex);

                            return;
                        }
                    }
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

                if (framesTable->layersCount() == 0) {
                    TupProjectRequest request = TupRequestBuilder::createLayerRequest(sceneIndex, 0, TupProjectRequest::Add,
                                                                                      tr("Layer %1").arg(1));
                    emit requestTriggered(&request);

                    request = TupRequestBuilder::createFrameRequest(sceneIndex, 0, 0, TupProjectRequest::Add, tr("Frame"));
                    emit requestTriggered(&request);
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
                        for (int i = 0; i < total; i++)
                            framesTable->insertFrame(newLayerIndex);
                    }
                }
            }
            break;
            case TupProjectRequest::Move:
            {
                int newLayerIndex = response->getArg().toInt();
                framesTable->moveLayer(layerIndex, newLayerIndex);
                selectedLayer = newLayerIndex;
            }
            break;
            /*
            case TupProjectRequest::Lock:
            {
                // SQA: Pending for implementation
            }
            break;
            */
            case TupProjectRequest::Rename:
            {
                framesTable->setLayerName(layerIndex, response->getArg().toString());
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
            case TupProjectRequest::AddLipSync:
                {
                    QString xml = response->getArg().toString();
                    TupLipSync *lipsync = new TupLipSync();
                    lipsync->fromXml(xml);
                    framesTable->setAttribute(layerIndex, lipsync->getInitFrame(), TupTimeLineTableItem::IsEmpty, false);
                }
            break;
            case TupProjectRequest::UpdateLipSync:
                {
                    QString xml = response->getArg().toString();
                    TupLipSync *lipsync = new TupLipSync();
                    lipsync->fromXml(xml);
                    framesTable->setAttribute(layerIndex, lipsync->getInitFrame(), TupTimeLineTableItem::IsEmpty, false);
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
                                     framesTable->setAttribute(layerIndex, i, TupTimeLineTableItem::IsEmpty, true);
                            }
                        }
                    }
                }
            break;
            default:
            break;
        }
    }
}

void TupTimeLine::frameResponse(TupFrameResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::frameResponse()] - action ->" << response->getAction();
    #endif

    int sceneIndex = response->getSceneIndex();
    TupTimeLineTable *framesTable = this->framesTable(sceneIndex);
    if (framesTable) {
        TimelineSelectionSignalGuard selectionGuard(framesTable);
        QScopedValueRollback<bool> frameResponseGuard(handlingFrameResponse, true);

        int layerIndex = response->getLayerIndex();
        int frameIndex = response->getFrameIndex();

        switch (response->getAction()) {
            case TupProjectRequest::Add:
              {
                  framesTable->insertFrame(layerIndex);

                  TupScene *scene = project->sceneAt(sceneIndex);
                  if (scene) {
                      int targetFrame = frameIndex;
                      int lastFrame = framesTable->lastFrameByLayer(layerIndex);
                      if (targetFrame < 0 || targetFrame > lastFrame)
                          targetFrame = lastFrame;

                      framesTable->updateFrameState(layerIndex, targetFrame,
                                                   scene->frameIsEmpty(layerIndex, targetFrame));
                  }
              }
            break;
            case TupProjectRequest::Remove:
              {
                  // Handle external request - another user removed a frame
                  if (response->external()) {
                      int currentLayerIndex = framesTable->currentLayer();
                      int currentFrameIndex = framesTable->currentFrame();

                      // Remove the frame from UI
                      framesTable->removeFrame(layerIndex, frameIndex);

                      // Check if local user's selection needs adjustment - only if same layer
                      if (layerIndex == currentLayerIndex) {
                          int lastFrame = framesTable->lastFrameByLayer(layerIndex);
                          // If current frame index is now invalid (> lastFrame), adjust
                          if (currentFrameIndex > lastFrame && lastFrame >= 0) {
                              framesTable->blockSignals(true);
                              framesTable->selectFrame(layerIndex, lastFrame);
                              framesTable->blockSignals(false);
                          }
                      }
                      return;
                  }

                  if (response->getMode() == TupProjectResponse::Redo || response->getMode() == TupProjectResponse::Undo) {
                      int lastFrame = framesTable->framesCountAtCurrentLayer() - 1;
                      int target = frameIndex;
                      if (target == lastFrame) { // Removing last frame
                          if (frameIndex > 0) {
                              framesTable->removeFrame(layerIndex, frameIndex);
                              frameIndex--;
                          }
                          framesTable->blockSignals(true);
                          framesTable->selectFrame(layerIndex, frameIndex);
                          framesTable->blockSignals(false);
                      } else { // When the item deleted is not the last one
                          framesTable->removeFrame(layerIndex, frameIndex);
                      }
                  } else {
                      framesTable->removeFrame(layerIndex, frameIndex);
                  }
              }
            break;
            case TupProjectRequest::RemoveSelection:
              {
                  QString selection = response->getArg().toString();
                  int layers = 0;
                  int frames = 0;
                  if (!parseSelectionDimensions(selection, &layers, &frames)) {
#ifdef TUP_DEBUG
                      qWarning() << "[TupTimeLine::frameResponse()] Invalid RemoveSelection payload:" << selection;
#endif
                      doSelection = false;
                      return;
                  }

                  if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                      framesTable->removeFrameSelection(layerIndex, frameIndex, layers, frames, doSelection);

                      // Keep timeline frame emptiness/used markers aligned with
                      // the authoritative model after bulk removal.
                      for (int l = layerIndex; l < layerIndex + layers; l++)
                          reconcileLayerFramesFromProject(sceneIndex, l);
                  } else {
                      framesTable->restoreFrameSelection(layerIndex, frameIndex, selection);
                      for (int l = layerIndex; l < layerIndex + layers; l++)
                          reconcileLayerFramesFromProject(sceneIndex, l);
                  }

                  doSelection = false;
              }
            break;
            case TupProjectRequest::Exchange:
              {
                  framesTable->exchangeFrame(frameIndex, layerIndex, response->getArg().toInt(), layerIndex);
              }
            break;
            case TupProjectRequest::Extend:
              {
                  int times = response->getArg().toInt();
                  if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                      // Get the empty state of the source frame before extending
                      bool sourceIsEmpty = framesTable->frameIsEmpty(layerIndex, frameIndex);
                      int lastFrame = framesTable->lastFrameByLayer(layerIndex);
                      
                      for (int i=0; i<times; i++)
                          framesTable->insertFrame(layerIndex);
                      
                      // Update the extended frames to match the source frame's state
                      for (int i=1; i<=times; i++)
                          framesTable->updateFrameState(layerIndex, lastFrame + i, sourceIsEmpty);
                  } else {
                      framesTable->removeFrameSelection(layerIndex, frameIndex, 1, times);
                  }
              }
            break;
            case TupProjectRequest::Select:
              {
                  // Skip selection change if this request came from another user
                  if (response->external())
                      return;

                  if (selectedLayer != layerIndex)
                      updateLayerOpacity(sceneIndex, layerIndex);

                  QString selection = response->getArg().toString();
                  selectedLayer = layerIndex;

                                    framesTable->blockSignals(true);
                                    framesTable->selectFrame(layerIndex, frameIndex, selection);
                                    framesTable->blockSignals(false);
              }
            break;
            case TupProjectRequest::CopySelection:
              {
                                    if (response->getMode() == TupProjectResponse::Do) {
                      frameSelection = response->getArg().toString();
                                            copiedSceneIndex = sceneIndex;
                                    }
              }
            break;
            case TupProjectRequest::PasteSelection:
              {
                  if (!frameSelection.isEmpty()) {
                      QString selection = response->getArg().toString();
                      QStringList params = selection.split(",");
                      if (params.count() == 5)
                          params = params.mid(1, 4);
                      if (params.count() == 4) {
                          QList<int> coords;
                          foreach(QString item, params)
                              coords << item.toInt();

                          int layers = coords.at(1) - coords.at(0) + 1;
                          int frames = coords.at(3) - coords.at(2) + 1;
                          if (response->getMode() == TupProjectResponse::Do || response->getMode() == TupProjectResponse::Redo) {
                              framesTable->pasteFrameSelection(layerIndex, frameIndex, layers, frames);
                              // Keep the UI in sync with actual model frame occupancy.
                              for (int l = layerIndex; l < layerIndex + layers; l++) {
                                  reconcileLayerFramesFromProject(sceneIndex, l);
                              }
                              hasLastSelectRequest = false;
                              lastSelectScene = -1;
                              lastSelectLayer = -1;
                              lastSelectFrame = -1;
                              lastSelectSelection.clear();
                          } else {
                              framesTable->removeFrameSelection(layerIndex, frameIndex, layers, frames);
                          }
                      }
                  }
              }
            break;
            default:
              // Do nothing
            break;
        }
    }
}

void TupTimeLine::libraryResponse(TupLibraryResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::libraryResponse()]";
    #endif

    if (response->getAction() == TupProjectRequest::InsertSymbolIntoFrame) {
        switch (response->symbolType()) {
            case TupLibraryObject::Audio:
            {
                TupTimeLineTable *framesTable = this->framesTable(response->getSceneIndex());
                if (framesTable) {
                    framesTable->insertSoundLayer(response->getLayerIndex() + 1, response->getArg().toString());
                    framesTable->insertFrame(response->getLayerIndex() + 1);
                }
            }
            break;
            default:
                // Do nothing
            break;
        }
    }
}

void TupTimeLine::reconcileLayerFramesFromProject(int sceneIndex, int layerIndex)
{
    TupTimeLineTable *table = framesTable(sceneIndex);
    TupScene *scene = project->sceneAt(sceneIndex);
    TupLayer *layer = scene ? scene->layerAt(layerIndex) : nullptr;
    if (!table || !layer)
        return;

    const int modelFrames = layer->framesCount();
    int uiFrames = table->lastFrameByLayer(layerIndex) + 1;

    while (uiFrames < modelFrames) {
        table->insertFrame(layerIndex);
        uiFrames++;
    }

    while (uiFrames > modelFrames && uiFrames > 0) {
        table->removeFrame(layerIndex, uiFrames - 1);
        uiFrames--;
    }

    for (int frameIndex = 0; frameIndex < modelFrames; frameIndex++) {
        TupFrame *frame = layer->frameAt(frameIndex);
        if (frame)
            table->updateFrameState(layerIndex, frameIndex, frame->isEmpty());
    }

    if (modelFrames > 0 && table->currentLayer() == layerIndex
            && table->currentFrame() >= modelFrames) {
        table->selectFrame(layerIndex, modelFrames - 1);
    }
}

void TupTimeLine::itemResponse(TupItemResponse *response)
{
    int sceneIndex = response->getSceneIndex();

    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::itemResponse()] - sceneIndex ->" << sceneIndex;
    #endif

    TupTimeLineTable *framesTable = this->framesTable(sceneIndex);
    if (framesTable) {
        int layerIndex = response->getLayerIndex();
        int frameIndex = response->getFrameIndex();

        // Background and foreground item responses are not addressed to a
        // timeline layer/frame. Do not run frame occupancy logic for them.
        if (layerIndex < 0 || frameIndex < 0)
            return;

        switch (response->getAction()) {
            case TupProjectRequest::Add:
            case TupProjectRequest::Remove:
              {
                  TupScene *scene = project->sceneAt(sceneIndex);
                  if (scene)
                      framesTable->updateFrameState(layerIndex, frameIndex, scene->frameIsEmpty(layerIndex, frameIndex));
              }
            break;
            case TupProjectRequest::ApplyMotionTween:
            case TupProjectRequest::RebaseTween:
              {
                  reconcileLayerFramesFromProject(sceneIndex, layerIndex);

                  // Keep presentation state aligned with the applied tween
                  // start frame without emitting a separate Select command. Remote
                  // collaborator rebases must not steal this client's selection.
                  if (!response->external()) {
                      TupScene *scene = project->sceneAt(sceneIndex);
                      TupLayer *layer = scene ? scene->layerAt(layerIndex) : nullptr;
                      if (layer && frameIndex >= 0 && frameIndex < layer->framesCount()) {
                          const QString selection = QString::number(layerIndex) + "," + QString::number(layerIndex) + ","
                                                    + QString::number(frameIndex) + "," + QString::number(frameIndex);
                          framesTable->blockSignals(true);
                          framesTable->selectFrame(layerIndex, frameIndex, selection);
                          framesTable->blockSignals(false);

                          if (selectedLayer != layerIndex)
                              updateLayerOpacity(sceneIndex, layerIndex);
                          selectedLayer = layerIndex;
                      }
                  }
              }
            break;
            default:
            break;
        }
    }
}

void TupTimeLine::requestCommand(int action)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestCommand()]";
    #endif

    int sceneIndex = scenesContainer->currentIndex();
    if (sceneIndex < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Scene index is invalid ->"
                       << sceneIndex;
        #endif

        return;
    }

    // Scene actions don't require valid layer/frame selection
    if (TupProjectActionBar::SceneActions & action) {
        if (!requestSceneAction(action, sceneIndex)) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Scene action has failed! - sceneIndex ->"
                           << sceneIndex;
            #endif
        }

        return;
    }

    int layerIndex = framesTable(sceneIndex)->currentLayer();
    if (layerIndex < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Layer index is invalid ->"
                       << layerIndex;
        #endif

        return;
    }

    int frameIndex = framesTable(sceneIndex)->lastFrameByLayer(layerIndex);
    if (frameIndex < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Frame index is invalid ->"
                       << frameIndex;
        #endif

        return;
    }

    if (TupProjectActionBar::FrameActions & action) {
        if (!requestFrameAction(action, frameIndex, layerIndex, sceneIndex)) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Frame action has failed!";
            #endif
        }

        return;
    }

    if (TupProjectActionBar::LayerActions & action) {
        if (!requestLayerAction(action, layerIndex, sceneIndex)) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupTimeLine::requestCommand()] - Fatal Error: Layer action has failed!";
            #endif
        }

        return;
    }
}

bool TupTimeLine::requestFrameAction(int action, int frameIndex, int layerIndex, int sceneIndex, const QVariant &arg)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestFrameAction()]";
    #endif

    Q_UNUSED(frameIndex)
    Q_UNUSED(arg)

    TupProjectRequest request;
    int currentFrame = framesTable(sceneIndex)->currentColumn();

    switch (action) {
        case TupProjectActionBar::InsertFrame:
        {
            int lastFrame = framesTable(sceneIndex)->lastFrameByLayer(layerIndex);
            if (currentFrame == lastFrame) {
                request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, lastFrame + 1,
                                             TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);
            } else {
                request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame + 1,
                                             TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);
                int target = currentFrame + 2;
                for (int index=target; index <= lastFrame+1; index++) {
                    target++;
                    request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, index, TupProjectRequest::Rename, tr("Frame"));
                    emit requestTriggered(&request);
                }
            }

            requestFrameSelection(layerIndex, lastFrame + 1);

            return true;
        }
        case TupProjectActionBar::DuplicateFrame:
        {
            extendFrameForward(layerIndex, currentFrame);

            return true;
        }
        case TupProjectActionBar::RemoveFrame:
        {
            requestRemoveFrame(true);

            return true;
        }
        case TupProjectActionBar::MoveFrameBackward:
        {
            TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame, TupProjectRequest::Exchange, currentFrame - 1);
            emit requestTriggered(&request);

            return true;
        }
        case TupProjectActionBar::MoveFrameForward:
        {
            int lastFrame = framesTable(sceneIndex)->lastFrameByLayer(layerIndex);

            if (currentFrame == lastFrame) {
                TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, lastFrame + 1, TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);
            }

            TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame, TupProjectRequest::Exchange, currentFrame + 1);
            emit requestTriggered(&request);

            return true;
        }
        case TupProjectActionBar::ReverseFrameSelection:
        {
            requestReverseFrameSelection();

            return true;
        }
        case TupProjectActionBar::CopyFrame:
        {
            requestCopyFrameSelection();

            return true;
        }
        case TupProjectActionBar::PasteFrame:
        {
            requestPasteSelectionInCurrentFrame();

            return true;
        }
        default:
            #ifdef TUP_DEBUG
                qDebug() << "[TupTimeLine::requestFrameAction()] - Error: Frame action unknown! ->" << action;
            #endif
        break;
    }
    
    return false;
}

bool TupTimeLine::requestLayerAction(int action, int layerIndex, int sceneIndex, const QVariant &arg)
{
    TupProjectRequest request;

    switch (action) {
        case TupProjectActionBar::InsertLayer:
        {
            int layerIndex = framesTable(sceneIndex)->layersCount();
            request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex, TupProjectRequest::Add, tr("Layer %1").arg(layerIndex + 1));
            emit requestTriggered(&request);

            if (layerIndex == 0) {
                request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, 0, TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);
            } else {
                int total = framesTable(sceneIndex)->lastFrameByLayer(layerIndex - 1);
                for (int j=0; j <= total; j++) {
                    request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, j, TupProjectRequest::Add, tr("Frame"));
                    emit requestTriggered(&request);
                }
            }

            return true;
        }
        case TupProjectActionBar::DuplicateLayer:
        {
            request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex, TupProjectRequest::Duplicate);
            emit requestTriggered(&request);

            return true;
        }
        case TupProjectActionBar::RemoveLayer:
        {
            request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex, TupProjectRequest::Remove, arg);
            emit requestTriggered(&request);

            return true;
        }
        case TupProjectActionBar::MoveLayerUp:
        {
            if (layerIndex > 0) {
                request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex,
                                                                TupProjectRequest::Move, layerIndex - 1);
                emit requestTriggered(&request);
            }
            return true;
        }
        case TupProjectActionBar::MoveLayerDown:
        {
            int totalLayers = framesTable(sceneIndex)->layersCount();
            if (layerIndex < totalLayers - 1) {
                request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex,
                                                                TupProjectRequest::Move, layerIndex + 1);
                emit requestTriggered(&request);
            }
            return true;
        }
        default:
            #ifdef TUP_DEBUG
                qDebug() << "[TupTimeLine::requestLayerAction()] - Error: Layer action unknown! ->" << action;
            #endif
        break;
    }

    return false;
}

bool TupTimeLine::requestSceneAction(int action, int sceneIndex, const QVariant &arg)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestSceneAction()] - sceneIndex ->" << sceneIndex;
    #endif

    TupProjectRequest request;

    switch (action) {
        case TupProjectActionBar::InsertScene:
        {            
            int sceneTarget = scenesContainer->count();
            QString sceneName = tr("Scene %1").arg(sceneTarget + 1);
            TupSceneNameDialog *dialog = new TupSceneNameDialog(TupSceneNameDialog::Add, sceneName);
            if (dialog->exec() == QDialog::Accepted) {
                sceneName = dialog->getSceneName();
                request = TupRequestBuilder::createSceneRequest(sceneTarget, TupProjectRequest::Add, sceneName);
                emit requestTriggered(&request);

                request = TupRequestBuilder::createLayerRequest(sceneTarget, 0, TupProjectRequest::Add, tr("Layer 1"));
                emit requestTriggered(&request);

                request = TupRequestBuilder::createFrameRequest(sceneTarget, 0, 0, TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);

                request = TupRequestBuilder::createSceneRequest(sceneTarget, TupProjectRequest::Select);
                emit requestTriggered(&request);
            }

            return true;
        }
        case TupProjectActionBar::DuplicateScene:
        {
            request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Duplicate,
                                                            TAlgorithm::refactorDuplicatedSceneName(scenesContainer->currentSceneName()));
            emit requestTriggered(&request);

            return true;
        }
        case TupProjectActionBar::RemoveScene:
        {
            int scenesTotal = scenesContainer->count();
            if (scenesTotal > 1) {
                request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Remove, arg);
                emit requestTriggered(&request);

                request = TupRequestBuilder::createFrameRequest(sceneIndex - 1, 0, 0, TupProjectRequest::Select);
                emit requestTriggered(&request);
            } else {
                request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Reset, tr("Scene 1"));
                emit requestTriggered(&request);
            }

            return true;
        }
        case TupProjectActionBar::MoveSceneUp:
        {
            if (sceneIndex > 0 && scenesContainer->count() > 1) {
                request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Move, sceneIndex - 1);
                emit requestTriggered(&request);
            }

            return true;
        }
        case TupProjectActionBar::MoveSceneDown:
        {
            int scenesTotal = scenesContainer->count();
            if (sceneIndex < scenesTotal - 1 && scenesTotal > 1) {
                request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Move, sceneIndex + 1);
                emit requestTriggered(&request);
            }

            return true;
        }
        default:
            #ifdef TUP_DEBUG
                qDebug() << "[TupTimeLine::requestSceneAction()] - Error: Scene action unknown! ->" << action;
            #endif
        break;
    }

    return false;
}

void TupTimeLine::requestLayerVisibilityAction(int layerIndex, bool isVisible)
{
    /*
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestLayerVisibilityAction()]";
    #endif
    */

    int sceneIndex = scenesContainer->currentIndex();

    TupProjectRequest request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex, TupProjectRequest::View, isVisible);
    emit requestTriggered(&request);
}

void TupTimeLine::requestLayerRenameAction(int layerIndex, const QString &name)
{
    /*
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestLayerRenameAction()] - name: " << name;
    #endif
    */

    int sceneIndex = scenesContainer->currentIndex();
    
    TupProjectRequest request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex, TupProjectRequest::Rename, name);
    emit requestTriggered(&request);
}

void TupTimeLine::requestFrameSelection(int layerIndex, int frameIndex)
{
    if (handlingFrameResponse)
        return;

    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestFrameSelection()] - layerIndex, frameIndex -> ("
                 << layerIndex << ", " << frameIndex << ")";
    #endif

    int sceneIndex = scenesContainer->currentIndex();
    TupScene *scene = project->sceneAt(sceneIndex);
    if (scene) {
        int lastFrame = framesTable(sceneIndex)->lastFrameByLayer(layerIndex);
        QList<int> coords = framesTable(sceneIndex)->currentSelection();

        if (frameIndex > lastFrame) {
            for (int frame = lastFrame + 1; frame <= frameIndex; frame++) {
                TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, frame,
                                            TupProjectRequest::Add, tr("Frame"));
                emit requestTriggered(&request);
            }
        }

        QString selection = "";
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

        TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex,
                                                       frameIndex, TupProjectRequest::Select, selection);
        emit requestTriggered(&request);

        hasLastSelectRequest = true;
        lastSelectScene = sceneIndex;
        lastSelectLayer = layerIndex;
        lastSelectFrame = frameIndex;
        lastSelectSelection = selection;

        // Audio scrubbing
        if (audioScrubbingEnabled && frameIndex != scrubFrame) {
            scrubFrame = frameIndex;
            emit playSoundAt(sceneIndex, frameIndex);
        }
    }
}

void TupTimeLine::removeFrameSelection()
{
    actionBar->emitActionSelected(TupProjectActionBar::RemoveFrame);
}

void TupTimeLine::requestRemoveFrame(bool flag)
{
    doSelection = flag;

    int sceneIndex = scenesContainer->currentIndex();
    QList<int> coords = framesTable(sceneIndex)->currentSelection();
    if (coords.count() == 4) {
        int layers = coords.at(1) - coords.at(0) + 1;
        int frames = coords.at(3) - coords.at(2) + 1;

        QString flags = "";
        for (int i=coords.at(0); i<=coords.at(1); i++) {
            int framesCount = framesTable(sceneIndex)->lastFrameByLayer(i) + 1;
            if (framesCount > frames)
                flags += "0,";
            else
                flags += "1,";
        }
        flags.chop(1);

        QString selection = QString::number(layers) + "," + QString::number(frames) + ":" + flags;
        TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, coords.at(0), coords.at(2),
                                                                          TupProjectRequest::RemoveSelection, selection);
        emit requestTriggered(&request);
    }
}

void TupTimeLine::extendFrameForward(int layerIndex, int frameIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::extendFrameForward()]";
    #endif

    int sceneIndex = scenesContainer->currentIndex();
    
    // Check if multiple layers are selected at the same frame index
    QList<int> coords = framesTable(sceneIndex)->currentSelection();
    if (coords.count() == 4) {
        int firstLayer = coords.at(0);
        int lastLayer = coords.at(1);
        int firstFrame = coords.at(2);
        int lastFrame = coords.at(3);
        
        // Only extend multiple layers if they're all at the same frame index
        if (firstFrame == lastFrame && firstLayer != lastLayer) {
            #ifdef TUP_DEBUG
                qDebug() << "[TupTimeLine::extendFrameForward()] - Extending frame" 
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

void TupTimeLine::requestSceneSelection(int sceneIndex)
{
    if (scenesContainer->count() > 1) {
        int previewFrameIndex = scenesContainer->currentScene()->currentFrame();
        int previewLayerIndex = scenesContainer->currentScene()->currentLayer();
        int previewSceneIndex = scenesContainer->currentIndex();

        QString args = QString::number(previewSceneIndex) + ":" + QString::number(previewLayerIndex) + ":" + QString::number(previewFrameIndex);
        TupProjectRequest request = TupRequestBuilder::createSceneRequest(sceneIndex, TupProjectRequest::Select, args);
        emit localRequestTriggered(&request);
        emit sceneChanged(previewSceneIndex);
    }

    // Update audio scrubbing button state for new scene
    updateSceneAudioButtons();
}

void TupTimeLine::requestSceneMove(int from, int to)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestSceneMove()] - from ->" << from;
        qDebug() << "[TupTimeLine::requestSceneMove()] - to ->" << to;
    #endif

    if (scenesContainer->count() > 1) {
        localSceneMove = true;
        TupProjectRequest request = TupRequestBuilder::createSceneRequest(to, TupProjectRequest::Move, from);
        emit requestTriggered(&request);
    }
}

void TupTimeLine::requestLayerMove(int oldLayerIndex, int newLayerIndex)
{
    TupProjectRequest request = TupRequestBuilder::createLayerRequest(scenesContainer->currentIndex(), oldLayerIndex,
                                                   TupProjectRequest::Move, newLayerIndex);
    emit requestTriggered(&request);
}

void TupTimeLine::initLayerVisibility()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::initLayerVisibility()]";
    #endif

    int scenes = project->scenesCount();
    for (int sceneIndex=0; sceneIndex < scenes; sceneIndex++) {
         TupScene *scene = project->sceneAt(sceneIndex);
         if (scene) {
             int layers = scene->layersCount();
             for (int layerIndex=0; layerIndex < layers; layerIndex++) {
                  TupLayer *layer = scene->layerAt(layerIndex);
                  scenesContainer->getTable(sceneIndex)->setLayerVisibility(layerIndex, layer->isLayerVisible());
             }
         }
    }
}

void TupTimeLine::requestCopyFrameSelection()
{
    int sceneIndex = scenesContainer->currentIndex();
    int layerIndex = framesTable(sceneIndex)->currentLayer();
    int currentFrame = framesTable(sceneIndex)->currentColumn();

    QList<int> coords = framesTable(sceneIndex)->currentSelection();
    if (coords.count() == 4) {
        QString selection = QString::number(coords.at(0)) + "," + QString::number(coords.at(1)) + ","
                            + QString::number(coords.at(2)) + "," + QString::number(coords.at(3));
        frameSelection = selection;
        copiedSceneIndex = sceneIndex;

        TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame,
                                                                          TupProjectRequest::CopySelection, selection);
        emit requestTriggered(&request);
    }
}

void TupTimeLine::requestPasteSelectionInCurrentFrame()
{
    if (!frameSelection.isEmpty()) {
        int sceneIndex = scenesContainer->currentIndex();
        int layerIndex = framesTable(sceneIndex)->currentLayer();
        int currentFrame = framesTable(sceneIndex)->currentColumn();
        int sourceScene = copiedSceneIndex;
        if (sourceScene < 0)
            sourceScene = sceneIndex;
        QString pasteSelection = QString::number(sourceScene) + "," + frameSelection;

        TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame,
                                                                          TupProjectRequest::PasteSelection,
                                                                          pasteSelection);
        emit requestTriggered(&request);
    }
}

void TupTimeLine::requestReverseFrameSelection()
{
    int sceneIndex = scenesContainer->currentIndex();
    int layerIndex = framesTable(sceneIndex)->currentLayer();
    int currentFrame = framesTable(sceneIndex)->currentColumn();

    QList<int> coords = framesTable(sceneIndex)->currentSelection();
    if (coords.count() == 4) {
        if (coords.at(1) != coords.at(3)) {
            QString selection = QString::number(coords.at(0)) + "," + QString::number(coords.at(1)) + ","
                                + QString::number(coords.at(2)) + "," + QString::number(coords.at(3));

            TupProjectRequest request = TupRequestBuilder::createFrameRequest(sceneIndex, layerIndex, currentFrame,
                                                                              TupProjectRequest::ReverseSelection, selection);
            emit requestTriggered(&request);
        }
    } else {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::requestReverseFrameSelection()] - Selection must include at least 2 frames of the same layer";
        #endif
    }
}

void TupTimeLine::requestUpdateLayerOpacity(double opacity)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestUpdateLayerOpacity()] - opacity ->" << opacity;
    #endif

    int sceneIndex = scenesContainer->currentIndex();
    int layerIndex = framesTable(sceneIndex)->currentLayer();

    TupProjectRequest request = TupRequestBuilder::createLayerRequest(sceneIndex, layerIndex,
                                                                      TupProjectRequest::UpdateOpacity, opacity);
    emit requestTriggered(&request);
}

double TupTimeLine::getLayerOpacity(int sceneIndex, int layerIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::getLayerOpacity()] - sceneIndex/layerIndex ->"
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
                qWarning() << "[TupTimeLine::getLayerOpacity()] - Fatal Error: No layer at index ->"
                           << layerIndex;
            #endif
        }
    } else {
        #ifdef TUP_DEBUG
            qWarning() << "[TupTimeLine::getLayerOpacity()] - Fatal Error: No scene at index ->"
                       << sceneIndex;
            #endif
    }

    return opacity;
}

void TupTimeLine::updateLayerOpacity(int sceneIndex, int layerIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::updateLayerOpacity()] - sceneIndex/layerIndex ->"
                 << sceneIndex << "," << layerIndex;
    #endif

    double opacity = getLayerOpacity(sceneIndex, layerIndex);
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::updateLayerOpacity()] - layer opacity ->"
                 << opacity;
    #endif
    opacitySpinBox->blockSignals(true);
    opacitySpinBox->setValue(opacity);
    opacitySpinBox->blockSignals(false);
}

void TupTimeLine::updateFPS(int fps)
{
    currentTable = scenesContainer->currentScene();
    if (currentTable)
        currentTable->updateFPS(fps);
}

void TupTimeLine::updateFramesState()
{
    for (int i=0; i < project->scenesCount(); i++) {
         TupScene *scene = project->sceneAt(i);
         TupTimeLineTable *table = scenesContainer->getTable(i);
         int tableColumns = table->columnCount();
         for (int j=0; j < scene->layersCount(); j++) {
              TupLayer *layer = scene->layerAt(j);
              int framesCount = qMin(layer->framesCount(), tableColumns);
              for (int k=0; k < framesCount; k++) {
                   TupFrame *frame = layer->frameAt(k);
                   bool isEmpty = false;
                   if (frame->isEmpty())
                       isEmpty = true;
                   table->updateFrameState(j, k, isEmpty);
              }
         }
    }
}

void TupTimeLine::requestSceneRename(const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::requestSceneRename()] - name ->" << name;
    #endif

    TupProjectRequest event = TupRequestBuilder::createSceneRequest(scenesContainer->currentIndex(),
                                                                    TupProjectRequest::Rename, name);
    emit requestTriggered(&event);
}

void TupTimeLine::showRenameSceneDialog(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::showRenameSceneDialog()] - sceneIndex ->" << sceneIndex;
    #endif

    TupScene *scene = project->sceneAt(sceneIndex);
    QString name = scene->getSceneName();

    TupSceneNameDialog *dialog = new TupSceneNameDialog(TupSceneNameDialog::Rename, name);
    if (dialog->exec() == QDialog::Accepted)
        requestSceneRename(dialog->getSceneName());
}

void TupTimeLine::setAudioScrubbing(bool enabled)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::setAudioScrubbing()] - enabled ->" << enabled;
    #endif

    audioScrubbingEnabled = enabled;
    scrubFrame = -1;
}

void TupTimeLine::toggleAudioScrubbing(bool enabled)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::toggleAudioScrubbing()] - enabled ->" << enabled;
    #endif

    audioScrubbingEnabled = enabled;
    scrubFrame = -1;

    // Update icon based on state
    QString iconPath = enabled ? ICONS_DIR + "speaker_on.png" : ICONS_DIR + "speaker.png";
    QPixmap speakerPix(iconPath);
    audioScrubbingButton->setIcon(speakerPix.scaledToWidth(TResponsiveUI::fitSmallIconSize()));
}

void TupTimeLine::updateSceneAudioButtons()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupTimeLine::updateSceneAudioButtons()]";
    #endif

    int currentScene = scenesContainer->currentIndex();
    if (currentScene >= 0 && currentScene < project->scenesCount()) {
        bool hasAudio = project->sceneHasAudio(currentScene);
        audioScrubbingButton->setEnabled(hasAudio);
        if (!hasAudio) {
            audioScrubbingButton->blockSignals(true);
            audioScrubbingButton->setChecked(false);
            QPixmap speakerPix(ICONS_DIR + "speaker.png");
            audioScrubbingButton->setIcon(speakerPix.scaledToWidth(TResponsiveUI::fitSmallIconSize()));
            audioScrubbingButton->blockSignals(false);
            audioScrubbingEnabled = false;
        }
    }
}
