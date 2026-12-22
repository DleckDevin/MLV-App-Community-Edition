/*!
 * \file FcpxmlSelectDialog.cpp
 * \author masc4ii
 * \copyright 2018
 * \brief Assistant, which helps selection clips in session in dependency to clips which were used in FCPXML project
 */

#include "QFileDialog"
#include "FcpxmlClips.h"
#include "QDirIterator"

#include "FcpxmlSelectDialog.h"
#include "ui_FcpxmlSelectDialog.h"

//Constructor
FcpxmlSelectDialog::FcpxmlSelectDialog(QWidget *parent, SessionModel* pModel, QSortFilterProxyModel *pProxyModel, QItemSelectionModel *pSelectionModel) :
    QDialog(parent),
    ui(new Ui::FcpxmlSelectDialog)
{
    ui->setupUi(this);
    setWindowFlags( Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint | Qt::WindowStaysOnTopHint );
    m_pModel = pModel;
    m_pProxyModel = pProxyModel;
    m_pSelectionModel = pSelectionModel;
    ui->checkBoxInvert->setChecked( false );

    for( int i = 0; i < m_pModel->rowCount( QModelIndex() ); i++ )
    {
        ui->tableWidget->insertRow( i );
        QTableWidgetItem *item1 = new QTableWidgetItem( m_pModel->clip( i )->getName() );
        item1->setCheckState( Qt::Unchecked );
        item1->setFlags( item1->flags() ^ Qt::ItemIsUserCheckable );
        ui->tableWidget->setItem( i, 0, item1 );
    }

    counter();
}

//Destructor
FcpxmlSelectDialog::~FcpxmlSelectDialog()
{
    delete ui;
}

//Open and parse xml
void FcpxmlSelectDialog::on_pushButtonFcpxml_clicked()
{
    QString path = QDir::homePath();
    QString fileName = QFileDialog::getOpenFileName(this,
                                           tr("Open FCPXML..."), path,
                                           tr("FCPXML files (*.fcpxml *.xml)"));

    //Abort selected
    if( fileName.isEmpty() ) return;
    //Show filename
    ui->lineEditFcpxml->setText( fileName );
    if( xmlParser( fileName ) ) counter();
    else ui->pushButtonSelect->setEnabled( false );
}

//Search in the fcpxml for <clip... entries and bring to table
bool FcpxmlSelectDialog::xmlParser(QString fileName)
{
    ui->labelStatus->setText( "" );
    for( int row = 0; row < ui->tableWidget->rowCount(); ++row )
        ui->tableWidget->item( row, 0 )->setCheckState( Qt::Unchecked );

    const FcpxmlDocument document = fcpxmlDocument( fileName );
    if( !document.error.isEmpty() )
    {
        ui->labelStatus->setText( document.error );
        return false;
    }
    QSet<QString> matches;
    for( const FcpxmlClip &clip : document.clips ) matches.insert( FcpxmlDetail::clipKey( clip.name ) );
    for( int row = 0; row < ui->tableWidget->rowCount(); ++row )
    {
        QTableWidgetItem *item = ui->tableWidget->item( row, 0 );
        const QString key = FcpxmlDetail::clipKey( item->text() );
        const bool selected = !matches.isEmpty() && matches.contains( key ) != ui->checkBoxInvert->isChecked();
        item->setCheckState( selected ? Qt::Checked : Qt::Unchecked );
    }
    if( document.clips.isEmpty() )
    {
        ui->labelStatus->setText( tr( "No media clips found in FCPXML." ) );
        return false;
    }
    return true;
}

//Set status label and select button
void FcpxmlSelectDialog::counter()
{
    int cnt = 0;
    for( int i = 0; i < ui->tableWidget->rowCount(); i++ )
    {
        if( ui->tableWidget->item( i, 0 )->checkState() == Qt::Checked ) cnt++;
    }

    ui->labelStatus->setText( tr( "%1 clip(s) selected" ).arg( cnt ) );

    if( cnt == 0 ) ui->pushButtonSelect->setEnabled( false );
    else ui->pushButtonSelect->setEnabled( true );
}

//Invert all checkboxes in table
void FcpxmlSelectDialog::on_checkBoxInvert_clicked()
{
    for( int i = 0; i < ui->tableWidget->rowCount(); i++ )
    {
        if( ui->tableWidget->item( i, 0 )->checkState() == Qt::Unchecked ) ui->tableWidget->item( i, 0 )->setCheckState( Qt::Checked );
        else ui->tableWidget->item( i, 0 )->setCheckState( Qt::Unchecked );
    }

    counter();
}

//Select and quit
void FcpxmlSelectDialog::on_pushButtonSelect_clicked()
{
    m_pSelectionModel->clearSelection();
    for( int i = 0; i < m_pModel->rowCount( QModelIndex() ); i++ )
    {
        if( ui->tableWidget->item( i, 0 )->checkState() == Qt::Checked ) m_pSelectionModel->select( m_pProxyModel->mapFromSource( m_pModel->index( i, 0, QModelIndex() ) ), QItemSelectionModel::Select | QItemSelectionModel::Rows );
    }
    accept();
}
