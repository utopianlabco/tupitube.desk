/***************************************************************************
 *   Project TupiTube Desk                                                 *
 *   Project Contact: info@tupitube.com                                    *
 *   Project Website: http://www.tupitube.com                              *
 *                                                                         *
 *   Developers:                                                           *
 *   2025:                                                                 *
 *    Utopian Lab Development Team                                         *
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

#include "tupclipboardsyncpackage.h"

TupClipboardSyncPackage::TupClipboardSyncPackage(int sceneIndex,
                                                 int firstLayer, int lastLayer,
                                                 int firstFrame, int lastFrame)
    : QDomDocument()
{
    QDomElement root = createElement("clipboard_sync");
    root.setAttribute("scene", sceneIndex);
    root.setAttribute("firstLayer", firstLayer);
    root.setAttribute("lastLayer", lastLayer);
    root.setAttribute("firstFrame", firstFrame);
    root.setAttribute("lastFrame", lastFrame);
    appendChild(root);
}

TupClipboardSyncPackage::~TupClipboardSyncPackage()
{
}
