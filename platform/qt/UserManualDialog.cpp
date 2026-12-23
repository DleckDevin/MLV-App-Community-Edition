#include "UserManualDialog.h"
#include "ui_UserManualDialog.h"
#include <QFile>
#include <QTextDocument>
#include <QUrl>

UserManualDialog::UserManualDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::UserManualDialog)
{
    ui->setupUi(this);
    setWindowFlags( Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint );
    ui->textBrowser->setOpenExternalLinks(false);
    ui->textBrowser->setOpenLinks(false);
    ui->textBrowser->setTextInteractionFlags(
        Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard
    );

    QFile file(":/help/help/help.htm");
    constexpr qint64 maxManualSize = 8 * 1024 * 1024;
    if (!file.open(QFile::ReadOnly | QFile::Text) || file.size() > maxManualSize)
    {
        ui->textBrowser->setPlainText(tr("The user manual is unavailable."));
        return;
    }

    const QByteArray manual = file.readAll();
    if (file.error() != QFile::NoError)
    {
        ui->textBrowser->setPlainText(tr("The user manual is unavailable."));
        return;
    }

    ui->textBrowser->document()->setBaseUrl(QUrl("qrc:/help/help/help.htm"));
    ui->textBrowser->setHtml(QString::fromUtf8(manual));
}

UserManualDialog::~UserManualDialog()
{
    delete ui;
}
