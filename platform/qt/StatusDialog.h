/*!
 * \file StatusDialog.h
 * \author masc4ii
 * \copyright 2017
 * \brief Just a dialog with a progress bar
 */

#ifndef STATUSDIALOG_H
#define STATUSDIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include "ui_StatusDialog.h"

namespace Ui {
class StatusDialog;
}

class StatusDialog : public QDialog
{
    Q_OBJECT

public:
    explicit StatusDialog(QWidget *parent = 0);
    ~StatusDialog();
    Ui::StatusDialog *ui;
    void exportStart( int numberOfJobs, uint32_t totalFrames );
    void setJobFrames( uint32_t jobFrames );
    void drawTimeFromToDoFrames( uint32_t framesToDo );
    void totalProgressBar( uint32_t framesToDo );
    bool isPaused( void );
    void togglePauseResume( int state );
    QString getElapsedTimeString( void );
    bool m_isLoopRunning = false;

protected:
    void keyPressEvent( QKeyEvent *event ) override;

private:
    uint32_t m_totalTodoFrames = 0;
    uint32_t m_jobFrames = 0;
    QElapsedTimer m_clock;
    qint64 m_jobStart = 0;
    qint64 m_pauseStart = 0;
    qint64 m_pausedDuration = 0;
    double m_avgSecsPerFrame = 0;
    bool m_paused = false;
    qint64 elapsedMs() const;
    QString getTimeString( double secsRemaining );

signals:
    void resumePressed( void );
    void abortPressed( void );

private slots:
    void on_pushButtonPause_clicked();
    void on_pushButtonAbort_clicked();
};

#endif // STATUSDIALOG_H
