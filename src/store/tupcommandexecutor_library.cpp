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

#include "tupcommandexecutor.h"
#include "tupproject.h"
#include "tupscene.h"
#include "tuplayer.h"
#include "tupframe.h"
#include "tupprojectrequest.h"
#include "tupprojectresponse.h"

// This method adds an object into the library

bool TupCommandExecutor::createSymbol(TupLibraryResponse *response)
{
    QString id = response->getArg().toString();

    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::createSymbol()]";
        qDebug() << "*** Creating object ->" << id;
    #endif

    if (response->symbolType() == TupLibraryObject::Folder) {
        if (project->addFolder(id)) {
            emit responsed(response);
            return true;
        }
    } else {
        // For library symbols, action inversion already resolves Add/Remove
        // semantics for undo/redo. Creation must therefore execute in any
        // replay mode when the resolved action is Add.
        if (project->createSymbol(response->symbolType(), id, response->getData(),
                                  response->getParent())) {
            emit responsed(response);
            return true;
        }
    }

    return false;
}

// This method removes an object from the library

bool TupCommandExecutor::removeSymbol(TupLibraryResponse *response)
{
    QString id = response->getArg().toString();

    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::removeSymbol()]";
        qDebug() << "*** Removing object ->" << id;
    #endif

    if (response->symbolType() == TupLibraryObject::Folder) {
        if (project->removeFolder(id)) {
            emit responsed(response);
            return true;
        }
    } else {
        if (response->symbolType() == TupLibraryObject::Audio) {
            if (project->removeSound(id)) {
                emit responsed(response);
                return true;
            }
        } else {
            if (project->removeSymbol(id, response->symbolType())) {
                emit responsed(response);
                return true;
            }
        }
    }

    return false;
}

bool TupCommandExecutor::renameSymbol(TupLibraryResponse *response)
{
    const QString oldId = response->getArg().toString();
    const QString newId = response->getParent();

    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::renameSymbol()]";
        qDebug() << "*** Renaming object ->" << oldId << "to" << newId;
    #endif

    if (oldId.trimmed().isEmpty() || newId.trimmed().isEmpty())
        return false;

    if (response->symbolType() == TupLibraryObject::Folder) {
        if (project->renameFolder(oldId, newId)) {
            emit responsed(response);
            return true;
        }
    }

    return false;
}

bool TupCommandExecutor::moveSymbol(TupLibraryResponse *response)
{
    const QString id = response->getArg().toString();
    const QString targetFolder = response->getParent();

    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::moveSymbol()] - id ->" << id
                 << "targetFolder ->" << targetFolder;
    #endif

    if (id.trimmed().isEmpty())
        return false;

    if (project->moveObject(id, targetFolder)) {
        emit responsed(response);
        return true;
    }

    return false;
}

// This method inserts an object into one frame 

bool TupCommandExecutor::insertSymbolIntoFrame(TupLibraryResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::insertSymbolIntoFrame()] - "
                    "Adding symbol to project ->" << response->getArg().toString();
    #endif

    if (project->scenesCount() > 0) {
        if (project->insertSymbolIntoFrame(response->getSpaceMode(), response->getArg().toString(), 
            response->getSceneIndex(), response->getLayerIndex(), response->getFrameIndex(),
            response->getCommandId())) {
            emit responsed(response);
            return true;
        } 
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupCommandExecutor::insertSymbolIntoFrame()] - No scenes available!";
        #endif
    }

    return false;
}

// This method removes an object from one frame

bool TupCommandExecutor::removeSymbolFromFrame(TupLibraryResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::removeSymbolFromFrame()]";
    #endif

    if (project->scenesCount() > 0) {
        if (project->removeSymbolFromFrame(response->getArg().toString(), response->symbolType())) {
            TupScene *scene = project->sceneAt(response->getSceneIndex());
            if (scene) {
                TupLayer *layer = scene->layerAt(response->getLayerIndex());
                if (layer) {
                    TupFrame *frame = layer->frameAt(response->getFrameIndex());
                    if (frame) 
                        response->setFrameState(frame->isEmpty());
                }
            }
            emit responsed(response);
            return true;
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "TupCommandExecutor::removeSymbolFromFrame() - Error: Symbol can't be removed from project!";
            #endif
        }
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "TupCommandExecutor::removeSymbolFromFrame() - No scenes available!";
        #endif
    }

    return false;
}
