/*!
 * \file OverwriteListDialog.cpp
 * \author masc4ii
 * \copyright 2019
 * \brief Show files to be overwritten, or not
 */

#include "OverwriteListDialog.h"
#include "ui_OverwriteListDialog.h"

OverwriteListDialog::OverwriteListDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::OverwriteListDialog)
{
    ui->setupUi(this);
}

OverwriteListDialog::~OverwriteListDialog()
{
    delete ui;
}

void OverwriteListDialog::setFilesToOverwrite(const QStringList &files)
{
    ui->listWidget->clear();
    ui->listWidget->addItems( files );
}

void OverwriteListDialog::on_pushButtonAbort_clicked()
{
    done( Aborted );
}

void OverwriteListDialog::on_pushButtonOverwrite_clicked()
{
    done( Overwrite );
}

void OverwriteListDialog::on_pushButtonSkip_clicked()
{
    done( Skip );
}

