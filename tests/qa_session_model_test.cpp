#include <QFile>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>

#include <cassert>

#include "../platform/qt/QRecentFilesMenu.h"
#include "../platform/qt/SessionModel.h"

static QString read_all(const QString &path)
{
    QFile file(path);
    assert(file.open(QIODevice::ReadOnly));
    return QString::fromUtf8(file.readAll());
}

static void test_clip_path_state(const QTemporaryDir &directory)
{
    const QString unicodeDirectory = directory.filePath(QString::fromUtf8("路径/非常长的项目目录_значение_مرحبا"));
    assert(QDir().mkpath(unicodeDirectory));
    const QString clipPath = QDir(unicodeDirectory).filePath(QString::fromUtf8("测试_длинный_клип.MLV"));
    const QString chunkPath = clipPath.left(clipPath.size() - 2) + "00";
    QFile clipFile(clipPath);
    QFile chunkFile(chunkPath);
    assert(clipFile.open(QIODevice::WriteOnly));
    assert(chunkFile.open(QIODevice::WriteOnly));
    assert(clipFile.write(QByteArray(1024 * 1024, 'a')) == 1024 * 1024);
    assert(chunkFile.write(QByteArray(1024 * 1024, 'b')) == 1024 * 1024);
    clipFile.close();
    chunkFile.close();

    ClipInformation clip(QFileInfo(clipPath).fileName(), clipPath);
    assert(clip.getPath() == clipPath);
    assert(clip.getReceipt()->fileName() == clipPath);
    assert(clip.getElement(17).toString() == "2 MB");

    const QString renamedPath = QDir(unicodeDirectory).filePath(QString::fromUtf8("重新命名_é.MLV"));
    clip.setPathName(QFileInfo(renamedPath).fileName(), renamedPath);
    assert(clip.getPath() == renamedPath);
    assert(clip.getReceipt()->fileName() == renamedPath);

    const QString elementPath = QDir(unicodeDirectory).filePath(QString::fromUtf8("另一个.MLV"));
    clip.setElement(1, elementPath);
    assert(clip.getPath() == elementPath);
    assert(clip.getReceipt()->fileName() == elementPath);
}

static void test_recent_files(const QTemporaryDir &directory)
{
    QRecentFilesMenu menu;
    menu.setMaxCount(2);
    const QString unicodePath = directory.filePath(QString::fromUtf8("路径/非常长的会话_é_длинный_مرحبا.masxml"));
    const QString secondPath = directory.filePath("second.masxml");
    menu.addRecentFile(unicodePath);
    menu.addRecentFile(secondPath);
    menu.addRecentFile(unicodePath);
    assert(menu.actions().size() == 4);
    assert(menu.actions().at(0)->data().toString() == unicodePath);
    assert(menu.actions().at(1)->data().toString() == secondPath);

    const QByteArray saved = menu.saveState();
    QRecentFilesMenu restored;
    restored.setMaxCount(2);
    assert(restored.restoreState(saved));
    assert(restored.actions().at(0)->data().toString() == unicodePath);
    assert(restored.actions().at(1)->data().toString() == secondPath);

    const QString keepPath = directory.filePath("keep.masxml");
    restored.addRecentFile(keepPath);
    assert(!restored.restoreState(saved.left(saved.size() - 1)));
    assert(restored.actions().at(0)->data().toString() == keepPath);

    restored.setMaxCount(-1);
    restored.addRecentFile(unicodePath);
    assert(restored.maxCount() == 0);
    assert(!restored.isEnabled());
}

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    QTemporaryDir directory;
    assert(directory.isValid());

    test_clip_path_state(directory);
    test_recent_files(directory);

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
