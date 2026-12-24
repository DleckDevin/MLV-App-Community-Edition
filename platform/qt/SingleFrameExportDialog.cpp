/*!
 * \file SingleFrameExportDialog.cpp
 * \author masc4ii, bouncyball
 * \copyright 2018
 * \brief A class for exporting single frames
 */

#include "SingleFrameExportDialog.h"
#include "ui_SingleFrameExportDialog.h"
#include "StretchFactors.h"
#include "ClipFiles.h"

#include <QFileDialog>
#include <QSaveFile>
#include <QMessageBox>
#include <QSettings>
#include <QDebug>
#include <QStandardPaths>
#include "avir/avirthreadpool.h"
#ifdef Q_OS_WIN
#include <io.h>
#include <qt_windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static bool canWriteSingleFrame( mlvObject_t *video, const QString &path )
{
    const QFileInfo destination( path );
    if( destination.isSymLink() ) return false;
    if( !destination.exists() ) return true;
    if( !destination.isFile() ) return false;

#ifdef Q_OS_WIN
    auto identify = []( int descriptor, BY_HANDLE_FILE_INFORMATION &info ) {
        return descriptor >= 0 && GetFileInformationByHandle( (HANDLE)_get_osfhandle( descriptor ), &info );
    };
    QFile target( path );
    BY_HANDLE_FILE_INFORMATION output;
    if( !target.open( QIODevice::ReadOnly ) || !identify( target.handle(), output ) ) return false;
    auto distinct = [&]( int descriptor ) {
        BY_HANDLE_FILE_INFORMATION source;
        return identify( descriptor, source ) && (source.dwVolumeSerialNumber != output.dwVolumeSerialNumber
            || source.nFileIndexHigh != output.nFileIndexHigh || source.nFileIndexLow != output.nFileIndexLow);
    };
#else
    struct stat output;
    if( stat( QFile::encodeName( path ).constData(), &output ) != 0 ) return false;
    auto distinct = [&]( int descriptor ) {
        struct stat source;
        return fstat( descriptor, &source ) == 0 && (source.st_dev != output.st_dev || source.st_ino != output.st_ino);
    };
#endif
    for( int chunk = 0; chunk < video->filenum; ++chunk )
    {
        if( !video->file[chunk] ) return false;
#ifdef Q_OS_WIN
        const int descriptor = _fileno( video->file[chunk] );
#else
        const int descriptor = fileno( video->file[chunk] );
#endif
        if( !distinct( descriptor ) ) return false;
    }
    const QString input = QString::fromLocal8Bit( video->path );
    for( const QString &member : ClipFiles::members( input ) )
    {
        if( !QFileInfo::exists( member ) ) continue;
        QFile source( member );
        if( !source.open( QIODevice::ReadOnly ) || !distinct( source.handle() ) ) return false;
    }
    return true;
}

//Constructor
SingleFrameExportDialog::SingleFrameExportDialog(QWidget *parent,
                                                 mlvObject_t *pMlvObject,
                                                 QString fileName,
                                                 int frameNr,
                                                 double stretchX,
                                                 double stretchY) :
    QDialog(parent),
    ui(new Ui::SingleFrameExportDialog)
{
    ui->setupUi(this);
    setWindowFlags( Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint );

    m_pMlvObject = pMlvObject;
    m_fileName = fileName;
    m_frameNr = frameNr;
    m_stretchX = stretchX;
    m_stretchY = stretchY;

    QSettings set( QSettings::UserScope, "magiclantern.MLVApp", "MLVApp" );
    ui->comboBoxCodec->setCurrentIndex( set.value( "singleFrameExportCodec", 0 ).toUInt() );
    m_lastPath = set.value( "lastSingleFramePath", QDir::homePath() ).toString();
}

//Destructor
SingleFrameExportDialog::~SingleFrameExportDialog()
{
    QSettings set( QSettings::UserScope, "magiclantern.MLVApp", "MLVApp" );
    set.setValue( "singleFrameExportCodec", ui->comboBoxCodec->currentIndex() );
    set.setValue( "lastSingleFramePath", m_lastPath );
    delete ui;
}

//Cancel dialog
void SingleFrameExportDialog::on_pushButtonCancel_clicked()
{
    this->reject();
}

//Ok and Export
void SingleFrameExportDialog::on_pushButtonOk_clicked()
{
    if( ui->comboBoxCodec->currentIndex() > 1 ? exportViaQt() : exportDng() ) accept();
}

//Qt export channel
bool SingleFrameExportDialog::exportViaQt()
{
    double stretchX = m_stretchX;
    double stretchY = m_stretchY;
    if( m_stretchY == STRETCH_V_033 ) //Upscale only
    {
        stretchY = 1.0;
        stretchX *= 3.0;
    }

    //File name proposal
    QString saveFileName = m_fileName;
    saveFileName = saveFileName.left( saveFileName.lastIndexOf( "." ) );
    if( ui->comboBoxCodec->currentIndex() == 2 )
        saveFileName.append( QString( "_frame_%1.png" ).arg( m_frameNr + 1 ) );
    else
        saveFileName.append( QString( "_frame_%1.jpg" ).arg( m_frameNr + 1 ) );

    //But take the folder from last export
    saveFileName = QString( "%1/%2" ).arg( m_lastPath ).arg( QFileInfo( saveFileName ).fileName() );

    //File Dialog
    QString fileName;
    if( ui->comboBoxCodec->currentIndex() == 2 )
        fileName = QFileDialog::getSaveFileName( this, tr("Export..."),
                                                 saveFileName,
                                                 "8bit PNG (*.png)" );
    else
        fileName = QFileDialog::getSaveFileName( this, tr("Export..."),
                                                 saveFileName,
                                                 "8bit JPG (*.jpg)" );

    //Exit if not an PNG file or aborted
    if( fileName == QString( "" )
            || !( fileName.endsWith( ".png", Qt::CaseInsensitive )
               || fileName.endsWith( ".jpg", Qt::CaseInsensitive ) ) ) return false;
    if( !canWriteSingleFrame( m_pMlvObject, fileName ) )
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ),
                               tr( "Cannot safely replace: %1" ).arg( fileName ) );
        return false;
    }

    //Save last path for next time
    m_lastPath = QFileInfo( fileName ).absolutePath();

    //Get frame from library
    const int width = int( getMlvWidth( m_pMlvObject ) * stretchX );
    const int height = int( getMlvHeight( m_pMlvObject ) * stretchY );
    const size_t inputBytes = size_t( 3 ) * getMlvWidth( m_pMlvObject ) * getMlvHeight( m_pMlvObject );
    const size_t outputBytes = size_t( 3 ) * width * height;
    if( width <= 0 || height <= 0 || inputBytes > INT_MAX || outputBytes > INT_MAX ) return false;
    QByteArray input( int( inputBytes ), 0 );
    QByteArray pixels( int( outputBytes ), 0 );
    auto *pRawImage = reinterpret_cast<uint8_t *>( input.data() );
    auto *imgBufferScaled8 = reinterpret_cast<uint8_t *>( pixels.data() );
    mlv_clear_last_error();
    getMlvProcessedFrame8( m_pMlvObject, m_frameNr, pRawImage, 1 );
    char error[512] = {0};
    mlv_get_last_error_copy( error, sizeof(error) );
    if( error[0] )
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ), QString::fromUtf8( error ) );
        return false;
    }

    avir_scale_thread_pool scaling_pool;
    avir::CImageResizerVars vars; vars.ThreadPool = &scaling_pool;
    avir::CImageResizerParamsUltra roptions;
    avir::CImageResizer<> image_resizer( 8, 0, roptions );
    image_resizer.resizeImage( pRawImage,
                                getMlvWidth(m_pMlvObject),
                                getMlvHeight(m_pMlvObject), 0,
                                imgBufferScaled8,
                                width, height,
                                3, 0, &vars );

    const QImage image( imgBufferScaled8, width, height, width * 3, QImage::Format_RGB888 );
    QSaveFile output( fileName );
    if( QFileInfo( fileName ).isSymLink() || !output.open( QIODevice::WriteOnly ) ||
        !image.save( &output, ui->comboBoxCodec->currentIndex() == 2 ? "png" : "jpg" ) || !output.commit() )
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ), tr( "Could not save: %1" ).arg( fileName ) );
        return false;
    }
    return true;
}

//DNG export channel
bool SingleFrameExportDialog::exportDng()
{
    if( isMlvJpeg2000( m_pMlvObject ) )
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ), tr( "CinemaDNG export is not supported for JPEG2000 clips." ) );
        return false;
    }

    //File name proposal
    QString saveFileName = m_fileName;
    saveFileName = saveFileName.left( saveFileName.lastIndexOf( "." ) );
    saveFileName.append( QString( "_frame_%1.dng" ).arg( m_frameNr + 1 ) );
    //But take the folder from last export
    saveFileName = QString( "%1/%2" ).arg( m_lastPath ).arg( QFileInfo( saveFileName ).fileName() );

    //File Dialog
    QString fileName = QFileDialog::getSaveFileName( this, tr("Export..."), saveFileName, "Raw frame as CinemaDNG (*.dng)" );

    //Exit if not an PNG file or aborted
    if( fileName == QString( "" )
            || !fileName.endsWith( ".dng", Qt::CaseInsensitive ) ) return false;
    if( !canWriteSingleFrame( m_pMlvObject, fileName ) )
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ),
                               tr( "Cannot safely replace: %1" ).arg( fileName ) );
        return false;
    }

    //Save last path for next time
    m_lastPath = QFileInfo( fileName ).absolutePath();

    //Set aspect ratio of the picture
    int32_t picAR[4] = { 0 };
    //Set horizontal stretch
    if( m_stretchX == STRETCH_H_125 )
    {
        picAR[0] = 5; picAR[1] = 4;
    }
    else if( m_stretchX == STRETCH_H_133 )
    {
        picAR[0] = 4; picAR[1] = 3;
    }
    else if( m_stretchX == STRETCH_H_150 )
    {
        picAR[0] = 3; picAR[1] = 2;
    }
    else if( m_stretchX == STRETCH_H_167 )
    {
        picAR[0] = 5; picAR[1] = 3;
    }
    else if( m_stretchX == STRETCH_H_175 )
    {
        picAR[0] = 7; picAR[1] = 4;
    }
    else if( m_stretchX == STRETCH_H_180 )
    {
        picAR[0] = 9; picAR[1] = 5;
    }
    else if( m_stretchX == STRETCH_H_200 )
    {
        picAR[0] = 2; picAR[1] = 1;
    }
    else
    {
        picAR[0] = 1; picAR[1] = 1;
    }
    //Set vertical stretch
    if( m_stretchY == STRETCH_V_167)
    {
        picAR[2] = 5; picAR[3] = 3;
    }
    else if( m_stretchY == STRETCH_V_300)
    {
        picAR[2] = 3; picAR[3] = 1;
    }
    else if( m_stretchY == STRETCH_V_033)
    {
        picAR[2] = 1; picAR[3] = 1; picAR[0] *= 3; //Upscale only
    }
    else
    {
        picAR[2] = 1; picAR[3] = 1;
    }

    //Init DNG data struct
    dngObject_t * cinemaDng = initDngObject( m_pMlvObject, ui->comboBoxCodec->currentIndex(), getMlvFramerate( m_pMlvObject ), picAR );

    //Save cDNG frame
#ifdef Q_OS_UNIX
    QString properties_fn = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    properties_fn.append("/mlv-dng-params.txt");
    if( saveDngFrame( m_pMlvObject, cinemaDng, m_frameNr, fileName.toUtf8().data(), properties_fn.toUtf8().data() ) )
#else
    QString properties_fn = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    properties_fn.append("/mlv-dng-params.txt");
    if( saveDngFrame( m_pMlvObject, cinemaDng, m_frameNr, fileName.toLatin1().data(), properties_fn.toLatin1().data() ) )
#endif
    {
        QMessageBox::critical( this, tr( "Mlvapp fork testing 404 - Export file error" ), tr( "Could not save: %1\n" ).arg( fileName ), QMessageBox::Cancel, QMessageBox::Cancel );
        freeDngObject( cinemaDng );
        return false;
    }

    //Free DNG data struct
    freeDngObject( cinemaDng );
    return true;
}
