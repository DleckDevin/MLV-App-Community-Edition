/*
###############################################################################
#                                                                             #
# The MIT License                                                             #
#                                                                             #
# Copyright (C) 2017 by Juergen Skrotzky (JorgenVikingGod@gmail.com)          #
#               >> https://github.com/Jorgen-VikingGod                        #
#                                                                             #
# Sources: https://github.com/Jorgen-VikingGod/Qt-Frameless-Window-DarkStyle  #
#                                                                             #
###############################################################################
*/

#ifndef _DarkStyleModern
#define _DarkStyleModern

/* INCLUDE FILES **************************************************************/
#include <QtCore>
#include <QtGui>
#include <QStyleFactory>

/* CLASS DECLARATION **********************************************************/
/** CMainWindow class is a simple singleton to adjust style/palette/stylesheets
*******************************************************************************/
class DarkStyleModern
{
  // PUBLIC MEMBERS *************************************************************
  // PROTECTED MEMBERS **********************************************************
  // PRIVATE MEMBERS ************************************************************
  // CONSTRUCTOR/DESTRUCTOR *****************************************************
  // PUBLIC METHODS *************************************************************
public:
  static void assign()
  {
    // set style
    qApp->setStyle(QStyleFactory::create("Fusion"));
    // increase font size for better reading
    //QFont defaultFont = QApplication::font();
    //defaultFont.setPointSize(defaultFont.pointSize()+2);
    //qApp->setFont(defaultFont);
    // modify palette to dark
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window,QColor(42,42,42));
    darkPalette.setColor(QPalette::WindowText,Qt::white);
    darkPalette.setColor(QPalette::Disabled,QPalette::WindowText,QColor(127,127,127));
    darkPalette.setColor(QPalette::Base,QColor(42,42,42));
    darkPalette.setColor(QPalette::AlternateBase,QColor(66,66,66));
    darkPalette.setColor(QPalette::ToolTipBase,Qt::white);
    darkPalette.setColor(QPalette::ToolTipText,Qt::white);
    darkPalette.setColor(QPalette::Text,Qt::white);
    darkPalette.setColor(QPalette::Disabled,QPalette::Text,QColor(127,127,127));
    darkPalette.setColor(QPalette::Dark,QColor(35,35,35));
    darkPalette.setColor(QPalette::Shadow,QColor(20,20,20));
    darkPalette.setColor(QPalette::Button,QColor(53,53,53));
    darkPalette.setColor(QPalette::ButtonText,Qt::white);
    darkPalette.setColor(QPalette::Disabled,QPalette::ButtonText,QColor(127,127,127));
    darkPalette.setColor(QPalette::BrightText,Qt::red);
    darkPalette.setColor(QPalette::Link,QColor(42,130,218));
    darkPalette.setColor(QPalette::Highlight,QColor(42,130,218));
    darkPalette.setColor(QPalette::Disabled,QPalette::Highlight,QColor(80,80,80));
    darkPalette.setColor(QPalette::HighlightedText,Qt::white);
    darkPalette.setColor(QPalette::Disabled,QPalette::HighlightedText,QColor(127,127,127));

    darkPalette.setColor(QPalette::Window, QColor("#15181d"));
    darkPalette.setColor(QPalette::WindowText, QColor("#e8ecf2"));
    darkPalette.setColor(QPalette::Base, QColor("#111419"));
    darkPalette.setColor(QPalette::AlternateBase, QColor("#1b2028"));
    darkPalette.setColor(QPalette::Text, QColor("#e8ecf2"));
    darkPalette.setColor(QPalette::Button, QColor("#252b35"));
    darkPalette.setColor(QPalette::ButtonText, QColor("#e8ecf2"));
    darkPalette.setColor(QPalette::Highlight, QColor("#4f7cff"));
    darkPalette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    darkPalette.setColor(QPalette::Mid, QColor("#657080"));
    darkPalette.setColor(QPalette::Dark, QColor("#0d1014"));
    darkPalette.setColor(QPalette::Shadow, QColor("#090b0e"));

    QFont applicationFont = QApplication::font();
    if( applicationFont.pointSizeF() < 9.0 ) applicationFont.setPointSizeF( 9.0 );
    qApp->setFont( applicationFont );
    qApp->setPalette(darkPalette);
    // loadstylesheet
#ifdef WIN32
    QFile qfDarkstyle(QString(":/darkstyle/darkstyleModern.qss"));
#else
    QFile qfDarkstyle(QString(":/darkstyle/darkstyleModernOSX.qss"));
#endif
    if (qfDarkstyle.open(QIODevice::ReadOnly | QIODevice::Text))
    {
      // set stylesheet
      QString qsStylesheet = QString(qfDarkstyle.readAll());
      qApp->setStyleSheet(qsStylesheet);
      qfDarkstyle.close();
    }
  }

  // PROTECTED METHODS **********************************************************
  // PRIVATE METHODS ************************************************************
};

#endif  // _DarkStyleModern

//*****************************************************************************
// END OF FILE
//*****************************************************************************
