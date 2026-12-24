/*!
 * \file ExportSettingsDialog.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief Select codec
 */

#include "ExportSettingsDialog.h"
#include "ui_ExportSettingsDialog.h"
#include <QMessageBox>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QSettings>
#include <QList>
#include <QDataStream>
#include <QDebug>
#include <QSignalBlocker>
#include <algorithm>

//From here for Preset Saving
struct ExportPreset {
    QString name;
    uint8_t currentCodecProfile;
    uint8_t currentCodecOption;
    uint8_t debayerMode;
    bool resize;
    uint16_t resizeWidth;
    uint16_t resizeHeight;
    bool fpsOverride;
    double fps;
    bool exportAudio;
    bool heightLocked;
    uint8_t smooth;
    uint8_t scaleAlgo; //not used
    bool hdrBlending;
};

Q_DECLARE_METATYPE(ExportPreset);

QDataStream& operator<<(QDataStream& out, const ExportPreset& v) {
    out << v.name
        << v.currentCodecProfile
        << v.currentCodecOption
        << v.debayerMode
        << v.resize
        << v.resizeWidth
        << v.resizeHeight
        << v.fpsOverride
        << v.fps
        << v.exportAudio
        << v.heightLocked
        << v.smooth
        << v.scaleAlgo //not used
        << v.hdrBlending;
    return out;
}

QDataStream& operator>>(QDataStream& in, ExportPreset& v) {
    in >> v.name;
    in >> v.currentCodecProfile;
    in >> v.currentCodecOption;
    in >> v.debayerMode;
    in >> v.resize;
    in >> v.resizeWidth;
    in >> v.resizeHeight;
    in >> v.fpsOverride;
    in >> v.fps;
    in >> v.exportAudio;
    in >> v.heightLocked;
    in >> v.smooth;
    in >> v.scaleAlgo;  //not used
    in >> v.hdrBlending;
    return in;
}

// Compare two variants.
bool exportPresetLessThan(const ExportPreset &v1, const ExportPreset &v2)
{
    return v1.name < v2.name;
}

static void registerExportPresetType()
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    qRegisterMetaTypeStreamOperators<QList<ExportPreset> >("QList<ExportPreset>");
#else
    qRegisterMetaType<QList<ExportPreset> >();
#endif
}

static QList<ExportPreset> readExportPresets()
{
    registerExportPresetType();
    QSettings settings( QSettings::UserScope, "magiclantern.MLVApp", "MLVApp" );
    return settings.value( "ExportPresets" ).value<QList<ExportPreset> >();
}

static void writeExportPresets( const QList<ExportPreset> &presets )
{
    registerExportPresetType();
    QSettings settings( QSettings::UserScope, "magiclantern.MLVApp", "MLVApp" );
    settings.setValue( "ExportPresets", QVariant::fromValue( presets ) );
    settings.sync();
}

static ExportPreset currentExportPreset( const Ui::ExportSettingsDialog *ui, const QString &name )
{
    ExportPreset preset;
    preset.name = name;
    preset.currentCodecProfile = ui->comboBoxCodec->currentIndex();
    preset.currentCodecOption = ui->comboBoxOption->currentIndex();
    preset.debayerMode = ui->comboBoxDebayer->currentIndex();
    preset.resize = ui->checkBoxResize->isChecked();
    preset.resizeWidth = ui->spinBoxWidth->value();
    preset.resizeHeight = ui->spinBoxHeight->value();
    preset.fpsOverride = ui->checkBoxFpsOverride->isChecked();
    preset.fps = ui->doubleSpinBoxFps->value();
    preset.exportAudio = ui->checkBoxExportAudio->isChecked();
    preset.heightLocked = ui->toolButtonLockHeight->isChecked();
    preset.smooth = ui->comboBoxSmoothing->currentIndex();
    preset.scaleAlgo = 0;
    preset.hdrBlending = ui->checkBoxHdrBlending->isChecked();
    return preset;
}
//Until here for Preset Saving

//Constructor
ExportSettingsDialog::ExportSettingsDialog(QWidget *parent, Scripting *scripting, uint8_t currentCodecProfile, uint8_t currentCodecOption, uint8_t debayerMode, bool resize, uint16_t resizeWidth, uint16_t resizeHeight, bool fpsOverride, double fps, bool exportAudio, bool heightLocked, uint8_t smooth, bool hdrBlending) :
    QDialog(parent),
    ui(new Ui::ExportSettingsDialog),
    m_lastAppliedPresetRow( -1 )
{
    ui->setupUi(this);
    setWindowFlags( Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint );
    m_applyingPreset = true;
    ui->comboBoxCodec->setCurrentIndex( currentCodecProfile );
    on_comboBoxCodec_currentIndexChanged( currentCodecProfile );
    ui->comboBoxOption->setCurrentIndex( currentCodecOption );
    ui->comboBoxDebayer->setCurrentIndex( debayerMode );
    ui->checkBoxResize->setChecked( resize );
    on_checkBoxResize_toggled( resize );
    ui->spinBoxWidth->setValue( resizeWidth );
    ui->spinBoxHeight->setValue( resizeHeight );
    ui->checkBoxFpsOverride->setChecked( fpsOverride );
    on_checkBoxFpsOverride_toggled( fpsOverride );
    ui->doubleSpinBoxFps->setValue( fps );
    ui->checkBoxExportAudio->setChecked( exportAudio );
    ui->toolButtonLockHeight->setChecked( heightLocked );
    ui->comboBoxSmoothing->setCurrentIndex( smooth );
    ui->checkBoxHdrBlending->setChecked( hdrBlending );

    //Disable some options for AVFoundation
    if( ui->comboBoxOption->currentText() == QString( "Apple AVFoundation" ) )
    {
        on_comboBoxOption_currentTextChanged( QString( "Apple AVFoundation" ) );
    }

#ifndef Q_OS_OSX
    //No scriptsupport for Windows and Linux
    ui->groupBoxScripting->setVisible( false );
#else
    m_pScripting = scripting;
    ui->comboBoxPostExportScript->blockSignals( true );
    ui->comboBoxPostExportScript->clear();
    ui->comboBoxPostExportScript->addItems( m_pScripting->getScriptNames() );
    ui->comboBoxPostExportScript->setCurrentText( m_pScripting->postExportScriptName() );
    ui->comboBoxPostExportScript->blockSignals( false );
#endif

    //Keep the visible order and persisted order identical.
    ui->listWidget->setSortingEnabled( false );
    populatePresetList();
    m_applyingPreset = false;
    updatePresetButtons();

    adjustSize();
}

//Destructor
ExportSettingsDialog::~ExportSettingsDialog()
{
    delete ui;
}

//Get Codec Profile
uint8_t ExportSettingsDialog::encoderSetting(void)
{
    return ui->comboBoxCodec->currentIndex();
}

//Get the current codec profile
QString ExportSettingsDialog::encoderSettingString()
{
    return encoderSettingString( encoderSetting() );
}

//Get the codec profile name from the id
QString ExportSettingsDialog::encoderSettingString(uint8_t encoder_id)
{
    return ui->comboBoxCodec->itemText( encoder_id );
}

//Get Codec Option
uint8_t ExportSettingsDialog::encoderOption()
{
    return ui->comboBoxOption->currentIndex();
}

//Get Debayer Mode
uint8_t ExportSettingsDialog::debayerMode()
{
    return ui->comboBoxDebayer->currentIndex();
}

//Get if resize is enabled
bool ExportSettingsDialog::isResizeEnabled()
{
    return ui->checkBoxResize->isChecked();
}

//Get resize width
uint16_t ExportSettingsDialog::resizeWidth()
{
    return ui->spinBoxWidth->value();
}

//Get resize height
uint16_t ExportSettingsDialog::resizeHeight()
{
    return ui->spinBoxHeight->value();
}

//Get if fps override
bool ExportSettingsDialog::isFpsOverride()
{
    return ui->checkBoxFpsOverride->isChecked();
}

//Get fps
double ExportSettingsDialog::getFps()
{
    return ui->doubleSpinBoxFps->value();
}

//Get export audio checkbox checked
bool ExportSettingsDialog::isExportAudioEnabled()
{
    return ui->checkBoxExportAudio->isChecked();
}

//Get if height locked
bool ExportSettingsDialog::isHeightLocked()
{
    return ui->toolButtonLockHeight->isChecked();
}

//Get if smooth filter is enabled
uint8_t ExportSettingsDialog::smoothSetting()
{
    return ui->comboBoxSmoothing->currentIndex();
}

bool ExportSettingsDialog::hdrBlending()
{
    return ui->checkBoxHdrBlending->isChecked();
}

//Close clicked
void ExportSettingsDialog::on_pushButtonClose_clicked()
{
    close();
}

//Change option when codec changed
void ExportSettingsDialog::on_comboBoxCodec_currentIndexChanged(int index)
{
    bool enableResize = true;

    ui->comboBoxOption->clear();
    if( !ui->checkBoxFpsOverride->isChecked() ) ui->checkBoxExportAudio->setEnabled( true );
    ui->label_Info->clear();
    ui->label_Info->setToolTip( "" );

    if( index <= CODEC_PRORES4444 )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "ffmpeg Kostya" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg Anatolyi" ) );
#ifdef Q_OS_MACX
#if MAC_OS_X_VERSION_MIN_REQUIRED < 101300
        if( index == CODEC_PRORES422ST || index == CODEC_PRORES4444 )
        {
#endif
            ui->comboBoxOption->addItem( QString( "Apple AVFoundation" ) );
#if MAC_OS_X_VERSION_MIN_REQUIRED < 101300
        }
#endif
#endif
        if( index == CODEC_PRORES4444 )
        {
            QStandardItemModel* model = qobject_cast<QStandardItemModel*>(ui->comboBoxOption->model());
            QStandardItem* item = model->item(1);
            item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
        }
    }
    else if( index == CODEC_AVI )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "YUV420 8bit" ) );
        ui->comboBoxOption->addItem( QString( "V210 10bit" ) );
        ui->comboBoxOption->addItem( QString( "BGR24 8bit" ) );
    }
    else if( index == CODEC_CDNG
          || index == CODEC_CDNG_LOSSLESS
          || index == CODEC_CDNG_FAST )
    {
        ui->labelDebayer->setEnabled( false );
        ui->comboBoxDebayer->setEnabled( false );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "Default Naming Scheme" ) );
        ui->comboBoxOption->addItem( QString( "DaVinci Resolve Naming Scheme" ) );
        enableResize = false;
    }
    else if( index == CODEC_H264
          || index == CODEC_H265_8
          || index == CODEC_H265_10
          || index == CODEC_H265_12 )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "ffmpeg Movie (*.mov) High Quality" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg MPEG-4 (*.mp4) High Quality" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg Matroska (*.mkv) High Quality" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg Movie (*.mov) Medium Quality" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg MPEG-4 (*.mp4) Medium Quality" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg Matroska (*.mkv) Medium Quality" ) );
#ifdef Q_OS_MACX
        if( index == CODEC_H264 )
        {
            ui->comboBoxOption->addItem( QString( "Apple AVFoundation" ) );
        }
#endif
#if MAC_OS_X_VERSION_MIN_REQUIRED >= 101300
        if( index == CODEC_H265_8 )
        {
            ui->comboBoxOption->addItem( QString( "Apple AVFoundation" ) );
        }
#endif
    }
    else if( index == CODEC_TIFF )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "Sequence" ) );
        ui->comboBoxOption->addItem( QString( "Averaged Frame (max. 128 frames)" ) );
    }
    else if( index == CODEC_PNG )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "16 bit" ) );
        ui->comboBoxOption->addItem( QString( "8 bit" ) );
    }
    else if( index == CODEC_JPG2K )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "Sequence (*.jp2)" ) );
        ui->comboBoxOption->addItem( QString( "Movie (*.mov)" ) );
    }
    else if( index == CODEC_FFVHUFF )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "10bit YUV 4:4:4" ) );
        ui->comboBoxOption->addItem( QString( "12bit YUV 4:4:4" ) );
        ui->comboBoxOption->addItem( QString( "16bit YUV 4:4:4" ) );
        ui->comboBoxOption->setCurrentIndex( 2 );
    }
    else if( index == CODEC_MLV )
    {
        ui->labelDebayer->setEnabled( false );
        ui->comboBoxDebayer->setEnabled( false );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "Fast Pass" ) );
        ui->comboBoxOption->addItem( QString( "Compress Lossless" ) );
        ui->comboBoxOption->addItem( QString( "Decompress" ) );
        ui->comboBoxOption->addItem( QString( "Averaged Frame" ) );
        ui->comboBoxOption->addItem( QString( "Extract Internal Darkframe" ) );
        ui->comboBoxOption->addItem( QString( "Compress Jpeg2000 Small" ) );
        ui->comboBoxOption->addItem( QString( "Compress Jpeg2000 Medium" ) );
        ui->comboBoxOption->addItem( QString( "Compress Jpeg2000 High Quality" ) );
        ui->comboBoxOption->addItem( QString( "Compress Jpeg2000 Very High Quality" ) );
        ui->comboBoxOption->addItem( QString( "Compress Jpeg2000 Visually Lossless" ) );
        enableResize = false;
    }
    else if( index == CODEC_DNXHD )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "1080p 10bit" ) );
        ui->comboBoxOption->addItem( QString( "1080p 8bit" ) );
        ui->comboBoxOption->addItem( QString( "720p 10bit" ) );
        ui->comboBoxOption->addItem( QString( "720p 8bit" ) );
        enableResize = false;
        QPixmap pic = QPixmap( ":/RetinaIMG/RetinaIMG/Status-dialog-warning-icon.png" ).scaled( 24 * devicePixelRatio(), 24 * devicePixelRatio() );
        pic.setDevicePixelRatio( devicePixelRatio() );
        ui->label_Info->setPixmap( pic );
        ui->label_Info->setToolTip( tr( "Note: DNxHD can only be exported @ 23.976, 25, 29.97, 50, 59.94 fps.\r\nPlease manually force to one of these, if your clips have diffent framerates!" ) );
    }
    else if( index == CODEC_DNXHR )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "444 10bit" ) );
        ui->comboBoxOption->addItem( QString( "HQX 10bit" ) );
        ui->comboBoxOption->addItem( QString( "HQ 8bit" ) );
        ui->comboBoxOption->addItem( QString( "SQ 8bit" ) );
        ui->comboBoxOption->addItem( QString( "LB 8bit" ) );
    }
    else if( index == CODEC_CINEFORM_10 || index == CODEC_CINEFORM_12 )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "Film3+" ) );
        ui->comboBoxOption->addItem( QString( "Film3" ) );
        ui->comboBoxOption->addItem( QString( "Film2+" ) );
        ui->comboBoxOption->addItem( QString( "Film2" ) );
        ui->comboBoxOption->addItem( QString( "Film1.5" ) );
        ui->comboBoxOption->addItem( QString( "Film1+" ) );
        ui->comboBoxOption->addItem( QString( "Film1" ) );
        ui->comboBoxOption->addItem( QString( "High+" ) );
        ui->comboBoxOption->addItem( QString( "High" ) );
        ui->comboBoxOption->addItem( QString( "Medium+" ) );
        ui->comboBoxOption->addItem( QString( "Medium" ) );
        ui->comboBoxOption->addItem( QString( "Low+" ) );
        ui->comboBoxOption->addItem( QString( "Low" ) );
    }
    else if( index == CODEC_VP9 )
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( true );
        ui->comboBoxOption->addItem( QString( "ffmpeg VP9 (*.webm) Lossless" ) );
        ui->comboBoxOption->addItem( QString( "ffmpeg VP9 (*.webm) High Quality" ) );
    }
    else if( index == CODEC_AUDIO_ONLY )
    {
        ui->labelDebayer->setEnabled( false );
        ui->comboBoxDebayer->setEnabled( false );
        ui->comboBoxOption->setEnabled( false );
        ui->checkBoxExportAudio->setEnabled( false );
        ui->checkBoxExportAudio->setChecked( true );
        enableResize = false;
    }
    else
    {
        ui->labelDebayer->setEnabled( true );
        ui->comboBoxDebayer->setEnabled( true );
        ui->comboBoxOption->setEnabled( false );
    }

    //If CDNG / MLV, disable resize feature
    if( !enableResize )
    {
        ui->checkBoxResize->setChecked( false );
        ui->comboBoxSmoothing->setCurrentIndex( 0 );
        on_comboBoxSmoothing_currentIndexChanged( 0 );
        ui->checkBoxHdrBlending->setChecked( false );
        on_checkBoxHdrBlending_toggled( false );
    }
    ui->checkBoxResize->setEnabled( enableResize );
    on_comboBoxSmoothing_currentIndexChanged( ui->comboBoxSmoothing->currentIndex() );
    on_checkBoxHdrBlending_toggled( ui->checkBoxHdrBlending->isChecked() );
    ui->comboBoxSmoothing->setEnabled( enableResize );
    ui->label_Smoothing->setEnabled( enableResize );
    ui->checkBoxHdrBlending->setEnabled( enableResize );

    //En-/disable fps override
    if( ( index == CODEC_MLV ) || ( index == CODEC_TIFF ) || ( index == CODEC_PNG ) || ( index == CODEC_JPG2K ) || ( index == CODEC_AUDIO_ONLY ) )
    {
        ui->checkBoxFpsOverride->setEnabled( false );
        ui->checkBoxFpsOverride->setChecked( false );
    }
    else
    {
        ui->checkBoxFpsOverride->setEnabled( true );
    }
}

//Change settings if FPS Override is clicked
void ExportSettingsDialog::on_checkBoxFpsOverride_toggled(bool checked)
{
    //Do nothing for WAV export
    if( ui->comboBoxCodec->currentIndex() == CODEC_AUDIO_ONLY ) return;

    //if override is checked, export audio is not possible, so disable and grey out
    if( checked )
    {
        ui->checkBoxExportAudio->setChecked( false );
    }
    ui->checkBoxExportAudio->setEnabled( !checked );
}

//Enable / Disable elements when resize is checked
void ExportSettingsDialog::on_checkBoxResize_toggled(bool checked)
{
    ui->toolButtonLockHeight->setEnabled( checked );
    ui->spinBoxWidth->setEnabled( checked );

    if( checked && !ui->toolButtonLockHeight->isChecked() ) ui->spinBoxHeight->setEnabled( true );
    else ui->spinBoxHeight->setEnabled( false );
}

//Disable some options for AVFoundation
void ExportSettingsDialog::on_comboBoxOption_currentTextChanged(const QString &arg1)
{
    if( arg1 == QString( "Apple AVFoundation" ) )
    {
        ui->comboBoxSmoothing->setCurrentIndex( 0 );
        ui->comboBoxSmoothing->setEnabled( false );
        ui->label_Smoothing->setEnabled( false );
        ui->checkBoxHdrBlending->setChecked( false );
        ui->checkBoxHdrBlending->setEnabled( false );
    }
    else
    {
        if( ( ui->comboBoxCodec->currentIndex() != CODEC_MLV )
         && ( ui->comboBoxCodec->currentIndex() != CODEC_CDNG )
         && ( ui->comboBoxCodec->currentIndex() != CODEC_CDNG_LOSSLESS )
         && ( ui->comboBoxCodec->currentIndex() != CODEC_CDNG_FAST )
         && ( ui->comboBoxCodec->currentIndex() != CODEC_DNXHD ) )
        {
            ui->checkBoxExportAudio->setEnabled( true );
            ui->checkBoxResize->setEnabled( true );
            ui->comboBoxSmoothing->setEnabled( true );
            ui->label_Smoothing->setEnabled( true );
            ui->checkBoxHdrBlending->setEnabled( true );
            on_comboBoxSmoothing_currentIndexChanged( ui->comboBoxSmoothing->currentIndex() );
            on_checkBoxHdrBlending_toggled( ui->checkBoxHdrBlending->isChecked() );
            on_checkBoxFpsOverride_toggled( ui->checkBoxFpsOverride->isChecked() );
        }

        //En-/disable fps override
        if( ( ( ui->comboBoxCodec->currentIndex() == CODEC_JPG2K )
             && ( arg1 != QString( "Movie (*.mov)" ) ) )
         || ( ui->comboBoxCodec->currentIndex() == CODEC_TIFF )
         || ( ui->comboBoxCodec->currentIndex() == CODEC_PNG ) )
        {
            ui->checkBoxFpsOverride->setEnabled( false );
            ui->checkBoxFpsOverride->setChecked( false );
        }
        else
        {
            ui->checkBoxFpsOverride->setEnabled( true );
        }
    }
}

//Toggle height lock
void ExportSettingsDialog::on_toolButtonLockHeight_toggled(bool checked)
{
    if( checked ) ui->toolButtonLockHeight->setIcon( QIcon( ":/RetinaIMG/RetinaIMG/Actions-document-encrypt-icon.png" ) );
    else ui->toolButtonLockHeight->setIcon( QIcon( ":/RetinaIMG/RetinaIMG/Actions-document-decrypt-icon.png" ) );

    if( !checked && ui->checkBoxResize->isChecked() ) ui->spinBoxHeight->setEnabled( true );
    else ui->spinBoxHeight->setEnabled( false );

}

//Post export script chosen
void ExportSettingsDialog::on_comboBoxPostExportScript_currentTextChanged(const QString &arg1)
{
    m_pScripting->setPostExportScript( arg1 );
}

//HDR toggled
void ExportSettingsDialog::on_checkBoxHdrBlending_toggled(bool checked)
{
    if( checked )
    {
        ui->comboBoxSmoothing->setCurrentIndex( 0 );
    }
    ui->comboBoxSmoothing->setEnabled( !checked );
    ui->label_Smoothing->setEnabled( !checked );
}

//Smooth aliasing changed
void ExportSettingsDialog::on_comboBoxSmoothing_currentIndexChanged(int index)
{
    if( index == 0 )
    {
        ui->checkBoxHdrBlending->setEnabled( true );
    }
    else
    {
        ui->checkBoxHdrBlending->setEnabled( false );
        ui->checkBoxHdrBlending->setChecked( false );
    }
}

void ExportSettingsDialog::on_comboBoxSmoothing_activated( int index )
{
    if( index != 0 && !m_applyingPreset )
        QMessageBox::warning( this, "Mlvapp fork testing 404", tr( "This option is very slow and runs when export progressbar is at 100%!\nIt won't bring good results in shots with much movement and much detail." ) );
}

//Add a new export preset
void ExportSettingsDialog::on_toolButtonAddPreset_clicked()
{
    QList<ExportPreset> presetList = readExportPresets();
    QString name = tr( "New Preset" );
    int suffix = 2;
    auto nameExists = [&presetList]( const QString &candidate ) {
        for( const ExportPreset &preset : presetList )
            if( preset.name.compare( candidate, Qt::CaseInsensitive ) == 0 ) return true;
        return false;
    };
    while( nameExists( name ) ) name = tr( "New Preset %1" ).arg( suffix++ );

    presetList.append( currentExportPreset( ui, name ) );
    writeExportPresets( presetList );
    const int selectedRow = presetList.size() - 1;
    populatePresetList( selectedRow );
    if( QListWidgetItem *item = ui->listWidget->currentItem() )
    {
        ui->listWidget->editItem( item );
    }
}

//Delete selected export preset
void ExportSettingsDialog::on_toolButtonDeletePreset_clicked()
{
    const int currentItem = ui->listWidget->currentRow();
    QList<ExportPreset> presetList = readExportPresets();
    if( currentItem < 0 || currentItem >= presetList.count() ) return;

    presetList.removeAt( currentItem );
    writeExportPresets( presetList );
    populatePresetList( qMin( currentItem, presetList.count() - 1 ) );
}

//Rename export preset
void ExportSettingsDialog::on_listWidget_itemChanged( QListWidgetItem *item )
{
    if( !item ) return;
    const int currentItem = ui->listWidget->row( item );
    QList<ExportPreset> presetList = readExportPresets();
    if( currentItem < 0 || currentItem >= presetList.count() ) return;

    const QString name = item->text().trimmed().isEmpty() ? presetList.at( currentItem ).name : item->text().trimmed();
    if( item->text() != name )
    {
        const QSignalBlocker blocker( ui->listWidget );
        item->setText( name );
    }
    presetList[currentItem].name = name;
    writeExportPresets( presetList );
}

//Apply the selected export preset
void ExportSettingsDialog::applyPreset( int row )
{
    const QList<ExportPreset> presetList = readExportPresets();
    if( row < 0 || row >= presetList.count() ) return;

    const ExportPreset &preset = presetList.at( row );
    m_applyingPreset = true;
    {
        const QSignalBlocker codecBlock( ui->comboBoxCodec );
        const QSignalBlocker optionBlock( ui->comboBoxOption );
        const QSignalBlocker debayerBlock( ui->comboBoxDebayer );
        const QSignalBlocker resizeBlock( ui->checkBoxResize );
        const QSignalBlocker widthBlock( ui->spinBoxWidth );
        const QSignalBlocker heightBlock( ui->spinBoxHeight );
        const QSignalBlocker fpsBlock( ui->checkBoxFpsOverride );
        const QSignalBlocker fpsValueBlock( ui->doubleSpinBoxFps );
        const QSignalBlocker audioBlock( ui->checkBoxExportAudio );
        const QSignalBlocker lockBlock( ui->toolButtonLockHeight );
        const QSignalBlocker smoothingBlock( ui->comboBoxSmoothing );
        const QSignalBlocker hdrBlock( ui->checkBoxHdrBlending );

        ui->comboBoxCodec->setCurrentIndex( qBound( 0, int( preset.currentCodecProfile ), ui->comboBoxCodec->count() - 1 ) );
        on_comboBoxCodec_currentIndexChanged( ui->comboBoxCodec->currentIndex() );
        if( ui->comboBoxOption->count() > 0 )
            ui->comboBoxOption->setCurrentIndex( qBound( 0, int( preset.currentCodecOption ), ui->comboBoxOption->count() - 1 ) );
        on_comboBoxOption_currentTextChanged( ui->comboBoxOption->currentText() );
        ui->comboBoxDebayer->setCurrentIndex( qBound( 0, int( preset.debayerMode ), ui->comboBoxDebayer->count() - 1 ) );
        ui->checkBoxResize->setChecked( preset.resize );
        ui->spinBoxWidth->setValue( preset.resizeWidth );
        ui->spinBoxHeight->setValue( preset.resizeHeight );
        ui->toolButtonLockHeight->setChecked( preset.heightLocked );
        on_toolButtonLockHeight_toggled( preset.heightLocked );
        on_checkBoxResize_toggled( preset.resize );
        ui->checkBoxFpsOverride->setChecked( preset.fpsOverride );
        ui->doubleSpinBoxFps->setValue( preset.fps );
        on_checkBoxFpsOverride_toggled( preset.fpsOverride );
        ui->checkBoxExportAudio->setChecked( preset.exportAudio );
        ui->comboBoxSmoothing->setCurrentIndex( qBound( 0, int( preset.smooth ), ui->comboBoxSmoothing->count() - 1 ) );
        on_comboBoxSmoothing_currentIndexChanged( ui->comboBoxSmoothing->currentIndex() );
        ui->checkBoxHdrBlending->setChecked( preset.hdrBlending );
        on_checkBoxHdrBlending_toggled( preset.hdrBlending );
    }
    m_applyingPreset = false;
    m_lastAppliedPresetRow = row;
}

void ExportSettingsDialog::populatePresetList( int selectedRow )
{
    const QList<ExportPreset> presetList = readExportPresets();
    int rowToApply = -1;
    m_lastAppliedPresetRow = -1;
    {
        const QSignalBlocker blocker( ui->listWidget );
        ui->listWidget->clear();
        for( const ExportPreset &preset : presetList )
        {
            QListWidgetItem *item = new QListWidgetItem( preset.name );
            item->setFlags( item->flags() | Qt::ItemIsEditable );
            ui->listWidget->addItem( item );
        }
        if( !presetList.isEmpty() )
        {
            const int rowToSelect = qBound( 0, selectedRow < 0 ? 0 : selectedRow, presetList.count() - 1 );
            ui->listWidget->setCurrentRow( rowToSelect );
            if( selectedRow >= 0 ) rowToApply = rowToSelect;
        }
        updatePresetButtons();
    }
    if( rowToApply >= 0 ) applyPreset( rowToApply );
}

void ExportSettingsDialog::updatePresetButtons()
{
    ui->toolButtonDeletePreset->setEnabled( ui->listWidget->currentRow() >= 0 );
}

void ExportSettingsDialog::on_listWidget_itemClicked( QListWidgetItem *item )
{
    if( !item ) return;
    const int row = ui->listWidget->row( item );
    if( row != m_lastAppliedPresetRow ) applyPreset( row );
}

void ExportSettingsDialog::on_listWidget_currentItemChanged( QListWidgetItem *current, QListWidgetItem *previous )
{
    Q_UNUSED( previous );
    updatePresetButtons();
    if( current ) applyPreset( ui->listWidget->row( current ) );
}
