/*!
 * \file OverwriteListDialog.h
 * \author masc4ii
 * \copyright 2019
 * \brief Show files to be overwritten, or not
 */

#ifndef OVERWRITELISTDIALOG_H
#define OVERWRITELISTDIALOG_H

#include <QDialog>
#include <QStringList>

namespace Ui {
class OverwriteListDialog;
}

class OverwriteListDialog : public QDialog
{
    Q_OBJECT

public:
    enum DialogResult {
        Aborted = QDialog::Rejected,
        Overwrite = QDialog::Accepted,
        Skip = 2
    };

    explicit OverwriteListDialog(QWidget *parent = nullptr);
    ~OverwriteListDialog();

    void setFilesToOverwrite(const QStringList &files);

private slots:
    void on_pushButtonAbort_clicked();
    void on_pushButtonOverwrite_clicked();
    void on_pushButtonSkip_clicked();

private:
    Ui::OverwriteListDialog *ui;
};

#endif // OVERWRITELISTDIALOG_H
