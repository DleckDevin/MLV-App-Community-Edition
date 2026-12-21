/*!
 * \file StatusDialog.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief Just a dialog with a progress bar
 */

#include "StatusDialog.h"
#include <QDebug>
#include <QKeyEvent>
#include <QFontDatabase>

//Constructor
StatusDialog::StatusDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::StatusDialog)
{
    ui->setupUi(this);
    setWindowFlags( Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint );

    // Use a monospace font for the labelEstimatedTime to prevent text "dancing" :)
    QFont monospace = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    ui->labelEstimatedTime->setFont(monospace);
}

//Destructor
StatusDialog::~StatusDialog()
{
    delete ui;
}

//Export initialization
void StatusDialog::exportStart(int numberOfJobs, uint32_t totalFrames)
{
    m_totalTodoFrames = totalFrames;
    m_clock.start();
    m_pausedDuration = 0;
    m_isLoopRunning = false;
    m_paused = false;

    ui->totalProgressBar->setMaximum( totalFrames );
    ui->totalProgressBar->setValue( 0 );

    if( numberOfJobs > 1)
    {
        ui->totalProgressBar->show();
    }
    else
    {
        ui->totalProgressBar->hide();
    }

    ui->labelEstimatedTime->setText( tr( "Estimating time remaining…" ) );
    ui->pushButtonPause->setText( tr( "Pause" ) );
    ui->pushButtonPause->hide();

    this->layout()->activate();
    this->adjustSize();
}

//Set job/clip frames
void StatusDialog::setJobFrames(uint32_t jobFrames)
{
    m_jobFrames = jobFrames;
    m_jobStart = elapsedMs();
    m_avgSecsPerFrame = 0;
}

qint64 StatusDialog::elapsedMs() const
{
    if( !m_clock.isValid() ) return 0;
    return (m_paused ? m_pauseStart : m_clock.elapsed()) - m_pausedDuration;
}

//Get formatted time string
QString StatusDialog::getTimeString(double secsRemaining)
{
    quint64 duration = static_cast<quint64>( secsRemaining + 0.5 );

    quint64 seconds = duration % 60;
    duration /= 60;
    quint64 minutes = duration % 60;
    duration /= 60;
    quint64 hours = duration;

    return QString( "%1:%2:%3" )
                .arg( hours, 2, 10, QChar('0') )
                .arg( minutes, 2, 10, QChar('0') )
                .arg( seconds, 2, 10, QChar('0') );
}

//Get elapsed time string (for export finished notification)
QString StatusDialog::getElapsedTimeString()
{
    return getTimeString( elapsedMs() / 1000.0 );
}

//Draw remaining time to UI, input is todoFrames
void StatusDialog::drawTimeFromToDoFrames(uint32_t framesToDo)
{
    const int done = ui->progressBar->value();
    if( done <= 0 || uint32_t( done ) > m_jobFrames ) return;
    const qint64 elapsed = elapsedMs();
    const double jobSecsElapsed = (elapsed - m_jobStart) / 1000.0;
    const double secsPerFrame = jobSecsElapsed / done;
    if( m_avgSecsPerFrame <= 0.0 ) m_avgSecsPerFrame = secsPerFrame;

    // Adaptive smoothing (better accuracy with less jitter)
    // Gradually smooths from 0.5 to 0.125 with every job/clip
    double progress = static_cast<double>( done ) / m_jobFrames;
    double alpha = 0.5 - ( 0.375 * progress );

    m_avgSecsPerFrame = ( 1.0 - alpha ) * m_avgSecsPerFrame + alpha * secsPerFrame;

    // Compute remaining and elapsed time
    const double jobSecsRemaining = m_avgSecsPerFrame * ( m_jobFrames - done );

    if( ui->totalProgressBar->isVisible() )
    {
        const double secsRemaining = m_avgSecsPerFrame * framesToDo;

        ui->labelEstimatedTime->setText(
            tr( "%1 Remaining / %2 Elapsed (Current)\n%3 Remaining / %4 Elapsed (Total)" )
                .arg( getTimeString( jobSecsRemaining ) )
                .arg( getTimeString( jobSecsElapsed ) )
                .arg( getTimeString( secsRemaining ) )
                .arg( getTimeString( elapsed / 1000.0 ) )
        );
    }
    else
    {
        ui->labelEstimatedTime->setText(
            tr( "%1 Remaining / %2 Elapsed" )
                .arg( getTimeString( jobSecsRemaining ) )
                .arg( getTimeString( jobSecsElapsed ) )
        );
    }
}

void StatusDialog::totalProgressBar(uint32_t framesToDo)
{
    if( ui->totalProgressBar->isVisible() )
    {
        ui->totalProgressBar->setValue( m_totalTodoFrames - framesToDo );
    }
}

bool StatusDialog::isPaused()
{
    return m_paused;
}

//Toggle pause/resume
void StatusDialog::togglePauseResume( int state )
{
    QString label = tr( " (Paused)" );

    // Resume
    if( state )
    {
        // Allow resuming only after the parallel loop has finished (prevents double-clicks on the pause button)
        if( m_isLoopRunning ) return;

        if( m_paused )
        {
            m_paused = false;

            // Subtract paused time from start time
            m_pausedDuration += m_clock.elapsed() - m_pauseStart;

            ui->label->setText( ui->label->text().replace( label, "" ) );
            ui->pushButtonPause->setText( tr( "Pause" ) );
        }

        if( state == 2 ) emit resumePressed();
    }
    // Pause
    else if( !m_paused )
    {
        m_paused = true;
        m_pauseStart = m_clock.elapsed();

        ui->label->setText( ui->label->text().append( label ) );
        ui->pushButtonPause->setText( tr( "Resume" ) );
    }
}

void StatusDialog::keyPressEvent( QKeyEvent *event )
{
    if( event->key() == Qt::Key_Escape ||
        event->key() == Qt::Key_Enter ||
        event->key() == Qt::Key_Return )
    {
        // Ignoriere diese Tasten vollständig
        event->ignore();
        return;
    }

    // Alle anderen Tasten normal behandeln
    QDialog::keyPressEvent( event );
}

//Pause clicked
void StatusDialog::on_pushButtonPause_clicked()
{
    togglePauseResume( m_paused ? 2 : 0 );
}

//Abort clicked
void StatusDialog::on_pushButtonAbort_clicked()
{
    emit abortPressed();
}
