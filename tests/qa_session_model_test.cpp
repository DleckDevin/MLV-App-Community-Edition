#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>

#include <cassert>

#include "../platform/qt/SessionModel.h"

static QString read_all(const QString &path)
{
    QFile file(path);
    assert(file.open(QIODevice::ReadOnly));
    return QString::fromUtf8(file.readAll());
}

int main(int argc, char **argv)
{
    QGuiApplication application(argc, argv);
    QTemporaryDir directory;
    assert(directory.isValid());

    const QString clipPath = directory.filePath("clip.MLV");
    QFile clipFile(clipPath);
    assert(clipFile.open(QIODevice::WriteOnly));
    assert(clipFile.write("synthetic") == 9);
    clipFile.close();

    SessionModel model(nullptr);
    assert(model.rowCount(QModelIndex()) == 0);
    assert(model.columnCount(QModelIndex()) == 19);
    model.append(new ClipInformation("clip.MLV", clipPath));
    assert(model.rowCount(QModelIndex()) == 1);
    assert(model.activeRow() == -1);
    model.setActiveRow(0);
    assert(model.activeRow() == 0);
    assert(model.activeClip() == model.clip(0));
    assert(model.data(model.index(0, 0, QModelIndex()), Qt::DisplayRole).toString() == "clip.MLV");
    model.setActiveRow(99);
    assert(model.activeRow() == 0);

    const QString csvPath = directory.filePath("metadata.tsv");
    assert(model.writeMetadataToCsv(csvPath));
    const QString csv = read_all(csvPath);
    assert(csv.startsWith("Name\tPath\tCamera"));
    assert(csv.contains("clip.MLV\t" + clipPath));

    const QString targetPath = directory.filePath("target.tsv");
    QFile target(targetPath);
    assert(target.open(QIODevice::WriteOnly));
    assert(target.write("do not replace") == 14);
    target.close();
    const QString linkPath = directory.filePath("link.tsv");
    assert(QFile::link(targetPath, linkPath));
    assert(!model.writeMetadataToCsv(linkPath));
    assert(read_all(targetPath) == "do not replace");

    model.append(new ClipInformation("second.MLV", clipPath));
    model.setActiveRow(1);
    model.removeRow(0, QModelIndex());
    assert(model.rowCount(QModelIndex()) == 1);
    assert(model.activeRow() == 0);
    model.removeRow(-1, QModelIndex());
    model.removeRow(1, QModelIndex());
    assert(model.rowCount(QModelIndex()) == 1);
    model.clear();
    assert(model.rowCount(QModelIndex()) == 0);
    assert(model.activeRow() == -1);
    return 0;
}
