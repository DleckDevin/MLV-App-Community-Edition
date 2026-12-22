/*!
 * \file RenderFrameThread.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief The render thread
 */

#include "RenderFrameThread.h"
#include <QDebug>

//Constructor
RenderFrameThread::RenderFrameThread()
    : m_pMlvObject( nullptr ),
      m_pRawImage( nullptr ),
      m_initialized( false ),
      m_stop( false ),
      m_renderFrame( false ),
      m_rendering( false ),
      m_frameReady( false ),
      m_frameNumber( 0 ),
      m_requestId( 0 ),
      m_completedRequestId( 0 )
{
}

//Destructor
RenderFrameThread::~RenderFrameThread()
{
    stop();
}

//Init all objects
void RenderFrameThread::init(mlvObject_t *pMlvObject, uint8_t *pRawImage)
{
    QMutexLocker locker( &m_mutex );

    ++m_requestId;
    m_renderFrame = false;
    m_frameReady = false;
    m_completedRequestId = 0;

    while( m_rendering ) m_idle.wait( &m_mutex );

    m_pMlvObject = pMlvObject;
    m_pRawImage = pRawImage;
    m_initialized = pMlvObject != nullptr && pRawImage != nullptr;
    m_workAvailable.wakeAll();
}

//Start rendering
void RenderFrameThread::renderFrame(uint32_t frameNumber)
{
    QMutexLocker locker( &m_mutex );
    if( m_stop || !m_initialized ) return;

    ++m_requestId;
    m_frameNumber = frameNumber;
    m_renderFrame = true;
    m_frameReady = false;
    m_completedRequestId = 0;
    m_workAvailable.wakeOne();
}

//Is rendering finished?
bool RenderFrameThread::isFrameReady()
{
    QMutexLocker locker( &m_mutex );
    return m_frameReady;
}

bool RenderFrameThread::isFrameReady( quint64 requestId )
{
    QMutexLocker locker( &m_mutex );
    return m_frameReady && m_requestId == requestId && m_completedRequestId == requestId;
}

//Returns if there is a frame in the pipeline...
bool RenderFrameThread::isIdle()
{
    QMutexLocker locker( &m_mutex );
    return !m_renderFrame && !m_rendering;
}
void RenderFrameThread::cancel()
{
    QMutexLocker locker( &m_mutex );
    ++m_requestId;
    m_renderFrame = false;
    m_frameReady = false;
    m_completedRequestId = 0;
    m_workAvailable.wakeAll();
}
void RenderFrameThread::waitForIdle()
{
    QMutexLocker locker( &m_mutex );
    while( m_renderFrame || m_rendering ) m_idle.wait( &m_mutex );
}

//Stop the thread
void RenderFrameThread::stop()
{
    {
        QMutexLocker locker( &m_mutex );
        m_stop = true;
        ++m_requestId;
        m_renderFrame = false;
        m_frameReady = false;
        m_completedRequestId = 0;
        m_workAvailable.wakeAll();
    }

    if( QThread::currentThread() != this ) wait();
}

//Main loop of the thread
void RenderFrameThread::run(void)
{
    while( true )
    {
        mlvObject_t *pMlvObject = nullptr;
        uint8_t *pRawImage = nullptr;
        uint32_t frameNumber = 0;
        quint64 requestId = 0;

        {
            QMutexLocker locker( &m_mutex );
            while( !m_stop && ( !m_renderFrame || !m_initialized ) )
                m_workAvailable.wait( &m_mutex );

            if( m_stop ) break;

            pMlvObject = m_pMlvObject;
            pRawImage = m_pRawImage;
            frameNumber = m_frameNumber;
            requestId = m_requestId;
            m_renderFrame = false;
            m_rendering = true;
        }

        m_renderMutex.lock();
        drawFrame( pMlvObject, pRawImage, frameNumber );
        m_renderMutex.unlock();

        bool completed = false;
        {
            QMutexLocker locker( &m_mutex );
            m_rendering = false;
            completed = !m_stop
                     && requestId == m_requestId
                     && pMlvObject == m_pMlvObject
                     && pRawImage == m_pRawImage;
            if( completed )
            {
                m_frameReady = true;
                m_completedRequestId = requestId;
            }
            m_idle.wakeAll();
        }

        if( completed ) emit frameReady( requestId );
    }

    QMutexLocker locker( &m_mutex );
    m_renderFrame = false;
    m_rendering = false;
    m_stop = false;
    m_idle.wakeAll();
    m_workAvailable.wakeAll();
}

//render the picture
void RenderFrameThread::drawFrame( mlvObject_t *pMlvObject,
                                   uint8_t *pRawImage,
                                   uint32_t frameNumber )
{
    //Get frame from library
    getMlvProcessedFrame8( pMlvObject, frameNumber, pRawImage, QThread::idealThreadCount() );
}
