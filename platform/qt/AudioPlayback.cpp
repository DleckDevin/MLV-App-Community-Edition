/*!
 * \file AudioPlayback.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief Handles the mlv audio playback
 */

#include "AudioPlayback.h"
#include <QtGlobal>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAudioFormat>
#endif
#include <QDebug>
#include <climits>
#include <cmath>

//Constructor
AudioPlayback::AudioPlayback( QObject *parent )
    : QObject( parent )
{
    m_audioEngineInitialized = false;
    m_audioEngineRunning = false;
}

//Destructor
AudioPlayback::~AudioPlayback()
{
    if( m_audioEngineInitialized ) resetAudioEngine();
}

//Initialize audio engine
void AudioPlayback::initAudioEngine( mlvObject_t *pMlvObject )
{
    resetAudioEngine();
    if( !pMlvObject || !doesMlvHaveAudio( pMlvObject ) || !getMlvAudioData( pMlvObject ) || !getMlvAudioSize( pMlvObject )
        || getMlvAudioSize( pMlvObject ) > INT_MAX || getMlvAudioBitsPerSample( pMlvObject ) != 16
        || pMlvObject->WAVI.format != 1 || !getMlvSampleRate( pMlvObject ) || getMlvSampleRate( pMlvObject ) > INT_MAX
        || !(getMlvFramerate( pMlvObject ) > 0) || !std::isfinite( getMlvFramerate( pMlvObject ) )
        || uint64_t( getMlvAudioChannels( pMlvObject ) ) * sizeof( int16_t ) == 0
        || getMlvAudioSize( pMlvObject ) % ( uint64_t( getMlvAudioChannels( pMlvObject ) ) * sizeof( int16_t ) ) ) return;

    m_audioSampleRate = getMlvSampleRate( pMlvObject );
    m_audioChannels = getMlvAudioChannels( pMlvObject );
    m_pMlvAudioData = getMlvAudioData( pMlvObject );
    m_mlvAudioSize = getMlvAudioSize( pMlvObject );
    m_mlvFrameRate = getMlvFramerate( pMlvObject );

    //Set up the format, eg.
    QAudioFormat format;
    format.setSampleRate( m_audioSampleRate );
    format.setChannelCount( m_audioChannels );
 #if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    format.setSampleSize( 16 );
    format.setCodec( "audio/pcm" );
    format.setByteOrder( QAudioFormat::LittleEndian );
    format.setSampleType( QAudioFormat::SignedInt );
    m_pAudioOutput = new QAudioOutput( format, this );
#else
    format.setSampleFormat( QAudioFormat::Int16 );
    m_pAudioOutput = new QAudioSink(format, (QObject*)this );
#endif

    m_pByteArrayAudio = new QByteArray( reinterpret_cast<const char *>( m_pMlvAudioData ), int( m_mlvAudioSize ) );
    m_pAudioStream = new QDataStream( m_pByteArrayAudio, QIODevice::ReadOnly );
#ifdef Q_OS_LINUX
    m_pAudioOutput->setBufferSize( 131072 );
#elif defined(Q_OS_WIN)
    m_pAudioOutput->setBufferSize( 32768 );
#else //Q_OS_OSX
    m_pAudioOutput->setBufferSize( 524288 );
#endif
    m_pAudioOutput->setVolume( 1.0 );
    m_pAudioOutput->suspend();

    m_audioEngineInitialized = true;
}

//Unload the audio of a mlv
void AudioPlayback::resetAudioEngine()
{
    if( !m_audioEngineInitialized ) return;

    stop();
    delete m_pAudioStream;
    delete m_pByteArrayAudio;
    delete m_pAudioOutput;

    m_audioEngineInitialized = false;
    m_audioEngineRunning = false;
}

//Jump to frame
void AudioPlayback::jumpToPos( int frame )
{
    if( !m_audioEngineInitialized ) return;

    const qint64 stride = m_audioChannels * sizeof( int16_t );
    const double sample = double( qMax( frame, 0 ) ) * m_audioSampleRate / m_mlvFrameRate;
    const qint64 limit = m_pAudioStream->device()->size() / stride;
    m_pAudioStream->device()->seek( sample >= limit ? limit * stride : qint64( sample ) * stride );
}

//Play audio
void AudioPlayback::play()
{
    if( !m_audioEngineInitialized ) return;

    m_pAudioOutput->start( m_pAudioStream->device() );
    m_pAudioOutput->resume();
    m_audioEngineRunning = true;
}

//Stop audio
void AudioPlayback::stop()
{
    if( !m_audioEngineInitialized ) return;

    if( !m_audioEngineRunning ) return;
    m_pAudioOutput->suspend();
    m_pAudioOutput->stop();
    m_pAudioOutput->reset();
    m_audioEngineRunning = false;
}

