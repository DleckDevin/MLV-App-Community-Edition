/*!
 * \file FcpxmlAssistantDialog.cpp
 * \author masc4ii
 * \copyright 2018
 * \brief Import MLV files to session, which were used in FCPXML project
 */

#include "QFileDialog"
#include "QFile"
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
    const QStringList clips = fcpxmlClips( fileName );
    for( const QString &clip : clips )
    {
        const int row = ui->tableWidget->rowCount();
        ui->tableWidget->insertRow( row );
        ui->tableWidget->setItem( row, 0, new QTableWidgetItem( clip ) );
        ui->tableWidget->setItem( row, 1, new QTableWidgetItem() );
    }
}

void FcpxmlAssistantDialog::searchMlvs()
{
    m_fileList.clear();
    ui->labelStatus->clear();
    ui->pushButtonImport->setEnabled( false );
    const QString directory = ui->lineEditMlvFolder->text();
    if( directory.isEmpty() || !ui->tableWidget->rowCount() ) return;
    QHash<QString, QStringList> matches;
    QDirIterator files( directory, QDir::Files, ui->checkBoxScanRecursively->isChecked()
                        ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags );
    while( files.hasNext() )
    {
        const QFileInfo file( files.next() );
        if( file.suffix().compare( "mlv", Qt::CaseInsensitive ) ) continue;
        matches[file.completeBaseName().toCaseFolded()].append( file.absoluteFilePath() );
    }
    for( int row = 0; row < ui->tableWidget->rowCount(); ++row )
    {
        const QString key = ui->tableWidget->item( row, 0 )->text().toCaseFolded();
        const QStringList paths = matches.value( key );
        if( paths.size() == 1 ) m_fileList.append( paths.first() );
        ui->tableWidget->item( row, 1 )->setText( paths.size() > 1 ? tr( "Multiple matches" ) : paths.value( 0 ) );
    }

    //Status
    ui->labelStatus->setText( tr( "Found %1 MLV file(s)" ).arg( m_fileList.size() ) );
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
