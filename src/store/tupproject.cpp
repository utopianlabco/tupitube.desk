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

#include "tupproject.h"
#include "tupscene.h"
#include "tuplayer.h"
#include "tupsoundlayer.h"
#include "tupframe.h"
#include "tupbackground.h"
#include "tuplibrary.h"
#include "tuplibraryobject.h"
#include "tupgraphiclibraryitem.h"
#include "tupitemfactory.h"
#include "tupprojectresponse.h"
#include "tupprojectloader.h"
#include "talgorithm.h"
#include <QUuid>
#include <QSet>
#include <QPair>

TupProject::TupProject(QObject *parent) : QObject(parent)
{
    #ifdef TUP_DEBUG
       qDebug() << "[TupProject()]";
    #endif    
    
    spaceMode = TupProject::NONE;
    currentBgColor = QColor(255, 255, 255);
    dimension = QSize(1920, 1080);
    fps = 24;
    sceneCounter = 0;
    isOpen = false;
    library = new TupLibrary("library", this);
    cachePath = "";
}

TupProject::~TupProject()
{
    #ifdef TUP_DEBUG
        qDebug() << "[~TupProject()]";
    #endif    
        
    scenesList.clear();
}

bool TupProject::loadLibrary(const QString &filename)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::loadLibrary()]";
    #endif

    QFile file(filename);

    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        int size = file.size();
        if (size == 0) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupProject::loadLibrary()] - Fatal Error: Library file (TPL) has size ZERO! ->" << filename;
            #endif
            file.close();
            return false;
        }

        QString content = QString::fromLocal8Bit(file.readAll());
        file.close();

        if (content.trimmed().isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupProject::loadLibrary()] - Fatal Error: Library file (TPL) is empty! ->" << filename;
            #endif
            return false;
        }

        library->fromXml(content);
        return true;
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::loadLibrary()] - Cannot open library from ->" << filename;
        #endif
        return false;
    }
}

void TupProject::registerLibrarySounds()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::registerLibrarySounds()]";
    #endif

    QList<TupLibraryObject *> soundList = library->getLibrarySoundItems();
    foreach(TupLibraryObject *sound, soundList)
        addSoundResource(sound);
}

void TupProject::clear()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::clear()]";
    #endif

    while (!scenesList.isEmpty()) {
         TupScene *scene = scenesList.takeFirst();
         if (scene) {
             scene->clear();
             delete scene;
         }
    }

    sceneCounter = 0;

}

void TupProject::setProjectName(const QString &name)
{
    projectName = name;
    kAppProp->setProjectDir(projectName);
}

void TupProject::setTempProjectName(const QString &tempFolder, const QString &name)
{
    projectName = name;
    kAppProp->setTempProjectDir(tempFolder, projectName);
}

void TupProject::setAuthor(const QString &author)
{
    projectAuthor = author;
}

void TupProject::setCurrentBgColor(const QColor &bgColor)
{
    currentBgColor = bgColor;
}

void TupProject::setSceneBgColor(int sceneIndex, const QColor &bgColor)
{

    setCurrentBgColor(bgColor);

    TupScene *scene = scenesList.at(sceneIndex);
    scene->setBgColor(bgColor);
}

void TupProject::setDescription(const QString &description)
{
    projectDesc = description;
}

void TupProject::setDimension(const QSize size)
{
    dimension = size;
}

void TupProject::setFPS(const int value, const int sceneIndex)
{
    if (sceneIndex == 0)
        fps = value;

    if (sceneIndex < scenesList.count()) {
        TupScene *scene = scenesList.at(sceneIndex);
        if (scene)
            scene->setFPS(value);
    }
}

void TupProject::setVersion(const QString &value)
{
    version = value.toFloat();
}

void TupProject::setDataDir(const QString &path)
{
    cachePath = path;
}

QString TupProject::getName() const
{
    return projectName;
}

QString TupProject::getAuthor() const
{
    return projectAuthor;
}

QString TupProject::getDescription() const
{
    return projectDesc;
}

QSize TupProject::getDimension() const
{
    return dimension;
}

int TupProject::getFPS(const int sceneIndex) const
{
    int value = 0;
    if (sceneIndex > -1 && sceneIndex < scenesList.size()) {
        if (sceneIndex == 0)
            return fps;

        TupScene *scene = scenesList.at(sceneIndex);
        value = fps;
        if (scene)
            value = scene->getFPS();
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::getFPS()] - Fatal Error: Invalid sceneIndex ->" << sceneIndex;
        #endif
    }

    return value;
}

float TupProject::getVersion()
{
    return version;
}

QColor TupProject::getCurrentBgColor() const
{
    return currentBgColor;
}

QColor TupProject::getSceneBgColor(int sceneIndex) const
{
    return scenesList.at(sceneIndex)->getBgColor();
}

QString TupProject::getDataDir() const
{
    return cachePath;
}

TupScene *TupProject::createScene(QString name, int position, bool loaded)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::createScene()] - name ->" << name;
        qDebug() << "[TupProject::createScene()] - position ->" << position;
        qDebug() << "[TupProject::createScene()] - loaded ->" << loaded;
    #endif

    if (position < 0 || position > scenesList.count())
        return nullptr;

    TupScene *scene = new TupScene(this, position, dimension, currentBgColor);
    scene->setFPS(fps);
    scenesList.insert(position, scene);
    sceneCounter++;
    scene->setSceneName(name);

    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::createScene()] - scenesList.count() ->" << scenesList.count();
    #endif

    if (loaded)
        TupProjectLoader::createScene(scene->getSceneName(), position, this);

    return scene;
}

void TupProject::updateScene(int position, TupScene *scene)
{
    scenesList.insert(position, scene);
}

bool TupProject::restoreScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::restoreScene()] - sceneIndex ->" << sceneIndex;
    #endif

    if (undoScenes.count() > 0) {
        TupScene *scene = undoScenes.takeLast();
        if (scene) {
            scenesList.insert(sceneIndex, scene);
            sceneCounter++;
            soundRecords = undoSoundRecords.takeLast();
            #ifdef TUP_DEBUG
                qDebug() << "[TupProject::restoreScene()] - Scene restored successfully!";
            #endif

            return true;
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[TupProject::restoreScene()] - Fatal Error: Scene from undoScenes is NULL!";
            #endif
        }

        return false;
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::restoreScene()] - Fatal Error: undoScenes stack is empty!";
        #endif
    }

    return false;
}

bool TupProject::duplicateScene(int sceneIndex, const QString &sceneName, const QString &commandId)
{
    Q_UNUSED(commandId)

    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::duplicateScene()] - sceneIndex ->" << sceneIndex;
        qDebug() << "[TupProject::duplicateScene()] - sceneName ->" << sceneName;
    #endif

    if (sceneAt(sceneIndex)) {
        QDomDocument doc;
        doc.appendChild(sceneAt(sceneIndex)->toXml(doc));
        QDomElement rootElement = doc.documentElement();
        rootElement.setAttribute("name", sceneName);

        TupScene *copy = createScene(sceneName, sceneIndex + 1, true);
        if (!copy)
            return false;
        copy->fromXml(doc.toString());
        sceneCounter++;
    } else {
        return false;
    }

    return true;
}

bool TupProject::removeScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeScene()] - sceneIndex ->" << sceneIndex;
    #endif

    TupScene *toRemove = sceneAt(sceneIndex);
    if (toRemove) {
        QString path = getDataDir() + "/scene" + QString::number(sceneIndex) + ".tps";
        if (QFile::exists(path)) {
            if (!QFile::remove(path)) {
                #ifdef TUP_DEBUG
                    qCritical() << "[TupProject::removeScene()] - Error removing file ->" << path;
                #endif
            
                return false;
            }
        }

        int total = sceneCounter - 1;
        if (sceneIndex < total) {
            for (int i=sceneIndex + 1; i<=total; i++) {
                 QString oldName = getDataDir() + "/scene" + QString::number(i) + ".tps";
                 QString newName = getDataDir() + "/scene" + QString::number(i-1) + ".tps";
                 QFile::rename(oldName, newName); 
            }
        }

        undoScenes << scenesList.takeAt(sceneIndex);
        undoSoundRecords << soundRecords;
        sceneCounter--;

        return true;
    } 

    return false;
}

bool TupProject::resetScene(int sceneIndex, const QString &newName)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::resetScene()] - sceneIndex ->" << sceneIndex;
    #endif

    TupScene *scene = sceneAt(sceneIndex);
    if (scene) {
        undoScenes << scenesList.takeAt(sceneIndex);
        undoSoundRecords << soundRecords;

        TupScene *emptyScene = new TupScene(this, sceneIndex, dimension, Qt::white);
        emptyScene->setSceneName(newName);
        emptyScene->setBasicStructure();
        scenesList.insert(sceneIndex, emptyScene);

        return true;
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::resetScene()] - No scene at index ->" << sceneIndex;
        #endif
    }

    return false;
}

QString TupProject::recoverScene(int sceneIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::recoverScene()] - sceneIndex ->" << sceneIndex;
    #endif

    TupScene *scene = undoScenes.takeLast();
    if (scene) {
        scenesList[sceneIndex] = scene;
        soundRecords = undoSoundRecords.takeLast();

        return scene->getSceneName();
    }

    return "";
}

bool TupProject::moveScene(int index, int newIndex)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::moveScene()] - index ->" << index;
        qDebug() << "[TupProject::moveScene()] - newIndex ->" << newIndex;
    #endif

    if (index < 0 || newIndex < 0) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::moveScene()] - Failed moving scene from ->" << index
                     << " to ->" << newIndex;
        #endif

        return false;
    }

    scenesList.swapItemsAt(index, newIndex);
    swapSoundScenes(index, newIndex);

    return true;
}

TupScene *TupProject::sceneAt(int sceneIndex) const
{    
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::sceneAt()] - sceneIndex ->" << sceneIndex;
    #endif    

    if (sceneIndex < 0) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::sceneAt()] - FATAL ERROR: index out of bound ->" << sceneIndex;
        #endif

        return nullptr;
    }

    return scenesList.value(sceneIndex);
}

TupBackground * TupProject::getBackgroundFromScene(int sceneIndex)
{
    if (sceneIndex < 0) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::getBackgroundFromScene()] - FATAL ERROR: index out of bound ->" << sceneIndex;
        #endif

        return nullptr;
    }

    return scenesList.value(sceneIndex)->sceneBackground();
}

int TupProject::visualIndexOf(TupScene *scene) const
{
    return scenesList.indexOf(scene);
}

void TupProject::fromXml(const QString &xml)
{
    QDomDocument document;

    if (!document.setContent(xml)) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupProject::fromXml()] - Fatal Error: Xml input is corrupt! ->" << xml;
        #endif

        return;
    }

    QDomElement root = document.documentElement();
    setVersion(root.attribute("version"));

    QDomNode n = root.firstChild();

    // int i = 0;
    while (!n.isNull()) {
       QDomElement e = n.toElement();

       if (!e.isNull()) {
           if (e.tagName() == "project") {
               setProjectName(e.attribute("name", getName()));
               QDomNode n1 = e.firstChild();
               e = n1.toElement();

               if (e.tagName() == "meta") {
                   QDomNode n1 = e.firstChild();

                   while (!n1.isNull()) {
                        QDomElement e1 = n1.toElement();
                        if (e1.tagName() == "author") {
                            if (e1.firstChild().isText())
                                setAuthor(e1.text());
                        } else if (e1.tagName() == "bgcolor" || e1.tagName() == "defaultBgColor") {
                            const QColor savedColor(e1.text());
                            if (savedColor.isValid())
                                currentBgColor = savedColor;
                        } else if (e1.tagName() == "description") {
                            if (e1.firstChild().isText())
                                setDescription(e1.text());
                        } else if (e1.tagName() == "dimension") {
                            if (e1.firstChild().isText()) {
                                QStringList list = e1.text().split(",");
                                int x = list.at(0).toInt();
                                int y = list.at(1).toInt();
                                if (x % 2)
                                    x++;
                                if (y % 2)
                                    y++;
                                QSize size(x, y);
                                setDimension(size);
                            }
                        } else if (e1.tagName() == "fps") {
                            if (e1.firstChild().isText())
                                fps = e1.text().toInt();
                        }
                        n1 = n1.nextSibling();
                    }
                }
            }
        }
        n = n.nextSibling();
        // i++;
    }
}

QDomElement TupProject::toXml(QDomDocument &doc) const
{
    QDomElement tupi = doc.createElement("Tupi");
    tupi.setAttribute("version", "1.1");

    QDomElement project = doc.createElement("project");
    project.setAttribute("name", projectName);

    QDomElement meta = doc.createElement("meta");

    QDomElement author = doc.createElement("author");
    author.appendChild(doc.createTextNode(projectAuthor));

    QDomElement description = doc.createElement("description");
    description.appendChild(doc.createTextNode(projectDesc));

    QDomElement size = doc.createElement("dimension");
    int w = dimension.width();
    if (w % 2)
        w++;
    int h = dimension.height();
    if (h % 2)
        h++;
    QString xy = QString::number(w) + "," + QString::number(h);
    size.appendChild(doc.createTextNode(xy));

    QDomElement fpsElement = doc.createElement("fps");
    QString frames = QString::number(fps);
    fpsElement.appendChild(doc.createTextNode(frames));

    QDomElement defaultColor = doc.createElement("defaultBgColor");
    defaultColor.appendChild(doc.createTextNode(currentBgColor.name()));
    meta.appendChild(defaultColor);
    meta.appendChild(author);
    meta.appendChild(description);
    meta.appendChild(size);
    meta.appendChild(fpsElement);

    project.appendChild(meta);
    tupi.appendChild(project);
    
    return tupi;
}

Scenes TupProject::getScenes() const
{
    return scenesList;
}

QStringList TupProject::getSceneNames()
{
    QStringList sceneNames;
    int scenesCount = scenesList.size();
    for (int i = 0; i < scenesCount; i++) {
        TupScene *scene = scenesList.at(i);
        if (scene)
            sceneNames << scene->getSceneName();
    }

    return sceneNames;
}

QList<int> TupProject::getFrameLimits()
{
    QList<int> limits;
    int scenesCount = scenesList.size();
    for (int i = 0; i < scenesCount; i++) {
        TupScene *scene = scenesList.at(i);
        if (scene)
            limits << scene->framesCount();
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::getFrameLimits()] - limits ->" << limits;
    #endif

    return limits;
}

bool TupProject::createSymbol(int type, const QString &name, const QByteArray &data, const QString &folder)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::createSymbol()] - name ->" << name;
        qDebug() << "[TupProject::createSymbol()] - folder ->" << folder;
    #endif

    if (!isOpen) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupProject::createSymbol()] - Fatal Error: Project is NOT open!";
        #endif

        return false;
    }

    if (library->createSymbol(TupLibraryObject::ObjectType(type), name, data, folder) == nullptr) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupProject::createSymbol()] - Fatal Error: Object can't be created. Data is NULL!";
        #endif    

        return false;
    }         

    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::createSymbol()] - Object added successfully ->" << name;
    #endif

    return true;
}

bool TupProject::removeSymbol(const QString &name, TupLibraryObject::ObjectType type)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeSymbol()]";
    #endif    
    
    int totalScenes = scenesList.size();
    for (int i = 0; i < totalScenes; i++) {
         TupScene *scene = scenesList.at(i);

         TupBackground *bg = scene->sceneBackground();
         if (bg) {
             TupFrame *frame = bg->vectorStaticFrame();
             if (frame) {
                 if (type != TupLibraryObject::Svg)
                     frame->removeImageItemFromFrame(name);
                 else
                     frame->removeSvgItemFromFrame(name);
             }

             frame = bg->vectorForegroundFrame();
             if (frame) {
                 if (type != TupLibraryObject::Svg)
                     frame->removeImageItemFromFrame(name);
                 else
                     frame->removeSvgItemFromFrame(name);
             }

             frame = bg->vectorDynamicFrame();
             if (frame) {
                 bool found = false;

                 if (type != TupLibraryObject::Svg)
                     found = frame->removeImageItemFromFrame(name);
                 else
                     found = frame->removeSvgItemFromFrame(name);

                 if (found)
                     bg->scheduleVectorRender(true);
             }
         }

         int totalLayers = scene->getLayers().size();
         for (int j = 0; j < totalLayers; j++) {
              TupLayer *layer = scene->getLayers().at(j);
              int totalFrames = layer->getFrames().size();
              for (int t = 0; t < totalFrames; t++) {
                   TupFrame *frame = layer->getFrames().at(t);
                   if (type != TupLibraryObject::Svg)
                       frame->removeImageItemFromFrame(name);
                   else
                       frame->removeSvgItemFromFrame(name);
              }
         }
    }

    return library->removeObject(name, true);
}

bool TupProject::addFolder(const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::addFolder()]";
    #endif

    TupLibraryFolder *folder = new TupLibraryFolder(name, this);

    return library->addFolder(folder);
}

bool TupProject::removeFolder(const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeFolder()]";
    #endif

    return library->removeFolder(name);
}

bool TupProject::renameFolder(const QString &oldName, const QString &newName)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::renameFolder()]";
    #endif

    return library->renameFolder(oldName, newName);
}

bool TupProject::moveObject(const QString &id, const QString &targetFolder)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::moveObject()] - id ->" << id << "targetFolder ->" << targetFolder;
    #endif

    if (targetFolder.isEmpty())
        return library->moveObjectToRoot(id);
    return library->moveObject(id, targetFolder);
}

bool TupProject::removeSound(const QString &name)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeSound()] - item ->" << name;
    #endif

    return library->removeObject(name, true);
}

bool TupProject::insertSymbolIntoFrame(TupProject::Mode spaceMode, const QString &name, int sceneIndex, 
                                       int layerIndex, int frameIndex, const QString &objectId)
{    
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::insertSymbolIntoFrame()] - spaceMode ->" << spaceMode;
    #endif
    
    TupFrame *frame = nullptr;
    TupScene *scene = this->sceneAt(sceneIndex);

    if (scene) {
        if (spaceMode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);

            if (layer)
                frame = layer->frameAt(frameIndex);
            else
                return false;

        } else if (spaceMode == TupProject::VECTOR_STATIC_BG_MODE) {
            TupBackground *bg = scene->sceneBackground();

            if (bg)
                frame = bg->vectorStaticFrame();
            else
                return false;

        } else if (spaceMode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
            TupBackground *bg = scene->sceneBackground();

            if (bg) {
                frame = bg->vectorDynamicFrame();
                bg->scheduleVectorRender(true);
            } else {
                return false;
            }

        } else if (spaceMode == TupProject::VECTOR_FG_MODE) {
            TupBackground *bg = scene->sceneBackground();

            if (bg)
                frame = bg->vectorForegroundFrame();
            else
                return false;

        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[TupProject::insertSymbolIntoFrame()] - Fatal Error: invalid spaceMode!";
            #endif

            return false;
        }

        if (frame) {
            TupLibraryObject *object = library->getObject(name);
            if (object) {
                switch (object->getObjectType()) {
                    case TupLibraryObject::Item:
                    {
                         TupGraphicLibraryItem *libraryItem = new TupGraphicLibraryItem(object->clone());
                         int zLevel = frame->getTopZLevel();
                         libraryItem->setZValue(zLevel);
                         frame->addLibraryItem(name, libraryItem);
                    }
                    break;
                    case TupLibraryObject::Image:
                    {
                         TupGraphicLibraryItem *libraryItem = new TupGraphicLibraryItem(object);
                         int imageW = static_cast<int>(libraryItem->boundingRect().width());
                         int imageH = static_cast<int> (libraryItem->boundingRect().height());

                         qreal xPos = 0;
                         qreal yPos = 0;
                         if (dimension.width() > imageW)
                             xPos = (dimension.width() - imageW) / 2;
                         if (dimension.height() > imageH)
                             yPos = (dimension.height() - imageH) / 2;

                         libraryItem->moveBy(xPos, yPos);

                         int zLevel = frame->getTopZLevel();
                         libraryItem->setZValue(zLevel);
                         frame->addItem(name, libraryItem);
                    }
                    break;
                    case TupLibraryObject::Svg:
                    {
                         QString path(object->getDataPath());
                         TupSvgItem *svgItem = new TupSvgItem(path, frame);
                         svgItem->setSymbolName(name);
                         svgItem->setObjectId(objectId);

                         int svgW = static_cast<int> (svgItem->boundingRect().width());
                         int svgH = static_cast<int> (svgItem->boundingRect().height());
                         if (dimension.width() < svgW || dimension.height() < svgH) {
                             qreal factorW = static_cast<qreal>(dimension.width()) / static_cast<qreal>(svgW);
                             qreal factorH = static_cast<qreal>(dimension.height()) / static_cast<qreal>(svgH);
                             if (svgW < svgH) {
                                 svgItem->setScale(factorW);
                                 svgW = static_cast<int> (svgW * factorW);
                                 svgH = static_cast<int> (svgH * factorW);
                             } else {
                                 svgItem->setScale(factorH);
                                 svgW = static_cast<int> (svgW * factorH);
                                 svgH = static_cast<int> (svgH * factorH);
                             }
                         }

                         qreal xPos = 0;
                         qreal yPos = 0;
                         if (dimension.width() > svgW)
                             xPos = (dimension.width() - svgW) / 2;
                         if (dimension.height() > svgH)
                             yPos = (dimension.height() - svgH) / 2;

                         svgItem->moveBy(xPos, yPos);

                         int zLevel = frame->getTopZLevel();
                         svgItem->setZValue(zLevel);
                         frame->addSvgItem(name, svgItem);
                    }
                    break;
                    /*
                    case TupLibraryObject::Text:
                    {
                         // SQA: Just out of curiosity, check if this case really happens!
                         // tFatal() << "TupProject::insertSymbolIntoFrame() - Just tracing text!";
                         TupGraphicLibraryItem *libraryItem = new TupGraphicLibraryItem(object);

                         int zLevel = frame->getTopZLevel();
                         libraryItem->setZValue(zLevel);
                         frame->addItem(name, libraryItem);
                    }
                    break;
                    */
                    case TupLibraryObject::Audio:
                    {
                         TupSoundLayer *sound = scene->createSoundLayer(scene->getSoundLayers().count());
                         sound->fromSymbol(object->getSymbolName());
                    }
                    break;
                    default:
                         #ifdef TUP_DEBUG
                             qDebug() << "[TupProject::insertSymbolIntoFrame()] -> Unknown Object Type";
                         #endif
                    break;
                }

                return true;
            } else {                
                #ifdef TUP_DEBUG
                    qDebug() << "[TupProject::insertSymbolIntoFrame()] - Object NOT found at library! ->" << name;
                #endif
                
                return false;
            }
        } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupProject::insertSymbolIntoFrame()] - Invalid frame!";
                #endif
        }
    } else {        
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::insertSymbolIntoFrame()] - Invalid scene!";
        #endif
    }

    return false;
}

bool TupProject::removeSymbolFromFrame(const QString &name, TupLibraryObject::ObjectType type)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeSymbolFromFrame()] - Removing symbol from project ->" << name;
    #endif
    
    if (type == TupLibraryObject::Folder) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupProject::removeSymbolFromFrame()] - Ignoring! Object is a folder ->" << name;
        #endif

        return true;
    }

    int totalScenes = scenesList.size();
    for (int i = 0; i < totalScenes; i++) {
         TupScene *scene =  scenesList.at(i);
         int totalLayers = scene->getLayers().size();
         for (int j = 0; j < totalLayers; j++) {
              TupLayer *layer = scene->getLayers().at(j);
              int totalFrames = layer->getFrames().size(); 
              for (int t = 0; t < totalFrames; t++) {
                   TupFrame *frame = layer->getFrames().at(t);
                   if (type != TupLibraryObject::Svg)
                       frame->removeImageItemFromFrame(name);
                   else
                       frame->removeSvgItemFromFrame(name);
              }
         }

         TupBackground *bg = scene->sceneBackground();
         if (bg) {
             TupFrame *frame = bg->vectorStaticFrame();
             if (frame) {
                 if (type == TupLibraryObject::Svg)
                     frame->removeSvgItemFromFrame(name);
                 else
                     frame->removeImageItemFromFrame(name);
             }

             frame = bg->vectorForegroundFrame();
             if (frame) {
               if (type == TupLibraryObject::Svg)
                   frame->removeSvgItemFromFrame(name);
               else
                   frame->removeImageItemFromFrame(name);
             }

             frame = bg->vectorDynamicFrame();
             if (frame) {
                 bool found = false;

                 if (type == TupLibraryObject::Svg)
                     found = frame->removeSvgItemFromFrame(name);
                 else
                     found = frame->removeImageItemFromFrame(name);

                 if (found)
                     bg->scheduleVectorRender(true);
             }
         }
    }

    return true;
}

bool TupProject::updateSymbolId(TupLibraryObject::ObjectType type, const QString &oldId, const QString &newId)
{
    int scenesCount = scenesList.size();
    for (int i = 0; i < scenesCount; i++) {
         TupScene *scene = scenesList.at(i);
         int layersCount = scene->getLayers().size();
         for (int j = 0; j < layersCount; j++) {
              TupLayer *layer = scene->getLayers().at(j);
              int framesCount = layer->getFrames().size();  
              for (int t = 0; t < framesCount; t++) {
                   TupFrame *frame = layer->getFrames().at(t); 
                   if (type != TupLibraryObject::Svg)
                       frame->updateIdFromFrame(oldId, newId);
                   else 
                       frame->updateSvgIdFromFrame(oldId, newId);
              }
         }

         TupBackground *bg = scene->sceneBackground();
         if (bg) {
             TupFrame *frame = bg->vectorStaticFrame();
             if (frame) {
                 if (type != TupLibraryObject::Svg)
                     frame->updateIdFromFrame(oldId, newId);
                 else
                     frame->updateSvgIdFromFrame(oldId, newId);
             }

             frame = bg->vectorForegroundFrame();
             if (frame) {
               if (type != TupLibraryObject::Svg)
                   frame->updateIdFromFrame(oldId, newId);
               else
                   frame->updateSvgIdFromFrame(oldId, newId);
             }

             frame = bg->vectorDynamicFrame();
             if (frame) {
                 if (type != TupLibraryObject::Svg)
                     frame->updateIdFromFrame(oldId, newId);
                 else
                     frame->updateSvgIdFromFrame(oldId, newId);
             }
         }
    }

    return true;
}

void TupProject::reloadLibraryItem(TupLibraryObject::ObjectType type, const QString &id, TupLibraryObject *object)
{
    int scenesCount = scenesList.size();
    for (int i = 0; i < scenesCount; i++) {
         TupScene *scene = scenesList.at(i);
         int layersCount = scene->getLayers().size();
         for (int j = 0; j < layersCount; j++) {
              TupLayer *layer = scene->getLayers().at(j);
              int framesCount = layer->getFrames().size();
              for (int t = 0; t < framesCount; t++) {
                   TupFrame *frame = layer->getFrames().at(t);
                   if (type == TupLibraryObject::Svg)
                       frame->reloadSVGItem(id, object);
                   else
                       frame->reloadGraphicItem(id, object->getDataPath());
              }
         }

         TupBackground *bg = scene->sceneBackground();
         if (bg) {
             TupFrame *frame = bg->vectorStaticFrame();
             if (frame) {
                 if (type == TupLibraryObject::Svg)
                     frame->reloadSVGItem(id, object);
                 else
                     frame->reloadGraphicItem(id, object->getDataPath());
             }

             frame = bg->vectorForegroundFrame();
             if (frame) {
                 if (type == TupLibraryObject::Svg)
                     frame->reloadSVGItem(id, object);
                 else
                     frame->reloadGraphicItem(id, object->getDataPath());
             }

             frame = bg->vectorDynamicFrame();
             if (frame) {
                 if (type == TupLibraryObject::Svg)
                     frame->reloadSVGItem(id, object);
                 else
                     frame->reloadGraphicItem(id, object->getDataPath());
             }
         }
    }
}

TupLibrary *TupProject::getLibrary()
{
    return library;
}

void TupProject::setLibrary(TupLibrary *lib)
{
    library = lib;
}

bool TupProject::isLibraryEmpty()
{
    return library->isEmpty();
}

void TupProject::emitResponse(TupProjectResponse *response)
{
    emit responsed(response);
}

void TupProject::migrateSvgInstanceIds()
{
    // IDs are resolved within each frame. Tweener targeting compares members
    // frame-by-frame, so cross-frame identity must be preserved when present.
    const QUuid ns(QStringLiteral("{e471f2b0-59c7-5d9c-8d5f-9f5785d12f92}"));

    const auto normalizeFrame = [ns](TupFrame *frame, const QString &key) {
        if (!frame)
            return;

        QSet<QString> seenInFrame;
        for (int i = 0; i < frame->svgItemsCount(); ++i) {
            TupSvgItem *item = frame->svgAt(i);
            if (!item)
                continue;

            QString id = item->objectId().trimmed();
            const QUuid parsed(id);
            const bool invalid = parsed.isNull();
            const bool duplicateInFrame = !invalid && seenInFrame.contains(id);

            if (invalid || duplicateInFrame) {
                int attempt = 0;
                do {
                    id = QUuid::createUuidV5(
                        ns,
                        (QStringLiteral("svg-instance:") + key
                         + QStringLiteral(":") + QString::number(i)
                         + QStringLiteral(":") + QString::number(attempt++)).toUtf8())
                        .toString(QUuid::WithoutBraces);
                } while (seenInFrame.contains(id));

                item->setObjectId(id);
            }

            seenInFrame.insert(id);
        }
    };

    for (int s = 0; s < scenesCount(); ++s) {
        TupScene *scene = sceneAt(s);
        if (!scene)
            continue;
        const QString prefix = QStringLiteral("scene:%1:").arg(s);
        for (int l = 0; l < scene->layersCount(); ++l) {
            TupLayer *layer = scene->layerAt(l);
            if (!layer)
                continue;
            for (int f = 0; f < layer->framesCount(); ++f)
                normalizeFrame(layer->frameAt(f), prefix + QStringLiteral("layer:%1:frame:%2").arg(l).arg(f));
        }
        TupBackground *bg = scene->sceneBackground();
        if (bg) {
            normalizeFrame(bg->vectorStaticFrame(), prefix + QStringLiteral("bg:static"));
            normalizeFrame(bg->vectorDynamicFrame(), prefix + QStringLiteral("bg:dynamic"));
            normalizeFrame(bg->vectorForegroundFrame(), prefix + QStringLiteral("bg:foreground"));
        }
    }
}

void TupProject::setOpen(bool open)
{
    isOpen = open;
}

bool TupProject::isProjectOpen()
{
    return isOpen;
}

int TupProject::scenesCount() const
{
    return scenesList.count();
}

void TupProject::updateSpaceContext(TupProject::Mode mode)
{
    spaceMode = mode;
}

TupProject::Mode TupProject::spaceContext()
{
    return spaceMode;
}

void TupProject::importLayer(int sceneIndex, const QString &layer)
{
    TupScene *scene = scenesList.at(sceneIndex);
    scene->addLayer(layer);
}

void TupProject::updateRasterBackground(TupProject::Mode spaceContext, int sceneIndex, const QString &imgPath)
{
    scenesList.at(sceneIndex)->updateRasterBackground(spaceContext, imgPath);
}

void TupProject::releaseLipSyncVoices(int sceneIndex, const QString &lipSyncName)
{
    TupScene *scene = scenesList.at(sceneIndex);
    if (scene) {
        TupLipSync *lipsync = scene->getLipSync(lipSyncName);
        if (lipsync) {
            QString soundKey = lipsync->getSoundFile();
            library->releaseLipSyncVoices(soundKey);
            if (!updateSoundType(soundKey, Effect)) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupProject::releaseLipSyncVoices()] - "
                                  "Fatal Error: Couldn't update sound resource type ->"
                               << soundKey;
                #endif
            }
        }
    }
}

// Sound Records API

SoundResource TupProject::getSoundResource(const QString &key)
{
    SoundResource sound;
    foreach(SoundResource record, soundRecords) {
        if (record.key.compare(key) == 0) {
            sound = record;
            break;
        }
    }

    return sound;
}

void TupProject::addSoundResource(TupLibraryObject *object)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::addSoundResource()] - Symbol name ->" << object->getSymbolName();
        QList<SoundScene> scenes = object->getAudioScenes();
        qDebug() << "[TupProject::addSoundResource()] - scenes ->" << scenes.size();
        if (scenes.isEmpty()) {
            qDebug() << "[TupProject::addSoundResource()] - Warning: No scenes available!";
        } else {
            SoundScene scene = scenes.first();
            qDebug() << "[TupProject::addSoundResource()] - frames ->" << scene.frames;
        }
    #endif

    SoundResource record = object->getSoundResourceParams();
    soundRecords << record;
}

bool TupProject::removeSoundResource(const QString &id)
{
    #ifdef TUP_DEBUG
        qDebug() << "---";
        qDebug() << "[TupProject::removeSoundResource()] - id ->" << id;
        qDebug() << "[TupProject::removeSoundResource()] - soundRecords.size() ->" << soundRecords.size();
    #endif

    for (int i=0; i<soundRecords.size(); i++) {
        SoundResource item = soundRecords.at(i);
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::removeSoundResource()] - record key ->" << item.key;
        #endif
        if (item.key.compare(id) == 0) {
            soundRecords.removeAt(i);
            #ifdef TUP_DEBUG
                qDebug() << "[TupProject::removeSoundResource()] - Success!";
                qDebug() << "---";
            #endif

            return true;
        }
    }
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::removeSoundResource()] - Failed!";
        qDebug() << "---";
    #endif

    return false;
}

bool TupProject::updateSoundResourcesItem(TupLibraryObject *item)
{
    int size = soundRecords.count();
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::updateSoundResourcesItem()] - item ->"
                 << item->getSymbolName();
        qDebug() << "[TupProject::updateSoundResourcesItem()] - item path ->"
                 << item->getDataPath();
        qDebug() << "[TupProject::updateSoundResourcesItem()] - soundRecords.count() ->"
                 << size;
    #endif

    for(int i=0; i<size; i++) {
        SoundResource record = soundRecords.at(i);
        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::updateSoundResourcesItem()] - record path ->"
                     << record.path;
        #endif

        if (item->getSymbolName().compare(record.key) == 0) {
            record = item->getSoundResourceParams();
            soundRecords.replace(i, record);

            #ifdef TUP_DEBUG
                qDebug() << "[TupProject::updateSoundResourcesItem()] - Record updated successfully!";
            #endif

            return true;
        }
    }

    return false;
}

void TupProject::updateLibraryPaths(const QString &newPath)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::updateLibraryPaths()] - newPath ->" << newPath;
    #endif

    library->updatePaths(newPath);
    updateSoundPaths(newPath);
}

void TupProject::updateSoundPaths(const QString &newPath)
{
    #ifdef TUP_DEBUG
        qDebug() << "---";
        qDebug() << "[TupProject::updateSoundPaths()] - newPath ->" << newPath;
        qDebug() << "[TupProject::updateSoundPaths()] - old path ->" << kAppProp->projectDir();
        qDebug() << "[TupProject::updateSoundPaths()] - soundRecords.size() ->" << soundRecords.size();
        qDebug() << "---";
    #endif

    for (int i=0; i<soundRecords.size(); i++) {
        SoundResource item = soundRecords.at(i);
        QString oldPath = item.path;
        int range = oldPath.length() - oldPath.indexOf("audio");
        QString path = newPath + "/" + oldPath.right(range);

        #ifdef TUP_DEBUG
            qDebug() << "[TupProject::updateSoundPaths()] - oldPath ->" << oldPath;
            qDebug() << "[TupProject::updateSoundPaths()] - path ->" << path;
        #endif

        item.path = path;
        soundRecords[i] = item;
    }
}

bool TupProject::updateSoundType(const QString audioId, SoundType type)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::updateSoundType()] - audioId ->" << audioId;
    #endif

    for (int i=0; i<soundRecords.size(); i++) {
        SoundResource item = soundRecords.at(i);
        if (item.key.compare(audioId) == 0) {
            item.type = type;
            soundRecords[i] = item;

            return true;
        }
    }

    return false;
}

bool TupProject::updateSoundFramesToPlay(const QString audioId, int sceneIndex, QList<int> frames)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::updateSoundFramesToPlay()] - audioId ->" << audioId;
        qDebug() << "[TupProject::updateSoundFramesToPlay()] - sceneIndex ->" << sceneIndex;
        qDebug() << "[TupProject::updateSoundFramesToPlay()] - soundRecords.size() ->" << soundRecords.size();
    #endif

    for (int i=0; i<soundRecords.size(); i++) {
        SoundResource sound = soundRecords.at(i);
        if (sound.key.compare(audioId) == 0) {
            library->updateSoundFramesToPlay(audioId, sceneIndex, frames);
            QList<SoundScene> scenes = sound.scenes;
            if (!scenes.isEmpty()) {
                for (int j=0; j<scenes.size(); j++) {
                    SoundScene scene = scenes.at(j);
                    if (scene.sceneIndex == sceneIndex) {
                        scene.frames = frames;
                        scenes.replace(j, scene);
                        break;
                    }
                }
                sound.scenes = scenes;
                soundRecords.replace(i, sound);
            } else { // No scenes
                SoundScene scene;
                scene.sceneIndex = sceneIndex;
                scene.frames = frames;
                sound.scenes << scene;
                soundRecords.replace(i, sound);
            }

            return true;
        }
    }

    return false;
}

QList<SoundResource> TupProject::getSoundResourcesList() const
{
    #ifdef TUP_DEBUG
        qDebug() << "";
        qDebug() << "[TupProject::getSoundResourcesList()] - items size ->"
                 << soundRecords.size();
        foreach(SoundResource resource, soundRecords) {
            qDebug() << "---";
            qDebug() << "resource key ->" << resource.key;
            qDebug() << "resource path ->" << resource.path;
            QList<SoundScene> scenes = resource.scenes;
            foreach(SoundScene scene, scenes) {
               qDebug() << "   scene.sceneIndex ->" << scene.sceneIndex;
               qDebug() << "   scene.frames ->" << scene.frames;
            }
        }
        qDebug() << "";
    #endif

    return soundRecords;
}

bool TupProject::sceneHasAudio(int sceneIndex) const
{
    foreach(SoundResource resource, soundRecords) {
        if (resource.isBackgroundTrack && !resource.muted)
            return true;
        foreach(SoundScene scene, resource.scenes) {
            if (scene.sceneIndex == sceneIndex && !scene.frames.isEmpty() && !resource.muted)
                return true;
        }
    }
    return false;
}

void TupProject::swapSoundScenes(int sceneIndex, int newSceneIndex)
{
    for(int i=0; i<soundRecords.size(); i++) {
        SoundResource sound = soundRecords.at(i);
        if (!sound.isBackgroundTrack) {
            library->swapSoundScenes(sceneIndex, newSceneIndex);
            QList<SoundScene> scenes = sound.scenes;
            if (!scenes.isEmpty()) {
               for (int j=0; j<scenes.size(); j++) {
                SoundScene scene = scenes.at(j);
                if (scene.sceneIndex == sceneIndex) {
                    scene.sceneIndex = newSceneIndex;
                    scenes.replace(j, scene);
                } else if (scene.sceneIndex == newSceneIndex) {
                    scene.sceneIndex = sceneIndex;
                    scenes.replace(j, scene);
                }
               }
               sound.scenes = scenes;
               soundRecords.replace(i, sound);
            }
        }
    }
}

bool TupProject::hasLibrarySounds()
{
    return !soundRecords.isEmpty();
}

int TupProject::soundsListSize()
{
    return soundRecords.size();
}

void TupProject::resetSoundRecordsList()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupProject::resetSoundRecordsList()]";
    #endif

    if (!soundRecords.isEmpty())
        soundRecords.clear();
}
