/*!
 * \file RenderFrameThread.h
 * \author masc4ii
 * \copyright 2017
 * \brief The render thread
 */

#ifndef RENDERFRAMETHREAD_H
#define RENDERFRAMETHREAD_H

#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include "../../src/mlv_include.h"

class RenderFrameThread : public QThread
{
    Q_OBJECT

public:
    RenderFrameThread();
    ~RenderFrameThread();
    void init( mlvObject_t *pMlvObject,
          uint8_t *pRawImage );
    void renderFrame( uint32_t frameNumber );
    bool isFrameReady( void );
    bool isFrameReady( quint64 requestId );
    bool isIdle( void );
    void cancel( void );
    void waitForIdle( void );
    void stop( void );
    void lock( void ){ m_renderMutex.lock(); }
    void unlock( void ){ m_renderMutex.unlock(); }

signals:
    void frameReady( quint64 requestId );

private:
    QMutex m_mutex;
    QWaitCondition m_workAvailable;
    QWaitCondition m_idle;
    QMutex m_renderMutex;
    mlvObject_t *m_pMlvObject;
    uint8_t *m_pRawImage;
    bool m_initialized;
    bool m_stop;
    bool m_renderFrame;
    bool m_rendering;
    bool m_frameReady;
    uint32_t m_frameNumber;
    quint64 m_requestId;
    quint64 m_completedRequestId;

    void run( void );
    void drawFrame( mlvObject_t *pMlvObject,
                    uint8_t *pRawImage,
                    uint32_t frameNumber );
};

#endif // RENDERFRAMETHREAD_H
