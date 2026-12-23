#include "../ExportSettingsDialog.h"

#include <QComboBox>
#include <QEvent>
#include <QMessageBox>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTest>
#include <QToolButton>

class ModalWarningTracker : public QObject
{
public:
    bool warningShown = false;

protected:
    bool eventFilter( QObject *watched, QEvent *event ) override
    {
        if( event->type() == QEvent::Show )
        {
            if( QMessageBox *messageBox = qobject_cast<QMessageBox *>( watched ) )
            {
                warningShown = true;
                QMetaObject::invokeMethod( messageBox, "accept", Qt::QueuedConnection );
            }
        }
        return QObject::eventFilter( watched, event );
    }
};

class ExportSettingsDialogTest : public QObject
{
    Q_OBJECT

private:
    static QSettings exportSettings()
    {
        return QSettings( QSettings::UserScope, "magiclantern.MLVApp", "MLVApp" );
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled( true );
        QSettings settings = exportSettings();
        settings.clear();
        settings.sync();
    }

    void cleanup()
    {
        QSettings settings = exportSettings();
        settings.clear();
        settings.sync();
    }

    void appliesSmoothingPresetWithoutWarningDialog()
    {
        ExportSettingsDialog dialog;
        dialog.show();

        QComboBox *smoothing = dialog.findChild<QComboBox *>( "comboBoxSmoothing" );
        QToolButton *addPreset = dialog.findChild<QToolButton *>( "toolButtonAddPreset" );
        QListWidget *presetList = dialog.findChild<QListWidget *>( "listWidget" );
        QVERIFY( smoothing );
        QVERIFY( addPreset );
        QVERIFY( presetList );

        {
            const QSignalBlocker blocker( smoothing );
            smoothing->setCurrentIndex( 1 );
        }

        ModalWarningTracker tracker;
        qApp->installEventFilter( &tracker );
        QTest::mouseClick( addPreset, Qt::LeftButton );
        qApp->removeEventFilter( &tracker );

        QVERIFY2( !tracker.warningShown, "Applying a preset must not reopen its smoothing warning dialog." );
        QCOMPARE( presetList->count(), 1 );
        QCOMPARE( smoothing->currentIndex(), 1 );
    }

    void selectingRenamingAndDeletingPresetsKeepsRowsInOrder()
    {
        ExportSettingsDialog dialog;
        dialog.show();

        QComboBox *smoothing = dialog.findChild<QComboBox *>( "comboBoxSmoothing" );
        QToolButton *addPreset = dialog.findChild<QToolButton *>( "toolButtonAddPreset" );
        QToolButton *deletePreset = dialog.findChild<QToolButton *>( "toolButtonDeletePreset" );
        QListWidget *presetList = dialog.findChild<QListWidget *>( "listWidget" );
        QVERIFY( smoothing );
        QVERIFY( addPreset );
        QVERIFY( deletePreset );
        QVERIFY( presetList );
        QVERIFY( smoothing->count() > 1 );

        smoothing->setCurrentIndex( 1 );
        QTest::mouseClick( addPreset, Qt::LeftButton );
        QCOMPARE( presetList->count(), 1 );

        presetList->item( 0 )->setText( "First Preset" );
        smoothing->setCurrentIndex( 0 );
        QTest::mouseClick( addPreset, Qt::LeftButton );
        QCOMPARE( presetList->count(), 2 );

        QCOMPARE( presetList->item( 0 )->text(), QString( "First Preset" ) );
        QCOMPARE( presetList->currentRow(), 1 );

        presetList->setCurrentRow( 0 );
        QCOMPARE( smoothing->currentIndex(), 1 );
        presetList->setCurrentRow( 1 );
        QCOMPARE( smoothing->currentIndex(), 0 );

        QTest::mouseClick( deletePreset, Qt::LeftButton );
        QCOMPARE( presetList->count(), 1 );
        QCOMPARE( presetList->currentRow(), 0 );
        QCOMPARE( presetList->item( 0 )->text(), QString( "First Preset" ) );
    }
};

QTEST_MAIN( ExportSettingsDialogTest )
#include "ExportSettingsDialogTest.moc"
