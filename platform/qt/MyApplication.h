/*!
 * \file MyApplication.h
 * \author masc4ii
 * \copyright 2017
 * \brief Catch some file open information and send it to main window
 */

#ifndef MYAPPLICATION_H
#define MYAPPLICATION_H

#include <QApplication>
#include <QFileOpenEvent>
#include <QWindow>

//Only for FileOpenEvent...
class MyApplication : public QApplication
{
public:
    MyApplication(int &argc, char **argv)
        : QApplication(argc, argv)
    {
    }

    bool event(QEvent *event) override
    {
        if( event && event->type() == QEvent::FileOpen )
        {
            QWindow *fallback = nullptr;
            for( QWindow *window : topLevelWindows() )
            {
                if( !window || window->transientParent() ) continue;
                if( !fallback ) fallback = window;
                if( window->isVisible() ) return sendEvent( window, event );
            }
            if( fallback ) return sendEvent( fallback, event );
        }

        return QApplication::event(event);
    }
};

#endif // MYAPPLICATION_H
