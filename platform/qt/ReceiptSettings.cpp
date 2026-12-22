/*!
 * \file ReceiptSettings.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief Holds slider settings
 */

#include "ReceiptSettings.h"

#include <QSet>
#include <QXmlStreamReader>

#include <cmath>
#include <limits>

namespace
{
const QSet<QString> receiptBooleanTags = {
    "gradientEnabled", "highlightReconstruction", "chromaSeparation",
    "allowCreativeAdjustments", "exrMode", "agx", "rawFixesEnabled",
    "upsideDown", "vidstabEnable", "vidstabTripod", "lutEnabled",
    "filterEnabled"
};

const QSet<QString> receiptUnsigned32Tags = {
    "dualIsoWhite", "dualIsoBlack", "cutIn", "cutOut", "lastPlaybackPosition"
};

const QSet<QString> receiptUnsigned8Tags = {
    "profile", "tone", "toningStrength", "filterIndex", "debayer"
};

const QSet<QString> receiptDoubleTags = {
    "stretchFactorX", "stretchFactorY"
};

const QSet<QString> receiptIntegerTags = {
    "exposure", "contrast", "pivot", "temperature", "tint", "clarity",
    "vibrance", "saturation", "ds", "dr", "ls", "lr", "lightening",
    "shadows", "highlights", "gradientExposure", "gradientContrast",
    "gradientStartX", "gradientStartY", "gradientLength", "gradientAngle",
    "sharpen", "sharpenMasking", "chromaBlur", "camMatrixUsed", "tonemap",
    "gamut", "gamma", "denoiserStrength", "denoiserWindow",
    "rbfDenoiserLuma", "rbfDenoiserChroma", "rbfDenoiserRange",
    "grainStrength", "grainLumaWeight", "verticalStripes", "focusPixels",
    "fpiMethod", "badPixels", "bpsMethod", "bpiMethod", "chromaSmooth",
    "patternNoise", "deflickerTarget", "dualIsoForced", "dualIso",
    "dualIsoAutoCorrected", "dualIsoPattern", "dualIsoEvCorrection",
    "dualIsoBlackDelta", "dualIsoInterpolation", "dualIsoAliasMap",
    "dualIsoFrBlending", "darkFrameEnabled", "rawBlack", "rawWhite",
    "filterStrength", "vignetteStrength", "vignetteRadius", "vignetteShape",
    "caRed", "caBlue", "caDesaturate", "caRadius", "vidstabStepsize",
    "vidstabShakiness", "vidstabAccuracy", "vidstabZoom", "vidstabSmoothing"
};

bool setError( QString *errorMessage, const QString &message )
{
    if( errorMessage ) *errorMessage = message;
    return false;
}

bool parseVersion( const QString &text, int *version, QString *errorMessage )
{
    if( text.trimmed().isEmpty() )
    {
        *version = 0;
        return true;
    }

    bool ok = false;
    const int value = text.toInt( &ok );
    if( !ok || value < 0 ) return setError( errorMessage, QStringLiteral( "Invalid receipt XML version" ) );
    *version = value;
    return true;
}

bool validateReceiptValue( const QString &name, const QString &text, QString *errorMessage )
{
    const QString valueText = text.trimmed();
    if( valueText.isEmpty() )
        return setError( errorMessage, QStringLiteral( "Empty value for receipt field '%1'" ).arg( name ) );

    if( receiptBooleanTags.contains( name ) )
    {
        bool ok = false;
        const qlonglong value = valueText.toLongLong( &ok );
        if( !ok || ( value != 0 && value != 1 ) )
            return setError( errorMessage, QStringLiteral( "Invalid boolean value for receipt field '%1'" ).arg( name ) );
        return true;
    }

    if( receiptDoubleTags.contains( name ) )
    {
        bool ok = false;
        const double value = valueText.toDouble( &ok );
        if( !ok || !std::isfinite( value ) )
            return setError( errorMessage, QStringLiteral( "Invalid numeric value for receipt field '%1'" ).arg( name ) );
        if( name == QStringLiteral( "stretchFactorX" ) && ( value < 0.1 || value > 10.0 ) )
            return setError( errorMessage, QStringLiteral( "Out-of-range value for receipt field '%1'" ).arg( name ) );
        if( name == QStringLiteral( "stretchFactorY" ) && ( value < -1.0 || value > 10.0 ) )
            return setError( errorMessage, QStringLiteral( "Out-of-range value for receipt field '%1'" ).arg( name ) );
        return true;
    }

    if( receiptUnsigned32Tags.contains( name ) )
    {
        bool ok = false;
        const qulonglong value = valueText.toULongLong( &ok );
        if( !ok || value > std::numeric_limits<uint32_t>::max() )
            return setError( errorMessage, QStringLiteral( "Invalid unsigned value for receipt field '%1'" ).arg( name ) );
        return true;
    }

    if( receiptUnsigned8Tags.contains( name ) )
    {
        bool ok = false;
        const qulonglong value = valueText.toULongLong( &ok );
        if( !ok || value > std::numeric_limits<uint8_t>::max() )
            return setError( errorMessage, QStringLiteral( "Invalid unsigned value for receipt field '%1'" ).arg( name ) );
        if( name == QStringLiteral( "profile" ) && value > 12 )
            return setError( errorMessage, QStringLiteral( "Invalid profile preset index" ) );
        if( name == QStringLiteral( "debayer" ) && value > 8 )
            return setError( errorMessage, QStringLiteral( "Invalid debayer algorithm" ) );
        return true;
    }

    if( !receiptIntegerTags.contains( name ) ) return true;

    bool ok = false;
    const qlonglong value = valueText.toLongLong( &ok );
    if( !ok || value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max() )
        return setError( errorMessage, QStringLiteral( "Invalid integer value for receipt field '%1'" ).arg( name ) );

    if( name == QStringLiteral( "camMatrixUsed" ) && ( value < -1 || value > 1 ) )
        return setError( errorMessage, QStringLiteral( "Invalid camera matrix mode" ) );
    if( name == QStringLiteral( "tonemap" ) && ( value < -1 || value > 12 ) )
        return setError( errorMessage, QStringLiteral( "Invalid tonemapping function" ) );
    if( name == QStringLiteral( "gamut" ) && ( value < -1 || value > 11 ) )
        return setError( errorMessage, QStringLiteral( "Invalid processing gamut" ) );
    if( name == QStringLiteral( "dualIso" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO mode" ) );
    if( name == QStringLiteral( "dualIsoForced" ) && ( value < -1 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO validity" ) );
    if( name == QStringLiteral( "darkFrameEnabled" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid dark-frame mode" ) );
    if( name == QStringLiteral( "denoiserWindow" ) && ( value < 2 || value > 16 ) )
        return setError( errorMessage, QStringLiteral( "Invalid denoiser window" ) );
    if( name == QStringLiteral( "verticalStripes" ) && ( value < -1 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid vertical-stripe mode" ) );
    if( name == QStringLiteral( "focusPixels" ) && ( value < -1 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid focus-pixel mode" ) );
    if( name == QStringLiteral( "fpiMethod" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid focus-pixel interpolation method" ) );
    if( name == QStringLiteral( "badPixels" ) && ( value < 0 || value > 3 ) )
        return setError( errorMessage, QStringLiteral( "Invalid bad-pixel mode" ) );
    if( name == QStringLiteral( "bpsMethod" ) && ( value < 0 || value > 1 ) )
        return setError( errorMessage, QStringLiteral( "Invalid bad-pixel search method" ) );
    if( name == QStringLiteral( "bpiMethod" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid bad-pixel interpolation method" ) );
    if( name == QStringLiteral( "chromaSmooth" ) && ( value < 0 || value > 3 ) )
        return setError( errorMessage, QStringLiteral( "Invalid chroma-smooth mode" ) );
    if( name == QStringLiteral( "patternNoise" ) && ( value < 0 || value > 1 ) )
        return setError( errorMessage, QStringLiteral( "Invalid pattern-noise mode" ) );
    if( name == QStringLiteral( "dualIsoAutoCorrected" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO auto-correction mode" ) );
    if( name == QStringLiteral( "dualIsoPattern" ) && ( value < 0 || value > 5 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO pattern" ) );
    if( name == QStringLiteral( "dualIsoInterpolation" ) && ( value < 0 || value > 2 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO interpolation method" ) );
    if( ( name == QStringLiteral( "dualIsoAliasMap" ) || name == QStringLiteral( "dualIsoFrBlending" ) ) &&
        ( value < 0 || value > 1 ) )
        return setError( errorMessage, QStringLiteral( "Invalid Dual ISO toggle" ) );
    return true;
}

bool validateReceiptChildren( QXmlStreamReader &xml, QString *errorMessage )
{
    while( xml.readNextStartElement() )
    {
        const QString name = xml.name().toString();
        if( receiptBooleanTags.contains( name ) || receiptUnsigned32Tags.contains( name ) ||
            receiptUnsigned8Tags.contains( name ) || receiptDoubleTags.contains( name ) ||
            receiptIntegerTags.contains( name ) )
        {
            const QString value = xml.readElementText();
            if( !validateReceiptValue( name, value, errorMessage ) ) return false;
        }
        else
        {
            xml.skipCurrentElement();
        }
    }

    if( xml.hasError() ) return setError( errorMessage, xml.errorString() );
    return true;
}

bool validateDocumentEnd( QXmlStreamReader &xml, QString *errorMessage )
{
    while( !xml.atEnd() )
    {
        xml.readNext();
        if( xml.isStartElement() ) return setError( errorMessage, QStringLiteral( "Multiple XML roots in receipt file" ) );
    }
    if( xml.hasError() ) return setError( errorMessage, xml.errorString() );
    return true;
}
}

bool ReceiptSettings::validateXml( const QByteArray &contents, bool session, QString *errorMessage )
{
    QXmlStreamReader xml( contents );
    if( !xml.readNextStartElement() )
        return setError( errorMessage, xml.hasError() ? xml.errorString() : QStringLiteral( "Receipt XML has no root element" ) );

    const QString rootName = xml.name().toString();
    int version = 0;
    if( !parseVersion( xml.attributes().value( QStringLiteral( "version" ) ).toString(), &version, errorMessage ) ) return false;

    if( session )
    {
        if( rootName != QStringLiteral( "mlv_files" ) )
            return setError( errorMessage, QStringLiteral( "Expected an mlv_files session root" ) );

        while( xml.readNextStartElement() )
        {
            if( xml.name() != QStringLiteral( "clip" ) )
            {
                xml.skipCurrentElement();
                continue;
            }
            if( xml.attributes().value( QStringLiteral( "file" ) ).toString().trimmed().isEmpty() )
                return setError( errorMessage, QStringLiteral( "Session clip has no file path" ) );
            if( xml.attributes().hasAttribute( QStringLiteral( "mark" ) ) )
            {
                bool ok = false;
                const uint mark = xml.attributes().value( QStringLiteral( "mark" ) ).toString().trimmed().toUInt( &ok );
                if( !ok || mark > 3 )
                    return setError( errorMessage, QStringLiteral( "Invalid session clip mark" ) );
            }
            if( !validateReceiptChildren( xml, errorMessage ) ) return false;
        }
    }
    else
    {
        if( rootName != QStringLiteral( "receipt" ) )
            return setError( errorMessage, QStringLiteral( "Expected a receipt root" ) );
        if( !validateReceiptChildren( xml, errorMessage ) ) return false;
    }

    Q_UNUSED( version );
    return validateDocumentEnd( xml, errorMessage );
}

ReceiptSettings::ReceiptSettings()
{
    m_neverLoaded = true;

    //default settings
    m_exposure = 0;
    m_contrast = 0;
    m_pivot = 75;
    m_temperature = -1;
    m_tint = 0;
    m_clarity = 0;
    m_vibrance = 0;
    m_saturation = 0;
    m_ds = 20;
    m_dr = 70;
    m_ls = 0;
    m_lr = 50;
    m_lightening = 0;
    m_shadows = 0;
    m_highlights = 0;
    m_gradationCurve = QString( "1e-5;1e-5;1;1;?1e-5;1e-5;1;1;?1e-5;1e-5;1;1;?1e-5;1e-5;1;1;" );
    m_hueVsHue = QString( "0;0;1;0;" );
    m_hueVsSat = QString( "0;0;1;0;" );
    m_hueVsLuma = QString( "0;0;1;0;" );
    m_lumaVsSat = QString( "0;0;1;0;" );

    m_isGradientEnabled = false;
    m_gradientExposure = 0;
    m_gradientContrast = 0;
    m_gradientX1 = 0;
    m_gradientY1 = 0;
    m_gradientLength = 1;
    m_gradientAngle = 0;

    m_sharpen = 0;
    m_shMasking = 0;
    m_chromaBlur = 0;
    m_denoiserWindow = 3;
    m_denoiserStrength = 0;
    m_rbfDenoiserLuma = 0;
    m_rbfDenoiserChroma = 0;
    m_rbfDenoiserRange = 40;
    m_grainStrength = 0;
    m_grainLumaWeight = 0;
    m_highlightReconstruction = false;
    m_useCamMatrix = -1;
    m_chromaSeparation = false;
    m_rawFixesEnabled = true;
    m_vertical_stripes = -1;
    m_focus_pixels = -1;
    m_fpi_method = 0;
    m_bad_pixels = 0;
    m_bps_method = 0;
    m_bpi_method = 0;
    m_chroma_smooth = 0;
    m_pattern_noise = 0;
    m_deflicker_target = 0;
    m_dualIsoForced = -1;
    m_dualIsoOn = 0;
    m_dualIsoAutoCorrected = 0;
    m_dualIsoPattern = 0;
    m_dualIsoEvCorrection = 0;
    m_dualIsoBlackDelta = 0;
    m_dualIsoInt = 0;
    m_dualIsoAliasMap = 0;
    m_dualIsoFrBlending = 1;
    m_dualIsoWhite = 0;
    m_dualIsoBlack = 0;
    m_darkFrameSubtractionMode = -1;
    m_darkFrameSubtractionName = QString( "No file selected" );
    m_stretchFactorX = 1.0;
    m_stretchFactorY = -1;
    m_upsideDown = false;
    m_vidstabEnable = false;
    m_vidstabZoom = 0;
    m_vidstabSmoothing = 10;
    m_vidstabStepsize = 32;
    m_vidstabShakiness = 10;
    m_vidstabAccuracy = 10;
    m_vidstabTripod = false;
    m_lutEnabled = false;
    m_lutName = QString( "" );
    m_lutStrength = 100;
    m_filterEnabled = false;
    m_filterIndex = 0;
    m_filterStrength = 100;
    m_vignetteStrength = 0;
    m_vignetteRadius = 20;
    m_vignetteShape = 0;
    m_caRed = 0;
    m_caBlue = 0;
    m_caDesaturate = 0;
    m_caRadius = 1;
    m_profile = 2;
    m_tonemap = -1;
    m_transferFunction = QString( "" );
    m_gamut = -1;
    m_gamma = 315;
    m_creativeAdjustments = 1;
    m_exrMode = false;
    m_agx = true;
    m_rawWhite = -1;
    m_rawBlack = -1;
    m_tone = 0;
    m_toningStrength = 0;
    m_cutIn = 1;
    m_cutOut = INT32_MAX;
    m_lastPlaybackPosition = 0;
    m_debayer = AMaZE;
    m_mark = 0;
}
