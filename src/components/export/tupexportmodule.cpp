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

#include "tupexportmodule.h"
#include "tapptheme.h"
#include "tconfig.h"
#include "tosd.h"
#include "tupexportpluginobject.h"
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QUuid>

TupExportModule::TupExportModule(TupProject *project, OutputFormat output,
                                 QString title) : TupExportWizardPage(title), fps(0), m_currentExporter(nullptr),
                                 m_currentFormat(TupExportInterface::NONE), m_project(project)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::TupExportModule()] - title ->" << title;
    #endif

    outputFormat = output;
    transparency = false;
    browserWasOpened = false;

    if (output == Animation) {
        setTag("ANIMATION");
    } else if (output == ImagesArray) {
        setTag("IMAGES_ARRAY");
    } else if (output == AnimatedImage) {
        setTag("ANIMATED_IMAGE");
    }

    bgTransparency = new QCheckBox(tr("Enable Background Transparency"));

    QWidget *container = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(container);
    TCONFIG->beginGroup("General");
    path = TCONFIG->value("DefaultPath", QDir::homePath()).toString();

    QHBoxLayout *prefixLayout = new QHBoxLayout;
    prefixLayout->addWidget(new QLabel(tr("Image Name Prefix: ")));
    QHBoxLayout *filePathLayout = new QHBoxLayout;
    if (output == ImagesArray)
        filePathLayout->addWidget(new QLabel(tr("Directory: ")));
    else // Animation or AnimatedImage
        filePathLayout->addWidget(new QLabel(tr("File: ")));

    QString prefix = m_project->getName() + "_img";
    m_prefix = new QLineEdit(prefix);

    m_filePath = new QLineEdit;
    connect(m_filePath, SIGNAL(textChanged(const QString &)), this, SLOT(updateState(const QString &)));

    if (output == ImagesArray)
        connect(m_prefix, SIGNAL(textChanged(const QString &)), this, SLOT(updateState(const QString &)));

    filePathLayout->addWidget(m_filePath);

    QToolButton *button = new QToolButton;
    button->setIcon(QIcon(THEME_DIR + "icons/open.png"));
    button->setToolTip(tr("Choose another path"));

    if (output == ImagesArray)
        connect(button, SIGNAL(clicked()), this, SLOT(chooseDirectory()));
    else
        connect(button, SIGNAL(clicked()), this, SLOT(chooseFile()));

    filePathLayout->addWidget(button);

    if (output == ImagesArray) {
        prefixLayout->addWidget(m_prefix);
        prefixLayout->addWidget(new QLabel(tr("i.e. ") + "<B>" + prefix + "</B>01.png / jpeg / svg"));
        layout->addLayout(prefixLayout);
    }

    layout->addLayout(filePathLayout);

    QWidget *configWidget = new QWidget;
    QHBoxLayout *configureLayout = new QHBoxLayout(configWidget);
    configureLayout->addStretch();

    dimension = m_project->getDimension();
    /*
    int maxDimension = dimension.width();
    if (maxDimension < dimension.height())
        maxDimension = dimension.height();
    */

    if (output == ImagesArray) {
        connect(bgTransparency, SIGNAL(toggled(bool)), this, SLOT(enableTransparency(bool)));
        configureLayout->addWidget(bgTransparency);
    }

    TCONFIG->beginGroup("Theme");
    int uiTheme = TCONFIG->value("UITheme", DARK_THEME).toInt();
    QString style = "QProgressBar { background-color: #DDDDDD; text-align: center; color: #FFFFFF; border-radius: 2px; } ";
    QString color = "#009500";
    if (uiTheme == DARK_THEME)
        color = "#444444";
    style += "QProgressBar::chunk { background-color: " + color + "; border-radius: 2px; }";

    progressBar = new QProgressBar;
    progressBar->setTextVisible(true);
    progressBar->setStyleSheet(style);
    progressBar->setRange(1, 100);

    progressWidget = new QWidget;
    progressLabel = new QLabel("");
    progressLabel->setAlignment(Qt::AlignHCenter);
    QVBoxLayout *progressLayout = new QVBoxLayout(progressWidget);
    progressLayout->addSpacing(50);
    progressLayout->addWidget(progressLabel);
    progressLayout->addWidget(progressBar);
    progressLayout->addSpacing(50);
    progressWidget->setVisible(false);

    configureLayout->addStretch();
    layout->addWidget(configWidget);
    layout->addWidget(progressWidget);
    layout->addStretch();

    setWidget(container);
}

TupExportModule::~TupExportModule()
{
}

bool TupExportModule::isComplete() const
{
    return !m_filePath->text().isEmpty();
}

void TupExportModule::resetUI()
{
}

void TupExportModule::setScenesIndexes(const QList<int> &indexes)
{
    sceneIndexes = indexes;
    scenes = scenesToExport();
    fps = 0;
    if (scenes.isEmpty() || !scenes.first()) {
        qWarning() << "[TupExportModule::setScenesIndexes()] - No valid scenes selected";
        return;
    }
    fps = scenes.first()->getFPS();
    if (fps <= 0) {
        qWarning() << "[TupExportModule::setScenesIndexes()] - Invalid FPS";
        return;
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::setScenesIndexes()] - Scenes total ->" << scenes.count();
        qDebug() << "[TupExportModule::setScenesIndexes()] - FPS ->" << fps;
    #endif

    if (outputFormat == Animation) {
        double duration = calculateProjectDuration(scenes, fps);
        if (duration < 3) { // Duration is too short to be played
            #ifdef TUP_DEBUG
                qWarning() << "[TupExportModule::setScenesIndexes()] - Fatal Error: The project duration is too short. Aborting export action!";
                qWarning() << "[TupExportModule::setScenesIndexes()] - duration ->" << duration;
            #endif

            QMessageBox msgBox;
            msgBox.setStyleSheet(TAppTheme::themeStyles());
            msgBox.setWindowTitle(tr("Can't export project"));
            msgBox.setIcon(QMessageBox::Critical);
            msgBox.setTextFormat(Qt::RichText);
            msgBox.setText(tr("The duration of the project is TOO SHORT to generate an accurate MP4 file.\n"
                              "Please, try to export the scene several times to extend the animation duration\n"
                              "until reaches at least 3 seconds."));
            msgBox.addButton(QString(tr("Ok")), QMessageBox::AcceptRole);
            msgBox.show();

            if (msgBox.exec() == QMessageBox::AcceptRole) {
                TOsd::self()->display(TOsd::Error, tr("Sorry, export attempt failed!"));
                emit isDone();
            }
        }
    }
}

void TupExportModule::setCurrentExporter(TupExportInterface *currentExporter)
{
    // The exporter plugin is shared between wizard instances. Subscribe only
    // during exportIt() so earlier wizard pages cannot receive later progress.
    m_currentExporter = currentExporter;
}

void TupExportModule::setCurrentFormat(TupExportInterface::Format format, const QString &value)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::setCurrentFormat()] - current format ->" << format;
        qDebug() << "[TupExportModule::setCurrentFormat()] - extension ->" << extension;
    #endif

    m_currentFormat = format;
    extension = value;
    filename = path;
    filename = QDir::fromNativeSeparators(filename);

    #ifdef Q_OS_WIN
        QString outputPath = SHARE_DIR;
        outputPath.replace("\\", "/");
        if (filename.contains(outputPath))
            filename = QDir::homePath();
    #else
        if (filename.contains(SHARE_DIR))
            filename = QDir::homePath();
    #endif

    // Animated Image or Animation
    if (outputFormat == Animation) {        
        if (!filename.endsWith("/"))
            filename += "/";

        filename += m_project->getName();
        filename += extension;
    } else { // Images Array
        if (m_currentFormat == TupExportInterface::JPEG || m_currentFormat == TupExportInterface::SVG) {
            bgTransparency->setVisible(false);
        } else { // PNG
            if (!bgTransparency->isVisible())
                bgTransparency->setVisible(true);
        }
    }    

    m_filePath->setText(filename);
}

void TupExportModule::updateNameField()
{
   if (filename.length() > 0) 
       m_filePath->setText(filename);
}

void TupExportModule::enableTransparency(bool flag)
{
   transparency = flag; 
}

void TupExportModule::chooseFile()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::chooseFile()]";
    #endif

    #ifdef Q_OS_WIN
        QString outputPath = SHARE_DIR;
        outputPath.replace("\\", "/");
        path.replace("\\", "/");
        if (path.contains(outputPath))
            path = QDir::homePath();
    #else
        if (path.contains(SHARE_DIR))
            path = QDir::homePath();
    #endif

    // Defer the single overwrite confirmation to exportIt(), after the final
    // destination (including its extension) has been resolved.
    filename = QFileDialog::getSaveFileName(this, tr("Export video as..."), path,
                                            tr("Video File") + " (*" + extension.toLocal8Bit() + ")",
                                            nullptr, QFileDialog::DontConfirmOverwrite);
    if (!filename.isEmpty()) {
        browserWasOpened = true;
        QString lower = filename.toLower();
        if (!lower.endsWith(extension))
            filename += extension;

        m_filePath->setText(filename);

        QFileInfo fileInfo(filename);
        QString dir = fileInfo.dir().absolutePath();

        TCONFIG->beginGroup("General");
        TCONFIG->setValue("DefaultPath", dir);
        TCONFIG->sync();
    }
}

void TupExportModule::chooseDirectory()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::chooseDirectory()]";
    #endif

    filename = QFileDialog::getExistingDirectory(this, tr("Choose a directory..."), path,
                                                 QFileDialog::ShowDirsOnly
                                                 | QFileDialog::DontResolveSymlinks);

    if (!filename.isEmpty()) {
        m_filePath->setText(filename);

        TCONFIG->beginGroup("General");
        TCONFIG->setValue("DefaultPath", filename);
        TCONFIG->sync();
    }
}

void TupExportModule::updateState(const QString &name)
{
    if (name.length() > 0) 
        emit completed();
    else
        emit emptyField(); 
}

void TupExportModule::exportIt()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::exportIt()] - current format ->" << m_currentFormat;
    #endif

    bool done = false; 
    QString outputError;
    bool isArray = false;
    QString name = "";

    QList<TupExportInterface::Format> imageFormats;
    imageFormats << TupExportInterface::JPEG << TupExportInterface::PNG << TupExportInterface::SVG;

    if (outputFormat == ImagesArray) {
        isArray = true;
        name = m_prefix->text();
        path = m_filePath->text();
        path = QDir::fromNativeSeparators(path);

        if (name.length() == 0) {
            TOsd::self()->display(TOsd::Error, tr("Images name prefix is unset! Please, type a prefix."));
            return;
        }

        if (path.length() == 0) {
            TOsd::self()->display(TOsd::Error, tr("Images path can't be unset! Please, choose one."));
            return;
        }

        QDir dir(path);
        if (!dir.exists()) {
            TOsd::self()->display(TOsd::Error, tr("Images path doesn't exist! Please, choose another."));
            return;
        }

        QDir imagesDir(path);
        bool folderIsEmpty = imagesDir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty();
        if (!folderIsEmpty) {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, tr("Warning!"), tr("Target folder already contains images. Continue?"),
                                          QMessageBox::Yes | QMessageBox::No);

            if (reply == QMessageBox::No)
                return;
        }

        filename = path + "/" + name;

    } else { // Animation or Animated Image
        filename = m_filePath->text();
        filename = QDir::fromNativeSeparators(filename);

        if (filename.length() == 0) {
            TOsd::self()->display(TOsd::Error, tr("Animation path is unset! Please, choose one."));
            #ifdef TUP_DEBUG
                qDebug() << "[TupExportModule::exportIt()] - [Tracer 01] Fatal Error: Animation path is unset! ->"
                         << path.toLocal8Bit();
            #endif
            return;
        }

        QFileInfo fileInfo(filename);
        name = fileInfo.completeBaseName();
        path = fileInfo.dir().absolutePath();

        QString lower = name.toLower();
        if (!lower.endsWith(extension))
            name += extension;

        if (path.length() == 0) {
            TOsd::self()->display(TOsd::Error, tr("Animation path can't be unset! Please, choose one."));
            return;
        }

        QDir dir(path);
        if (!dir.exists()) {
            TOsd::self()->display(TOsd::Error, tr("Animation path doesn't exist! Please, choose another."));
            return;
        }

        if (QFile::exists(filename)) {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, tr("Warning!"),
                                          tr("Video file exists. Overwrite it?"),
                                          QMessageBox::Yes | QMessageBox::No);
            if (reply != QMessageBox::Yes)
                return;
        }
    }

    QString stagedPath;
    if (outputFormat == ImagesArray) {
        QFileInfo dir(path);
        if (!dir.isReadable() || !dir.isWritable()) {
            TOsd::self()->display(TOsd::Error, tr("Insufficient permissions. Please, choose another directory"));
            return;
        }
    } else {
        // Probe write permission without leaving an open Windows file handle on stagedPath.
        QFile probe(QDir(path).filePath(".tupitube-probe-" + QUuid::createUuid().toString(QUuid::WithoutBraces)));
        if (!probe.open(QIODevice::WriteOnly)) {
            TOsd::self()->display(TOsd::Error, tr("Insufficient permissions. Please, choose another path"));
            return;
        }
        probe.close();
        probe.remove();
        stagedPath = QDir(path).filePath(".tupitube-export-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + extension);

        #ifdef Q_OS_WIN
        if (QFileInfo::exists(filename)) {
            QFile lockCheck(filename);
            if (!lockCheck.open(QIODevice::ReadWrite)) {
                TOsd::self()->display(TOsd::Error,
                    tr("Video file is in use by another application. Close any preview and try again."));
                return;
            }
            lockCheck.close();
        }
        #endif
    }

    scenes = scenesToExport();
    if (scenes.isEmpty() || fps <= 0) {
        TOsd::self()->display(TOsd::Error, tr("No valid scenes or frame rate for export."));
        return;
    }
    int totalFrames = 0;
    foreach (TupScene *scene, scenes) {
        if (!scene) {
            TOsd::self()->display(TOsd::Error, tr("Invalid scene selected for export."));
            return;
        }
        totalFrames += scene->framesCount();
    }
    if (totalFrames <= 0) {
        TOsd::self()->display(TOsd::Error, tr("No frames available for export."));
        return;
    }

    emit exportHasStarted();

    progressWidget->setVisible(true);
    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    if (m_currentExporter) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupExportModule::exportIt()] -  Exporting to file ->" << path.toLocal8Bit();
        #endif

        if (outputFormat == ImagesArray)
            scenes = scenesToExport();

        #ifdef TUP_DEBUG
            qWarning() << "[TupExportModule::exportIt()] - Exporting " << scenes.count() << " scenes";
        #endif

        if (scenes.count() > 0) {
            int width = dimension.width();
            int height = dimension.height();
            // libav requirement: resolution must be a multiple of two
            if ((width % 2) != 0)
                width++;
            if ((height % 2) != 0)
                height++;

            // QColor color = m_project->getCurrentBgColor();
            int colorAlpha = 0;
            if (m_currentFormat == TupExportInterface::PNG || m_currentFormat == TupExportInterface::SVG) {
                if (transparency)
                    colorAlpha = 0;
                    // color.setAlpha(0);
                else
                    colorAlpha = 255;
                    // color.setAlpha(255);
            }

            // SQA: The QSize second parameter will contain the resizing value of the animation
            //      * Pending feature
            TupExportPluginObject *plugin = (TupExportPluginObject *) m_currentExporter;
            connect(plugin, SIGNAL(messageChanged(const QString &)), this, SLOT(updateProgressMessage(const QString &)), Qt::UniqueConnection);
            connect(plugin, SIGNAL(progressChanged(int)), this, SLOT(updateProgressLabel(int)), Qt::UniqueConnection);
            const QString exportPath = isArray ? filename : stagedPath;
            done = m_currentExporter->exportToFormat(colorAlpha, exportPath, scenes, m_currentFormat,
                                      QSize(width, height), QSize(width, height), fps /* m_project->getFPS() */,
                                      // QSize(width, height), QSize(newWidth, newHeight), m_fps->value(),
                                      m_project);
            disconnect(plugin, SIGNAL(messageChanged(const QString &)), this, SLOT(updateProgressMessage(const QString &)));
            disconnect(plugin, SIGNAL(progressChanged(int)), this, SLOT(updateProgressLabel(int)));
        }
    } else {
        TOsd::self()->display(TOsd::Error, tr("Format problem. TupiTube internal error"));
    }

    if (done && !isArray) {
        const QFileInfo renderedInfo(stagedPath);
        if (!renderedInfo.exists() || renderedInfo.size() == 0) {
            outputError = tr("Exported video is missing or empty.");
            done = false;
        } else {
            QFile::setPermissions(filename,
                QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                QFileDevice::ReadUser  | QFileDevice::WriteUser  |
                QFileDevice::ReadGroup | QFileDevice::WriteGroup |
                QFileDevice::ReadOther | QFileDevice::WriteOther);
            QFile::remove(filename);
            if (QFileInfo::exists(filename)) {
                outputError = tr("Video file is in use by another application. Close any preview and try again.");
                done = false;
            } else if (!QFile::rename(stagedPath, filename) && !QFile::copy(stagedPath, filename)) {
                outputError = tr("Could not save exported video to destination.");
                done = false;
            }
        }
    }

    if (!isArray && QFile::exists(stagedPath) && !QFile::remove(stagedPath))
        qWarning() << "[TupExportModule::exportIt()] - Could not remove staged video" << stagedPath;

    QApplication::restoreOverrideCursor();

    if (done) {
        QString message = tr("Video file") + " " + name + " " + tr("was saved successful");
        if (isArray)
            message = tr("Image sequence was saved successful");
        TOsd::self()->display(TOsd::Info, tr(message.toLocal8Bit()));
        emit isDone();
    } else {
        if (m_currentExporter) {
            QString msg = outputError.isEmpty() ? m_currentExporter->getExceptionMsg() : outputError;
            if (msg.isEmpty())
                msg = tr("Export failed.");
            #ifdef TUP_DEBUG
                qWarning() << "[TupExportModule::exportIt()] -  Error Message ->" << msg;
            #endif

            QMessageBox msgBox;
            msgBox.setStyleSheet(TAppTheme::themeStyles());
            msgBox.setWindowTitle(isArray ? tr("Can't export image sequence") : tr("Fatal Error: Can't export video"));
            msgBox.setIcon(QMessageBox::Critical);
            msgBox.setTextFormat(Qt::RichText);
            if (isArray && msg.isEmpty())
                msg = tr("Image sequence export failed.");
            msgBox.setText(tr(msg.toLocal8Bit()));
            msgBox.addButton(QString(tr("Ok")), QMessageBox::AcceptRole);
            msgBox.show();

            if (msgBox.exec() == QMessageBox::AcceptRole) {
                if (isArray)
                    msg = tr("Image sequence export failed.");
                else
                    msg = tr("Sorry, animation is too short!");
                TOsd::self()->display(TOsd::Error, tr(msg.toLocal8Bit()));
                emit isDone();
            }
        }
    }
}

QList<TupScene *> TupExportModule::scenesToExport() const
{
    QList<TupScene *> scenes;
    foreach (int index, sceneIndexes) {
        if (index < 0)
            return QList<TupScene *>();
        TupScene *scene = m_project->sceneAt(index);
        if (!scene)
            return QList<TupScene *>();
        scenes << scene;
    }

    return scenes;
}

double TupExportModule::calculateProjectDuration(const QList<TupScene *> &scenes, int fps)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::calculateProjectDuration()] - fps ->" << fps;
        qDebug() << "[TupExportModule::calculateProjectDuration()] - scenes.size() ->" << scenes.size();
    #endif

    double durationInSeconds = 0;
    foreach (TupScene *scene, scenes)
        durationInSeconds += static_cast<double>(scene->framesCount()) / static_cast<double>(fps);

    return durationInSeconds;
}

void TupExportModule::updateProgressMessage(const QString &title)
{
    progressLabel->setText(title);
}

void TupExportModule::updateProgressLabel(int percent)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupExportModule::updateProgressLabel()] - percent ->" << percent;
    #endif

    progressBar->setValue(percent);
}
