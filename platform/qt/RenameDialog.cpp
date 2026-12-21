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
}

RenameDialog::~RenameDialog()
{
    delete ui;
}

QString RenameDialog::clipName()
{
    return ui->lineEdit->text();
}

void RenameDialog::on_lineEdit_textChanged(const QString &arg1)
{
    const QFileInfo name( arg1 );
    const QString stem = name.completeBaseName().trimmed();
    ui->pushButtonRename->setEnabled( !stem.isEmpty() && stem != "." && stem != ".."
        && !arg1.contains( '/' ) && !arg1.contains( '\\' ) && !arg1.contains( ':' )
        && name.suffix().compare( m_extension, Qt::CaseInsensitive ) == 0 );
}

