#include "Design.h"
#include "canvas.h"

#include <QFontDatabase>
#include <QSettings>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QDialog>
#include <QFormLayout>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QAbstractItemView>
#include <QTabWidget>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QLineEdit>
#include <QFontDialog>
#include <QColorDialog>
#include <QApplication>
#include <QScrollArea>
#include <QPainter>
#include <QPainterPath>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QMessageBox>
#include <QFileDialog>
#include <QCoreApplication>
#include <QMetaObject>
#include <QPointer>
#include <QRegularExpression>
#include <QScrollBar>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextStream>
#include <QThread>
#include "NuFileDialog.h"
#include <iostream>
#include <mutex>
#include <cmath>

#include <TCanvas.h>
#include <TPad.h>
#include <TColor.h>
#include <TStyle.h>
#include <TFrame.h>
#include <TList.h>
#include <TIterator.h>

//==============================================================================
// Design Typography & Color Engine Implementation
//==============================================================================
namespace Design {

static QFont s_buttonPromptFont;
static QFont s_dialogFont;
static QFont s_graphFont;
static int s_rootFontFamilyIndex = 13; // 13 = Times (Classic Xtrackn baseline)
static bool s_typographyInitialized = false;

// Authentic Classic Xtrackn baseline (glwlib.c, trackn.F, and legacy screenshot)
static QColor s_buttonBgColor("#7790ad"); // GLW_LABELCOLOR_1
static QColor s_buttonTextColor("#00ffff"); // CYAN
static QColor s_uiBgColor("#708090");     // GLW_FRAMECOLOR
static QColor s_promptBgColor("#7790ad"); // GLW_LABELCOLOR_1
static QColor s_promptTextColor("#000000"); // BLACK

static QColor s_dialogBgColor("#708090"); // GLW_FRAMECOLOR
static QColor s_dialogTextColor("#000000"); // BLACK
static QColor s_dialogAccentColor("#2f4f4f"); // GLW_FRAMECOLOR_DARK

static QColor s_graphBgColor("#000000"); // GLW_DRAWBG = BLACK
static std::vector<QColor> s_spectrumColors = {
    QColor("#ffffff"), // 1: WHITE   (glwlib.c:2577)
    QColor("#ff0000"), // 2: RED     (glwlib.c:2578)
    QColor("#00ff00"), // 3: GREEN   (glwlib.c:2579)
    QColor("#ffff00"), // 4: YELLOW  (glwlib.c:2580)
    QColor("#0000ff"), // 5: BLUE    (glwlib.c:2581)
    QColor("#00ffff"), // 6: CYAN    (glwlib.c:2582)
    QColor("#ff00ff"), // 7: MAGENTA (glwlib.c:2583)
    QColor("#ff9900"), // 8: ORANGE
    QColor("#800080")  // 9: PURPLE
};

static QColor s_peakMarkerColor("#ffff00");     // YELLOW (trackn.F:2166, glwlib.c:2137)
static QColor s_zoomMarkerColor("#00ffff");     // CYAN   (ROI marker standard)
static QColor s_bgMarkerColor("#0000ff");       // BLUE   (trackn.F:628 CALL SHOWMARKERS(XMBGD,NMBGD,2,4))
static QColor s_integralMarkerColor("#ffff00"); // YELLOW (trackn.F:644 CALL SHOWMARKERS(XMINT,NMINT,2,3))
static QColor s_rangeMarkerColor("#ff00ff");    // MAGENTA(trackn.F:640 CALL SHOWMARKERS(XMREG,NMREG,2,6))
static QColor s_gaussMarkerColor("#ffff00");    // YELLOW (trackn.F:631 CALL SHOWMARKERS(XMGAU,NMGAU,1,3))
static QColor s_gateMarkerColor("#ff0000");     // RED    (trackn.F:665 CALL SHOWMARKERS(CGATE,NGATES*2+mod(NGNEXT,2),2,1))
static QColor s_fitCurveColor("#ff0000");       // RED    (Gaussian fit curve default)
static QColor s_bkgCurveColor("#0000ff");       // BLUE   (Fitted background baseline default)

void initializeTypography() {
  if (s_typographyInitialized) return;

  // Category 1: Buttons and Prompt (Times New Roman Bold matching legacy Xtrackn)
  QFont timesFont("Times New Roman", 11);
  timesFont.setStyleHint(QFont::Times);
  s_buttonPromptFont = timesFont;
  s_buttonPromptFont.setBold(true);

  // Category 2: Dialogs
  s_dialogFont = timesFont;

  // Category 3: Graph overlay & ROOT Times
  s_graphFont = timesFont;
  s_rootFontFamilyIndex = 13; // ROOT Font 13: Times

  s_buttonBgColor = QColor("#7790ad");
  s_buttonTextColor = QColor("#00ffff");
  s_uiBgColor = QColor("#708090");
  s_promptBgColor = QColor("#7790ad");
  s_promptTextColor = QColor("#000000");

  s_dialogBgColor = QColor("#708090");
  s_dialogTextColor = QColor("#000000");
  s_dialogAccentColor = QColor("#2f4f4f");

  s_graphBgColor = QColor("#000000");
  s_spectrumColors = {
      QColor("#ffffff"),
      QColor("#ff0000"),
      QColor("#00ff00"),
      QColor("#ffff00"),
      QColor("#0000ff"),
      QColor("#00ffff"),
      QColor("#ff00ff"),
      QColor("#ff9900"),
      QColor("#800080")
  };
  s_peakMarkerColor = QColor("#ffff00");
  s_zoomMarkerColor = QColor("#00ffff");
  s_bgMarkerColor = QColor("#0000ff");
  s_integralMarkerColor = QColor("#ffff00");
  s_rangeMarkerColor = QColor("#ff00ff");
  s_gaussMarkerColor = QColor("#ffff00");
  s_gateMarkerColor = QColor("#ff0000");
  s_fitCurveColor = QColor("#ff0000");
  s_bkgCurveColor = QColor("#0000ff");

  loadSettings();
  s_typographyInitialized = true;
}

void resetToDefaults() {
  // Authentic Classic Xtrackn baseline (glwlib.c, trackn.F & screenshot)
  QFont timesFont("Times New Roman", 11);
  timesFont.setStyleHint(QFont::Times);
  s_buttonPromptFont = timesFont;
  s_buttonPromptFont.setBold(true);
  s_dialogFont = timesFont;
  s_graphFont = timesFont;
  s_rootFontFamilyIndex = 13; // ROOT Font 13: Times

  s_buttonBgColor = QColor("#7790ad");
  s_buttonTextColor = QColor("#00ffff");
  s_uiBgColor = QColor("#708090");
  s_promptBgColor = QColor("#7790ad");
  s_promptTextColor = QColor("#000000");

  s_dialogBgColor = QColor("#708090");
  s_dialogTextColor = QColor("#000000");
  s_dialogAccentColor = QColor("#2f4f4f");

  s_graphBgColor = QColor("#000000");
  s_spectrumColors = {
      QColor("#ffffff"),
      QColor("#ff0000"),
      QColor("#00ff00"),
      QColor("#ffff00"),
      QColor("#0000ff"),
      QColor("#00ffff"),
      QColor("#ff00ff"),
      QColor("#ff9900"),
      QColor("#800080")
  };
  s_peakMarkerColor = QColor("#ffff00");
  s_zoomMarkerColor = QColor("#00ffff");
  s_bgMarkerColor = QColor("#0000ff");
  s_integralMarkerColor = QColor("#ffff00");
  s_rangeMarkerColor = QColor("#ff00ff");
  s_gaussMarkerColor = QColor("#ffff00");
  s_gateMarkerColor = QColor("#ff0000");
  s_fitCurveColor = QColor("#ff0000");
  s_bkgCurveColor = QColor("#0000ff");

  saveSettings();
}

void saveSettings() {
  QSettings settings("NuGASP", "NuTrackN");
  settings.setValue("Design/ButtonPromptFont", s_buttonPromptFont);
  settings.setValue("Design/DialogFont", s_dialogFont);
  settings.setValue("Design/GraphFont", s_graphFont);
  settings.setValue("Design/RootFontFamilyIndex", s_rootFontFamilyIndex);

  settings.setValue("Design/ButtonBgColor", s_buttonBgColor.name());
  settings.setValue("Design/ButtonTextColor", s_buttonTextColor.name());
  settings.setValue("Design/UIBgColor", s_uiBgColor.name());
  settings.setValue("Design/PromptBgColor", s_promptBgColor.name());
  settings.setValue("Design/PromptTextColor", s_promptTextColor.name());

  settings.setValue("Design/DialogBgColor", s_dialogBgColor.name());
  settings.setValue("Design/DialogTextColor", s_dialogTextColor.name());
  settings.setValue("Design/DialogAccentColor", s_dialogAccentColor.name());

  settings.setValue("Design/GraphBgColor", s_graphBgColor.name());

  for (std::size_t i = 0; i < s_spectrumColors.size(); ++i) {
    settings.setValue(QString("Design/SpectrumColor_%1").arg(i), s_spectrumColors[i].name());
  }
  if (!s_spectrumColors.empty()) {
    settings.setValue("Design/SpectrumColor", s_spectrumColors[0].name());
  }

  settings.setValue("Design/PeakMarkerColor", s_peakMarkerColor.name());
  settings.setValue("Design/ZoomMarkerColor", s_zoomMarkerColor.name());
  settings.setValue("Design/BgMarkerColor", s_bgMarkerColor.name());
  settings.setValue("Design/IntegralMarkerColor", s_integralMarkerColor.name());
  settings.setValue("Design/RangeMarkerColor", s_rangeMarkerColor.name());
  settings.setValue("Design/GaussMarkerColor", s_gaussMarkerColor.name());
  settings.setValue("Design/GateMarkerColor", s_gateMarkerColor.name());
  settings.setValue("Design/FitCurveColor", s_fitCurveColor.name());
  settings.setValue("Design/BackgroundCurveColor", s_bkgCurveColor.name());
  settings.sync();
}

void loadSettings() {
  QSettings settings("NuGASP", "NuTrackN");
  if (settings.contains("Design/ButtonPromptFont")) {
    s_buttonPromptFont = settings.value("Design/ButtonPromptFont").value<QFont>();
  } else if (settings.contains("Typography/ButtonPromptFont")) {
    s_buttonPromptFont = settings.value("Typography/ButtonPromptFont").value<QFont>();
  }

  if (settings.contains("Design/DialogFont")) {
    s_dialogFont = settings.value("Design/DialogFont").value<QFont>();
  } else if (settings.contains("Typography/DialogFont")) {
    s_dialogFont = settings.value("Typography/DialogFont").value<QFont>();
  }

  if (settings.contains("Design/GraphFont")) {
    s_graphFont = settings.value("Design/GraphFont").value<QFont>();
  } else if (settings.contains("Typography/GraphFont")) {
    s_graphFont = settings.value("Typography/GraphFont").value<QFont>();
  }

  if (settings.contains("Design/RootFontFamilyIndex")) {
    s_rootFontFamilyIndex = settings.value("Design/RootFontFamilyIndex", 13).toInt();
  }

  if (settings.contains("Design/ButtonBgColor")) s_buttonBgColor = QColor(settings.value("Design/ButtonBgColor").toString());
  if (settings.contains("Design/ButtonTextColor")) s_buttonTextColor = QColor(settings.value("Design/ButtonTextColor").toString());
  if (settings.contains("Design/UIBgColor")) s_uiBgColor = QColor(settings.value("Design/UIBgColor").toString());
  if (settings.contains("Design/PromptBgColor")) s_promptBgColor = QColor(settings.value("Design/PromptBgColor").toString());
  if (settings.contains("Design/PromptTextColor")) s_promptTextColor = QColor(settings.value("Design/PromptTextColor").toString());

  if (settings.contains("Design/DialogBgColor")) s_dialogBgColor = QColor(settings.value("Design/DialogBgColor").toString());
  if (settings.contains("Design/DialogTextColor")) s_dialogTextColor = QColor(settings.value("Design/DialogTextColor").toString());
  if (settings.contains("Design/DialogAccentColor")) s_dialogAccentColor = QColor(settings.value("Design/DialogAccentColor").toString());

  if (settings.contains("Design/GraphBgColor")) s_graphBgColor = QColor(settings.value("Design/GraphBgColor").toString());

  if (s_spectrumColors.size() < 9) s_spectrumColors.resize(9, QColor("#ffffff"));
  for (std::size_t i = 0; i < 9; ++i) {
    const QString key = QString("Design/SpectrumColor_%1").arg(i);
    if (settings.contains(key)) {
      s_spectrumColors[i] = QColor(settings.value(key).toString());
    } else if (i == 0 && settings.contains("Design/SpectrumColor")) {
      s_spectrumColors[0] = QColor(settings.value("Design/SpectrumColor").toString());
    }
  }

  if (settings.contains("Design/PeakMarkerColor")) s_peakMarkerColor = QColor(settings.value("Design/PeakMarkerColor").toString());
  if (settings.contains("Design/ZoomMarkerColor")) s_zoomMarkerColor = QColor(settings.value("Design/ZoomMarkerColor").toString());
  if (settings.contains("Design/BgMarkerColor")) s_bgMarkerColor = QColor(settings.value("Design/BgMarkerColor").toString());
  if (settings.contains("Design/IntegralMarkerColor")) s_integralMarkerColor = QColor(settings.value("Design/IntegralMarkerColor").toString());
  if (settings.contains("Design/RangeMarkerColor")) s_rangeMarkerColor = QColor(settings.value("Design/RangeMarkerColor").toString());
  if (settings.contains("Design/GaussMarkerColor")) s_gaussMarkerColor = QColor(settings.value("Design/GaussMarkerColor").toString());
  if (settings.contains("Design/GateMarkerColor")) s_gateMarkerColor = QColor(settings.value("Design/GateMarkerColor").toString());
  if (settings.contains("Design/FitCurveColor")) s_fitCurveColor = QColor(settings.value("Design/FitCurveColor").toString());
  if (settings.contains("Design/BackgroundCurveColor")) s_bkgCurveColor = QColor(settings.value("Design/BackgroundCurveColor").toString());
}

QFont getButtonFont() {
  if (!s_typographyInitialized) initializeTypography();
  QFont btnFont = s_buttonPromptFont;
  btnFont.setBold(true);
  return btnFont;
}

QFont getPromptFont() {
  if (!s_typographyInitialized) initializeTypography();
  int pt = s_buttonPromptFont.pointSize() > 0 ? s_buttonPromptFont.pointSize() : 11;
  QFont pFont("DejaVu Sans Mono", pt + 1);
  pFont.setStyleHint(QFont::Monospace);
  pFont.setFixedPitch(true);
  pFont.setBold(false);
  return pFont;
}

QFont getButtonPromptFont() {
  if (!s_typographyInitialized) initializeTypography();
  return s_buttonPromptFont;
}

void setButtonPromptFont(const QFont &font) {
  s_buttonPromptFont = font;
  saveSettings();
  if (CommandPrompt::getInstance()) {
    CommandPrompt::getInstance()->setFont(getPromptFont());
  }
}

QColor getButtonBackgroundColor() { if (!s_typographyInitialized) initializeTypography(); return s_buttonBgColor; }
void setButtonBackgroundColor(const QColor &color) { s_buttonBgColor = color; saveSettings(); }

QColor getButtonTextColor() { if (!s_typographyInitialized) initializeTypography(); return s_buttonTextColor; }
void setButtonTextColor(const QColor &color) { s_buttonTextColor = color; saveSettings(); }

QColor getUIBackgroundColor() { if (!s_typographyInitialized) initializeTypography(); return s_uiBgColor; }
void setUIBackgroundColor(const QColor &color) { s_uiBgColor = color; saveSettings(); }

QColor getPromptBackgroundColor() { if (!s_typographyInitialized) initializeTypography(); return s_promptBgColor; }
void setPromptBackgroundColor(const QColor &color) { s_promptBgColor = color; saveSettings(); }

QColor getPromptTextColor() { if (!s_typographyInitialized) initializeTypography(); return s_promptTextColor; }
void setPromptTextColor(const QColor &color) { s_promptTextColor = color; saveSettings(); }

QString getButtonStyleSheet() {
  if (!s_typographyInitialized) initializeTypography();
  const QString bg = s_buttonBgColor.name();
  const QString fg = s_buttonTextColor.name();
  const QString pressedBg = s_buttonBgColor.darker(115).name();
  const QString topBorder = s_buttonBgColor.lighter(130).name();
  const QString bottomBorder = s_buttonBgColor.darker(140).name();

  return QString(
      "QPushButton {"
      "  background-color: %1;"
      "  color: %2;"
      "  border-top: 2px solid %3;"
      "  border-left: 2px solid %3;"
      "  border-right: 2px solid %4;"
      "  border-bottom: 2px solid %4;"
      "  padding: 3px 6px;"
      "}"
      "QPushButton:pressed {"
      "  background-color: %5;"
      "  border-top: 2px solid %4;"
      "  border-left: 2px solid %4;"
      "  border-right: 2px solid %3;"
      "  border-bottom: 2px solid %3;"
      "}"
      "QPushButton:disabled {"
      "  color: #888888;"
      "  background-color: #e8e8e8;"
      "  border: 1px solid #a0a0a0;"
      "}"
  ).arg(bg, fg, topBorder, bottomBorder, pressedBg);
}

QString getPromptStyleSheet() {
  if (!s_typographyInitialized) initializeTypography();
  return QString(
      "QPlainTextEdit {"
      "  background-color: %1;"
      "  color: %2;"
      "  border: 1px solid #cccccc;"
      "  selection-background-color: %3;"
      "  selection-color: #ffffff;"
      "}"
  ).arg(s_promptBgColor.name(), s_promptTextColor.name(), s_dialogAccentColor.name());
}

QString getStatusLabelStyleSheet() {
  if (!s_typographyInitialized) initializeTypography();
  const QString bg = s_promptBgColor.name();
  const QString fg = s_promptTextColor.name();
  const QString border = s_buttonBgColor.darker(135).name();
  return QString(
      "QLabel {"
      "  background-color: %1;"
      "  color: %2;"
      "  border: 1px solid %3;"
      "  padding: 2px 6px;"
      "}"
  ).arg(bg, fg, border);
}

QFont getDialogFont() {
  if (!s_typographyInitialized) initializeTypography();
  return s_dialogFont;
}

void setDialogFont(const QFont &font) {
  s_dialogFont = font;
  saveSettings();
}

QColor getDialogBackgroundColor() { if (!s_typographyInitialized) initializeTypography(); return s_dialogBgColor; }
void setDialogBackgroundColor(const QColor &color) { s_dialogBgColor = color; saveSettings(); }

QColor getDialogTextColor() { if (!s_typographyInitialized) initializeTypography(); return s_dialogTextColor; }
void setDialogTextColor(const QColor &color) { s_dialogTextColor = color; saveSettings(); }

QColor getDialogAccentColor() { if (!s_typographyInitialized) initializeTypography(); return s_dialogAccentColor; }
void setDialogAccentColor(const QColor &color) { s_dialogAccentColor = color; saveSettings(); }

static void ensureDialogArrowIcons(const QColor &fgCol, QString &upPath, QString &downPath) {
  const QString hex = fgCol.name().mid(1);
  const QString tmp = QDir::tempPath();
  upPath = tmp + QString("/nutrackn_dlg_arrow_up_%1.png").arg(hex);
  downPath = tmp + QString("/nutrackn_dlg_arrow_down_%1.png").arg(hex);

  if (!QFile::exists(upPath)) {
    QPixmap pix(10, 6);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(fgCol);
    QPolygonF poly;
    poly << QPointF(1.0, 5.5) << QPointF(9.0, 5.5) << QPointF(5.0, 0.5);
    p.drawPolygon(poly);
    pix.save(upPath);
  }
  if (!QFile::exists(downPath)) {
    QPixmap pix(10, 6);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(fgCol);
    QPolygonF poly;
    poly << QPointF(1.0, 0.5) << QPointF(9.0, 0.5) << QPointF(5.0, 5.5);
    p.drawPolygon(poly);
    pix.save(downPath);
  }
}

QString buildDialogStyleSheet(const QFont &font, const QColor &bgCol, const QColor &fgCol, const QColor &accentCol) {
  const QString family = font.family();
  const int pt = font.pointSize() > 0 ? font.pointSize() : 11;
  const QString bg = bgCol.name();
  const QString fg = fgCol.name();
  const QString accent = accentCol.name();

  const bool isDark = bgCol.lightness() < 128;
  const QString panelBg = isDark ? bgCol.lighter(125).name() : bgCol.darker(110).name();
  const QString border = isDark ? bgCol.lighter(160).name() : bgCol.darker(135).name();
  const QString inputBg = isDark ? bgCol.lighter(118).name() : bgCol.lighter(112).name();

  QString upArrowPath, downArrowPath;
  ensureDialogArrowIcons(fgCol, upArrowPath, downArrowPath);

  return QString(
      "QDialog { background-color: %1; color: %2; font-family: \"%3\"; font-size: %4pt; }\n"
      "QGroupBox { border: 1px solid %5; border-radius: 4px; margin-top: 10px; font-weight: bold; color: %6; font-family: \"%3\"; font-size: %4pt; }\n"
      "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }\n"
      "QLabel { color: %2; font-family: \"%3\"; font-size: %4pt; }\n"
      "QLineEdit { background-color: %7; color: %2; border: 1px solid %5; border-radius: 3px; padding: 4px 6px; font-family: \"%3\"; font-size: %4pt; }\n"
      "QLineEdit:focus { border: 1px solid %6; }\n"
      "QComboBox { background-color: %7; color: %2; border: 1px solid %5; border-radius: 3px; padding: 4px 6px; font-family: \"%3\"; font-size: %4pt; min-height: 22px; }\n"
      "QComboBox:hover, QComboBox:focus { border: 1px solid %6; }\n"
      "QComboBox:editable { background-color: %7; color: %2; }\n"
      "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; width: 22px; border-left: 1px solid %5; background-color: %8; border-top-right-radius: 3px; border-bottom-right-radius: 3px; }\n"
      "QComboBox::drop-down:hover { background-color: %5; }\n"
      "QComboBox::down-arrow { image: url(%9); width: 10px; height: 6px; }\n"
      "QComboBox QAbstractItemView { background-color: %7; color: %2; selection-background-color: %6; selection-color: #ffffff; border: 1px solid %5; outline: none; padding: 2px; font-family: \"%3\"; font-size: %4pt; }\n"
      "QComboBox QAbstractItemView::item { min-height: 24px; padding: 4px 8px; color: %2; background-color: %7; }\n"
      "QComboBox QAbstractItemView::item:selected, QComboBox QAbstractItemView::item:hover { background-color: %6; color: #ffffff; }\n"
      "QSpinBox, QDoubleSpinBox { background-color: %7; color: %2; border: 1px solid %5; border-radius: 3px; padding: 3px 22px 3px 6px; font-family: \"%3\"; font-size: %4pt; min-height: 22px; }\n"
      "QSpinBox:focus, QDoubleSpinBox:focus, QSpinBox:hover, QDoubleSpinBox:hover { border: 1px solid %6; }\n"
      "QSpinBox QLineEdit, QDoubleSpinBox QLineEdit { background-color: transparent; color: %2; border: none; padding: 0; }\n"
      "QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 18px; background-color: %8; border-left: 1px solid %5; border-bottom: 1px solid %5; border-top-right-radius: 3px; }\n"
      "QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover { background-color: %5; }\n"
      "QSpinBox::up-button:pressed, QDoubleSpinBox::up-button:pressed { background-color: %6; }\n"
      "QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url(%10); width: 8px; height: 5px; }\n"
      "QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 18px; background-color: %8; border-left: 1px solid %5; border-bottom-right-radius: 3px; }\n"
      "QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover { background-color: %5; }\n"
      "QSpinBox::down-button:pressed, QDoubleSpinBox::down-button:pressed { background-color: %6; }\n"
      "QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url(%9); width: 8px; height: 5px; }\n"
      "QCheckBox, QRadioButton { color: %2; font-family: \"%3\"; font-size: %4pt; spacing: 6px; }\n"
      "QTableWidget { background-color: %8; color: %2; gridline-color: %5; border: 1px solid %5; border-radius: 4px; font-family: \"%3\"; font-size: %4pt; }\n"
      "QHeaderView::section { background-color: %8; color: %6; font-weight: bold; border: 1px solid %5; padding: 4px; font-family: \"%3\"; font-size: %4pt; }\n"
      "QPushButton { background-color: %7; color: %2; border: 1px solid %5; border-radius: 4px; padding: 5px 14px; font-weight: bold; font-family: \"%3\"; font-size: %4pt; }\n"
      "QPushButton:hover { background-color: %5; }\n"
      "QPushButton:pressed { background-color: %6; color: #ffffff; }\n"
      "QPushButton:checked { background-color: #b71c1c; color: #ffffff; border: 1px solid #ef5350; }\n"
      "QPushButton:disabled { color: #888888; background-color: %8; border: 1px solid %5; }\n"
      "QPushButton:default { background-color: %7; color: %2; border: 1px solid %6; }\n"
      "QTextBrowser, QTextEdit, QPlainTextEdit { background-color: %8; color: %2; border: 1px solid %5; border-radius: 4px; font-family: \"%3\"; font-size: %4pt; }\n"
      "QTabWidget::pane { border: 1px solid %5; background-color: %1; }\n"
      "QTabBar::tab { background-color: %8; color: %2; padding: 6px 14px; border: 1px solid %5; font-family: \"%3\"; font-size: %4pt; }\n"
      "QTabBar::tab:selected { background-color: %1; color: %6; border-bottom: 2px solid %6; }\n"
      "QScrollArea { background-color: %1; border: none; }\n"
      "QScrollArea > QWidget { background-color: %1; border: none; }\n"
      "QScrollArea > QWidget > QWidget { background-color: %1; border: none; }\n"
      "QWidget#tabCanvas { background-color: %1; }\n"
  ).arg(bg, fg, family).arg(pt).arg(border, accent, inputBg, panelBg, downArrowPath, upArrowPath);
}

QString getDialogStyleSheet() {
  if (!s_typographyInitialized) initializeTypography();
  return buildDialogStyleSheet(s_dialogFont, s_dialogBgColor, s_dialogTextColor, s_dialogAccentColor);
}

QFont getGraphFont() {
  if (!s_typographyInitialized) initializeTypography();
  return s_graphFont;
}

int getRootGraphFont(int precision) {
  if (!s_typographyInitialized) initializeTypography();
  return s_rootFontFamilyIndex * 10 + precision;
}

int getRootFontFamilyIndex() {
  if (!s_typographyInitialized) initializeTypography();
  return s_rootFontFamilyIndex;
}

void setGraphFont(const QFont &qtFont, int rootFontFamilyIndex) {
  s_graphFont = qtFont;
  s_rootFontFamilyIndex = rootFontFamilyIndex;
  saveSettings();
  applyGraphTypography();
}

QColor getGraphBackgroundColor() { if (!s_typographyInitialized) initializeTypography(); return s_graphBgColor; }
void setGraphBackgroundColor(const QColor &color) { s_graphBgColor = color; saveSettings(); }

std::vector<QColor> getSpectrumColors() {
  if (!s_typographyInitialized) initializeTypography();
  return s_spectrumColors;
}

QColor getSpectrumColor() {
  return getSpectrumColor(0);
}

QColor getSpectrumColor(int index) {
  if (!s_typographyInitialized) initializeTypography();
  if (index >= 0 && index < static_cast<int>(s_spectrumColors.size())) {
    return s_spectrumColors[index];
  }
  return s_spectrumColors.empty() ? QColor("#ffffff") : s_spectrumColors[0];
}

void setSpectrumColor(const QColor &color) {
  setSpectrumColor(0, color);
}

void setSpectrumColor(int index, const QColor &color) {
  if (!s_typographyInitialized) initializeTypography();
  if (index >= 0 && index < static_cast<int>(s_spectrumColors.size())) {
    s_spectrumColors[index] = color;
    saveSettings();
  }
}

void setSpectrumColors(const std::vector<QColor> &colors) {
  if (!s_typographyInitialized) initializeTypography();
  for (std::size_t i = 0; i < colors.size() && i < s_spectrumColors.size(); ++i) {
    s_spectrumColors[i] = colors[i];
  }
  saveSettings();
}

QColor getPeakMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_peakMarkerColor; }
void setPeakMarkerColor(const QColor &color) { s_peakMarkerColor = color; saveSettings(); }

QColor getZoomMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_zoomMarkerColor; }
void setZoomMarkerColor(const QColor &color) { s_zoomMarkerColor = color; saveSettings(); }

QColor getBackgroundMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_bgMarkerColor; }
void setBackgroundMarkerColor(const QColor &color) { s_bgMarkerColor = color; saveSettings(); }

QColor getIntegralMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_integralMarkerColor; }
void setIntegralMarkerColor(const QColor &color) { s_integralMarkerColor = color; saveSettings(); }

QColor getRangeMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_rangeMarkerColor; }
void setRangeMarkerColor(const QColor &color) { s_rangeMarkerColor = color; saveSettings(); }

QColor getGaussMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_gaussMarkerColor; }
void setGaussMarkerColor(const QColor &color) { s_gaussMarkerColor = color; saveSettings(); }

QColor getGateMarkerColor() { if (!s_typographyInitialized) initializeTypography(); return s_gateMarkerColor; }
void setGateMarkerColor(const QColor &color) { s_gateMarkerColor = color; saveSettings(); }

QColor getFitCurveColor() { if (!s_typographyInitialized) initializeTypography(); return s_fitCurveColor; }
void setFitCurveColor(const QColor &color) { s_fitCurveColor = color; saveSettings(); }

QColor getBackgroundCurveColor() { if (!s_typographyInitialized) initializeTypography(); return s_bkgCurveColor; }
void setBackgroundCurveColor(const QColor &color) { s_bkgCurveColor = color; saveSettings(); }

void applyGraphTypography() {
  if (gStyle) {
    int rf = getRootGraphFont(2);
    gStyle->SetTextFont(rf);
    gStyle->SetLabelFont(rf, "x");
    gStyle->SetLabelFont(rf, "y");
    gStyle->SetLabelFont(rf, "z");
    gStyle->SetTitleFont(rf, "x");
    gStyle->SetTitleFont(rf, "y");
    gStyle->SetTitleFont(rf, "z");
    gStyle->SetStatFont(rf);
  }
}

void applyUITheme(QMainCanvas *mainCanvas) {
  // 1. Buttons, Status Readouts & Console Prompt
  if (mainCanvas) {
    const QString btnStyle = getButtonStyleSheet();
    const QFont btnFont = getButtonFont();
    const QList<QPushButton*> buttons = mainCanvas->findChildren<QPushButton*>();
    for (QPushButton *btn : buttons) {
      if (!btn) continue;

      // Do NOT style buttons inside dialogs: dialog buttons must respond to Dialog options
      if (btn->window() != mainCanvas) continue;
      bool insideDialog = false;
      for (QWidget *w = btn->parentWidget(); w && w != mainCanvas; w = w->parentWidget()) {
        if (qobject_cast<QDialog*>(w)) {
          insideDialog = true;
          break;
        }
      }
      if (insideDialog) continue;

      btn->setFont(btnFont);
      btn->setStyleSheet(btnStyle);
    }

    // Update status readout fields (Xmin, Xmax, Ymin, Ymax, Ch, En, Cts, etc.)
    const QString labelStyle = getStatusLabelStyleSheet();
    const QList<QLabel*> labels = mainCanvas->findChildren<QLabel*>();
    for (QLabel *lbl : labels) {
      if (!lbl) continue;
      if (lbl->window() != mainCanvas) continue;
      bool insideDialog = false;
      for (QWidget *w = lbl->parentWidget(); w && w != mainCanvas; w = w->parentWidget()) {
        if (qobject_cast<QDialog*>(w)) {
          insideDialog = true;
          break;
        }
      }
      if (insideDialog) continue;

      lbl->setFont(btnFont);
      lbl->setStyleSheet(labelStyle);
    }

    // Set matching background color on toolbar container and mainCanvas
    QWidget *topContainer = mainCanvas->findChild<QWidget*>("topContainer");
    if (topContainer) {
      topContainer->setAttribute(Qt::WA_StyledBackground, true);
      topContainer->setStyleSheet(QString("QWidget#topContainer { background-color: %1; }").arg(s_uiBgColor.name()));
    }
    mainCanvas->setStyleSheet(QString("QMainCanvas { background-color: %1; }").arg(s_uiBgColor.name()));
  }

  if (CommandPrompt::getInstance()) {
    CommandPrompt::getInstance()->setFont(getPromptFont());
    CommandPrompt::getInstance()->setStyleSheet(getPromptStyleSheet());
  }

  // 2. Global application font, palette and stylesheets for dialogs and popups
  if (qApp) {
    const QFont dlgFont = getDialogFont();
    const QString dlgSheet = getDialogStyleSheet();
    qApp->setFont(dlgFont);
    qApp->setStyleSheet(dlgSheet);

    const bool isDark = s_dialogBgColor.lightness() < 128;
    const QString panelBg = isDark ? s_dialogBgColor.lighter(125).name() : s_dialogBgColor.darker(110).name();
    const QString inputBg = isDark ? s_dialogBgColor.lighter(118).name() : s_dialogBgColor.lighter(112).name();

    QPalette pal = qApp->palette();
    pal.setColor(QPalette::Window, s_dialogBgColor);
    pal.setColor(QPalette::WindowText, s_dialogTextColor);
    pal.setColor(QPalette::Base, QColor(inputBg));
    pal.setColor(QPalette::Text, s_dialogTextColor);
    pal.setColor(QPalette::Button, QColor(panelBg));
    pal.setColor(QPalette::ButtonText, s_dialogTextColor);
    pal.setColor(QPalette::Highlight, s_dialogAccentColor);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    qApp->setPalette(pal);

    for (QWidget *widget : QApplication::topLevelWidgets()) {
      if (QDialog *dlg = qobject_cast<QDialog*>(widget)) {
        dlg->setFont(dlgFont);
        dlg->setStyleSheet(dlgSheet);
        dlg->setPalette(pal);
        dlg->update();
      }
    }
  }

  // 3. Graph canvas & spectrum colors
  applyGraphTypography();

  if (mainCanvas) {
    const Color_t rootBg = TColor::GetColor(s_graphBgColor.name().toUtf8().constData());
    const Color_t axisCol = (s_graphBgColor.lightness() > 130) ? kBlack : kWhite;

    gStyle->SetCanvasColor(rootBg);
    gStyle->SetPadColor(rootBg);
    gStyle->SetFrameFillColor(rootBg);
    gStyle->SetFrameLineColor(axisCol);
    gStyle->SetAxisColor(axisCol, "X");
    gStyle->SetAxisColor(axisCol, "Y");
    gStyle->SetAxisColor(axisCol, "Z");
    gStyle->SetLabelColor(axisCol, "X");
    gStyle->SetLabelColor(axisCol, "Y");
    gStyle->SetLabelColor(axisCol, "Z");

    if (mainCanvas->getRootCanvas()) {
      TCanvas *tc = mainCanvas->getRootCanvas()->getCanvas();
      if (tc) {
        tc->SetFillColor(rootBg);
        if (tc->GetFrame()) {
          tc->GetFrame()->SetFillColor(rootBg);
          tc->GetFrame()->SetLineColor(axisCol);
        }
        if (tc->GetListOfPrimitives()) {
          TIter next(tc->GetListOfPrimitives());
          TObject *obj = nullptr;
          while ((obj = next())) {
            if (obj && obj->InheritsFrom(TPad::Class())) {
              TPad *pad = static_cast<TPad*>(obj);
              pad->SetFillColor(rootBg);
              pad->SetFrameFillColor(rootBg);
              if (pad->GetFrame()) {
                pad->GetFrame()->SetFillColor(rootBg);
                pad->GetFrame()->SetLineColor(axisCol);
              }
            }
          }
        }
        tc->Modified();
        tc->Update();
      }
      mainCanvas->getRootCanvas()->update();
    }

    // Synchronize all 9 spectrum colors with mainCanvas->colors_hist
    if (mainCanvas->colors_hist.size() < s_spectrumColors.size()) {
      mainCanvas->colors_hist.resize(s_spectrumColors.size());
    }
    for (std::size_t i = 0; i < s_spectrumColors.size(); ++i) {
      mainCanvas->colors_hist[i] = TColor::GetColor(s_spectrumColors[i].name().toUtf8().constData());
    }

    if (mainCanvas->selectedHisto && !mainCanvas->colors_hist.empty()) {
      mainCanvas->selectedHisto->SetLineColor(mainCanvas->colors_hist[0]);
    }

    for (int z = 0; z < 12; ++z) {
      for (int g = 0; g < 12; ++g) {
        if (mainCanvas->HijF[z][g] && !mainCanvas->colors_hist.empty()) {
          mainCanvas->HijF[z][g]->SetLineColor(mainCanvas->colors_hist[0]);
        }
        for (std::size_t k = 0; k < mainCanvas->HijC[z][g].size(); ++k) {
          if (mainCanvas->HijC[z][g][k]) {
            mainCanvas->HijC[z][g][k]->SetLineColor(mainCanvas->colors_hist[k % mainCanvas->colors_hist.size()]);
          }
        }
      }
    }

    mainCanvas->RefreshScreen();
  }
}

ThemeSettings getCurrentTheme() {
  if (!s_typographyInitialized) initializeTypography();
  ThemeSettings theme;
  theme.buttonPromptFont = s_buttonPromptFont;
  theme.dialogFont = s_dialogFont;
  theme.graphFont = s_graphFont;
  theme.rootFontFamilyIndex = s_rootFontFamilyIndex;

  theme.buttonBgColor = s_buttonBgColor;
  theme.buttonTextColor = s_buttonTextColor;
  theme.uiBgColor = s_uiBgColor;
  theme.promptBgColor = s_promptBgColor;
  theme.promptTextColor = s_promptTextColor;

  theme.dialogBgColor = s_dialogBgColor;
  theme.dialogTextColor = s_dialogTextColor;
  theme.dialogAccentColor = s_dialogAccentColor;

  theme.graphBgColor = s_graphBgColor;
  theme.spectrumColors = s_spectrumColors;

  theme.peakMarkerColor = s_peakMarkerColor;
  theme.zoomMarkerColor = s_zoomMarkerColor;
  theme.bgMarkerColor = s_bgMarkerColor;
  theme.integralMarkerColor = s_integralMarkerColor;
  theme.rangeMarkerColor = s_rangeMarkerColor;
  theme.gaussMarkerColor = s_gaussMarkerColor;
  theme.gateMarkerColor = s_gateMarkerColor;
  theme.fitCurveColor = s_fitCurveColor;
  theme.backgroundCurveColor = s_bkgCurveColor;
  return theme;
}

void setCurrentTheme(const ThemeSettings &theme) {
  if (!s_typographyInitialized) initializeTypography();
  s_buttonPromptFont = theme.buttonPromptFont;
  s_dialogFont = theme.dialogFont;
  s_graphFont = theme.graphFont;
  s_rootFontFamilyIndex = theme.rootFontFamilyIndex;

  s_buttonBgColor = theme.buttonBgColor;
  s_buttonTextColor = theme.buttonTextColor;
  s_uiBgColor = theme.uiBgColor;
  s_promptBgColor = theme.promptBgColor;
  s_promptTextColor = theme.promptTextColor;

  s_dialogBgColor = theme.dialogBgColor;
  s_dialogTextColor = theme.dialogTextColor;
  s_dialogAccentColor = theme.dialogAccentColor;

  s_graphBgColor = theme.graphBgColor;
  s_spectrumColors = theme.spectrumColors;
  while (s_spectrumColors.size() < 9) {
    s_spectrumColors.push_back(QColor("#ffffff"));
  }

  s_peakMarkerColor = theme.peakMarkerColor;
  s_zoomMarkerColor = theme.zoomMarkerColor;
  s_bgMarkerColor = theme.bgMarkerColor;
  s_integralMarkerColor = theme.integralMarkerColor;
  s_rangeMarkerColor = theme.rangeMarkerColor;
  s_gaussMarkerColor = theme.gaussMarkerColor;
  s_gateMarkerColor = theme.gateMarkerColor;
  if (theme.fitCurveColor.isValid()) s_fitCurveColor = theme.fitCurveColor;
  if (theme.backgroundCurveColor.isValid()) s_bkgCurveColor = theme.backgroundCurveColor;

  saveSettings();
}

bool exportThemeToFile(const QString &filePath, const ThemeSettings &theme, QString *errorMessage) {
  QJsonObject rootObj;
  rootObj["format"] = "NuGASP-Theme";
  rootObj["version"] = 1;
  rootObj["description"] = "NuTrackN Aesthetic Theme Settings";
  rootObj["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);

  // Typography
  QJsonObject typObj;
  auto fontToJson = [](const QFont &f) -> QJsonObject {
    QJsonObject obj;
    obj["family"] = f.family();
    obj["pointSize"] = f.pointSize() > 0 ? f.pointSize() : 11;
    obj["bold"] = f.bold();
    obj["italic"] = f.italic();
    obj["rawString"] = f.toString();
    return obj;
  };

  typObj["buttonPromptFont"] = fontToJson(theme.buttonPromptFont);
  typObj["dialogFont"] = fontToJson(theme.dialogFont);
  typObj["graphFont"] = fontToJson(theme.graphFont);
  typObj["rootFontFamilyIndex"] = theme.rootFontFamilyIndex;
  rootObj["typography"] = typObj;

  // Colors
  QJsonObject colObj;
  colObj["buttonBgColor"] = theme.buttonBgColor.name();
  colObj["buttonTextColor"] = theme.buttonTextColor.name();
  colObj["uiBgColor"] = theme.uiBgColor.name();
  colObj["promptBgColor"] = theme.promptBgColor.name();
  colObj["promptTextColor"] = theme.promptTextColor.name();

  colObj["dialogBgColor"] = theme.dialogBgColor.name();
  colObj["dialogTextColor"] = theme.dialogTextColor.name();
  colObj["dialogAccentColor"] = theme.dialogAccentColor.name();

  colObj["graphBgColor"] = theme.graphBgColor.name();

  QJsonArray specArr;
  for (const auto &c : theme.spectrumColors) {
    specArr.append(c.name());
  }
  colObj["spectrumColors"] = specArr;

  QJsonObject markObj;
  markObj["peakMarkerColor"] = theme.peakMarkerColor.name();
  markObj["zoomMarkerColor"] = theme.zoomMarkerColor.name();
  markObj["bgMarkerColor"] = theme.bgMarkerColor.name();
  markObj["integralMarkerColor"] = theme.integralMarkerColor.name();
  markObj["rangeMarkerColor"] = theme.rangeMarkerColor.name();
  markObj["gaussMarkerColor"] = theme.gaussMarkerColor.name();
  markObj["gateMarkerColor"] = theme.gateMarkerColor.name();
  markObj["fitCurveColor"] = theme.fitCurveColor.name();
  markObj["backgroundCurveColor"] = theme.backgroundCurveColor.name();
  colObj["markers"] = markObj;

  rootObj["colors"] = colObj;

  QJsonDocument doc(rootObj);
  QFile file(filePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
    if (errorMessage) *errorMessage = file.errorString();
    return false;
  }
  file.write(doc.toJson(QJsonDocument::Indented));
  file.close();
  return true;
}

bool exportCurrentTheme(const QString &filePath, QString *errorMessage) {
  return exportThemeToFile(filePath, getCurrentTheme(), errorMessage);
}

bool importThemeFromFile(const QString &filePath, ThemeSettings &theme, QString *errorMessage) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    if (errorMessage) *errorMessage = file.errorString();
    return false;
  }

  QByteArray data = file.readAll();
  file.close();

  QJsonParseError parseErr;
  QJsonDocument doc = QJsonDocument::fromJson(data, &parseErr);
  if (doc.isNull()) {
    if (errorMessage) *errorMessage = parseErr.errorString();
    return false;
  }

  if (!doc.isObject()) {
    if (errorMessage) *errorMessage = "Invalid theme file format: Root JSON element is not an object.";
    return false;
  }

  QJsonObject rootObj = doc.object();

  auto jsonToFont = [](const QJsonObject &obj, const QFont &fallback) -> QFont {
    if (obj.contains("rawString")) {
      QFont f;
      if (f.fromString(obj["rawString"].toString())) {
        return f;
      }
    }
    QFont f = fallback;
    if (obj.contains("family")) f.setFamily(obj["family"].toString());
    if (obj.contains("pointSize")) f.setPointSize(obj["pointSize"].toInt());
    if (obj.contains("bold")) f.setBold(obj["bold"].toBool());
    if (obj.contains("italic")) f.setItalic(obj["italic"].toBool());
    return f;
  };

  // Typography
  if (rootObj.contains("typography") && rootObj["typography"].isObject()) {
    QJsonObject typObj = rootObj["typography"].toObject();
    if (typObj.contains("buttonPromptFont")) {
      theme.buttonPromptFont = jsonToFont(typObj["buttonPromptFont"].toObject(), theme.buttonPromptFont);
    }
    if (typObj.contains("dialogFont")) {
      theme.dialogFont = jsonToFont(typObj["dialogFont"].toObject(), theme.dialogFont);
    }
    if (typObj.contains("graphFont")) {
      theme.graphFont = jsonToFont(typObj["graphFont"].toObject(), theme.graphFont);
    }
    if (typObj.contains("rootFontFamilyIndex")) {
      theme.rootFontFamilyIndex = typObj["rootFontFamilyIndex"].toInt(13);
    }
  }

  // Colors
  if (rootObj.contains("colors") && rootObj["colors"].isObject()) {
    QJsonObject colObj = rootObj["colors"].toObject();
    if (colObj.contains("buttonBgColor")) theme.buttonBgColor = QColor(colObj["buttonBgColor"].toString());
    if (colObj.contains("buttonTextColor")) theme.buttonTextColor = QColor(colObj["buttonTextColor"].toString());
    if (colObj.contains("uiBgColor")) theme.uiBgColor = QColor(colObj["uiBgColor"].toString());
    if (colObj.contains("promptBgColor")) theme.promptBgColor = QColor(colObj["promptBgColor"].toString());
    if (colObj.contains("promptTextColor")) theme.promptTextColor = QColor(colObj["promptTextColor"].toString());

    if (colObj.contains("dialogBgColor")) theme.dialogBgColor = QColor(colObj["dialogBgColor"].toString());
    if (colObj.contains("dialogTextColor")) theme.dialogTextColor = QColor(colObj["dialogTextColor"].toString());
    if (colObj.contains("dialogAccentColor")) theme.dialogAccentColor = QColor(colObj["dialogAccentColor"].toString());

    if (colObj.contains("graphBgColor")) theme.graphBgColor = QColor(colObj["graphBgColor"].toString());

    if (colObj.contains("spectrumColors") && colObj["spectrumColors"].isArray()) {
      QJsonArray specArr = colObj["spectrumColors"].toArray();
      theme.spectrumColors.clear();
      for (int i = 0; i < specArr.size(); ++i) {
        theme.spectrumColors.push_back(QColor(specArr[i].toString()));
      }
    }

    if (colObj.contains("markers") && colObj["markers"].isObject()) {
      QJsonObject markObj = colObj["markers"].toObject();
      if (markObj.contains("peakMarkerColor")) theme.peakMarkerColor = QColor(markObj["peakMarkerColor"].toString());
      if (markObj.contains("zoomMarkerColor")) theme.zoomMarkerColor = QColor(markObj["zoomMarkerColor"].toString());
      if (markObj.contains("bgMarkerColor")) theme.bgMarkerColor = QColor(markObj["bgMarkerColor"].toString());
      if (markObj.contains("integralMarkerColor")) theme.integralMarkerColor = QColor(markObj["integralMarkerColor"].toString());
      if (markObj.contains("rangeMarkerColor")) theme.rangeMarkerColor = QColor(markObj["rangeMarkerColor"].toString());
      if (markObj.contains("gaussMarkerColor")) theme.gaussMarkerColor = QColor(markObj["gaussMarkerColor"].toString());
      if (markObj.contains("gateMarkerColor")) theme.gateMarkerColor = QColor(markObj["gateMarkerColor"].toString());
      if (markObj.contains("fitCurveColor")) theme.fitCurveColor = QColor(markObj["fitCurveColor"].toString());
      if (markObj.contains("backgroundCurveColor")) theme.backgroundCurveColor = QColor(markObj["backgroundCurveColor"].toString());
    } else {
      if (colObj.contains("peakMarkerColor")) theme.peakMarkerColor = QColor(colObj["peakMarkerColor"].toString());
      if (colObj.contains("zoomMarkerColor")) theme.zoomMarkerColor = QColor(colObj["zoomMarkerColor"].toString());
      if (colObj.contains("bgMarkerColor")) theme.bgMarkerColor = QColor(colObj["bgMarkerColor"].toString());
      if (colObj.contains("integralMarkerColor")) theme.integralMarkerColor = QColor(colObj["integralMarkerColor"].toString());
      if (colObj.contains("rangeMarkerColor")) theme.rangeMarkerColor = QColor(colObj["rangeMarkerColor"].toString());
      if (colObj.contains("gaussMarkerColor")) theme.gaussMarkerColor = QColor(colObj["gaussMarkerColor"].toString());
      if (colObj.contains("gateMarkerColor")) theme.gateMarkerColor = QColor(colObj["gateMarkerColor"].toString());
    }
  }

  while (theme.spectrumColors.size() < 9) {
    theme.spectrumColors.push_back(QColor("#ffffff"));
  }

  return true;
}

bool importAndApplyTheme(const QString &filePath, QMainCanvas *canvasWidget, QString *errorMessage) {
  ThemeSettings theme = getCurrentTheme();
  if (!importThemeFromFile(filePath, theme, errorMessage)) {
    return false;
  }
  setCurrentTheme(theme);
  applyUITheme(canvasWidget);
  return true;
}

} // namespace Design

// Static member definitions for the CommandPrompt singleton
CommandPrompt *CommandPrompt::instance = nullptr;
QMainCanvas *CommandPrompt::mainCanvas = nullptr;

//==============================================================================
// CommandPrompt Constructor
//==============================================================================
CommandPrompt::CommandPrompt(QWidget *parent) : QPlainTextEdit(parent) {
  setPlaceholderText("NuTrackN Output Console...");
  setReadOnly(true);

  // Typography & Styling: Category 1
  setFont(Design::getPromptFont());
  setStyleSheet(Design::getPromptStyleSheet());
  setMaximumBlockCount(10000);
}

//==============================================================================
// CommandPrompt Destructor
//==============================================================================
CommandPrompt::~CommandPrompt() {
  if (instance == this) {
    instance = nullptr;
  }
}

void CommandPrompt::setMainCanvas(QMainCanvas *m) { mainCanvas = m; }

CommandPrompt *CommandPrompt::getInstance() {
  if (!instance) {
    instance = new CommandPrompt(mainCanvas);
  }
  return instance;
}

namespace {
std::mutex s_logIOMutex;
bool s_logConfigLoaded = false;
bool s_loggingShutDown = false;
CommandPrompt::LogConfig s_logConfig;
QFile s_logFile;
QString s_activeLogPath;
QString s_activeLogCanonical;

QString normalizedDirPath(const QString &dir) {
  QString d = dir.trimmed();
  if (d.isEmpty()) {
    return CommandPrompt::getDefaultLogDirectory();
  }
  return QDir::cleanPath(d);
}

void loadLogConfigLocked() {
  if (s_logConfigLoaded) return;
  QSettings settings("NuGASP", "NuTrackN");
  settings.beginGroup("Logging");
  s_logConfig.diskLoggingEnabled = settings.value("diskLoggingEnabled", true).toBool();
  s_logConfig.logDirectory = normalizedDirPath(
      settings.value("logDirectory", CommandPrompt::getDefaultLogDirectory()).toString());
  s_logConfig.autoPruneEnabled = settings.value("autoPruneEnabled", false).toBool();
  s_logConfig.pruneByCount = settings.value("pruneByCount", true).toBool();
  s_logConfig.maxLogFiles = qBound(1, settings.value("maxLogFiles", 20).toInt(), 1000);
  s_logConfig.pruneByAge = settings.value("pruneByAge", false).toBool();
  s_logConfig.maxLogAgeDays = qBound(1, settings.value("maxLogAgeDays", 30).toInt(), 3650);
  settings.endGroup();
  s_logConfigLoaded = true;
}

void saveLogConfigLocked(const CommandPrompt::LogConfig &cfg) {
  QSettings settings("NuGASP", "NuTrackN");
  settings.beginGroup("Logging");
  settings.setValue("diskLoggingEnabled", cfg.diskLoggingEnabled);
  settings.setValue("logDirectory", cfg.logDirectory);
  settings.setValue("autoPruneEnabled", cfg.autoPruneEnabled);
  settings.setValue("pruneByCount", cfg.pruneByCount);
  settings.setValue("maxLogFiles", cfg.maxLogFiles);
  settings.setValue("pruneByAge", cfg.pruneByAge);
  settings.setValue("maxLogAgeDays", cfg.maxLogAgeDays);
  settings.endGroup();
}

void closeSessionLogLocked() {
  if (s_logFile.isOpen()) {
    QTextStream out(&s_logFile);
    out << "=== NuTrackN session ended ("
        << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")
        << ") ===\n";
    out.flush();
    s_logFile.flush();
    s_logFile.close();
  }
  s_activeLogPath.clear();
  s_activeLogCanonical.clear();
}

void openSessionLogLocked() {
  if (!s_logConfig.diskLoggingEnabled || s_loggingShutDown || s_logFile.isOpen()) {
    return;
  }
  const QString dirPath = normalizedDirPath(s_logConfig.logDirectory);
  if (!QDir().mkpath(dirPath)) {
    return;
  }

  const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
  const qint64 pid = QCoreApplication::applicationPid();
  QString candidate = QDir(dirPath).filePath(QString("nutrackn_%1_%2.log").arg(stamp).arg(pid));
  int suffix = 2;
  while (QFileInfo::exists(candidate)) {
    candidate = QDir(dirPath).filePath(QString("nutrackn_%1_%2_%3.log").arg(stamp).arg(pid).arg(suffix++));
  }

  s_logFile.setFileName(candidate);
  if (!s_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
    return;
  }

  const QFileInfo fi(s_logFile);
  s_activeLogPath = fi.absoluteFilePath();
  s_activeLogCanonical = fi.canonicalFilePath();

  QTextStream out(&s_logFile);
  out << "=== NuTrackN session started ("
      << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")
      << ", PID " << pid << ") ===\n";
  out.flush();
  s_logFile.flush();
}

bool isManagedLogFileName(const QString &fileName) {
  static const QRegularExpression kLogNameRe("^nutrackn_\\d{8}_\\d{6}(_\\d+)*\\.log$");
  return kLogNameRe.match(fileName).hasMatch();
}

bool isSameFileAsActiveLocked(const QFileInfo &fi) {
  if (s_activeLogPath.isEmpty()) return false;
  if (fi.absoluteFilePath() == s_activeLogPath) return true;
  if (!s_activeLogCanonical.isEmpty() && !fi.canonicalFilePath().isEmpty() &&
      fi.canonicalFilePath() == s_activeLogCanonical) {
    return true;
  }
  return false;
}

QFileInfoList listManagedLogFilesSortedNewestFirst(const QString &dirPath) {
  QFileInfoList out;
  QDir dir(dirPath);
  if (!dir.exists()) return out;

  const QFileInfoList all = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
  for (const QFileInfo &fi : all) {
    if (isManagedLogFileName(fi.fileName())) {
      out.push_back(fi);
    }
  }
  std::sort(out.begin(), out.end(), [](const QFileInfo &a, const QFileInfo &b) {
    if (a.lastModified() != b.lastModified()) {
      return a.lastModified() > b.lastModified();
    }
    return a.fileName() > b.fileName();
  });
  return out;
}

const char* diskLevelTag(CommandPrompt::LogLevel level) {
  switch (level) {
    case CommandPrompt::LogLevel::Debug:   return "DEBUG";
    case CommandPrompt::LogLevel::Info:    return "INFO ";
    case CommandPrompt::LogLevel::Warning: return "WARN ";
    case CommandPrompt::LogLevel::Error:   return "ERROR";
  }
  return "INFO ";
}
} // namespace

QString CommandPrompt::getDefaultLogDirectory() {
  QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  if (base.isEmpty()) {
    base = QDir::homePath() + "/.local/share/NuGASP/NuTrackN";
  }
  return QDir::cleanPath(base + "/logs");
}

void CommandPrompt::initializeFileLogging() {
  LogConfig cfgCopy;
  {
    std::lock_guard<std::mutex> lock(s_logIOMutex);
    s_loggingShutDown = false;
    loadLogConfigLocked();
    if (s_logConfig.diskLoggingEnabled) {
      openSessionLogLocked();
    }
    cfgCopy = s_logConfig;
  }
  if (cfgCopy.autoPruneEnabled) {
    qint64 freed = 0;
    const int pruned = pruneLogs(cfgCopy, false, &freed);
    if (pruned > 0) {
      logDebug("Log", QString("Startup auto-prune removed %1 old log file(s) (%2 bytes freed).")
                          .arg(pruned)
                          .arg(freed));
    }
  }
}

void CommandPrompt::shutdownFileLogging() {
  std::lock_guard<std::mutex> lock(s_logIOMutex);
  s_loggingShutDown = true;
  closeSessionLogLocked();
}

CommandPrompt::LogConfig CommandPrompt::getLogConfig() {
  std::lock_guard<std::mutex> lock(s_logIOMutex);
  loadLogConfigLocked();
  return s_logConfig;
}

void CommandPrompt::setLogConfig(const LogConfig &config) {
  LogConfig norm = config;
  norm.logDirectory = normalizedDirPath(norm.logDirectory);
  norm.maxLogFiles = qBound(1, norm.maxLogFiles, 1000);
  norm.maxLogAgeDays = qBound(1, norm.maxLogAgeDays, 3650);

  std::lock_guard<std::mutex> lock(s_logIOMutex);
  loadLogConfigLocked();
  const bool dirChanged = (norm.logDirectory != s_logConfig.logDirectory);
  const bool enabledChanged = (norm.diskLoggingEnabled != s_logConfig.diskLoggingEnabled);
  s_logConfig = norm;
  s_logConfigLoaded = true;
  saveLogConfigLocked(s_logConfig);

  if (enabledChanged || dirChanged || (s_logConfig.diskLoggingEnabled && !s_logFile.isOpen())) {
    closeSessionLogLocked();
    if (s_logConfig.diskLoggingEnabled && !s_loggingShutDown) {
      openSessionLogLocked();
    }
  }
}

QString CommandPrompt::getCurrentLogFilePath() {
  std::lock_guard<std::mutex> lock(s_logIOMutex);
  return s_logFile.isOpen() ? s_activeLogPath : QString();
}

CommandPrompt::LogDirectoryStats CommandPrompt::getLogDirectoryStats(const QString &dirOverride) {
  std::lock_guard<std::mutex> lock(s_logIOMutex);
  loadLogConfigLocked();
  const QString dirPath = dirOverride.trimmed().isEmpty() ? s_logConfig.logDirectory : normalizedDirPath(dirOverride);
  const QFileInfoList files = listManagedLogFilesSortedNewestFirst(dirPath);

  LogDirectoryStats stats;
  for (const QFileInfo &fi : files) {
    stats.totalFiles++;
    stats.totalBytes += fi.size();
    if (!isSameFileAsActiveLocked(fi)) {
      stats.oldFiles++;
    }
  }
  return stats;
}

QStringList CommandPrompt::findPrunableLogs(const LogConfig &config,
                                            bool clearAllOld,
                                            qint64 *outTotalBytes) {
  std::lock_guard<std::mutex> lock(s_logIOMutex);
  loadLogConfigLocked();
  const QString dirPath = normalizedDirPath(config.logDirectory);
  const QFileInfoList allFiles = listManagedLogFilesSortedNewestFirst(dirPath);

  QFileInfoList oldFiles;
  int activeInDir = 0;
  for (const QFileInfo &fi : allFiles) {
    if (isSameFileAsActiveLocked(fi)) {
      activeInDir = 1;
    } else {
      oldFiles.push_back(fi);
    }
  }

  std::vector<bool> marked(oldFiles.size(), false);
  if (clearAllOld) {
    std::fill(marked.begin(), marked.end(), true);
  } else {
    if (config.pruneByCount) {
      const int maxKeep = qBound(1, config.maxLogFiles, 1000);
      const int keepOld = std::max(0, maxKeep - activeInDir);
      for (int i = keepOld; i < oldFiles.size(); ++i) {
        marked[i] = true;
      }
    }
    if (config.pruneByAge) {
      const int maxDays = qBound(1, config.maxLogAgeDays, 3650);
      const QDateTime cutoff = QDateTime::currentDateTime().addDays(-maxDays);
      for (int i = 0; i < oldFiles.size(); ++i) {
        if (oldFiles[i].lastModified() < cutoff) {
          marked[i] = true;
        }
      }
    }
  }

  QStringList result;
  qint64 totalBytes = 0;
  for (int i = 0; i < oldFiles.size(); ++i) {
    if (marked[i]) {
      result.push_back(oldFiles[i].absoluteFilePath());
      totalBytes += oldFiles[i].size();
    }
  }
  if (outTotalBytes) {
    *outTotalBytes = totalBytes;
  }
  return result;
}

int CommandPrompt::pruneLogs(const LogConfig &config,
                             bool clearAllOld,
                             qint64 *outFreedBytes) {
  const QStringList targets = findPrunableLogs(config, clearAllOld, nullptr);
  int deletedCount = 0;
  qint64 freed = 0;
  for (const QString &path : targets) {
    QFileInfo fi(path);
    const qint64 sz = fi.size();
    if (QFile::remove(path)) {
      deletedCount++;
      freed += sz;
    }
  }
  if (outFreedBytes) {
    *outFreedBytes = freed;
  }
  return deletedCount;
}

void CommandPrompt::appendLogLine(const QString &formatted, const QString &coalesceKey) {
  QTextBlock lastBlock = document()->lastBlock();
  if (!coalesceKey.isEmpty() && !formatted.contains('\n') &&
      coalesceKey == m_lastCoalesceKey && !m_lastCoalesceText.isEmpty() &&
      lastBlock.isValid() && lastBlock.text() == m_lastCoalesceText) {
    QTextCursor cursor(lastBlock);
    cursor.movePosition(QTextCursor::StartOfBlock);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    cursor.insertText(formatted);
    m_lastCoalesceText = formatted;
  } else {
    appendPlainText(formatted);
    if (!coalesceKey.isEmpty() && !formatted.contains('\n')) {
      m_lastCoalesceKey = coalesceKey;
      m_lastCoalesceText = formatted;
    } else {
      m_lastCoalesceKey.clear();
      m_lastCoalesceText.clear();
    }
  }
  if (QScrollBar *sb = verticalScrollBar()) {
    sb->setValue(sb->maximum());
  }
}

void CommandPrompt::log(const QString &source,
                        const QString &message,
                        LogLevel level,
                        const QString &coalesceKey) {
  QString cleanMsg = message;
  while (cleanMsg.endsWith('\n') || cleanMsg.endsWith('\r')) {
    cleanMsg.chop(1);
  }
  if (cleanMsg.trimmed().isEmpty()) {
    return;
  }

  QString prefix;
  if (!source.isEmpty()) {
    prefix = QString("[%1] ").arg(source);
  }
  if (level == LogLevel::Warning) {
    prefix += "WARNING: ";
  } else if (level == LogLevel::Error) {
    prefix += "ERROR: ";
  }
  const QString formatted = prefix + cleanMsg;

  {
    std::lock_guard<std::mutex> lock(s_logIOMutex);
    loadLogConfigLocked();
    if (s_logConfig.diskLoggingEnabled && !s_loggingShutDown) {
      if (!s_logFile.isOpen()) {
        openSessionLogLocked();
      }
      if (s_logFile.isOpen()) {
        const QString ts = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
        const QString srcTag = source.isEmpty() ? "" : QString("[%1] ").arg(source);
        const QString diskLine = QString("[%1] [%2] %3%4\n")
                                     .arg(ts, diskLevelTag(level), srcTag, cleanMsg);
        s_logFile.write(diskLine.toUtf8());
        s_logFile.flush();
      }
    }

    if (level != LogLevel::Debug) {
      std::ostream &out = (level == LogLevel::Info) ? std::cout : std::cerr;
      out << formatted.toStdString() << std::endl;
    }
  }

  if (level == LogLevel::Debug) {
    return;
  }

  CommandPrompt *prompt = CommandPrompt::instance;
  if (!prompt || !QCoreApplication::instance()) {
    return;
  }

  if (QThread::currentThread() == prompt->thread()) {
    prompt->appendLogLine(formatted, coalesceKey);
  } else {
    QPointer<CommandPrompt> guard(prompt);
    QMetaObject::invokeMethod(
        prompt,
        [guard, formatted, coalesceKey]() {
          if (guard) {
            guard->appendLogLine(formatted, coalesceKey);
          }
        },
        Qt::QueuedConnection);
  }
}

void CommandPrompt::logDebug(const QString &source, const QString &message) {
  log(source, message, LogLevel::Debug);
}

void CommandPrompt::logInfo(const QString &source,
                            const QString &message,
                            const QString &coalesceKey) {
  log(source, message, LogLevel::Info, coalesceKey);
}

void CommandPrompt::logWarning(const QString &source,
                               const QString &message,
                               const QString &coalesceKey) {
  log(source, message, LogLevel::Warning, coalesceKey);
}

void CommandPrompt::logError(const QString &source, const QString &message) {
  log(source, message, LogLevel::Error);
}

//==============================================================================
// addCommandPrompt
//==============================================================================
void addCommandPrompt(QMainCanvas *m) {
  if (!m) return;

  CommandPrompt::setMainCanvas(m);
  CommandPrompt *prompt = CommandPrompt::getInstance();

  QSplitter *splitter = m->getMainSplitter();
  if (splitter) {
    prompt->setParent(splitter);
    splitter->addWidget(prompt);
    prompt->setMinimumHeight(60);

    const int totalHeight = (m->height() > 0) ? m->height() : 720;
    const int promptHeight = std::max(60, static_cast<int>(totalHeight * 0.20));
    const int topHeight = totalHeight - promptHeight;

    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>() << topHeight << promptHeight);
  } else {
    QVBoxLayout *layout = qobject_cast<QVBoxLayout *>(m->layout());
    if (layout) {
      layout->addWidget(prompt);
      layout->update();
    }
  }
}

//==============================================================================
// changeBackgroundColor
//==============================================================================
void changeBackgroundColor(TCanvas *canvas) {
  if (canvas) {
    Color_t rootBg = TColor::GetColor(Design::getGraphBackgroundColor().name().toUtf8().constData());
    canvas->SetFillColor(rootBg);
    if (gPad) {
      gPad->SetFillColor(rootBg);
      gPad->SetFrameFillColor(rootBg);
    }
    canvas->Modified();
    canvas->Update();
  }
}

//==============================================================================
// CanvasPreviewWidget (Live Simulation of ROOT Canvas, Spectra & Markers)
//==============================================================================
class CanvasPreviewWidget : public QWidget {
public:
  explicit CanvasPreviewWidget(QWidget *parent = nullptr) : QWidget(parent) {
    setMinimumHeight(140);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  }

  void setPreviewData(const QColor &bg,
                      const std::vector<QColor> &spectra,
                      const QColor &peak,
                      const QColor &zoom,
                      const QColor &integral,
                      const QColor &gauss,
                      const QColor &gate) {
    m_bg = bg;
    m_spectra = spectra;
    m_peak = peak;
    m_zoom = zoom;
    m_integral = integral;
    m_gauss = gauss;
    m_gate = gate;
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRect r = rect();
    p.fillRect(r, m_bg);

    // Subtle border around canvas
    p.setPen(QPen(m_bg.lighter(130), 1));
    p.drawRect(r.adjusted(0, 0, -1, -1));

    const int w = r.width();
    const int h = r.height();
    const int baseline = h - 24;
    const int top = 22;

    // Coordinate axes
    p.setPen(QPen(QColor(128, 128, 128, 120), 1));
    p.drawLine(35, baseline, w - 15, baseline);
    p.drawLine(35, top, 35, baseline);

    // Shaded ROI / Integral region
    const int xRoi1 = static_cast<int>(w * 0.38);
    const int xRoi2 = static_cast<int>(w * 0.60);
    QColor shadeCol = m_integral;
    shadeCol.setAlpha(45);
    p.fillRect(QRect(xRoi1, top, xRoi2 - xRoi1, baseline - top), shadeCol);

    // Vertical ROI marker lines
    p.setPen(QPen(m_zoom, 1, Qt::DashLine));
    p.drawLine(xRoi1, top, xRoi1, baseline);
    p.drawLine(xRoi2, top, xRoi2, baseline);

    // Gate marker line
    const int xGate = static_cast<int>(w * 0.78);
    p.setPen(QPen(m_gate, 2, Qt::SolidLine));
    p.drawLine(xGate, top, xGate, baseline);

    // Gauss centroid marker line
    const int xPeak = static_cast<int>(w * 0.50);
    p.setPen(QPen(m_gauss, 1, Qt::DotLine));
    p.drawLine(xPeak, top, xPeak, baseline);

    // Primary Spectrum (Spectrum 1)
    if (!m_spectra.empty()) {
      QPainterPath path1;
      path1.moveTo(35, baseline - 4);
      for (int x = 35; x <= w - 15; ++x) {
        double normX = (x - 35.0) / (w - 50.0);
        double bgLevel = 6.0 + 4.0 * (1.0 - normX);
        double peak1 = 70.0 * std::exp(-0.5 * std::pow((x - xPeak) / 16.0, 2));
        double peak2 = 28.0 * std::exp(-0.5 * std::pow((x - (w * 0.24)) / 11.0, 2));
        double yVal = baseline - (bgLevel + peak1 + peak2);
        path1.lineTo(x, yVal);
      }
      p.setPen(QPen(m_spectra[0], 2));
      p.drawPath(path1);
    }

    // Secondary Spectrum Overlay (Spectrum 2)
    if (m_spectra.size() > 1) {
      QPainterPath path2;
      path2.moveTo(35, baseline - 3);
      for (int x = 35; x <= w - 15; ++x) {
        double normX = (x - 35.0) / (w - 50.0);
        double bgLevel = 4.0 + 3.0 * (1.0 - normX);
        double peak = 45.0 * std::exp(-0.5 * std::pow((x - (xPeak + 26)) / 14.0, 2));
        double yVal = baseline - (bgLevel + peak);
        path2.lineTo(x, yVal);
      }
      p.setPen(QPen(m_spectra[1], 1, Qt::DashLine));
      p.drawPath(path2);
    }

    // Peak Marker (Arrow / indicator on top of main peak)
    p.setPen(QPen(m_peak, 2));
    p.setBrush(m_peak);
    QPolygon triangle;
    triangle << QPoint(xPeak, top + 6) << QPoint(xPeak - 5, top - 2) << QPoint(xPeak + 5, top - 2);
    p.drawPolygon(triangle);
    p.drawLine(xPeak, top + 6, xPeak, top + 18);

    // Legend
    QFont legFont("sans-serif", 8);
    p.setFont(legFont);
    p.setPen(m_bg.lightness() > 130 ? Qt::black : Qt::white);
    p.drawText(40, 15, "■ Spec 1");
    if (m_spectra.size() > 1) {
      p.setPen(m_spectra[1]);
      p.drawText(100, 15, "- - Spec 2");
    }
    p.setPen(m_peak);
    p.drawText(168, 15, "▼ Peak");
    p.setPen(m_zoom);
    p.drawText(220, 15, "| ROI");
    p.setPen(m_gauss);
    p.drawText(265, 15, ": Gauss");
    p.setPen(m_gate);
    p.drawText(320, 15, "| Gate");
  }

private:
  QColor m_bg{"#000000"};
  std::vector<QColor> m_spectra;
  QColor m_peak{"#ffff00"};
  QColor m_zoom{"#00ffff"};
  QColor m_integral{"#ffff00"};
  QColor m_gauss{"#ffff00"};
  QColor m_gate{"#ff0000"};
};

//==============================================================================
// AppearanceDialog (Full Settings Dialog for Fonts, Sizes, and Colors)
//==============================================================================
class AppearanceDialog : public QDialog {
public:
  AppearanceDialog(QWidget *parent, QMainCanvas *canvasWidget);

private:
  void setupUI();
  void addColorRow(QGridLayout *grid, int row, int colOffset, const QString &label, QColor *colorVar, std::function<void()> onChange);
  void updateBtnPreview();
  void updateDlgPreview();
  void updateGraphPreview();
  void updateCanvasPreview();
  void updateAllSwatches();
  void refreshDialogTheme();
  void commitChanges();
  void revertChanges();
  void exportTheme();
  void importTheme();

  QMainCanvas *m_canvasWidget;

  // Snapshot of original values
  QFont m_origBtnFont;
  QFont m_origDialogFont;
  QFont m_origGraphFont;
  int m_origRootFontIdx;

  QColor m_origBtnBg;
  QColor m_origBtnFg;
  QColor m_origUIBg;
  QColor m_origPromptBg;
  QColor m_origPromptFg;

  QColor m_origDlgBg;
  QColor m_origDlgFg;
  QColor m_origDlgAccent;

  QColor m_origGraphBg;
  std::vector<QColor> m_origSpectrumColors;
  QColor m_origPeak;
  QColor m_origZoom;
  QColor m_origBgMarker;
  QColor m_origIntegral;
  QColor m_origRange;
  QColor m_origGauss;
  QColor m_origGate;
  QColor m_origFitCurve;
  QColor m_origBkgCurve;

  // Working values
  QFont m_curBtnFont;
  QFont m_curDialogFont;
  QFont m_curGraphFont;
  int m_curRootFontIdx;

  QColor m_curBtnBg;
  QColor m_curBtnFg;
  QColor m_curUIBg;
  QColor m_curPromptBg;
  QColor m_curPromptFg;

  QColor m_curDlgBg;
  QColor m_curDlgFg;
  QColor m_curDlgAccent;

  QColor m_curGraphBg;
  std::vector<QColor> m_curSpectrumColors;
  QColor m_curPeak;
  QColor m_curZoom;
  QColor m_curBgMarker;
  QColor m_curIntegral;
  QColor m_curRange;
  QColor m_curGauss;
  QColor m_curGate;
  QColor m_curFitCurve;
  QColor m_curBkgCurve;

  // UI elements for live updates
  QComboBox *m_presetCombo{nullptr};

  // Tab 1 UI
  QLabel *m_lblBtnFontDesc{nullptr};
  QSpinBox *m_spinBtnSize{nullptr};
  QFrame *m_mockToolbarBox{nullptr};
  QPushButton *m_sampleBtn{nullptr};
  QLineEdit *m_samplePrompt{nullptr};

  // Tab 2 UI
  QLabel *m_lblDlgFontDesc{nullptr};
  QSpinBox *m_spinDlgSize{nullptr};
  QFrame *m_mockDialogBox{nullptr};
  QLabel *m_mockLabel{nullptr};
  QPushButton *m_mockButton{nullptr};

  // Tab 3 UI
  QLabel *m_lblGraphFontDesc{nullptr};
  QSpinBox *m_spinGraphSize{nullptr};
  QComboBox *m_comboRootFont{nullptr};
  QFrame *m_mockGraphBox{nullptr};
  QLabel *m_mockGraphSampleLabel{nullptr};

  // Tab 4 UI
  CanvasPreviewWidget *m_canvasPreview{nullptr};

  // Bottom action buttons
  QPushButton *m_btnReset{nullptr};
  QPushButton *m_btnApply{nullptr};
  QPushButton *m_btnOk{nullptr};
  QPushButton *m_btnCancel{nullptr};

  QList<std::function<void()>> m_swatchUpdaters;
};

AppearanceDialog::AppearanceDialog(QWidget *parent, QMainCanvas *canvasWidget)
    : QDialog(parent), m_canvasWidget(canvasWidget)
{
  setWindowTitle("Appearance & Typography Settings (Fonts & Colors)");
  resize(720, 660);

  // Snapshot original settings to allow clean Cancel / revert
  m_origBtnFont = Design::getButtonPromptFont();
  m_origDialogFont = Design::getDialogFont();
  m_origGraphFont = Design::getGraphFont();
  m_origRootFontIdx = Design::getRootFontFamilyIndex();

  m_origBtnBg = Design::getButtonBackgroundColor();
  m_origBtnFg = Design::getButtonTextColor();
  m_origUIBg = Design::getUIBackgroundColor();
  m_origPromptBg = Design::getPromptBackgroundColor();
  m_origPromptFg = Design::getPromptTextColor();

  m_origDlgBg = Design::getDialogBackgroundColor();
  m_origDlgFg = Design::getDialogTextColor();
  m_origDlgAccent = Design::getDialogAccentColor();

  m_origGraphBg = Design::getGraphBackgroundColor();
  m_origSpectrumColors = Design::getSpectrumColors();
  m_origPeak = Design::getPeakMarkerColor();
  m_origZoom = Design::getZoomMarkerColor();
  m_origBgMarker = Design::getBackgroundMarkerColor();
  m_origIntegral = Design::getIntegralMarkerColor();
  m_origRange = Design::getRangeMarkerColor();
  m_origGauss = Design::getGaussMarkerColor();
  m_origGate = Design::getGateMarkerColor();
  m_origFitCurve = Design::getFitCurveColor();
  m_origBkgCurve = Design::getBackgroundCurveColor();

  // Working copies
  m_curBtnFont = m_origBtnFont;
  m_curDialogFont = m_origDialogFont;
  m_curGraphFont = m_origGraphFont;
  m_curRootFontIdx = m_origRootFontIdx;

  m_curBtnBg = m_origBtnBg;
  m_curBtnFg = m_origBtnFg;
  m_curUIBg = m_origUIBg;
  m_curPromptBg = m_origPromptBg;
  m_curPromptFg = m_origPromptFg;

  m_curDlgBg = m_origDlgBg;
  m_curDlgFg = m_origDlgFg;
  m_curDlgAccent = m_origDlgAccent;

  m_curGraphBg = m_origGraphBg;
  m_curSpectrumColors = m_origSpectrumColors;
  while (m_curSpectrumColors.size() < 9) {
    m_curSpectrumColors.push_back(QColor("#ffffff"));
  }

  m_curPeak = m_origPeak;
  m_curZoom = m_origZoom;
  m_curBgMarker = m_origBgMarker;
  m_curIntegral = m_origIntegral;
  m_curRange = m_origRange;
  m_curGauss = m_origGauss;
  m_curGate = m_origGate;
  m_curFitCurve = m_origFitCurve;
  m_curBkgCurve = m_origBkgCurve;

  setupUI();
  refreshDialogTheme();
}

void AppearanceDialog::addColorRow(QGridLayout *grid, int row, int colOffset, const QString &label, QColor *colorVar, std::function<void()> onChange) {
  QLabel *lbl = new QLabel(label, this);
  grid->addWidget(lbl, row, colOffset);

  QPushButton *swatch = new QPushButton(this);
  swatch->setFixedSize(86, 28);
  swatch->setCursor(Qt::PointingHandCursor);
  swatch->setToolTip(QString("Click to choose %1").arg(label));

  auto updateSwatch = [swatch, colorVar]() {
    const QString hex = colorVar->name().toUpper();
    double lum = 0.299 * colorVar->red() + 0.587 * colorVar->green() + 0.114 * colorVar->blue();
    const QString textCol = lum > 140 ? "#000000" : "#ffffff";
    swatch->setText(hex);
    swatch->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 2px solid #888888; border-radius: 4px; font-weight: bold; font-family: monospace; font-size: 10pt; }\n"
        "QPushButton:hover { border: 2px solid #ffffff; }\n"
    ).arg(colorVar->name(), textCol));
  };
  updateSwatch();
  m_swatchUpdaters.append(updateSwatch);

  const QString dialogTitle = QString("Select %1").arg(label);
  connect(swatch, &QPushButton::clicked, this, [this, colorVar, dialogTitle, updateSwatch, onChange]() {
    QColor c = QColorDialog::getColor(*colorVar, this, dialogTitle);
    if (c.isValid()) {
      *colorVar = c;
      updateSwatch();
      if (onChange) onChange();
    }
  });

  grid->addWidget(swatch, row, colOffset + 1, Qt::AlignRight);
}

void AppearanceDialog::setupUI() {
  QVBoxLayout *dialogLayout = new QVBoxLayout(this);
  dialogLayout->setSpacing(10);
  dialogLayout->setContentsMargins(14, 14, 14, 14);

  // Top header with quick theme presets dropdown (Classic Xtrackn, Modern Dark & Modern Light)
  QHBoxLayout *presetLayout = new QHBoxLayout();
  QLabel *lblPreset = new QLabel("<b>Theme Preset:</b>", this);
  m_presetCombo = new QComboBox(this);
  m_presetCombo->addItem("(Custom / Keep Current)");
  m_presetCombo->addItem("Classic (Legacy Xtrackn)");
  m_presetCombo->addItem("Modern Dark (Deep Space Cyan)");
  m_presetCombo->addItem("Modern Light (Crisp Clean)");
  if (m_curUIBg == QColor("#708090") && m_curDlgBg == QColor("#708090")) {
    m_presetCombo->setCurrentIndex(1);
  } else if (m_curUIBg == QColor("#0f172a") && m_curDlgBg == QColor("#151b26")) {
    m_presetCombo->setCurrentIndex(2);
  } else if (m_curUIBg == QColor("#f1f5f9") && m_curDlgBg == QColor("#f8fafc")) {
    m_presetCombo->setCurrentIndex(3);
  } else {
    m_presetCombo->setCurrentIndex(0);
  }
  QPushButton *btnImport = new QPushButton(tr("📥 Import Theme..."), this);
  btnImport->setToolTip(tr("Import a theme file (*.nugasp-theme, *.json) to preview and apply"));
  QPushButton *btnExport = new QPushButton(tr("📤 Export Theme..."), this);
  btnExport->setToolTip(tr("Export current aesthetic settings (colors & fonts) to share with colleagues"));

  presetLayout->addWidget(lblPreset);
  presetLayout->addWidget(m_presetCombo, 1);
  presetLayout->addSpacing(8);
  presetLayout->addWidget(btnImport);
  presetLayout->addWidget(btnExport);
  dialogLayout->addLayout(presetLayout);

  connect(btnExport, &QPushButton::clicked, this, &AppearanceDialog::exportTheme);
  connect(btnImport, &QPushButton::clicked, this, &AppearanceDialog::importTheme);

  // 4-Category Tabs
  QTabWidget *tabs = new QTabWidget(this);

  // =========================================================================
  // TAB 1: Buttons & UI
  // =========================================================================
  QWidget *tabBtn = new QWidget();
  QVBoxLayout *tabBtnLayout = new QVBoxLayout(tabBtn);

  QGroupBox *grpBtnFont = new QGroupBox("Category 1 Typography (Buttons && Console)", tabBtn);
  QGridLayout *gridBtnFont = new QGridLayout(grpBtnFont);
  m_lblBtnFontDesc = new QLabel(tabBtn);
  QPushButton *btnChooseBtnFont = new QPushButton("Choose Font...", tabBtn);
  m_spinBtnSize = new QSpinBox(tabBtn);
  m_spinBtnSize->setRange(7, 32);
  m_spinBtnSize->setValue(m_curBtnFont.pointSize() > 0 ? m_curBtnFont.pointSize() : 11);
  m_spinBtnSize->setSuffix(" pt");

  gridBtnFont->addWidget(new QLabel("Font Family:"), 0, 0);
  gridBtnFont->addWidget(m_lblBtnFontDesc, 0, 1);
  gridBtnFont->addWidget(btnChooseBtnFont, 0, 2);
  gridBtnFont->addWidget(new QLabel("Point Size:"), 1, 0);
  gridBtnFont->addWidget(m_spinBtnSize, 1, 1);
  tabBtnLayout->addWidget(grpBtnFont);

  QGroupBox *grpBtnColors = new QGroupBox("Colors", tabBtn);
  QGridLayout *gridBtnColors = new QGridLayout(grpBtnColors);
  gridBtnColors->setColumnStretch(0, 1);
  gridBtnColors->setColumnStretch(1, 0);
  addColorRow(gridBtnColors, 0, 0, "Main UI Background (Button Panel):", &m_curUIBg, [this]() { updateBtnPreview(); });
  addColorRow(gridBtnColors, 1, 0, "Button Background:", &m_curBtnBg, [this]() { updateBtnPreview(); });
  addColorRow(gridBtnColors, 2, 0, "Button Text Color:", &m_curBtnFg, [this]() { updateBtnPreview(); });
  addColorRow(gridBtnColors, 3, 0, "Readouts & Console Background:", &m_curPromptBg, [this]() { updateBtnPreview(); });
  addColorRow(gridBtnColors, 4, 0, "Readouts & Console Text:", &m_curPromptFg, [this]() { updateBtnPreview(); });
  tabBtnLayout->addWidget(grpBtnColors);

  QGroupBox *grpBtnPreview = new QGroupBox("Live Preview (Main UI Toolbar)", tabBtn);
  QVBoxLayout *vboxBtnPreview = new QVBoxLayout(grpBtnPreview);
  m_mockToolbarBox = new QFrame(grpBtnPreview);
  QVBoxLayout *mockToolbarLayout = new QVBoxLayout(m_mockToolbarBox);
  m_sampleBtn = new QPushButton("EnCal", m_mockToolbarBox);
  m_sampleBtn->setFixedHeight(34);
  m_samplePrompt = new QLineEdit("X Min: 0.0   |   NuTrackN Output: Ready", m_mockToolbarBox);
  m_samplePrompt->setReadOnly(true);
  m_samplePrompt->setFixedHeight(34);
  mockToolbarLayout->addWidget(m_sampleBtn);
  mockToolbarLayout->addWidget(m_samplePrompt);
  vboxBtnPreview->addWidget(m_mockToolbarBox);
  tabBtnLayout->addWidget(grpBtnPreview);
  tabBtnLayout->addStretch();

  tabs->addTab(tabBtn, "1. Buttons && UI");

  // =========================================================================
  // TAB 2: Dialogs
  // =========================================================================
  QWidget *tabDlg = new QWidget();
  QVBoxLayout *tabDlgLayout = new QVBoxLayout(tabDlg);

  QGroupBox *grpDlgFont = new QGroupBox("Category 2 Typography (All Parameter && Analysis Dialogs)", tabDlg);
  QGridLayout *gridDlgFont = new QGridLayout(grpDlgFont);
  m_lblDlgFontDesc = new QLabel(tabDlg);
  QPushButton *btnChooseDlgFont = new QPushButton("Choose Font...", tabDlg);
  m_spinDlgSize = new QSpinBox(tabDlg);
  m_spinDlgSize->setRange(7, 32);
  m_spinDlgSize->setValue(m_curDialogFont.pointSize() > 0 ? m_curDialogFont.pointSize() : 11);
  m_spinDlgSize->setSuffix(" pt");

  gridDlgFont->addWidget(new QLabel("Font Family:"), 0, 0);
  gridDlgFont->addWidget(m_lblDlgFontDesc, 0, 1);
  gridDlgFont->addWidget(btnChooseDlgFont, 0, 2);
  gridDlgFont->addWidget(new QLabel("Point Size:"), 1, 0);
  gridDlgFont->addWidget(m_spinDlgSize, 1, 1);
  tabDlgLayout->addWidget(grpDlgFont);

  QGroupBox *grpDlgColors = new QGroupBox("Colors", tabDlg);
  QGridLayout *gridDlgColors = new QGridLayout(grpDlgColors);
  gridDlgColors->setColumnStretch(0, 1);
  gridDlgColors->setColumnStretch(1, 0);
  addColorRow(gridDlgColors, 0, 0, "Dialog Background:", &m_curDlgBg, [this]() {
    updateDlgPreview();
    refreshDialogTheme();
  });
  addColorRow(gridDlgColors, 1, 0, "Dialog Text & Labels:", &m_curDlgFg, [this]() {
    updateDlgPreview();
    refreshDialogTheme();
  });
  addColorRow(gridDlgColors, 2, 0, "Highlight / Accent:", &m_curDlgAccent, [this]() {
    updateDlgPreview();
    refreshDialogTheme();
  });
  tabDlgLayout->addWidget(grpDlgColors);

  QGroupBox *grpDlgPreview = new QGroupBox("Live Preview (Dialog Controls)", tabDlg);
  QVBoxLayout *vboxDlgPreview = new QVBoxLayout(grpDlgPreview);
  m_mockDialogBox = new QFrame(grpDlgPreview);
  QVBoxLayout *mockLayout = new QVBoxLayout(m_mockDialogBox);
  m_mockLabel = new QLabel("Integration Range: [ 1120 .. 1450 ]", m_mockDialogBox);
  m_mockButton = new QPushButton("Apply Parameters", m_mockDialogBox);
  mockLayout->addWidget(m_mockLabel);
  mockLayout->addWidget(m_mockButton);
  vboxDlgPreview->addWidget(m_mockDialogBox);
  tabDlgLayout->addWidget(grpDlgPreview);
  tabDlgLayout->addStretch();

  tabs->addTab(tabDlg, "2. Dialogs");

  // =========================================================================
  // TAB 3: Graph Typography
  // =========================================================================
  QWidget *tabGraph = new QWidget();
  QVBoxLayout *tabGraphLayout = new QVBoxLayout(tabGraph);

  QGroupBox *grpGraphFont = new QGroupBox("Category 3 Typography (ROOT Graph, Labels, ZoomHUD)", tabGraph);
  QGridLayout *gridGraphFont = new QGridLayout(grpGraphFont);
  m_lblGraphFontDesc = new QLabel(tabGraph);
  QPushButton *btnChooseGraphFont = new QPushButton("Choose Font...", tabGraph);
  m_spinGraphSize = new QSpinBox(tabGraph);
  m_spinGraphSize->setRange(7, 32);
  m_spinGraphSize->setValue(m_curGraphFont.pointSize() > 0 ? m_curGraphFont.pointSize() : 10);
  m_spinGraphSize->setSuffix(" pt");

  m_comboRootFont = new QComboBox(tabGraph);
  m_comboRootFont->addItem("Times (Serif - ROOT Font 13, Legacy Xtrackn)", 13);
  m_comboRootFont->addItem("Helvetica (Sans-Serif - Standard ROOT Font 4)", 4);
  m_comboRootFont->addItem("Courier (Monospace - ROOT Font 6)", 6);
  m_comboRootFont->addItem("Greek / Symbol (ROOT Font 12)", 12);
  int foundIdx = m_comboRootFont->findData(m_curRootFontIdx);
  if (foundIdx >= 0) m_comboRootFont->setCurrentIndex(foundIdx);

  gridGraphFont->addWidget(new QLabel("Qt Overlay Font:"), 0, 0);
  gridGraphFont->addWidget(m_lblGraphFontDesc, 0, 1);
  gridGraphFont->addWidget(btnChooseGraphFont, 0, 2);
  gridGraphFont->addWidget(new QLabel("Qt Overlay Size:"), 1, 0);
  gridGraphFont->addWidget(m_spinGraphSize, 1, 1);
  gridGraphFont->addWidget(new QLabel("ROOT Font Family:"), 2, 0);
  gridGraphFont->addWidget(m_comboRootFont, 2, 1, 1, 2);
  tabGraphLayout->addWidget(grpGraphFont);

  QGroupBox *grpGraphPreview = new QGroupBox("Live Preview (Graph Overlay Typography)", tabGraph);
  QVBoxLayout *vboxGraphPreview = new QVBoxLayout(grpGraphPreview);
  m_mockGraphBox = new QFrame(grpGraphPreview);
  m_mockGraphBox->setMinimumHeight(80);
  QHBoxLayout *mockGraphLayout = new QHBoxLayout(m_mockGraphBox);
  m_mockGraphSampleLabel = new QLabel("Channel: 1332.5 keV | Peak Counts: 24,510", m_mockGraphBox);
  m_mockGraphSampleLabel->setAlignment(Qt::AlignCenter);
  mockGraphLayout->addWidget(m_mockGraphSampleLabel);
  vboxGraphPreview->addWidget(m_mockGraphBox);
  tabGraphLayout->addWidget(grpGraphPreview);
  tabGraphLayout->addStretch();

  tabs->addTab(tabGraph, "3. Graph Typography");

  // =========================================================================
  // TAB 4: Canvas, Spectra & Markers
  // =========================================================================
  QWidget *tabCanvas = new QWidget();
  QVBoxLayout *tabCanvasLayout = new QVBoxLayout(tabCanvas);
  tabCanvasLayout->setSpacing(8);
  tabCanvasLayout->setContentsMargins(10, 10, 10, 10);

  // Group 1: Canvas Background
  QGroupBox *grpCanvasBg = new QGroupBox("Canvas Background", tabCanvas);
  QGridLayout *gridCanvasBg = new QGridLayout(grpCanvasBg);
  gridCanvasBg->setContentsMargins(10, 6, 10, 6);
  gridCanvasBg->setColumnStretch(0, 1);
  gridCanvasBg->setColumnStretch(1, 0);
  addColorRow(gridCanvasBg, 0, 0, "Canvas Background Color:", &m_curGraphBg, [this]() { updateCanvasPreview(); });
  tabCanvasLayout->addWidget(grpCanvasBg);

  // Group 2: Spectrum Colors (All 9 Options) - 3 Columns
  QGroupBox *grpSpectra = new QGroupBox("Spectrum Colors (Channels 1 - 9 / Overlays)", tabCanvas);
  QGridLayout *gridSpectra = new QGridLayout(grpSpectra);
  gridSpectra->setContentsMargins(10, 6, 10, 6);
  gridSpectra->setHorizontalSpacing(14);
  gridSpectra->setVerticalSpacing(4);
  for (int c = 0; c < 6; c += 2) {
    gridSpectra->setColumnStretch(c, 1);
    gridSpectra->setColumnStretch(c + 1, 0);
  }

  const QString specNames[9] = {
      "Spectrum 1 (Primary):",
      "Spectrum 2 (Overlay 1):",
      "Spectrum 3 (Overlay 2):",
      "Spectrum 4 (Overlay 3):",
      "Spectrum 5 (Overlay 4):",
      "Spectrum 6 (Overlay 5):",
      "Spectrum 7 (Overlay 6):",
      "Spectrum 8 (Overlay 7):",
      "Spectrum 9 (Overlay 8):"
  };

  for (int i = 0; i < 9; ++i) {
    int row = i % 3;
    int col = (i / 3) * 2;
    addColorRow(gridSpectra, row, col, specNames[i], &m_curSpectrumColors[i], [this]() { updateCanvasPreview(); });
  }
  tabCanvasLayout->addWidget(grpSpectra);

  // Group 3: Marker Colors - 3 Columns
  QGroupBox *grpMarkers = new QGroupBox("Marker Colors", tabCanvas);
  QGridLayout *gridMarkers = new QGridLayout(grpMarkers);
  gridMarkers->setContentsMargins(10, 6, 10, 6);
  gridMarkers->setHorizontalSpacing(14);
  gridMarkers->setVerticalSpacing(4);
  for (int c = 0; c < 6; c += 2) {
    gridMarkers->setColumnStretch(c, 1);
    gridMarkers->setColumnStretch(c + 1, 0);
  }

  addColorRow(gridMarkers, 0, 0, "Peak Search:", &m_curPeak, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 1, 0, "Zoom / ROI:", &m_curZoom, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 2, 0, "Background:", &m_curBgMarker, [this]() { updateCanvasPreview(); });

  addColorRow(gridMarkers, 0, 2, "Integral ROI:", &m_curIntegral, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 1, 2, "Range Marker:", &m_curRange, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 2, 2, "Gauss Centroid:", &m_curGauss, [this]() { updateCanvasPreview(); });

  addColorRow(gridMarkers, 0, 4, "Gate Marker:", &m_curGate, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 1, 4, "Fit Curve:", &m_curFitCurve, [this]() { updateCanvasPreview(); });
  addColorRow(gridMarkers, 2, 4, "Background Curve:", &m_curBkgCurve, [this]() { updateCanvasPreview(); });
  tabCanvasLayout->addWidget(grpMarkers);

  // Group 4: Live Canvas Preview
  QGroupBox *grpLiveCanvas = new QGroupBox("Live Canvas Preview", tabCanvas);
  QVBoxLayout *vboxLiveCanvas = new QVBoxLayout(grpLiveCanvas);
  vboxLiveCanvas->setContentsMargins(10, 6, 10, 6);
  m_canvasPreview = new CanvasPreviewWidget(grpLiveCanvas);
  vboxLiveCanvas->addWidget(m_canvasPreview);
  tabCanvasLayout->addWidget(grpLiveCanvas);

  tabCanvasLayout->addStretch();

  tabs->addTab(tabCanvas, "4. Canvas, Spectra && Markers");

  dialogLayout->addWidget(tabs, 1);

  // Wire Font Choosers
  connect(btnChooseBtnFont, &QPushButton::clicked, this, [this]() {
    bool ok = false;
    QFont f = QFontDialog::getFont(&ok, m_curBtnFont, this, "Choose Button & Prompt Font");
    if (ok) {
      m_curBtnFont = f;
      m_spinBtnSize->setValue(f.pointSize());
      updateBtnPreview();
    }
  });

  connect(m_spinBtnSize, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
    m_curBtnFont.setPointSize(val);
    updateBtnPreview();
  });

  connect(btnChooseDlgFont, &QPushButton::clicked, this, [this]() {
    bool ok = false;
    QFont f = QFontDialog::getFont(&ok, m_curDialogFont, this, "Choose Dialog Typography");
    if (ok) {
      m_curDialogFont = f;
      m_spinDlgSize->setValue(f.pointSize());
      updateDlgPreview();
      refreshDialogTheme();
    }
  });

  connect(m_spinDlgSize, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
    m_curDialogFont.setPointSize(val);
    updateDlgPreview();
    refreshDialogTheme();
  });

  connect(btnChooseGraphFont, &QPushButton::clicked, this, [this]() {
    bool ok = false;
    QFont f = QFontDialog::getFont(&ok, m_curGraphFont, this, "Choose Graph Overlay Typography");
    if (ok) {
      m_curGraphFont = f;
      m_spinGraphSize->setValue(f.pointSize());
      updateGraphPreview();
    }
  });

  connect(m_spinGraphSize, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
    m_curGraphFont.setPointSize(val);
    updateGraphPreview();
  });

  connect(m_comboRootFont, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
    m_curRootFontIdx = m_comboRootFont->itemData(idx).toInt();
  });

  // Wire Presets
  connect(m_presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
    if (idx == 1) {
      // 1. Classic (Authentic Legacy Xtrackn)
      QFont timesFont("Times New Roman", 11);
      timesFont.setStyleHint(QFont::Times);
      m_curBtnFont = timesFont;
      m_curBtnFont.setBold(true);
      m_curDialogFont = timesFont;
      m_curGraphFont = timesFont;
      m_curRootFontIdx = 13; // ROOT Font 13: Times

      m_curUIBg = QColor("#708090");
      m_curBtnBg = QColor("#7790ad");
      m_curBtnFg = QColor("#00ffff");
      m_curPromptBg = QColor("#7790ad");
      m_curPromptFg = QColor("#000000");

      m_curDlgBg = QColor("#708090");
      m_curDlgFg = QColor("#000000");
      m_curDlgAccent = QColor("#2f4f4f");

      m_curGraphBg = QColor("#000000");
      m_curSpectrumColors = {
          QColor("#ffffff"), // WHITE   (glwlib.c:2577)
          QColor("#ff0000"), // RED     (glwlib.c:2578)
          QColor("#00ff00"), // GREEN   (glwlib.c:2579)
          QColor("#ffff00"), // YELLOW  (glwlib.c:2580)
          QColor("#0000ff"), // BLUE    (glwlib.c:2581)
          QColor("#00ffff"), // CYAN    (glwlib.c:2582)
          QColor("#ff00ff"), // MAGENTA (glwlib.c:2583)
          QColor("#ff9900"), // ORANGE
          QColor("#800080")  // PURPLE
      };

      m_curPeak = QColor("#ffff00");     // YELLOW (trackn.F:2166, glwlib.c:2137)
      m_curZoom = QColor("#00ffff");     // CYAN   (ROI standard)
      m_curBgMarker = QColor("#0000ff"); // BLUE   (trackn.F:628)
      m_curIntegral = QColor("#ffff00"); // YELLOW (trackn.F:644)
      m_curRange = QColor("#ff00ff");    // MAGENTA(trackn.F:640)
      m_curGauss = QColor("#ffff00");    // YELLOW (trackn.F:631)
      m_curGate = QColor("#ff0000");     // RED    (trackn.F:665)
      m_curFitCurve = QColor("#ff0000"); // RED
      m_curBkgCurve = QColor("#0000ff"); // BLUE

      m_spinBtnSize->setValue(11);
      m_spinDlgSize->setValue(11);
      m_spinGraphSize->setValue(11);
      int rootIdx = m_comboRootFont->findData(13);
      if (rootIdx >= 0) m_comboRootFont->setCurrentIndex(rootIdx);
    } else if (idx == 2) {
      // 2. Modern (Deep Space Cyan)
      QFont modernFont("DejaVu Sans", 10);
      modernFont.setStyleHint(QFont::SansSerif);
      m_curBtnFont = modernFont;
      m_curBtnFont.setBold(true);
      m_curDialogFont = modernFont;
      m_curGraphFont = modernFont;
      m_curRootFontIdx = 4; // ROOT Font 4: Helvetica / Sans-Serif

      m_curUIBg = QColor("#0f172a");
      m_curBtnBg = QColor("#1e2638");
      m_curBtnFg = QColor("#e2e8f0");
      m_curPromptBg = QColor("#121824");
      m_curPromptFg = QColor("#38bdf8");

      m_curDlgBg = QColor("#151b26");
      m_curDlgFg = QColor("#e2e8f0");
      m_curDlgAccent = QColor("#00d2ff");

      m_curGraphBg = QColor("#0c1017");
      m_curSpectrumColors = {
          QColor("#00f0ff"), // Cyan
          QColor("#ff3366"), // Coral
          QColor("#10b981"), // Emerald
          QColor("#fbbf24"), // Amber
          QColor("#a855f7"), // Purple
          QColor("#38bdf8"), // Sky Blue
          QColor("#f97316"), // Orange
          QColor("#4ade80"), // Mint
          QColor("#e879f9")  // Fuchsia
      };

      m_curPeak = QColor("#ff2d75");
      m_curZoom = QColor("#00f0ff");
      m_curBgMarker = QColor("#3b82f6");
      m_curIntegral = QColor("#f59e0b");
      m_curRange = QColor("#fb923c");
      m_curGauss = QColor("#f472b6");
      m_curGate = QColor("#a855f7");
      m_curFitCurve = QColor("#fb923c");
      m_curBkgCurve = QColor("#38bdf8");

      m_spinBtnSize->setValue(10);
      m_spinDlgSize->setValue(10);
      m_spinGraphSize->setValue(10);
      int rootIdx = m_comboRootFont->findData(4);
      if (rootIdx >= 0) m_comboRootFont->setCurrentIndex(rootIdx);
    } else if (idx == 3) {
      // 3. Modern Light (Crisp Clean)
      QFont modernFont("DejaVu Sans", 10);
      modernFont.setStyleHint(QFont::SansSerif);
      m_curBtnFont = modernFont;
      m_curBtnFont.setBold(true);
      m_curDialogFont = modernFont;
      m_curGraphFont = modernFont;
      m_curRootFontIdx = 4; // ROOT Font 4: Helvetica / Sans-Serif

      m_curUIBg = QColor("#f1f5f9");
      m_curBtnBg = QColor("#e2e8f0");
      m_curBtnFg = QColor("#0f172a");
      m_curPromptBg = QColor("#ffffff");
      m_curPromptFg = QColor("#0f172a");

      m_curDlgBg = QColor("#f8fafc");
      m_curDlgFg = QColor("#0f172a");
      m_curDlgAccent = QColor("#0284c7");

      m_curGraphBg = QColor("#ffffff");
      m_curSpectrumColors = {
          QColor("#0284c7"), // Ocean / Deep Sky Blue
          QColor("#dc2626"), // Crimson Red
          QColor("#16a34a"), // Forest Green
          QColor("#d97706"), // Amber Orange
          QColor("#7c3aed"), // Royal Purple
          QColor("#0891b2"), // Deep Cyan / Teal
          QColor("#ea580c"), // Vibrant Tangerine
          QColor("#db2777"), // Deep Rose
          QColor("#2563eb")  // Indigo Blue
      };

      m_curPeak = QColor("#e11d48");
      m_curZoom = QColor("#0284c7");
      m_curBgMarker = QColor("#2563eb");
      m_curIntegral = QColor("#ffff00");
      m_curRange = QColor("#ea580c");
      m_curGauss = QColor("#9333ea");
      m_curGate = QColor("#b91c1c");
      m_curFitCurve = QColor("#dc2626");
      m_curBkgCurve = QColor("#2563eb");

      m_spinBtnSize->setValue(10);
      m_spinDlgSize->setValue(10);
      m_spinGraphSize->setValue(10);
      int rootIdx = m_comboRootFont->findData(4);
      if (rootIdx >= 0) m_comboRootFont->setCurrentIndex(rootIdx);
    }
    updateAllSwatches();
    refreshDialogTheme();
  });

  // Action Buttons Bar
  QHBoxLayout *btnBar = new QHBoxLayout();
  m_btnReset = new QPushButton("↺ Reset to Defaults", this);
  m_btnApply = new QPushButton("Apply", this);
  m_btnOk = new QPushButton("OK", this);
  m_btnCancel = new QPushButton("Cancel", this);

  m_btnOk->setDefault(true);

  btnBar->addWidget(m_btnReset);
  btnBar->addStretch();
  btnBar->addWidget(m_btnApply);
  btnBar->addWidget(m_btnOk);
  btnBar->addWidget(m_btnCancel);
  dialogLayout->addLayout(btnBar);

  connect(m_btnReset, &QPushButton::clicked, this, [this]() {
    Design::resetToDefaults();
    m_curBtnFont = Design::getButtonPromptFont();
    m_curDialogFont = Design::getDialogFont();
    m_curGraphFont = Design::getGraphFont();
    m_curRootFontIdx = Design::getRootFontFamilyIndex();

    m_curBtnBg = Design::getButtonBackgroundColor();
    m_curBtnFg = Design::getButtonTextColor();
    m_curUIBg = Design::getUIBackgroundColor();
    m_curPromptBg = Design::getPromptBackgroundColor();
    m_curPromptFg = Design::getPromptTextColor();

    m_curDlgBg = Design::getDialogBackgroundColor();
    m_curDlgFg = Design::getDialogTextColor();
    m_curDlgAccent = Design::getDialogAccentColor();

    m_curGraphBg = Design::getGraphBackgroundColor();
    m_curSpectrumColors = Design::getSpectrumColors();
    while (m_curSpectrumColors.size() < 9) {
      m_curSpectrumColors.push_back(QColor("#ffffff"));
    }

    m_curPeak = Design::getPeakMarkerColor();
    m_curZoom = Design::getZoomMarkerColor();
    m_curBgMarker = Design::getBackgroundMarkerColor();
    m_curIntegral = Design::getIntegralMarkerColor();
    m_curRange = Design::getRangeMarkerColor();
    m_curGauss = Design::getGaussMarkerColor();
    m_curGate = Design::getGateMarkerColor();
    m_curFitCurve = Design::getFitCurveColor();
    m_curBkgCurve = Design::getBackgroundCurveColor();

    m_spinBtnSize->setValue(m_curBtnFont.pointSize());
    m_spinDlgSize->setValue(m_curDialogFont.pointSize());
    m_spinGraphSize->setValue(m_curGraphFont.pointSize());
    int rootIdx = m_comboRootFont->findData(m_curRootFontIdx);
    if (rootIdx >= 0) m_comboRootFont->setCurrentIndex(rootIdx);
    m_presetCombo->setCurrentIndex(1);

    updateAllSwatches();
    refreshDialogTheme();
  });

  connect(m_btnApply, &QPushButton::clicked, this, &AppearanceDialog::commitChanges);

  connect(m_btnOk, &QPushButton::clicked, this, [this]() {
    commitChanges();
    accept();
  });

  connect(m_btnCancel, &QPushButton::clicked, this, [this]() {
    revertChanges();
    reject();
  });

  // Initial render
  updateBtnPreview();
  updateDlgPreview();
  updateGraphPreview();
  updateCanvasPreview();
}

void AppearanceDialog::updateBtnPreview() {
  if (!m_lblBtnFontDesc || !m_sampleBtn || !m_samplePrompt || !m_mockToolbarBox) return;
  m_lblBtnFontDesc->setText(QString("%1, %2pt, %3")
                               .arg(m_curBtnFont.family())
                               .arg(m_curBtnFont.pointSize() > 0 ? m_curBtnFont.pointSize() : 11)
                               .arg(m_curBtnFont.bold() ? "Bold" : "Normal"));

  m_mockToolbarBox->setStyleSheet(QString(
      "QFrame { background-color: %1; border: 1px solid #777777; border-radius: 4px; padding: 6px; }"
  ).arg(m_curUIBg.name()));

  QFont f = m_curBtnFont;
  f.setBold(true);
  m_sampleBtn->setFont(f);
  m_sampleBtn->setStyleSheet(QString(
      "QPushButton { background-color: %1; color: %2; font-weight: bold; padding: 4px; "
      "border-top: 2px solid #ffffff; border-left: 2px solid #ffffff; "
      "border-right: 2px solid #606060; border-bottom: 2px solid #606060; }"
  ).arg(m_curBtnBg.name(), m_curBtnFg.name()));

  QFont pf = m_curBtnFont;
  pf.setBold(false);
  m_samplePrompt->setFont(pf);
  m_samplePrompt->setStyleSheet(QString(
      "QLineEdit { background-color: %1; color: %2; border: 1px solid #888888; padding: 4px; }"
  ).arg(m_curPromptBg.name(), m_curPromptFg.name()));
}

void AppearanceDialog::updateDlgPreview() {
  if (!m_lblDlgFontDesc || !m_mockDialogBox || !m_mockLabel || !m_mockButton) return;
  m_lblDlgFontDesc->setText(QString("%1, %2pt")
                               .arg(m_curDialogFont.family())
                               .arg(m_curDialogFont.pointSize() > 0 ? m_curDialogFont.pointSize() : 11));
  m_mockDialogBox->setStyleSheet(QString(
      "QFrame { background-color: %1; border: 1px solid #555555; border-radius: 4px; }"
  ).arg(m_curDlgBg.name()));
  m_mockLabel->setFont(m_curDialogFont);
  m_mockLabel->setStyleSheet(QString("color: %1; border: none;").arg(m_curDlgFg.name()));
  m_mockButton->setFont(m_curDialogFont);
  m_mockButton->setStyleSheet(QString(
      "QPushButton { background-color: %1; color: #ffffff; border: 1px solid #777777; "
      "border-radius: 4px; padding: 4px 12px; font-weight: bold; }"
  ).arg(m_curDlgAccent.name()));
}

void AppearanceDialog::updateGraphPreview() {
  if (!m_lblGraphFontDesc || !m_mockGraphBox || !m_mockGraphSampleLabel) return;
  m_lblGraphFontDesc->setText(QString("%1, %2pt")
                                .arg(m_curGraphFont.family())
                                .arg(m_curGraphFont.pointSize() > 0 ? m_curGraphFont.pointSize() : 10));
  m_mockGraphBox->setStyleSheet(QString(
      "QFrame { background-color: %1; border: 1px solid #666666; border-radius: 4px; }"
  ).arg(m_curGraphBg.name()));

  m_mockGraphSampleLabel->setFont(m_curGraphFont);
  m_mockGraphSampleLabel->setStyleSheet(QString("color: %1; border: none;").arg(
      m_curSpectrumColors.empty() ? "#ffffff" : m_curSpectrumColors[0].name()));
}

void AppearanceDialog::updateCanvasPreview() {
  if (m_canvasPreview) {
    m_canvasPreview->setPreviewData(m_curGraphBg,
                                   m_curSpectrumColors,
                                   m_curPeak,
                                   m_curZoom,
                                   m_curIntegral,
                                   m_curGauss,
                                   m_curGate);
  }
  updateGraphPreview();
}

void AppearanceDialog::refreshDialogTheme() {
  setFont(m_curDialogFont);

  const QString family = m_curDialogFont.family();
  const int pt = m_curDialogFont.pointSize() > 0 ? m_curDialogFont.pointSize() : 11;
  const QString fg = m_curDlgFg.name();
  const QString accent = m_curDlgAccent.name();

  const bool isDark = m_curDlgBg.lightness() < 128;
  const QString panelBg = isDark ? m_curDlgBg.lighter(125).name() : m_curDlgBg.darker(110).name();
  const QString border = isDark ? m_curDlgBg.lighter(160).name() : m_curDlgBg.darker(135).name();
  const QString inputBg = isDark ? m_curDlgBg.lighter(118).name() : m_curDlgBg.lighter(112).name();

  setStyleSheet(Design::buildDialogStyleSheet(m_curDialogFont, m_curDlgBg, m_curDlgFg, m_curDlgAccent));

  QPalette pal = palette();
  pal.setColor(QPalette::Window, m_curDlgBg);
  pal.setColor(QPalette::WindowText, m_curDlgFg);
  pal.setColor(QPalette::Base, QColor(inputBg));
  pal.setColor(QPalette::Text, m_curDlgFg);
  pal.setColor(QPalette::Button, QColor(panelBg));
  pal.setColor(QPalette::ButtonText, m_curDlgFg);
  pal.setColor(QPalette::Highlight, m_curDlgAccent);
  pal.setColor(QPalette::HighlightedText, Qt::white);
  setPalette(pal);

  if (m_presetCombo && m_presetCombo->view()) {
    m_presetCombo->view()->setStyleSheet(QString(
        "QAbstractItemView { background-color: %1; color: %2; selection-background-color: %3; selection-color: #ffffff; border: 1px solid %4; outline: none; padding: 2px; font-family: \"%5\"; font-size: %6pt; }\n"
        "QAbstractItemView::item { min-height: 24px; padding: 4px 8px; color: %2; background-color: %1; }\n"
        "QAbstractItemView::item:selected, QAbstractItemView::item:hover { background-color: %3; color: #ffffff; }\n"
    ).arg(inputBg, fg, accent, border, family).arg(pt));
  }
  if (m_comboRootFont && m_comboRootFont->view()) {
    m_comboRootFont->view()->setStyleSheet(QString(
        "QAbstractItemView { background-color: %1; color: %2; selection-background-color: %3; selection-color: #ffffff; border: 1px solid %4; outline: none; padding: 2px; font-family: \"%5\"; font-size: %6pt; }\n"
        "QAbstractItemView::item { min-height: 24px; padding: 4px 8px; color: %2; background-color: %1; }\n"
        "QAbstractItemView::item:selected, QAbstractItemView::item:hover { background-color: %3; color: #ffffff; }\n"
    ).arg(inputBg, fg, accent, border, family).arg(pt));
  }
}

void AppearanceDialog::updateAllSwatches() {
  for (const auto &fn : m_swatchUpdaters) {
    fn();
  }
  updateBtnPreview();
  updateDlgPreview();
  updateGraphPreview();
  updateCanvasPreview();
}

void AppearanceDialog::commitChanges() {
  Design::setButtonPromptFont(m_curBtnFont);
  Design::setButtonBackgroundColor(m_curBtnBg);
  Design::setButtonTextColor(m_curBtnFg);
  Design::setUIBackgroundColor(m_curUIBg);
  Design::setPromptBackgroundColor(m_curPromptBg);
  Design::setPromptTextColor(m_curPromptFg);

  Design::setDialogFont(m_curDialogFont);
  Design::setDialogBackgroundColor(m_curDlgBg);
  Design::setDialogTextColor(m_curDlgFg);
  Design::setDialogAccentColor(m_curDlgAccent);

  Design::setGraphFont(m_curGraphFont, m_curRootFontIdx);
  Design::setGraphBackgroundColor(m_curGraphBg);
  Design::setSpectrumColors(m_curSpectrumColors);

  Design::setPeakMarkerColor(m_curPeak);
  Design::setZoomMarkerColor(m_curZoom);
  Design::setBackgroundMarkerColor(m_curBgMarker);
  Design::setIntegralMarkerColor(m_curIntegral);
  Design::setRangeMarkerColor(m_curRange);
  Design::setGaussMarkerColor(m_curGauss);
  Design::setGateMarkerColor(m_curGate);
  Design::setFitCurveColor(m_curFitCurve);
  Design::setBackgroundCurveColor(m_curBkgCurve);

  Design::saveSettings();
  Design::applyUITheme(m_canvasWidget);

  refreshDialogTheme();
}

void AppearanceDialog::revertChanges() {
  Design::setButtonPromptFont(m_origBtnFont);
  Design::setButtonBackgroundColor(m_origBtnBg);
  Design::setButtonTextColor(m_origBtnFg);
  Design::setUIBackgroundColor(m_origUIBg);
  Design::setPromptBackgroundColor(m_origPromptBg);
  Design::setPromptTextColor(m_origPromptFg);

  Design::setDialogFont(m_origDialogFont);
  Design::setDialogBackgroundColor(m_origDlgBg);
  Design::setDialogTextColor(m_origDlgFg);
  Design::setDialogAccentColor(m_origDlgAccent);

  Design::setGraphFont(m_origGraphFont, m_origRootFontIdx);
  Design::setGraphBackgroundColor(m_origGraphBg);
  Design::setSpectrumColors(m_origSpectrumColors);

  Design::setPeakMarkerColor(m_origPeak);
  Design::setZoomMarkerColor(m_origZoom);
  Design::setBackgroundMarkerColor(m_origBgMarker);
  Design::setIntegralMarkerColor(m_origIntegral);
  Design::setRangeMarkerColor(m_origRange);
  Design::setGaussMarkerColor(m_origGauss);
  Design::setGateMarkerColor(m_origGate);
  Design::setFitCurveColor(m_origFitCurve);
  Design::setBackgroundCurveColor(m_origBkgCurve);

  Design::saveSettings();
  Design::applyUITheme(m_canvasWidget);

  m_curDialogFont = m_origDialogFont;
  m_curDlgBg = m_origDlgBg;
  m_curDlgFg = m_origDlgFg;
  m_curDlgAccent = m_origDlgAccent;
  refreshDialogTheme();
}

void AppearanceDialog::exportTheme() {
  QString defaultPath = "MyTheme.nugasp-theme";
  QString filter = tr("NuGASP Theme Files (*.nugasp-theme *.json);;All Files (*)");
  QString remotePath;
  bool isRemote = false;
  QString filePath = NuFileDialog::getSaveFileName(this, tr("Export Aesthetic Theme Settings"), defaultPath, filter, nullptr, &remotePath, &isRemote);
  if (filePath.isEmpty()) return;

  if (!filePath.endsWith(".nugasp-theme", Qt::CaseInsensitive) && !filePath.endsWith(".json", Qt::CaseInsensitive)) {
    filePath += ".nugasp-theme";
  }

  Design::ThemeSettings theme;
  theme.buttonPromptFont = m_curBtnFont;
  theme.dialogFont = m_curDialogFont;
  theme.graphFont = m_curGraphFont;
  theme.rootFontFamilyIndex = m_curRootFontIdx;

  theme.buttonBgColor = m_curBtnBg;
  theme.buttonTextColor = m_curBtnFg;
  theme.uiBgColor = m_curUIBg;
  theme.promptBgColor = m_curPromptBg;
  theme.promptTextColor = m_curPromptFg;

  theme.dialogBgColor = m_curDlgBg;
  theme.dialogTextColor = m_curDlgFg;
  theme.dialogAccentColor = m_curDlgAccent;

  theme.graphBgColor = m_curGraphBg;
  theme.spectrumColors = m_curSpectrumColors;

  theme.peakMarkerColor = m_curPeak;
  theme.zoomMarkerColor = m_curZoom;
  theme.bgMarkerColor = m_curBgMarker;
  theme.integralMarkerColor = m_curIntegral;
  theme.rangeMarkerColor = m_curRange;
  theme.gaussMarkerColor = m_curGauss;
  theme.gateMarkerColor = m_curGate;
  theme.fitCurveColor = m_curFitCurve;
  theme.backgroundCurveColor = m_curBkgCurve;

  QString errorMsg;
  if (Design::exportThemeToFile(filePath, theme, &errorMsg)) {
    if (isRemote && !remotePath.isEmpty()) {
      NuFileDialog::finishRemoteSave(filePath, remotePath, nullptr, this);
    }
    if (CommandPrompt::getInstance()) {
      CommandPrompt::getInstance()->appendPlainText(QString("[Theme] Aesthetic settings exported to: %1").arg(isRemote ? remotePath : filePath));
    }
    QMessageBox::information(this, tr("Theme Exported Successfully"),
      tr("Aesthetic settings have been exported to:\n\n%1\n\nYou can now share this file with colleagues so they can import your custom colors and fonts.")
      .arg(isRemote ? remotePath : filePath));
  } else {
    QMessageBox::critical(this, tr("Export Failed"),
      tr("Failed to export aesthetic settings to:\n\n%1\n\nError: %2")
      .arg(filePath, errorMsg));
  }
}

void AppearanceDialog::importTheme() {
  QString filter = tr("NuGASP Theme Files (*.nugasp-theme *.json);;All Files (*)");
  QString remotePath;
  bool isRemote = false;
  QString filePath = NuFileDialog::getOpenFileName(this, tr("Import Aesthetic Theme Settings"), QDir::currentPath(), filter, nullptr, &remotePath, &isRemote);
  if (filePath.isEmpty()) return;

  Design::ThemeSettings theme;
  QString errorMsg;
  if (!Design::importThemeFromFile(filePath, theme, &errorMsg)) {
    QMessageBox::critical(this, tr("Import Failed"),
      tr("Failed to import theme from:\n\n%1\n\nError: %2")
      .arg(filePath, errorMsg));
    return;
  }

  // Populate working copies
  m_curBtnFont = theme.buttonPromptFont;
  m_curDialogFont = theme.dialogFont;
  m_curGraphFont = theme.graphFont;
  m_curRootFontIdx = theme.rootFontFamilyIndex;

  m_curBtnBg = theme.buttonBgColor;
  m_curBtnFg = theme.buttonTextColor;
  m_curUIBg = theme.uiBgColor;
  m_curPromptBg = theme.promptBgColor;
  m_curPromptFg = theme.promptTextColor;

  m_curDlgBg = theme.dialogBgColor;
  m_curDlgFg = theme.dialogTextColor;
  m_curDlgAccent = theme.dialogAccentColor;

  m_curGraphBg = theme.graphBgColor;
  m_curSpectrumColors = theme.spectrumColors;
  while (m_curSpectrumColors.size() < 9) {
    m_curSpectrumColors.push_back(QColor("#ffffff"));
  }

  m_curPeak = theme.peakMarkerColor;
  m_curZoom = theme.zoomMarkerColor;
  m_curBgMarker = theme.bgMarkerColor;
  m_curIntegral = theme.integralMarkerColor;
  m_curRange = theme.rangeMarkerColor;
  m_curGauss = theme.gaussMarkerColor;
  m_curGate = theme.gateMarkerColor;
  if (theme.fitCurveColor.isValid()) m_curFitCurve = theme.fitCurveColor;
  if (theme.backgroundCurveColor.isValid()) m_curBkgCurve = theme.backgroundCurveColor;

  // Update controls
  if (m_spinBtnSize) m_spinBtnSize->setValue(m_curBtnFont.pointSize() > 0 ? m_curBtnFont.pointSize() : 11);
  if (m_spinDlgSize) m_spinDlgSize->setValue(m_curDialogFont.pointSize() > 0 ? m_curDialogFont.pointSize() : 11);
  if (m_spinGraphSize) m_spinGraphSize->setValue(m_curGraphFont.pointSize() > 0 ? m_curGraphFont.pointSize() : 10);
  if (m_comboRootFont) {
    int rootIdx = m_comboRootFont->findData(m_curRootFontIdx);
    if (rootIdx >= 0) m_comboRootFont->setCurrentIndex(rootIdx);
  }
  if (m_presetCombo) {
    m_presetCombo->blockSignals(true);
    m_presetCombo->setCurrentIndex(0);
    m_presetCombo->blockSignals(false);
  }

  updateAllSwatches();
  refreshDialogTheme();

  if (CommandPrompt::getInstance()) {
    CommandPrompt::getInstance()->appendPlainText(QString("[Theme] Imported settings from: %1").arg(QFileInfo(filePath).fileName()));
  }

  QMessageBox::information(this, tr("Theme Loaded into Preview"),
    tr("Theme '%1' was loaded successfully into the preview tabs!\n\nYou can review the colors and typography, then click 'Apply' or 'OK' to save and use it.")
    .arg(QFileInfo(filePath).fileName()));
}

namespace Design {
QDialog* createAppearanceDialog(QWidget *parent, QMainCanvas *canvasWidget) {
  return new AppearanceDialog(parent, canvasWidget);
}
}

QDialog* createAppearanceDialog(QWidget *parent, QMainCanvas *canvasWidget) {
  return Design::createAppearanceDialog(parent, canvasWidget);
}

void openColorSelectionDialog(QWidget *parent, QMainCanvas *canvasWidget) {
  AppearanceDialog dialog(parent, canvasWidget);
  dialog.exec();
}
