/*!
 * \file FcpxmlAssistantDialog.cpp
 * \author masc4ii
 * \copyright 2018
 * \brief Import MLV files to session, which were used in FCPXML project
 */

#include "QFileDialog"
#include "FcpxmlClips.h"
#include "QDirIterator"

#include "FcpxmlAssistantDialog.h"
#include "ui_FcpxmlAssistantDialog.h"

//Constructor
FcpxmlAssistantDialog::FcpxmlAssistantDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::FcpxmlAssistantDialog)
{
    ui->setupUi(this);
    setWindowFlags( Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint | Qt::WindowStaysOnTopHint );
    m_fileList.clear();
    ui->labelStatus->setText( "" );
    ui->pushButtonImport->setEnabled( false );
}

//Destructor
FcpxmlAssistantDialog::~FcpxmlAssistantDialog()
{
    delete ui;
}

//Return the file names of found MLV's
QStringList FcpxmlAssistantDialog::getFileNames()
{
    return m_fileList;
}

//Open and parse xml
void FcpxmlAssistantDialog::on_pushButtonFcpxml_clicked()
{
    QString path = QDir::homePath();
    QString fileName = QFileDialog::getOpenFileName(this,
                                           tr("Open FCPXML..."), path,
                                           tr("FCPXML files (*.fcpxml *.xml)"));

    //Abort selected
    if( fileName.size() == 0 ) return;
    //Show filename
    ui->lineEditFcpxml->setText( fileName );
    xmlParser( fileName );
    searchMlvs();
}

//Search in the fcpxml for <clip... entries and bring to table
void FcpxmlAssistantDialog::xmlParser(QString fileName)
{
    ui->labelStatus->setText( "" );
    ui->pushButtonImport->setEnabled( false );
    while( ui->tableWidget->rowCount() > 0 ) ui->tableWidget->removeRow( 0 );

    m_fileList.clear();
    m_document = fcpxmlDocument( fileName );
    if( !m_document.error.isEmpty() )
    {
        ui->labelStatus->setText( m_document.error );
        return;
    }
    if( m_document.clips.isEmpty() )
    {
        ui->labelStatus->setText( tr( "No media clips found in FCPXML." ) );
        return;
    }

    for( const FcpxmlClip &clip : m_document.clips )
    {
        const int row = ui->tableWidget->rowCount();
        ui->tableWidget->insertRow( row );
        ui->tableWidget->setItem( row, 0, new QTableWidgetItem( clip.name ) );
        ui->tableWidget->setItem( row, 1, new QTableWidgetItem() );
    }
    ui->labelStatus->setText( tr( "%1 clip(s) found; select an MLV folder." ).arg( m_document.clips.size() ) );
}

void FcpxmlAssistantDialog::searchMlvs()
{
    m_fileList.clear();
    ui->pushButtonImport->setEnabled( false );
    const QString directory = ui->lineEditMlvFolder->text();
    if( directory.isEmpty() || !ui->tableWidget->rowCount() ) return;
    ui->labelStatus->clear();
    QHash<QString, QStringList> matches;
    QDirIterator files( directory, QDir::Files, ui->checkBoxScanRecursively->isChecked()
                        ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags );
    while( files.hasNext() )
    {
        const QFileInfo file( files.next() );
        if( file.suffix().compare( "mlv", Qt::CaseInsensitive ) ) continue;
        matches[FcpxmlDetail::clipKey( file.fileName() )].append( file.absoluteFilePath() );
    }
    for( int row = 0; row < ui->tableWidget->rowCount(); ++row )
    {
        const QString key = FcpxmlDetail::clipKey( ui->tableWidget->item( row, 0 )->text() );
        const QStringList paths = matches.value( key );
        if( paths.size() == 1 ) m_fileList.append( paths.first() );
        ui->tableWidget->item( row, 1 )->setText( paths.size() > 1 ? tr( "Multiple matches" ) :
                                                  paths.isEmpty() ? tr( "Not found" ) : paths.first() );
    }

    //Status
    int missing = 0;
    int ambiguous = 0;
    for( int row = 0; row < ui->tableWidget->rowCount(); ++row )
    {
        const QString text = ui->tableWidget->item( row, 1 )->text();
        if( text == tr( "Not found" ) ) ++missing;
        else if( text == tr( "Multiple matches" ) ) ++ambiguous;
    }
    ui->labelStatus->setText( tr( "Matched %1 of %2 clip(s); %3 missing, %4 ambiguous." )
                              .arg( m_fileList.size() )
                              .arg( ui->tableWidget->rowCount() )
                              .arg( missing )
                              .arg( ambiguous ) );
    if( m_fileList.size() > 0 ) ui->pushButtonImport->setEnabled( true );
    else ui->pushButtonImport->setEnabled( false );
}

//Select MLV folder
void FcpxmlAssistantDialog::on_pushButtonMlv_clicked()
{
    //Folder Dialog
    QString path = QDir::homePath();
    QString folderName = QFileDialog::getExistingDirectory(this, tr("Choose MLV Folder"),
                                                      path,
                                                      QFileDialog::ShowDirsOnly
                                                      | QFileDialog::DontResolveSymlinks);

    if( folderName.length() == 0 ) return;
    //Show folder name
    ui->lineEditMlvFolder->setText( folderName );

    searchMlvs();
}

//Changed recursively checkbox -> rescan
void FcpxmlAssistantDialog::on_checkBoxScanRecursively_clicked()
{
    searchMlvs();
}
