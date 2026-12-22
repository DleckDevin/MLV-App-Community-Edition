#include "../JumpSlider.h"
#include "../TimeCodeLabel.h"

#include <QTest>

#include <limits>

class PlaybackClockTest : public QObject
{
    Q_OBJECT

private slots:
    void formatsFrameBoundaries()
    {
        TimeCodeLabel label;

        QCOMPARE( label.getTimeCodeFromFps( 0, 25.0, true ), QStringLiteral( "00 : 00 : 00 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 24, 25.0, true ), QStringLiteral( "00 : 00 : 00 . 24" ) );
        QCOMPARE( label.getTimeCodeFromFps( 25, 25.0, true ), QStringLiteral( "00 : 00 : 01 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 1500, 25.0, true ), QStringLiteral( "00 : 01 : 00 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 25, 25.0 ), QStringLiteral( "00:00:01" ) );
    }

    void formatsRationalFrameRatesWithoutInvalidFrameDigits()
    {
        TimeCodeLabel label;
        const double ntscRate = 30000.0 / 1001.0;

        QCOMPARE( label.getTimeCodeFromFps( 30, ntscRate, true ), QStringLiteral( "00 : 00 : 01 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 2997, ntscRate, true ), QStringLiteral( "00 : 01 : 39 . 29" ) );
        QCOMPARE( label.getTimeCodeFromFps( 3000, ntscRate, true ), QStringLiteral( "00 : 01 : 40 . 03" ) );
        QCOMPARE( label.getTimeCodeFromFps( 1, 0.5, true ), QStringLiteral( "00 : 00 : 02 . 00" ) );
    }

    void handlesInvalidFrameRates()
    {
        TimeCodeLabel label;
        const double nan = std::numeric_limits<double>::quiet_NaN();
        const double infinity = std::numeric_limits<double>::infinity();

        QCOMPARE( label.getTimeCodeFromFps( 25, 0.0, true ), QStringLiteral( "00 : 00 : 25 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 25, -1.0, true ), QStringLiteral( "00 : 00 : 25 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 25, nan, true ), QStringLiteral( "00 : 00 : 25 . 00" ) );
        QCOMPARE( label.getTimeCodeFromFps( 25, infinity, true ), QStringLiteral( "00 : 00 : 25 . 00" ) );
        QVERIFY( !label.getTimeCodeLabel( 0, 0.0 ).isNull() );
    }

    void jumpsToClickedSliderPosition()
    {
        JumpSlider slider;
        slider.setOrientation( Qt::Horizontal );
        slider.setRange( 0, 100 );
        slider.resize( 101, 21 );
        slider.show();
        QTest::qWait( 1 );

        slider.setValue( 50 );
        QTest::mouseClick( &slider, Qt::LeftButton, Qt::NoModifier, QPoint( 10, slider.height() / 2 ) );
        QVERIFY( slider.value() < 20 );

        slider.setValue( 0 );
        QTest::mouseClick( &slider, Qt::LeftButton, Qt::NoModifier, QPoint( slider.width() / 2, slider.height() / 2 ) );
        QVERIFY( slider.value() >= 45 && slider.value() <= 55 );

        slider.setValue( 50 );
        QTest::mouseClick( &slider, Qt::LeftButton, Qt::NoModifier, QPoint( slider.width() - 11, slider.height() / 2 ) );
        QVERIFY( slider.value() > 80 );
    }

    void respectsInvertedAppearance()
    {
        JumpSlider slider;
        slider.setOrientation( Qt::Horizontal );
        slider.setRange( 0, 10 );
        slider.setInvertedAppearance( true );
        slider.resize( 101, 21 );
        slider.show();
        QTest::qWait( 1 );

        slider.setValue( 5 );
        QTest::mouseClick( &slider, Qt::LeftButton, Qt::NoModifier, QPoint( 10, slider.height() / 2 ) );
        QVERIFY( slider.value() > 8 );

        slider.setValue( 5 );
        QTest::mouseClick( &slider, Qt::LeftButton, Qt::NoModifier, QPoint( slider.width() - 11, slider.height() / 2 ) );
        QCOMPARE( slider.value(), 0 );
    }
};

QTEST_MAIN( PlaybackClockTest )
#include "PlaybackClockTest.moc"
