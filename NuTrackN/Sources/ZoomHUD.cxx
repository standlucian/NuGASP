#include "canvas.h"
#include "tracknhistogram.h"
#include "Design.h"

#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QPolygonF>
#include <QLinearGradient>
#include <cmath>
#include <algorithm>

//==============================================================================
// QZoomHUD Implementation
//==============================================================================
// Semi-transparent HUD overlay appearing in the top-right corner of the canvas
// when CTRL is held down. Previews +/- 25 channels around the cursor with a
// target reticle, counts, and calibrated energy (if available).
//==============================================================================
QZoomHUD::QZoomHUD(QWidget *parent)
    : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint),
      m_targetBin(0),
      m_targetCounts(0.0),
      m_targetEnergy(-1.0),
      m_isCalibrated(false),
      m_startBin(0),
      m_endBin(0),
      m_maxCount(1.0),
      m_hasFit(false)
{
    setFixedSize(360, 230);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setAttribute(Qt::WA_TranslucentBackground, false);
    hide();
}

void QZoomHUD::updateData(TH1F *hist, int targetBin, double energy, bool isCalibrated,
                         const std::vector<double> &fitCurve,
                         const std::vector<double> &bkgCurve,
                         bool hasFit,
                         const QString &fitInfo,
                         int halfRange)
{
    if (!hist || targetBin < 1 || targetBin > hist->GetNbinsX()) {
        m_targetBin = 0;
        m_counts.clear();
        m_fitCurve.clear();
        m_bkgCurve.clear();
        m_hasFit = false;
        m_fitInfo.clear();
        update();
        return;
    }

    m_targetBin = targetBin;
    m_targetCounts = hist->GetBinContent(targetBin);
    m_targetEnergy = energy;
    m_isCalibrated = isCalibrated;

    const int nBins = hist->GetNbinsX();
    const int actualHalfRange = (halfRange > 3) ? halfRange : 25; // default +/- 25 channels around target
    m_startBin = std::max(1, targetBin - actualHalfRange);
    m_endBin = std::min(nBins, targetBin + actualHalfRange);

    m_counts.clear();
    m_maxCount = 1.0;
    for (int b = m_startBin; b <= m_endBin; ++b) {
        double c = hist->GetBinContent(b);
        m_counts.push_back(c);
        if (c > m_maxCount) {
            m_maxCount = c;
        }
    }

    m_fitCurve = fitCurve;
    m_bkgCurve = bkgCurve;
    m_hasFit = hasFit;
    m_fitInfo = fitInfo;

    // Ensure m_maxCount accommodates the peak of the fit curve so it is never clipped
    for (double fv : m_fitCurve) {
        if (fv > m_maxCount) {
            m_maxCount = fv;
        }
    }

    update();
}

void QZoomHUD::paintEvent(QPaintEvent *)
{
    if (m_counts.empty() || m_targetBin <= 0) return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();

    const QColor dlgBg = Design::getDialogBackgroundColor();
    const QColor dlgFg = Design::getDialogTextColor();
    const QColor accentCol = Design::getDialogAccentColor();
    const QColor graphBg = Design::getGraphBackgroundColor();
    const QColor specCol = Design::getSpectrumColor(0);
    const QColor bkgLineCol = Design::getBackgroundCurveColor();
    const QColor fitLineCol = Design::getFitCurveColor();
    const bool isDlgDark = dlgBg.lightness() < 128;
    const bool isGraphDark = graphBg.lightness() < 128;

    // 1. Theme-aware rounded container
    QRectF bgRect(1.0, 1.0, w - 2.0, h - 2.0);
    QColor containerBg = dlgBg;
    containerBg.setAlpha(248);
    QColor borderCol = accentCol;
    borderCol.setAlpha(210);
    painter.setPen(QPen(borderCol, 1.5));
    painter.setBrush(containerBg);
    painter.drawRoundedRect(bgRect, 8.0, 8.0);

    // 2. Top Header / Target readout (uses Dialog font from Appearance settings)
    QFont dlgFont = Design::getDialogFont();
    const int basePt = (dlgFont.pointSize() > 0) ? dlgFont.pointSize() : 10;

    QFont headerFont = dlgFont;
    headerFont.setPointSize(basePt);
    headerFont.setBold(true);
    QFontMetrics fmHeader(headerFont);

    QFont badgeFont = dlgFont;
    badgeFont.setPointSize(std::max(8, basePt - 2));
    badgeFont.setBold(true);
    QFontMetrics fmBadge(badgeFont);

    const QString titleText = m_headerTitle.isEmpty() ? "🎯 AutoFit Target" : m_headerTitle;

    // Sanitize and simplify fit info to a single line
    QString cleanFitInfo = m_fitInfo;
    cleanFitInfo.replace('\n', "  •  ");
    cleanFitInfo = cleanFitInfo.simplified();

    int badgeW = 0;
    if (m_hasFit && !cleanFitInfo.isEmpty()) {
        int textW = fmBadge.horizontalAdvance(cleanFitInfo);
        const int maxBadgeW = static_cast<int>(w * 0.45);
        if (textW + 16 > maxBadgeW) {
            cleanFitInfo = fmBadge.elidedText(cleanFitInfo, Qt::ElideRight, maxBadgeW - 16);
            textW = fmBadge.horizontalAdvance(cleanFitInfo);
        }
        badgeW = textW + 14;
        const int badgeH = 20;
        QRectF badgeRect(w - badgeW - 12, 7, badgeW, badgeH);

        QColor badgeBorder = accentCol;
        badgeBorder.setAlpha(200);
        QColor badgeFill = accentCol;
        badgeFill.setAlpha(isDlgDark ? 45 : 28);
        painter.setPen(QPen(badgeBorder, 1.2));
        painter.setBrush(badgeFill);
        painter.drawRoundedRect(badgeRect, 4.0, 4.0);
        painter.setPen(dlgFg);
        painter.setFont(badgeFont);
        painter.drawText(badgeRect, Qt::AlignCenter, cleanFitInfo);
    }

    // Title on the left, strictly constrained so it never overlaps the badge
    const qreal maxTitleW = (badgeW > 0) ? (w - badgeW - 28) : (w - 24);
    QRectF titleRect(12, 7, maxTitleW, 20);
    painter.setPen(dlgFg);
    painter.setFont(headerFont);
    painter.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                     fmHeader.elidedText(titleText, Qt::ElideRight, maxTitleW));

    // Subheader readout: Target Channel, Energy, and Counts
    QFont readoutFont = dlgFont;
    readoutFont.setPointSize(std::max(8, basePt - 1));
    readoutFont.setBold(false);
    painter.setFont(readoutFont);
    const int ch = std::max(0, m_targetBin - 1);
    QString readout;
    if (m_isCalibrated) {
        readout = QString("Ch %1 (%2 keV) | %3 cts")
                      .arg(ch)
                      .arg(m_targetEnergy, 0, 'f', 2)
                      .arg(static_cast<long long>(std::round(m_targetCounts)));
    } else {
        readout = QString("Ch %1 | %2 cts")
                      .arg(ch)
                      .arg(static_cast<long long>(std::round(m_targetCounts)));
    }
    painter.setPen(accentCol);
    painter.drawText(QRectF(12, 29, w - 24, 18), Qt::AlignLeft | Qt::AlignVCenter, readout);

    // 3. Plot Area
    const qreal plotLeft = 14.0;
    const qreal plotRight = w - 14.0;
    const qreal plotTop = 50.0;
    const qreal plotBottom = h - 25.0;
    const qreal plotW = plotRight - plotLeft;
    const qreal plotH = plotBottom - plotTop;

    // Theme-aware plot background & subtle grid
    const QColor gridPenCol = isGraphDark ? QColor(255, 255, 255, 38) : QColor(15, 23, 42, 42);
    painter.setPen(QPen(gridPenCol, 1));
    painter.setBrush(graphBg);
    QRectF plotBox(plotLeft, plotTop, plotW, plotH);
    painter.drawRect(plotBox);

    // Horizontal guide line at 50%
    painter.drawLine(QPointF(plotLeft, plotTop + plotH * 0.5), QPointF(plotRight, plotTop + plotH * 0.5));

    // 4. Render spectrum bars / polygon (clipped strictly inside plotBox)
    const int countBins = static_cast<int>(m_counts.size());
    if (countBins > 1 && m_maxCount > 0.0) {
        painter.save();
        painter.setClipRect(plotBox);
        const qreal binW = plotW / static_cast<qreal>(countBins);

        QPolygonF poly;
        poly << QPointF(plotLeft, plotBottom);

        for (int i = 0; i < countBins; ++i) {
            qreal x1 = plotLeft + i * binW;
            qreal x2 = plotLeft + (i + 1) * binW;
            qreal normH = (m_counts[i] / m_maxCount) * (plotH - 4.0);
            qreal yTop = plotBottom - normH;

            poly << QPointF(x1, yTop);
            poly << QPointF(x2, yTop);
        }
        poly << QPointF(plotRight, plotBottom);

        // Fill area under spectrum using active primary spectrum color
        QColor fillTop = specCol;
        fillTop.setAlpha(isGraphDark ? 110 : 75);
        QColor fillBottom = specCol;
        fillBottom.setAlpha(isGraphDark ? 20 : 12);
        QLinearGradient grad(0, plotTop, 0, plotBottom);
        grad.setColorAt(0.0, fillTop);
        grad.setColorAt(1.0, fillBottom);
        painter.setPen(Qt::NoPen);
        painter.setBrush(grad);
        painter.drawPolygon(poly);

        // Outline spectrum trace
        QColor traceCol = specCol;
        traceCol.setAlpha(240);
        painter.setPen(QPen(traceCol, 1.5));
        for (int i = 0; i < countBins; ++i) {
            qreal x1 = plotLeft + i * binW;
            qreal x2 = plotLeft + (i + 1) * binW;
            qreal normH = (m_counts[i] / m_maxCount) * (plotH - 4.0);
            qreal yTop = plotBottom - normH;
            painter.drawLine(QPointF(x1, yTop), QPointF(x2, yTop));
            if (i + 1 < countBins) {
                qreal nextNormH = (m_counts[i + 1] / m_maxCount) * (plotH - 4.0);
                qreal nextYTop = plotBottom - nextNormH;
                painter.drawLine(QPointF(x2, yTop), QPointF(x2, nextYTop));
            }
        }

        // 5. Render Background Line (if present)
        if (m_hasFit && !m_bkgCurve.empty()) {
            const int nSamples = static_cast<int>(m_bkgCurve.size());
            QPolygonF bkgPoly;
            QColor bkgPenCol = bkgLineCol;
            bkgPenCol.setAlpha(210);
            painter.setPen(QPen(bkgPenCol, 1.4, Qt::DashLine));
            for (int k = 0; k < nSamples; ++k) {
                if (m_bkgCurve[k] >= 0.0) {
                    qreal frac = static_cast<qreal>(k) / static_cast<qreal>(nSamples - 1);
                    qreal xVal = plotLeft + frac * plotW;
                    qreal normH = (m_bkgCurve[k] / m_maxCount) * (plotH - 4.0);
                    qreal yVal = plotBottom - normH;
                    bkgPoly << QPointF(xVal, yVal);
                } else if (!bkgPoly.isEmpty()) {
                    if (bkgPoly.size() >= 2) {
                        painter.drawPolyline(bkgPoly);
                    }
                    bkgPoly.clear();
                }
            }
            if (bkgPoly.size() >= 2) {
                painter.drawPolyline(bkgPoly);
            }
        }

        // 6. Render Fit Shape Curve (Gaussian + Background)
        if (m_hasFit && !m_fitCurve.empty()) {
            const int nSamples = static_cast<int>(m_fitCurve.size());
            QPolygonF fitPoly;
            painter.setPen(QPen(fitLineCol, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            for (int k = 0; k < nSamples; ++k) {
                if (m_fitCurve[k] >= 0.0) {
                    qreal frac = static_cast<qreal>(k) / static_cast<qreal>(nSamples - 1);
                    qreal xVal = plotLeft + frac * plotW;
                    qreal normH = (m_fitCurve[k] / m_maxCount) * (plotH - 4.0);
                    qreal yVal = plotBottom - normH;
                    fitPoly << QPointF(xVal, yVal);
                } else if (!fitPoly.isEmpty()) {
                    if (fitPoly.size() >= 2) {
                        painter.drawPolyline(fitPoly);
                    }
                    fitPoly.clear();
                }
            }
            if (fitPoly.size() >= 2) {
                painter.drawPolyline(fitPoly);
            }
        }

        // 7. Target Reticle (cursor crosshair)
        const int targetIndex = m_targetBin - m_startBin;
        if (targetIndex >= 0 && targetIndex < countBins) {
            qreal reticleX = plotLeft + (targetIndex + 0.5) * binW;
            const QColor reticleCol = isGraphDark ? QColor(255, 70, 70, 240) : QColor(220, 38, 38, 240);
            painter.setPen(QPen(reticleCol, 1.5, Qt::DashLine));
            painter.drawLine(QPointF(reticleX, plotTop), QPointF(reticleX, plotBottom));

            // Small red triangle marker at the top of the reticle
            painter.setPen(Qt::NoPen);
            painter.setBrush(reticleCol);
            QPolygonF triangle;
            triangle << QPointF(reticleX, plotTop + 7.0)
                     << QPointF(reticleX - 4.0, plotTop)
                     << QPointF(reticleX + 4.0, plotTop);
            painter.drawPolygon(triangle);
        }
        painter.restore();
    }

    // 8. X-axis channel bounds labels (0-based channels)
    QFont axisFont = Design::getGraphFont();
    axisFont.setPointSize(8);
    painter.setFont(axisFont);
    QColor mutedFg = dlgFg;
    mutedFg.setAlpha(185);
    painter.setPen(mutedFg);
    painter.drawText(QRectF(plotLeft, plotBottom + 2, 60, 18), Qt::AlignLeft | Qt::AlignVCenter, QString::number(std::max(0, m_startBin - 1)));
    painter.drawText(QRectF(plotRight - 60, plotBottom + 2, 60, 18), Qt::AlignRight | Qt::AlignVCenter, QString::number(std::max(0, m_endBin - 1)));

    // Center channel label in theme accent
    axisFont.setBold(true);
    painter.setFont(axisFont);
    painter.setPen(accentCol);
    painter.drawText(QRectF(plotLeft, plotBottom + 2, plotW, 18), Qt::AlignCenter, QString::number(std::max(0, m_targetBin - 1)));
}
