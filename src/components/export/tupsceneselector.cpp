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

#include "tupsceneselector.h"

#include <QListWidget>
#include <QListWidgetItem>

TupSceneSelector::TupSceneSelector() : TupExportWizardPage(tr("Select Scenes")),
                                       format(static_cast<ExportOutputFormat>(-1)), duration(0.0)
{
    setTag("SCENE");
    m_selector = new TItemSelector(tr("Add Scene"), tr("Remove Scene"));

    connect(m_selector, SIGNAL(changed()), this, SLOT(updateState()));

    setWidget(m_selector);
}

TupSceneSelector::~TupSceneSelector()
{
}

bool TupSceneSelector::isComplete() const
{
    return m_selector->selectedItems().count() > 0;
}

void TupSceneSelector::resetUI()
{
}

void TupSceneSelector::setFormatType(ExportOutputFormat exportFormat)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupSceneSelector::setFormatType()] - format ->" << exportFormat;
    #endif

    format = exportFormat;
    bool visible = false;
    if (format == Animation)
        visible = true;

    setDurationLabelVisible(visible);
}

void TupSceneSelector::setScenes(const QList<TupScene *> &scenesList, int fps)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupSceneSelector::setScenes()]";
    #endif

    QList<int> selectedIndexes = m_selector->selectedIndexes();

    scenes = scenesList;
    duration = 0;
    sceneDuration.clear();
    m_selector->clear();

    if (scenes.isEmpty() || fps <= 0) {
        qWarning() << "[TupSceneSelector::setScenes()] - Invalid scenes or FPS";
        m_selector->updateDurationLabel(QString::number(0.0, 'f', 2));
        emit completed();
        return;
    }

    int pos = 1;
    foreach (TupScene *scene, scenes) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupSceneSelector::setScenes()] - Adding scene ->" << scene->getSceneName();
        #endif

        sceneDuration << static_cast<double>(scene->framesCount()) / static_cast<double>(fps);
        m_selector->addItem(QString("%1: ").arg(pos) + scene->getSceneName());
        pos++;
    }

    if (scenes.count() == 1) {
        TupScene *scene = scenes.first();
        m_selector->addSelectedItem(QString("1: ") + scene->getSceneName());
        duration = sceneDuration.first();
    } else {
        foreach (int index, selectedIndexes) {
            if (index >= 0 && index < scenes.count())
                m_selector->addSelectedItem(QString("%1: ").arg(index + 1) + scenes.at(index)->getSceneName());
        }

        if (format == Animation) {
            duration = 0;
            foreach (int index, m_selector->selectedIndexes()) {
                if (index >= 0 && index < sceneDuration.size())
                    duration += sceneDuration.at(index);
            }
        } else {
            duration = sceneDuration.first();
        }

        m_selector->selectFirstItem();
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupSceneSelector::setScenes()] - Available scenes ->" << (pos - 1);
        qDebug() << "[TupSceneSelector::setScenes()] - Scene duration ->" << duration;
        qDebug() << "[TupSceneSelector::setScenes()] - duration ->" << QString::number(duration,'f',2);
    #endif

    m_selector->updateDurationLabel(QString::number(duration,'f',2));
    updateState();
}

void TupSceneSelector::aboutToNextPage()
{
    emit selectedScenes(m_selector->selectedIndexes());
}

void TupSceneSelector::updateState()
{
    QList<int> indexes = m_selector->selectedIndexes();

    #ifdef TUP_DEBUG
        qDebug() << "[TupSceneSelector::updateState()] - selected indexes ->" << indexes;
        qDebug() << "[TupSceneSelector::updateState()] - format ->" << format;
    #endif

    if (format == Animation) {
        duration = 0;
        foreach(int index, indexes) {
            if (index >= 0 && index < sceneDuration.size())
                duration += sceneDuration.at(index);
        }

        #ifdef TUP_DEBUG
            qDebug() << "[TupSceneSelector::updateState()] - duration ->" << duration;
            qDebug() << "[TupSceneSelector::updateState()] - duration ->" << QString::number(duration,'f',2);
        #endif

        m_selector->updateDurationLabel(QString::number(duration,'f',2));
    }

    emit completed();
}

void TupSceneSelector::updateScenesList()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupSceneSelector::updateScenesList()] - duration ->" << duration;
    #endif
}

void TupSceneSelector::setDurationLabelVisible(bool visible)
{
    m_selector->setDurationLabelVisible(visible);
}
