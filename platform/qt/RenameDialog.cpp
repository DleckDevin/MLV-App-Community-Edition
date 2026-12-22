/*!
 * \file RenameDialog.cpp
 * \author masc4ii
 * \copyright 2022
 * \brief file rename window
 */

#include "RenameDialog.h"
#include "ui_RenameDialog.h"
#include <QFileInfo>

RenameDialog::RenameDialog(QWidget *parent, QString clipName) :
    QDialog(parent),
    ui(new Ui::RenameDialog),
    m_extension( QFileInfo( clipName ).suffix() )
{
    ui->setupUi(this);
    ui->lineEdit->setText( clipName );
    on_lineEdit_textChanged( ui->lineEdit->text() );
}

RenameDialog::~RenameDialog()
{
    delete ui;
}

QString RenameDialog::clipName() const
{
    return ui->lineEdit->text();
}

void RenameDialog::on_lineEdit_textChanged(const QString &arg1)
{
    const QFileInfo name( arg1 );
    const QString stem = name.completeBaseName().trimmed();
    ui->pushButtonRename->setEnabled( !stem.isEmpty() && stem != "." && stem != ".."
        && !arg1.contains( '/' ) && !arg1.contains( '\\' ) && !arg1.contains( ':' )
        && !arg1.contains( QChar::Null )
        && name.suffix().compare( m_extension, Qt::CaseInsensitive ) == 0 );
}

