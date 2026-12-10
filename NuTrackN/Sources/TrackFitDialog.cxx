#include "TrackFitDialog.h"
#include "canvas.h"
#include "tracknhistogram.h"
#include "calib.h"
#include "Design.h"
#include "CalibSources.h"
#include "RunByRunEngine.h"
#include "AutoCalibDialog.h"

#include "TF1.h"
#include "TCanvas.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include "NuFileDialog.h"
#include <QTabWidget>
#include <QSplitter>
#include <QScrollArea>
#include <QGridLayout>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QColor>
#include <QFont>
#include <QMouseEvent>
#include <QLinearGradient>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <iostream>

//==============================================================================
// PeakFitTileWidget Implementation
//==============================================================================
PeakFitTileWidget::PeakFitTileWidget(int peakIndex, bool isInteractive, QWidget *parent)
    : QWidget(parent),
      m_peakIndex(peakIndex),
      m_isInteractive(isInteractive),
      m_hasData(false)
{
    if (m_isInteractive) {
        setCursor(Qt::PointingHandCursor);
        setMinimumSize(270, 190);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    } else {
        setMinimumSize(320, 230);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
}

void PeakFitTileWidget::setPeakData(const TrackFitPeakResult &res, int peakIndex)
{
    m_res = res;
    m_peakIndex = peakIndex;
    m_hasData = true;
    update();
}

void PeakFitTileWidget::clearData()
{
    m_hasData = false;
    m_res = TrackFitPeakResult();
    update();
}

void PeakFitTileWidget::mousePressEvent(QMouseEvent *event)
{
    if (m_isInteractive && event->button() == Qt::LeftButton && m_peakIndex >= 0) {
        emit tileClicked(m_peakIndex);
    }
    QWidget::mousePressEvent(event);
}

void PeakFitTileWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal w = width();
    const qreal h = height();

    // 1. Container background & border
    QRectF bgRect(1.0, 1.0, w - 2.0, h - 2.0);
    const QColor dialogBg = Design::getDialogBackgroundColor();
    if (!m_hasData) {
        painter.setPen(QPen(dialogBg.lighter(135), 1.0));
        painter.setBrush(dialogBg);
        painter.drawRoundedRect(bgRect, 6.0, 6.0);
        painter.setPen(Design::getDialogTextColor());
        const QFont baseFont = Design::getDialogFont();
        QFont emptyFont = baseFont;
        emptyFont.setPointSize(baseFont.pointSize() > 0 ? baseFont.pointSize() : 10);
        painter.setFont(emptyFont);
        painter.drawText(bgRect, Qt::AlignCenter, "No peak selected / No fit data");
        return;
    }

    const bool isIncluded = m_res.isIncluded;
    const bool isFitted = (m_res.fittedCentroid > 0.0);

    QColor borderColor = !isIncluded ? QColor("#444444") : (isFitted ? QColor("#007acc") : QColor("#555555"));
    QColor bgColor = dialogBg;

    painter.setPen(QPen(borderColor, 1.2));
    painter.setBrush(bgColor);
    painter.drawRoundedRect(bgRect, 6.0, 6.0);

    // 2. Header: Reference Energy & Badge
    const QFont baseFont = Design::getDialogFont();
    painter.setFont(baseFont);
    painter.setPen(Design::getDialogTextColor());

    QString titleText = QString("Ref: %1 keV").arg(m_res.refEnergy, 0, 'f', 2);
    painter.drawText(QRectF(10, 6, w * 0.55, 20), Qt::AlignLeft | Qt::AlignVCenter, titleText);

    // Badge in top-right
    QString badgeText;
    QColor badgeBg, badgePen, badgeTextCol;
    if (!isIncluded) {
        badgeText = "EXCLUDED";
        badgeBg = QColor(60, 60, 60, 180);
        badgePen = QColor("#555555");
        badgeTextCol = QColor("#aaaaaa");
    } else if (isFitted) {
        badgeText = QString("ΔE: %1%2 keV")
                        .arg(m_res.residualEnergy >= 0 ? "+" : "")
                        .arg(m_res.residualEnergy, 0, 'f', 2);
        double absRes = std::abs(m_res.residualEnergy);
        if (absRes < 0.25) {
            badgeBg = QColor(22, 56, 43, 200);
            badgePen = QColor("#2e7d32");
            badgeTextCol = QColor("#4ec9b0");
        } else if (absRes < 0.75) {
            badgeBg = QColor(61, 50, 22, 200);
            badgePen = QColor("#f57f17");
            badgeTextCol = QColor("#f0c674");
        } else {
            badgeBg = QColor(61, 22, 22, 200);
            badgePen = QColor("#c62828");
            badgeTextCol = QColor("#f48771");
        }
    } else {
        badgeText = m_res.status;
        badgeBg = QColor(50, 25, 25, 200);
        badgePen = QColor("#803030");
        badgeTextCol = QColor("#f48771");
    }

    QFont badgeFont = baseFont;
    badgeFont.setPointSize(std::max(7, (baseFont.pointSize() > 0 ? baseFont.pointSize() : 11) - 2));
    badgeFont.setBold(true);
    painter.setFont(badgeFont);
    QFontMetrics fm(badgeFont);
    int badgeW = fm.horizontalAdvance(badgeText) + 12;
    QRectF badgeRect(w - badgeW - 8, 6, badgeW, 18);
    painter.setPen(badgePen);
    painter.setBrush(badgeBg);
    painter.drawRoundedRect(badgeRect, 3.0, 3.0);
    painter.setPen(badgeTextCol);
    painter.drawText(badgeRect, Qt::AlignCenter, badgeText);

    // 3. Plot Area boundaries
    const qreal plotLeft = 10.0;
    const qreal plotRight = w - 10.0;
    const qreal plotTop = 30.0;
    const qreal plotBottom = m_showFooter ? (h - 22.0) : (h - 10.0);
    const qreal plotW = plotRight - plotLeft;
    const qreal plotH = plotBottom - plotTop;

    // Dark plot canvas
    painter.setPen(QPen(QColor(255, 255, 255, 25), 1.0));
    painter.setBrush(QColor(12, 14, 18));
    QRectF plotBox(plotLeft, plotTop, plotW, plotH);
    painter.drawRect(plotBox);

    // Subtle 50% horizontal line
    painter.drawLine(QPointF(plotLeft, plotTop + plotH * 0.5), QPointF(plotRight, plotTop + plotH * 0.5));

    // 4. Render Raw Spectrum
    const int countBins = static_cast<int>(m_res.localCounts.size());
    if (countBins > 1) {
        double maxCount = 1.0;
        for (double c : m_res.localCounts) {
            if (c > maxCount) maxCount = c;
        }
        if (isFitted && (m_res.fitAmplitude + m_res.fitBaselineOffset) > maxCount) {
            maxCount = (m_res.fitAmplitude + m_res.fitBaselineOffset) * 1.05;
        }

        const qreal binW = plotW / static_cast<qreal>(countBins);

        QPolygonF poly;
        poly << QPointF(plotLeft, plotBottom);
        for (int i = 0; i < countBins; ++i) {
            qreal x1 = plotLeft + i * binW;
            qreal x2 = plotLeft + (i + 1) * binW;
            qreal normH = (m_res.localCounts[i] / maxCount) * (plotH - 4.0);
            qreal yTop = plotBottom - normH;
            poly << QPointF(x1, yTop);
            poly << QPointF(x2, yTop);
        }
        poly << QPointF(plotRight, plotBottom);

        // Fill area under spectrum
        QLinearGradient grad(0, plotTop, 0, plotBottom);
        if (isIncluded) {
            grad.setColorAt(0.0, QColor(0, 200, 255, 110));
            grad.setColorAt(1.0, QColor(0, 100, 200, 20));
        } else {
            grad.setColorAt(0.0, QColor(100, 100, 100, 80));
            grad.setColorAt(1.0, QColor(50, 50, 50, 15));
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(grad);
        painter.drawPolygon(poly);

        // Stepped outline
        painter.setPen(QPen(isIncluded ? QColor(0, 255, 255, 220) : QColor(130, 130, 130, 180), 1.2));
        for (int i = 0; i < countBins; ++i) {
            qreal x1 = plotLeft + i * binW;
            qreal x2 = plotLeft + (i + 1) * binW;
            qreal normH = (m_res.localCounts[i] / maxCount) * (plotH - 4.0);
            qreal yTop = plotBottom - normH;
            painter.drawLine(QPointF(x1, yTop), QPointF(x2, yTop));
            if (i + 1 < countBins) {
                qreal nextNormH = (m_res.localCounts[i + 1] / maxCount) * (plotH - 4.0);
                qreal nextYTop = plotBottom - nextNormH;
                painter.drawLine(QPointF(x2, yTop), QPointF(x2, nextYTop));
            }
        }

        // 5. Render Fitted Gaussian Curve + Baseline
        if (isFitted && m_res.fitSigma > 0.0) {
            QPen curvePen(isIncluded ? QColor(255, 200, 59) : QColor(160, 140, 70), isIncluded ? 2.0 : 1.2);
            if (!isIncluded) curvePen.setStyle(Qt::DashLine);
            painter.setPen(curvePen);

            const double chMin = m_res.fitStartBin - 1.0;
            const int numCurveSteps = static_cast<int>(plotW);
            QPolygonF curvePoints;
            for (int s = 0; s <= numCurveSteps; ++s) {
                qreal px = plotLeft + s;
                double ch = chMin + (px - plotLeft) / binW;
                double diff = (ch - m_res.fittedCentroid) / m_res.fitSigma;
                double gausVal = m_res.fitAmplitude * std::exp(-0.5 * diff * diff);
                double bkgVal = std::max(0.0, m_res.fitBaselineOffset + m_res.fitBaselineSlope * (ch - m_res.fittedCentroid));
                double totalFit = gausVal + bkgVal;
                qreal py = plotBottom - (totalFit / maxCount) * (plotH - 4.0);
                py = std::max(plotTop - 2.0, std::min(plotBottom + 2.0, py));
                curvePoints << QPointF(px, py);
            }
            painter.drawPolyline(curvePoints);

            // Centroid dashed vertical line
            if (m_res.fittedCentroid >= chMin && m_res.fittedCentroid <= m_res.fitEndBin) {
                qreal pxCent = plotLeft + (m_res.fittedCentroid - chMin) * binW;
                QPen centPen(QColor(255, 200, 59, 180), 1.0, Qt::DashLine);
                painter.setPen(centPen);
                painter.drawLine(QPointF(pxCent, plotTop), QPointF(pxCent, plotBottom));
            }
        }
    }

    // 6. Footer Readout
    if (m_showFooter) {
        QFont footerFont = baseFont;
        footerFont.setPointSize(std::max(7, (baseFont.pointSize() > 0 ? baseFont.pointSize() : 11) - 2));
        footerFont.setBold(false);
        painter.setFont(footerFont);
        painter.setPen(QColor("#cccccc"));

        QString footerLeft;
        if (isFitted) {
            footerLeft = QString("Ch: %1 | FWHM: %2 keV")
                             .arg(m_res.fittedCentroid, 0, 'f', 1)
                             .arg(m_res.fwhmEnergy, 0, 'f', 2);
        } else {
            footerLeft = QString("Pred Ch: %1").arg(m_res.expectedChannel, 0, 'f', 1);
        }
        painter.drawText(QRectF(10, h - 20, w * 0.6, 16), Qt::AlignLeft | Qt::AlignVCenter, footerLeft);

        QString footerRight = (m_res.netArea > 0.0) ? QString("Area: %1").arg(m_res.netArea, 0, 'f', 0) : "";
        painter.drawText(QRectF(w * 0.6, h - 20, w * 0.4 - 10, 16), Qt::AlignRight | Qt::AlignVCenter, footerRight);
    }
}

//==============================================================================
// TrackFitMath Namespace - Shared Calibration Regression & Evaluation
//==============================================================================
namespace TrackFitMath {

// Least-squares polynomial E(ch) = sum A_k ch^k. Channels are scaled to [0, 1]
// before forming the normal equations (raw channels make the cubic system
// ill-conditioned); coefficients are scaled back on return. Optional weights.
bool solvePolynomial(const std::vector<double> &chs,
                     const std::vector<double> &ens,
                     int order,
                     std::vector<double> &outCoeffs,
                     const std::vector<double> *weights = nullptr)
{
    const int N = static_cast<int>(chs.size());
    const int nPar = order + 1;
    if (N < nPar) return false;

    double scale = 0.0;
    for (double c : chs) scale = std::max(scale, std::abs(c));
    if (scale <= 0.0) scale = 1.0;

    // Normal Equations: M * A = Y
    std::vector<std::vector<double>> M(nPar, std::vector<double>(nPar, 0.0));
    std::vector<double> Y(nPar, 0.0);

    for (int i = 0; i < N; ++i) {
        const double c = chs[i] / scale;
        const double e = ens[i];
        const double w = (weights && i < static_cast<int>(weights->size())) ? (*weights)[i] : 1.0;
        std::vector<double> cp(2 * nPar, 1.0);
        for (int p = 1; p < 2 * nPar; ++p) {
            cp[p] = cp[p - 1] * c;
        }

        for (int j = 0; j < nPar; ++j) {
            Y[j] += w * e * cp[j];
            for (int k = 0; k < nPar; ++k) {
                M[j][k] += w * cp[j + k];
            }
        }
    }

    // Gaussian elimination with partial pivoting
    std::vector<double> coeffs(nPar, 0.0);
    for (int i = 0; i < nPar; ++i) {
        int maxRow = i;
        for (int k = i + 1; k < nPar; ++k) {
            if (std::abs(M[k][i]) > std::abs(M[maxRow][i])) {
                maxRow = k;
            }
        }
        std::swap(M[i], M[maxRow]);
        std::swap(Y[i], Y[maxRow]);

        if (std::abs(M[i][i]) < 1e-14 * std::max(1.0, std::abs(M[0][0]))) {
            return false;
        }

        for (int k = i + 1; k < nPar; ++k) {
            double factor = M[k][i] / M[i][i];
            Y[k] -= factor * Y[i];
            for (int j = i; j < nPar; ++j) {
                M[k][j] -= factor * M[i][j];
            }
        }
    }

    // Back-substitution
    for (int i = nPar - 1; i >= 0; --i) {
        double sum = Y[i];
        for (int j = i + 1; j < nPar; ++j) {
            sum -= M[i][j] * coeffs[j];
        }
        coeffs[i] = sum / M[i][i];
    }

    // Undo the channel scaling: A_k = A'_k / scale^k
    double sk = 1.0;
    for (int k = 0; k < nPar; ++k) {
        coeffs[k] /= sk;
        sk *= scale;
    }

    outCoeffs = coeffs;
    return true;
}

// Weighted energy calibration over the included, fitted peaks. Each point is
// weighted by 1 / (sigma_ch^2 * (dE/dch)^2 + sigma_E^2), with the slope taken
// from an unweighted first pass. With too few points the order is lowered to
// N-2, so one point stays spare and the RMS residual still checks the fit; with
// allowExact it is lowered only to N-1 (an exact fit, RMS 0). Linear is the floor.
bool fitCalibration(const std::vector<TrackFitPeakResult> &peaks,
                    int requestedOrder,
                    std::vector<double> &outCoeffs,
                    int &outUsed,
                    int &outOrder,
                    bool allowExact = false)
{
    std::vector<double> chs, ens, chErr, enErr;
    for (const auto &res : peaks) {
        if (res.isIncluded && res.fittedCentroid > 0.0 && res.refEnergy > 0.0) {
            chs.push_back(res.fittedCentroid);
            ens.push_back(res.refEnergy);
            chErr.push_back(std::max(0.02, res.centroidErr > 0.0 ? res.centroidErr : 0.05));
            enErr.push_back(std::max(0.0, res.refEnergyErr));
        }
    }
    const int N = static_cast<int>(chs.size());
    outUsed = N;
    outOrder = std::min(requestedOrder, std::max(1, N - (allowExact ? 1 : 2)));
    if (N < 2) return false;

    std::vector<double> seed;
    if (!solvePolynomial(chs, ens, outOrder, seed)) return false;

    std::vector<double> w(N, 1.0);
    for (int i = 0; i < N; ++i) {
        double slope = 0.0, cp = 1.0;
        for (int k = 1; k < static_cast<int>(seed.size()); ++k) {
            slope += k * seed[k] * cp;
            cp *= chs[i];
        }
        const double sE = slope * chErr[i];
        w[i] = 1.0 / std::max(1e-8, sE * sE + enErr[i] * enErr[i]);
    }
    return solvePolynomial(chs, ens, outOrder, outCoeffs, &w);
}

void evaluateResiduals(std::vector<TrackFitPeakResult> &peaks,
                       const std::vector<double> &coeffs,
                       double &outRmsResidualKeV)
{
    const int nPar = static_cast<int>(coeffs.size());
    double sumSqRes = 0.0;
    int evaluatedCount = 0;

    for (auto &res : peaks) {
        if (res.fittedCentroid > 0.0) {
            double c = res.fittedCentroid;
            double eCalc = 0.0;
            double cp = 1.0;
            for (int p = 0; p < nPar; ++p) {
                eCalc += coeffs[p] * cp;
                cp *= c;
            }
            res.calcEnergy = eCalc;
            res.residualEnergy = eCalc - res.refEnergy;

            double slopeAtCh = (nPar > 1) ? coeffs[1] : 1.0;
            if (nPar > 2) slopeAtCh += 2.0 * coeffs[2] * c;
            if (nPar > 3) slopeAtCh += 3.0 * coeffs[3] * c * c;
            res.fwhmEnergy = std::abs(slopeAtCh * res.fwhmChannel);

            if (res.isIncluded) {
                sumSqRes += res.residualEnergy * res.residualEnergy;
                evaluatedCount++;
            }
        } else {
            res.calcEnergy = 0.0;
            res.residualEnergy = 0.0;
            res.fwhmEnergy = 0.0;
        }
    }

    outRmsResidualKeV = (evaluatedCount > 0) ? std::sqrt(sumSqRes / evaluatedCount) : 0.0;
}

void fitFwhmRelation(const std::vector<TrackFitPeakResult> &peaks,
                     double &outIntercept, double &outSlope)
{
    outIntercept = 0.0;
    outSlope = 0.0;
    double sumX = 0.0, sumY = 0.0, sumXX = 0.0, sumXY = 0.0;
    int fwhmPts = 0;
    for (const auto &res : peaks) {
        if (res.isIncluded && res.fwhmEnergy > 0.1 && res.refEnergy > 0.0) {
            sumX += res.refEnergy;
            sumY += res.fwhmEnergy;
            sumXX += res.refEnergy * res.refEnergy;
            sumXY += res.refEnergy * res.fwhmEnergy;
            fwhmPts++;
        }
    }
    if (fwhmPts >= 2) {
        double denom = fwhmPts * sumXX - sumX * sumX;
        if (std::abs(denom) > 1e-9) {
            outSlope = (fwhmPts * sumXY - sumX * sumY) / denom;
            outIntercept = (sumY - outSlope * sumX) / fwhmPts;
        }
    }
}

QString formatEquation(const std::vector<double> &coeffs, int order, int pointCount)
{
    const int nPar = static_cast<int>(coeffs.size());
    QString eqStr = "<b>Energy Calibration:</b> <span style='color:#00ffff;'>E(ch) = ";
    for (int p = 0; p < nPar; ++p) {
        if (p > 0) eqStr += (coeffs[p] >= 0 ? " + " : " - ");
        else if (coeffs[p] < 0) eqStr += "-";
        double absVal = std::abs(coeffs[p]);
        eqStr += QString::number(absVal, 'g', 6);
        if (p == 1) eqStr += "&middot;ch";
        else if (p == 2) eqStr += "&middot;ch&sup2;";
        else if (p == 3) eqStr += "&middot;ch&sup3;";
    }
    eqStr += QString("</span> &nbsp; (Order %1 fit across %2 points)").arg(order).arg(pointCount);
    return eqStr;
}

// Explains a lowered order or an exact fit (empty when neither applies).
QString orderNote(int requestedOrder, int order, int pointCount, bool allowExact)
{
    const bool isDark = Design::getDialogBackgroundColor().lightness() < 128;
    const QString warnColor = isDark ? "#f0c674" : "#b45309";
    QString text;
    if (!allowExact && order < requestedOrder && order + 1 <= pointCount - 1) {
        text = QString("Order lowered to %1 so that one of the %2 points stays spare to check the fit. "
                       "Tick <i>Allow exact fit</i> to use order %3.")
                   .arg(order).arg(pointCount).arg(order + 1);
    } else if (pointCount >= 2 && order == pointCount - 1) {
        text = QString("Exact fit: %1 points for %2 coefficients, so the RMS residual is 0 and does not check the calibration.")
                   .arg(pointCount).arg(order + 1);
    }
    if (text.isEmpty()) return text;
    return QString("<br><span style='color:%1;'>%2</span>").arg(warnColor, text);
}

} // namespace TrackFitMath

//==============================================================================
// TrackFitInspectionDialog Implementation
//==============================================================================
TrackFitInspectionDialog::TrackFitInspectionDialog(const std::vector<TrackFitPeakResult> &peakResults,
                                                   int polyOrder,
                                                   bool allowExactFit,
                                                   QWidget *parent)
    : QDialog(parent),
      m_peaks(peakResults),
      m_polyOrder(std::max(1, std::min(3, polyOrder))),
      m_allowExactFit(allowExactFit),
      m_rmsResidual(0.0),
      m_fwhmIntercept(0.0),
      m_fwhmSlope(0.0),
      m_accepted(false)
{
    setWindowTitle("AutoTrace - Visual Fit Inspection (Xtrackn)");
    resize(1180, 800);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(12, 12, 12, 12);

    // 1. Top Header Bar
    QGroupBox *headerBox = new QGroupBox("Inspection && Recalibration", this);
    QHBoxLayout *headerLayout = new QHBoxLayout(headerBox);
    headerLayout->setContentsMargins(10, 8, 10, 8);

    m_lblSummary = new QLabel(headerBox);
    headerLayout->addWidget(m_lblSummary);

    headerLayout->addStretch(1);

    QLabel *lblOrder = new QLabel("Polynomial Order:", headerBox);
    m_comboPolyOrder = new QComboBox(headerBox);
    m_comboPolyOrder->addItems({"Order 1 (Linear)", "Order 2 (Quadratic)", "Order 3 (Cubic)"});
    m_comboPolyOrder->setCurrentIndex(m_polyOrder - 1);
    connect(m_comboPolyOrder, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &TrackFitInspectionDialog::onPolyOrderChanged);

    headerLayout->addWidget(lblOrder);
    headerLayout->addWidget(m_comboPolyOrder);
    headerLayout->addSpacing(15);

    QLabel *lblTip = new QLabel("💡 <i>Click any tile to toggle Include/Exclude</i>", headerBox);
    lblTip->setStyleSheet(QString("color: %1;").arg(Design::getDialogAccentColor().name()));
    headerLayout->addWidget(lblTip);

    mainLayout->addWidget(headerBox);

    // 2. Center Scroll Area with Grid of Tiles
    QScrollArea *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    QWidget *gridContainer = new QWidget(scrollArea);
    gridContainer->setStyleSheet(QString("background-color: %1;").arg(Design::getDialogBackgroundColor().name()));
    QGridLayout *gridLayout = new QGridLayout(gridContainer);
    gridLayout->setSpacing(10);
    gridLayout->setContentsMargins(10, 10, 10, 10);

    const int numPeaks = static_cast<int>(m_peaks.size());
    const int cols = 3;
    m_tiles.resize(numPeaks, nullptr);

    for (int i = 0; i < numPeaks; ++i) {
        PeakFitTileWidget *tile = new PeakFitTileWidget(i, true, gridContainer);
        tile->setMinimumSize(340, 220);
        tile->setPeakData(m_peaks[i], i);
        connect(tile, &PeakFitTileWidget::tileClicked, this, &TrackFitInspectionDialog::onTileClicked);
        gridLayout->addWidget(tile, i / cols, i % cols);
        m_tiles[i] = tile;
    }

    gridContainer->setLayout(gridLayout);
    scrollArea->setWidget(gridContainer);
    mainLayout->addWidget(scrollArea, 1);

    // 3. Bottom Footer Bar: Equation & Buttons
    QGroupBox *footerBox = new QGroupBox("Calibration Results", this);
    QVBoxLayout *footerLayout = new QVBoxLayout(footerBox);
    footerLayout->setContentsMargins(10, 8, 10, 8);
    footerLayout->setSpacing(6);

    QHBoxLayout *eqRow = new QHBoxLayout();
    m_lblEquation = new QLabel(footerBox);
    const QFont inspDlgFont = Design::getDialogFont();
    const int inspPt = inspDlgFont.pointSize() > 0 ? inspDlgFont.pointSize() : 11;
    m_lblRms = new QLabel(footerBox);
    m_lblRms->setFont(inspDlgFont);
    m_lblRms->setStyleSheet(QString("font-weight: bold; color: #4ec9b0; font-family: \"%1\"; font-size: %2pt;")
        .arg(inspDlgFont.family()).arg(inspPt));
    eqRow->addWidget(m_lblEquation, 1);
    eqRow->addWidget(m_lblRms);
    footerLayout->addLayout(eqRow);

    QHBoxLayout *fwhmRow = new QHBoxLayout();
    m_lblFwhm = new QLabel(footerBox);
    fwhmRow->addWidget(m_lblFwhm);
    footerLayout->addLayout(fwhmRow);

    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->addStretch(1);

    QPushButton *btnAccept = new QPushButton("✓ Accept Calibration", footerBox);
    btnAccept->setDefault(true);
    connect(btnAccept, &QPushButton::clicked, this, &TrackFitInspectionDialog::onAcceptCalibration);

    QPushButton *btnClose = new QPushButton("Close / Return", footerBox);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);

    btnRow->addWidget(btnAccept);
    btnRow->addWidget(btnClose);
    footerLayout->addLayout(btnRow);

    mainLayout->addWidget(footerBox);

    // Initial calculation and UI update
    recalculateRegression();
}

void TrackFitInspectionDialog::onTileClicked(int peakIndex)
{
    if (peakIndex >= 0 && peakIndex < static_cast<int>(m_peaks.size())) {
        m_peaks[peakIndex].isIncluded = !m_peaks[peakIndex].isIncluded;
        recalculateRegression();
    }
}

void TrackFitInspectionDialog::onPolyOrderChanged(int orderIndex)
{
    m_polyOrder = orderIndex + 1;
    recalculateRegression();
}

void TrackFitInspectionDialog::onAcceptCalibration()
{
    m_accepted = true;
    accept();
}

void TrackFitInspectionDialog::recalculateRegression()
{
    int matchedCount = 0;
    for (const auto &res : m_peaks) {
        if (res.fittedCentroid > 0.0) matchedCount++;
    }

    int N = 0;
    int effectiveOrder = 1;
    const bool ok = TrackFitMath::fitCalibration(m_peaks, m_polyOrder, m_calibCoeffs, N, effectiveOrder,
                                                 m_allowExactFit);

    if (ok) {
        TrackFitMath::evaluateResiduals(m_peaks, m_calibCoeffs, m_rmsResidual);
        TrackFitMath::fitFwhmRelation(m_peaks, m_fwhmIntercept, m_fwhmSlope);

        m_lblEquation->setText(TrackFitMath::formatEquation(m_calibCoeffs, effectiveOrder, N) +
                               TrackFitMath::orderNote(m_polyOrder, effectiveOrder, N, m_allowExactFit));
        m_lblRms->setText(QString("RMS Residual: ±%1 keV").arg(m_rmsResidual, 0, 'f', 4));
        m_lblFwhm->setText(QString("<b>Resolution:</b> <i>FWHM(E) = %1 + %2 &middot; E (keV)</i>")
                              .arg(m_fwhmIntercept, 0, 'f', 3).arg(m_fwhmSlope, 0, 'g', 4));
    } else {
        m_calibCoeffs.clear();
        m_rmsResidual = 0.0;
        m_lblEquation->setText("<b>Energy Calibration:</b> <span style='color:#f48771;'>Need at least 2 valid included peaks.</span>");
        m_lblRms->setText("RMS Residual: -");
        m_lblFwhm->setText("<b>Resolution:</b> <i>FWHM(E) = -</i>");
    }

    m_lblSummary->setText(QString("<b>Fitted Peaks:</b> <span style='color:#4ec9b0;'>%1 / %2</span> matched &nbsp;|&nbsp; <b>Active in Fit:</b> <span style='color:#00ffff;'>%3</span>")
                              .arg(matchedCount).arg(m_peaks.size()).arg(N));

    updateHeaderAndTiles();
}

void TrackFitInspectionDialog::updateHeaderAndTiles()
{
    for (size_t i = 0; i < m_tiles.size() && i < m_peaks.size(); ++i) {
        if (m_tiles[i]) {
            m_tiles[i]->setPeakData(m_peaks[i], static_cast<int>(i));
        }
    }
}

//==============================================================================
// TrackFitDialog Constructor
//==============================================================================
TrackFitDialog::TrackFitDialog(QMainCanvas *mainCanvas,
                               TracknHistogram *activeHistogram,
                               int currentDetId,
                               QWidget *parent)
    : QDialog(parent),
      m_mainCanvas(mainCanvas),
      m_activeHist(activeHistogram),
      m_currentDetId(currentDetId),
      m_selectedPeakIndex(0)
{
    setWindowTitle("AutoTrace / TrackFit Calibration Manager (DT)");
    resize(1080, 720);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(12, 12, 12, 12);

    // --- Header Box: Target spectrum info & current status ---
    QGroupBox *headerBox = new QGroupBox("Target Spectrum && Calibration", this);
    QHBoxLayout *headerLayout = new QHBoxLayout(headerBox);
    headerLayout->setContentsMargins(10, 8, 10, 8);

    const int sel_i = m_mainCanvas ? m_mainCanvas->SelectedElement_i : 1;
    const int sel_j = m_mainCanvas ? m_mainCanvas->SelectedElement_j : 1;
    const int specIdx = m_mainCanvas ? m_mainCanvas->getCurrentSpectrumIndex() : 0;

    QString statusText = (m_activeHist && m_activeHist->IsCalibrated()) ? "CALIBRATED" : "UNCALIBRATED";

    const QFont dlgFont = Design::getDialogFont();
    const int pt = dlgFont.pointSize() > 0 ? dlgFont.pointSize() : 11;
    QLabel *lblPadInfo = new QLabel(
        QString("<b>Pad:</b> (%1, %2) &nbsp;|&nbsp; <b>Spectrum Index:</b> #%3 &nbsp;|&nbsp; <b>Current Status:</b> %4")
            .arg(sel_i).arg(sel_j).arg(specIdx).arg(statusText),
        headerBox);
    lblPadInfo->setFont(dlgFont);
    headerLayout->addWidget(lblPadInfo);
    headerLayout->addStretch(1);
    mainLayout->addWidget(headerBox);

    // --- Tab Widget ---
    QTabWidget *tabWidget = new QTabWidget(this);
    mainLayout->addWidget(tabWidget, 1);

    // =========================================================================
    // TAB 1: Table & Live Peak Inspector
    // =========================================================================
    QWidget *tabTable = new QWidget();
    QHBoxLayout *tabTableLayout = new QHBoxLayout(tabTable);
    tabTableLayout->setSpacing(10);
    tabTableLayout->setContentsMargins(8, 8, 8, 8);

    // Left pane: Controls & Table
    QWidget *leftPane = new QWidget(tabTable);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftPane);
    leftLayout->setSpacing(8);
    leftLayout->setContentsMargins(0, 0, 0, 0);

    // Controls box
    QGroupBox *controlsBox = new QGroupBox("Calibration Source && Search Settings", leftPane);
    QVBoxLayout *controlsLayout = new QVBoxLayout(controlsBox);
    controlsLayout->setSpacing(6);
    controlsLayout->setContentsMargins(8, 8, 8, 8);

    QHBoxLayout *row1 = new QHBoxLayout();
    QLabel *lblPreset = new QLabel("Source:", controlsBox);
    m_comboPreset = new QComboBox(controlsBox);
    m_comboPreset->setMinimumWidth(240);

    QPushButton *btnAddLine = new QPushButton("+ Add Line...", controlsBox);
    btnAddLine->setToolTip("Add custom gamma energy (keV)");
    QPushButton *btnRemoveLine = new QPushButton("- Remove Selected", controlsBox);

    row1->addWidget(lblPreset);
    row1->addWidget(m_comboPreset, 1);
    row1->addWidget(btnAddLine);
    row1->addWidget(btnRemoveLine);
    controlsLayout->addLayout(row1);

    QHBoxLayout *row2 = new QHBoxLayout();
    QLabel *lblGain = new QLabel("Initial Gain:", controlsBox);
    m_spinInitGain = new QDoubleSpinBox(controlsBox);
    m_spinInitGain->setRange(0.001, 100.0);
    m_spinInitGain->setDecimals(5);
    double initialGain = (m_activeHist && m_activeHist->IsCalibrated()) ? m_activeHist->GetCalibA1() : 0.50;
    m_spinInitGain->setValue(initialGain);
    m_spinInitGain->setFixedWidth(90);

    QLabel *lblOffset = new QLabel("Offset:", controlsBox);
    m_spinInitOffset = new QDoubleSpinBox(controlsBox);
    m_spinInitOffset->setRange(-1000.0, 1000.0);
    m_spinInitOffset->setDecimals(4);
    double initialOffset = (m_activeHist && m_activeHist->IsCalibrated()) ? m_activeHist->GetCalibA0() : 0.0;
    m_spinInitOffset->setValue(initialOffset);
    m_spinInitOffset->setFixedWidth(80);

    QPushButton *btnSeedFromAK = new QPushButton("Seed from AK", controlsBox);
    btnSeedFromAK->setToolTip(
        "Find the gain and offset by AK pattern matching of this line list against a peak search\n"
        "(AK's last search settings), then run Auto-Trace. Use it when the spectrum is uncalibrated\n"
        "or the current calibration is too far off for the search window.");

    QLabel *lblWindow = new QLabel("Window (±ch):", controlsBox);
    m_spinSearchWindow = new QSpinBox(controlsBox);
    m_spinSearchWindow->setRange(5, 200);
    m_spinSearchWindow->setValue(25);
    m_spinSearchWindow->setFixedWidth(65);

    QLabel *lblFitWidth = new QLabel("Fit Width:", controlsBox);
    m_spinFitWidth = new QDoubleSpinBox(controlsBox);
    m_spinFitWidth->setRange(1.2, 6.0);
    m_spinFitWidth->setSingleStep(0.2);
    m_spinFitWidth->setDecimals(1);
    m_spinFitWidth->setValue(2.5);
    m_spinFitWidth->setFixedWidth(65);

    QPushButton *btnRunAutoTrace = new QPushButton("▶ Auto-Trace && Fit", controlsBox);
    QPushButton *btnViewAllFits = new QPushButton("🔍 All Fits...", controlsBox);
    btnViewAllFits->setToolTip("Open dedicated visual inspection window showing all fitted peaks");

    row2->addWidget(lblGain);
    row2->addWidget(m_spinInitGain);
    row2->addSpacing(6);
    row2->addWidget(lblOffset);
    row2->addWidget(m_spinInitOffset);
    row2->addSpacing(4);
    row2->addWidget(btnSeedFromAK);
    row2->addSpacing(6);
    row2->addWidget(lblWindow);
    row2->addWidget(m_spinSearchWindow);
    row2->addSpacing(6);
    row2->addWidget(lblFitWidth);
    row2->addWidget(m_spinFitWidth);
    row2->addStretch(1);
    row2->addWidget(btnRunAutoTrace);
    row2->addSpacing(4);
    row2->addWidget(btnViewAllFits);
    controlsLayout->addLayout(row2);

    QHBoxLayout *row3 = new QHBoxLayout();
    QLabel *lblEngine = new QLabel("Fit Engine:", controlsBox);
    m_comboEngine = new QComboBox(controlsBox);
    m_comboEngine->addItem("Coupled (Xtrackn boundfit)");
    m_comboEngine->addItem("Independent peaks");
    m_comboEngine->setCurrentIndex(0);
    m_comboEngine->setToolTip(
        "Coupled: after the peaks are located, one global fit of all peak regions in which the peak\n"
        "positions follow a shared calibration polynomial and the widths a shared FWHM(E) curve\n"
        "(legacy Xtrackn boundfit, as used by AR). Strong peaks stabilise weak ones.\n"
        "Independent: each peak is fitted on its own (Gaussian + linear background).");
    row3->addWidget(lblEngine);
    row3->addWidget(m_comboEngine);
    row3->addStretch(1);
    controlsLayout->addLayout(row3);
    leftLayout->addWidget(controlsBox);

    // Table
    m_tablePeaks = new QTableWidget(leftPane);
    m_tablePeaks->setColumnCount(10);
    m_tablePeaks->setHorizontalHeaderLabels({
        "Use", "Ref (keV)", "Pred. Ch", "Centroid (ch)",
        "Err", "FWHM (keV)", "Area", "Recal (keV)", "ΔE (keV)", "Status"
    });
    m_tablePeaks->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tablePeaks->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tablePeaks->verticalHeader()->setVisible(false);
    m_tablePeaks->setSelectionBehavior(QAbstractItemView::SelectRows);
    leftLayout->addWidget(m_tablePeaks, 1);
    tabTableLayout->addWidget(leftPane, 6);

    // Right pane: Live Peak Inspector
    QGroupBox *inspectorBox = new QGroupBox("🔍 Live Peak Fit Inspector", tabTable);
    QVBoxLayout *inspectorLayout = new QVBoxLayout(inspectorBox);
    inspectorLayout->setSpacing(8);
    inspectorLayout->setContentsMargins(8, 8, 8, 8);

    m_inspectorTile = new PeakFitTileWidget(-1, false, inspectorBox);
    m_inspectorTile->setShowFooter(false);
    inspectorLayout->addWidget(m_inspectorTile, 1);

    m_lblInspectorDetails = new QLabel(inspectorBox);
    m_lblInspectorDetails->setFont(dlgFont);
    m_lblInspectorDetails->setStyleSheet(QString("background: %1; color: %2; border: 1px solid %3; padding: 6px; border-radius: 4px; font-family: \"%4\"; font-size: %5pt;")
        .arg(Design::getDialogBackgroundColor().name(),
             Design::getDialogTextColor().name(),
             Design::getDialogBackgroundColor().lighter(135).name(),
             dlgFont.family()).arg(pt));
    m_lblInspectorDetails->setWordWrap(true);
    inspectorLayout->addWidget(m_lblInspectorDetails);

    m_btnToggleInclude = new QPushButton("Toggle Exclude / Include Peak", inspectorBox);
    m_btnToggleInclude->setFont(dlgFont);
    inspectorLayout->addWidget(m_btnToggleInclude);

    tabTableLayout->addWidget(inspectorBox, 4);

    tabWidget->addTab(tabTable, "📋 Table && Live Inspector");

    // =========================================================================
    // TAB 2: Multi-Peak Fit Grid (Xtrackn View)
    // =========================================================================
    QWidget *tabGrid = new QWidget();
    QVBoxLayout *tabGridLayout = new QVBoxLayout(tabGrid);
    tabGridLayout->setSpacing(6);
    tabGridLayout->setContentsMargins(8, 8, 8, 8);

    m_lblGridSummary = new QLabel("All Fitted Peaks Grid (Xtrackn View) &mdash; Click any tile to toggle its inclusion in the calibration polynomial:", tabGrid);
    tabGridLayout->addWidget(m_lblGridSummary);

    m_gridScrollArea = new QScrollArea(tabGrid);
    m_gridScrollArea->setWidgetResizable(true);
    m_gridContainer = new QWidget(m_gridScrollArea);
    m_gridLayout = new QGridLayout(m_gridContainer);
    m_gridLayout->setSpacing(10);
    m_gridLayout->setContentsMargins(6, 6, 6, 6);
    m_gridScrollArea->setWidget(m_gridContainer);
    tabGridLayout->addWidget(m_gridScrollArea, 1);

    tabWidget->addTab(tabGrid, "👁 Multi-Peak Fit Grid (Xtrackn View)");

    // --- Regression Summary & Order Controls ---
    QGroupBox *summaryBox = new QGroupBox("Recalibration Results && Polynomial Equation", this);
    QVBoxLayout *summaryLayout = new QVBoxLayout(summaryBox);
    summaryLayout->setSpacing(5);
    summaryLayout->setContentsMargins(10, 8, 10, 8);

    QHBoxLayout *sumRow1 = new QHBoxLayout();
    QLabel *lblOrder = new QLabel("Polynomial Order:", summaryBox);
    m_comboPolyOrder = new QComboBox(summaryBox);
    m_comboPolyOrder->addItems({"1st Order (Linear: A0, A1)",
                                "2nd Order (Quadratic: A0, A1, A2)",
                                "3rd Order (Cubic: A0, A1, A2, A3)"});
    m_comboPolyOrder->setCurrentIndex(1); // Default to quadratic

    m_chkAllowExact = new QCheckBox("Allow exact fit", summaryBox);
    m_chkAllowExact->setFont(dlgFont);
    m_chkAllowExact->setToolTip(
        "With too few matched peaks the order is lowered to N-2, keeping one point spare so the\n"
        "RMS residual still checks the fit. Tick to allow order N-1 instead (an exact fit, RMS 0).");

    m_lblRmsResidual = new QLabel("RMS Residual: - keV", summaryBox);
    m_lblRmsResidual->setFont(dlgFont);

    sumRow1->addWidget(lblOrder);
    sumRow1->addWidget(m_comboPolyOrder);
    sumRow1->addSpacing(10);
    sumRow1->addWidget(m_chkAllowExact);
    sumRow1->addSpacing(20);
    sumRow1->addWidget(m_lblRmsResidual);
    sumRow1->addStretch(1);
    summaryLayout->addLayout(sumRow1);

    m_lblEquation = new QLabel("<b>Energy Calibration:</b> <i>Run Auto-Trace to compute calibration.</i>", summaryBox);
    summaryLayout->addWidget(m_lblEquation);

    m_lblFwhmEquation = new QLabel("<b>Energy Resolution (FWHM):</b> <i>FWHM(E) = -</i>", summaryBox);
    m_lblFwhmEquation->setFont(dlgFont);
    m_lblFwhmEquation->setStyleSheet(QString("color: %1; font-family: \"%2\"; font-size: %3pt;")
        .arg(Design::getDialogTextColor().name(), dlgFont.family()).arg(pt));
    summaryLayout->addWidget(m_lblFwhmEquation);

    mainLayout->addWidget(summaryBox);

    // --- Bottom Action Buttons ---
    QHBoxLayout *actionLayout = new QHBoxLayout();
    actionLayout->setSpacing(10);

    QPushButton *btnApplyActive = new QPushButton("✓ Apply to Active Spectrum", this);
    btnApplyActive->setFont(dlgFont);
    QPushButton *btnApplyAll = new QPushButton("Apply to All Open Spectra", this);
    btnApplyAll->setFont(dlgFont);
    QPushButton *btnSave = new QPushButton("Save...", this);
    btnSave->setFont(dlgFont);
    btnSave->setToolTip("Save calibrated parameters to a .cal or .mcal file.");

    QPushButton *btnClose = new QPushButton("Close", this);
    btnClose->setFont(dlgFont);

    actionLayout->addWidget(btnApplyActive);
    actionLayout->addWidget(btnApplyAll);
    actionLayout->addWidget(btnSave);
    actionLayout->addStretch(1);
    actionLayout->addWidget(btnClose);
    mainLayout->addLayout(actionLayout);

    // --- Connections ---
    connect(m_comboPreset, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &TrackFitDialog::onSourcePresetChanged);
    connect(btnAddLine, &QPushButton::clicked, this, &TrackFitDialog::onAddCustomLine);
    connect(btnRemoveLine, &QPushButton::clicked, this, &TrackFitDialog::onRemoveSelectedLine);
    connect(btnRunAutoTrace, &QPushButton::clicked, this, &TrackFitDialog::onAutoTraceClicked);
    connect(btnSeedFromAK, &QPushButton::clicked, this, &TrackFitDialog::onSeedFromAKClicked);
    connect(btnViewAllFits, &QPushButton::clicked, this, &TrackFitDialog::onViewAllFitsClicked);
    connect(m_comboPolyOrder, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &TrackFitDialog::onPolyOrderChanged);
    connect(m_chkAllowExact, &QCheckBox::toggled, this, [this](bool) { onPolyOrderChanged(0); });
    connect(m_tablePeaks, &QTableWidget::itemChanged, this, &TrackFitDialog::onTableItemChanged);
    connect(m_tablePeaks, &QTableWidget::itemSelectionChanged, this, &TrackFitDialog::onTableSelectionChanged);
    connect(m_btnToggleInclude, &QPushButton::clicked, this, &TrackFitDialog::onToggleCurrentInclude);
    connect(btnApplyActive, &QPushButton::clicked, this, &TrackFitDialog::onApplyActiveClicked);
    connect(btnApplyAll, &QPushButton::clicked, this, &TrackFitDialog::onApplyAllClicked);
    connect(btnSave, &QPushButton::clicked, this, &TrackFitDialog::onSaveClicked);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    // Predict channels with the spectrum's own (possibly non-linear) calibration until
    // the user, or the AK hand-off, sets an explicit gain / offset.
    m_seedFromHistCalib = (m_activeHist && m_activeHist->IsCalibrated());
    // Editing either value switches to the linear gain / offset seed and re-predicts channels
    // (existing fit results are kept).
    auto onSeedEdited = [this]() {
        m_seedFromHistCalib = false;
        for (auto &res : m_peakResults) res.expectedChannel = predictChannel(res.refEnergy);
        refreshTableDisplay();
    };
    connect(m_spinInitGain, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, onSeedEdited);
    connect(m_spinInitOffset, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, onSeedEdited);

    // Initialize presets
    initSourcePresets();
}

//==============================================================================
// initSourcePresets
//==============================================================================
void TrackFitDialog::initSourcePresets()
{
    // Standard sources from the shared catalog (CalibSources.h), then a trailing "Custom" entry.
    m_comboPreset->blockSignals(true);
    const auto &cat = calibSourceCatalog();
    for (int i = 0; i < static_cast<int>(cat.size()); ++i) {
        m_comboPreset->addItem(cat[i].label, i);
    }
    m_customPresetIndex = m_comboPreset->count();
    m_comboPreset->addItem("Custom / User-Defined...", m_customPresetIndex);

    // Default to 152Eu
    const int defaultIdx = std::max(0, findCalibSource("152Eu"));
    m_comboPreset->setCurrentIndex(defaultIdx);
    m_comboPreset->blockSignals(false);
    onSourcePresetChanged(defaultIdx);
}

//==============================================================================
// onSourcePresetChanged
//==============================================================================
// Loads a catalog source. Primary (strong, isolated) lines are enabled; the
// remaining lines are listed but unchecked. The Custom entry keeps the current list.
//==============================================================================
void TrackFitDialog::onSourcePresetChanged(int index)
{
    const auto &cat = calibSourceCatalog();
    if (index < 0 || index >= static_cast<int>(cat.size())) return;

    const CalibSource &src = cat[index];
    std::vector<ReferenceGamma> lines;
    for (const CalibLine &l : src.lines) {
        lines.push_back({l.energy, QString("%1 %2").arg(src.name).arg(l.energy, 0, 'f', 2), l.primary, l.uncertainty});
    }
    updateReferenceList(lines);
}

//==============================================================================
// setInitialCalibration / selectSourceByName / setCustomReferenceEnergies
//==============================================================================
// Seeding hooks used by the AK -> DT hand-off. Set the calibration first so the
// predicted channels shown in the table use it.
//==============================================================================
void TrackFitDialog::setInitialCalibration(double offset, double gain)
{
    m_seedFromHistCalib = false;
    m_spinInitOffset->blockSignals(true);
    m_spinInitGain->blockSignals(true);
    m_spinInitOffset->setValue(offset);
    m_spinInitGain->setValue(gain);
    m_spinInitOffset->blockSignals(false);
    m_spinInitGain->blockSignals(false);
    updateReferenceList(m_currentRefLines);
}

bool TrackFitDialog::selectSourceByName(const QString &name)
{
    const int idx = findCalibSource(name);
    if (idx < 0) return false;
    if (m_comboPreset->currentIndex() == idx) {
        onSourcePresetChanged(idx);
    } else {
        m_comboPreset->setCurrentIndex(idx);
    }
    return true;
}

void TrackFitDialog::setCustomReferenceEnergies(const std::vector<double> &energies)
{
    std::vector<ReferenceGamma> lines;
    for (double e : energies) {
        lines.push_back({e, QString("Custom %1").arg(e, 0, 'f', 2), true, 0.0});
    }
    std::sort(lines.begin(), lines.end(),
              [](const ReferenceGamma &a, const ReferenceGamma &b) { return a.energy < b.energy; });
    m_comboPreset->blockSignals(true);
    m_comboPreset->setCurrentIndex(m_customPresetIndex);
    m_comboPreset->blockSignals(false);
    updateReferenceList(lines);
}

//==============================================================================
// updateReferenceList
//==============================================================================
void TrackFitDialog::updateReferenceList(const std::vector<ReferenceGamma> &lines)
{
    m_currentRefLines = lines;
    m_peakResults.clear();

    for (const auto &ref : m_currentRefLines) {
        TrackFitPeakResult res;
        res.refEnergy = ref.energy;
        res.refEnergyErr = ref.uncertainty;
        res.isIncluded = ref.enabled;
        res.expectedChannel = predictChannel(ref.energy);
        res.status = "Pending";
        m_peakResults.push_back(res);
    }

    refreshTableDisplay();
    refreshGridTiles();
    updateInspectorView(0);
}

//==============================================================================
// onAddCustomLine
//==============================================================================
void TrackFitDialog::onAddCustomLine()
{
    bool ok = false;
    double energy = QInputDialog::getDouble(this, "Add Reference Gamma Line",
                                            "Gamma Energy (keV):", 500.0, 1.0, 20000.0, 2, &ok);
    if (!ok || energy <= 0.0) return;

    ReferenceGamma ref;
    ref.energy = energy;
    ref.label = QString("Custom %1").arg(energy, 0, 'f', 2);
    ref.enabled = true;

    m_currentRefLines.push_back(ref);
    std::sort(m_currentRefLines.begin(), m_currentRefLines.end(),
              [](const ReferenceGamma &a, const ReferenceGamma &b) { return a.energy < b.energy; });

    updateReferenceList(m_currentRefLines);
    m_comboPreset->setCurrentIndex(m_customPresetIndex); // Custom
}

//==============================================================================
// onRemoveSelectedLine
//==============================================================================
void TrackFitDialog::onRemoveSelectedLine()
{
    int row = m_tablePeaks->currentRow();
    if (row < 0 || row >= static_cast<int>(m_currentRefLines.size())) return;

    m_currentRefLines.erase(m_currentRefLines.begin() + row);
    updateReferenceList(m_currentRefLines);
    m_comboPreset->setCurrentIndex(m_customPresetIndex); // Custom
}

//==============================================================================
// refreshTableDisplay
//==============================================================================
void TrackFitDialog::refreshTableDisplay()
{
    m_tablePeaks->blockSignals(true);
    m_tablePeaks->setRowCount(static_cast<int>(m_peakResults.size()));

    for (int r = 0; r < static_cast<int>(m_peakResults.size()); ++r) {
        const auto &res = m_peakResults[r];

        // Column 0: Checkbox
        QTableWidgetItem *chkItem = new QTableWidgetItem();
        chkItem->setCheckState(res.isIncluded ? Qt::Checked : Qt::Unchecked);
        chkItem->setTextAlignment(Qt::AlignCenter);
        m_tablePeaks->setItem(r, 0, chkItem);

        // Column 1: Ref Energy (keV)
        QTableWidgetItem *itemRef = new QTableWidgetItem(QString::number(res.refEnergy, 'f', 2));
        itemRef->setTextAlignment(Qt::AlignCenter);
        itemRef->setFlags(itemRef->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 1, itemRef);

        // Column 2: Pred. Ch
        QTableWidgetItem *itemPred = new QTableWidgetItem(QString::number(res.expectedChannel, 'f', 1));
        itemPred->setTextAlignment(Qt::AlignCenter);
        itemPred->setFlags(itemPred->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 2, itemPred);

        // Column 3: Centroid (ch)
        QString cStr = (res.fittedCentroid > 0.0) ? QString::number(res.fittedCentroid, 'f', 2) : "-";
        QTableWidgetItem *itemCentroid = new QTableWidgetItem(cStr);
        itemCentroid->setTextAlignment(Qt::AlignCenter);
        itemCentroid->setFlags(itemCentroid->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 3, itemCentroid);

        // Column 4: Centroid Err
        QString errStr = (res.centroidErr > 0.0) ? QString::number(res.centroidErr, 'f', 3) : "-";
        QTableWidgetItem *itemErr = new QTableWidgetItem(errStr);
        itemErr->setTextAlignment(Qt::AlignCenter);
        itemErr->setFlags(itemErr->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 4, itemErr);

        // Column 5: FWHM (keV)
        QString fwhmStr = (res.fwhmEnergy > 0.0) ? QString::number(res.fwhmEnergy, 'f', 2) :
                          (res.fwhmChannel > 0.0) ? QString("%1 ch").arg(res.fwhmChannel, 0, 'f', 1) : "-";
        QTableWidgetItem *itemFwhm = new QTableWidgetItem(fwhmStr);
        itemFwhm->setTextAlignment(Qt::AlignCenter);
        itemFwhm->setFlags(itemFwhm->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 5, itemFwhm);

        // Column 6: Net Area
        QString areaStr = (res.netArea > 0.0) ? QString::number(res.netArea, 'f', 0) : "-";
        QTableWidgetItem *itemArea = new QTableWidgetItem(areaStr);
        itemArea->setTextAlignment(Qt::AlignCenter);
        itemArea->setFlags(itemArea->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 6, itemArea);

        // Column 7: Recalib (keV)
        QString calcStr = (res.calcEnergy > 0.0) ? QString::number(res.calcEnergy, 'f', 2) : "-";
        QTableWidgetItem *itemCalc = new QTableWidgetItem(calcStr);
        itemCalc->setTextAlignment(Qt::AlignCenter);
        itemCalc->setFlags(itemCalc->flags() & ~Qt::ItemIsEditable);
        m_tablePeaks->setItem(r, 7, itemCalc);

        // Column 8: Residual Delta E (keV)
        QString resStr = (res.fittedCentroid > 0.0 && res.calcEnergy > 0.0) ?
                             QString("%1%2").arg(res.residualEnergy >= 0 ? "+" : "").arg(res.residualEnergy, 0, 'f', 3) : "-";
        QTableWidgetItem *itemRes = new QTableWidgetItem(resStr);
        itemRes->setTextAlignment(Qt::AlignCenter);
        itemRes->setFlags(itemRes->flags() & ~Qt::ItemIsEditable);
        if (std::abs(res.residualEnergy) > 1.0) {
            itemRes->setForeground(QColor("#f48771"));
        } else if (res.fittedCentroid > 0.0) {
            itemRes->setForeground(QColor("#4ec9b0"));
        }
        m_tablePeaks->setItem(r, 8, itemRes);

        // Column 9: Status
        QTableWidgetItem *itemStat = new QTableWidgetItem(res.status);
        itemStat->setTextAlignment(Qt::AlignCenter);
        itemStat->setFlags(itemStat->flags() & ~Qt::ItemIsEditable);
        if (res.status.startsWith("✓")) {
            itemStat->setForeground(QColor("#4ec9b0"));
        } else if (res.status.contains("Low") || res.status.contains("Out") || res.status.contains("Shared")) {
            itemStat->setForeground(QColor("#f48771"));
        }
        m_tablePeaks->setItem(r, 9, itemStat);
    }

    m_tablePeaks->blockSignals(false);
}

//==============================================================================
// onTableSelectionChanged
//==============================================================================
void TrackFitDialog::onTableSelectionChanged()
{
    int row = m_tablePeaks->currentRow();
    if (row >= 0 && row < static_cast<int>(m_peakResults.size())) {
        updateInspectorView(row);
    }
}

//==============================================================================
// updateInspectorView
//==============================================================================
void TrackFitDialog::updateInspectorView(int row)
{
    const QFont dlgFont = Design::getDialogFont();
    const int pt = dlgFont.pointSize() > 0 ? dlgFont.pointSize() : 11;
    const QString textColor = Design::getDialogTextColor().name();

    if (row < 0 || row >= static_cast<int>(m_peakResults.size())) {
        m_inspectorTile->clearData();
        m_lblInspectorDetails->setFont(dlgFont);
        m_lblInspectorDetails->setText(QString("<div style='font-family:\"%1\"; font-size:%2pt; color:%3;'>No peak selected.</div>")
            .arg(dlgFont.family()).arg(pt).arg(textColor));
        return;
    }

    m_selectedPeakIndex = row;
    const auto &res = m_peakResults[row];
    m_inspectorTile->setPeakData(res, row);

    QString details = QString(
        "<div>"
        "<b>Peak:</b> %1 keV &nbsp;|&nbsp; <b>Status:</b> %2<br>"
        "<b>Predicted Ch:</b> %3 &nbsp;|&nbsp; <b>Fitted Centroid:</b> %4<br>"
        "<b>FWHM:</b> %5 keV (%6 ch) &nbsp;|&nbsp; <b>Net Area:</b> %7 counts<br>"
        "<b>Recalibrated Energy:</b> %8 keV &nbsp;|&nbsp; <b>Residual ΔE:</b> %9 keV"
        "</div>")
        .arg(res.refEnergy, 0, 'f', 2)
        .arg(res.status)
        .arg(res.expectedChannel, 0, 'f', 1)
        .arg(res.fittedCentroid > 0 ? QString("%1 ± %2").arg(res.fittedCentroid, 0, 'f', 2).arg(res.centroidErr, 0, 'f', 3) : "None")
        .arg(res.fwhmEnergy > 0 ? QString::number(res.fwhmEnergy, 'f', 2) : "-")
        .arg(res.fwhmChannel > 0 ? QString::number(res.fwhmChannel, 'f', 1) : "-")
        .arg(res.netArea > 0 ? QString::number(res.netArea, 'f', 0) : "-")
        .arg(res.calcEnergy > 0 ? QString::number(res.calcEnergy, 'f', 2) : "-")
        .arg(res.fittedCentroid > 0 ? QString("%1%2").arg(res.residualEnergy >= 0 ? "+" : "").arg(res.residualEnergy, 0, 'f', 3) : "-");

    m_lblInspectorDetails->setFont(dlgFont);
    m_lblInspectorDetails->setText(details);

    m_btnToggleInclude->setFont(dlgFont);
    if (res.isIncluded) {
        m_btnToggleInclude->setText(tr("Exclude This Peak From Fit"));
    } else {
        m_btnToggleInclude->setText(tr("Include This Peak In Fit"));
    }
}

//==============================================================================
// onToggleCurrentInclude
//==============================================================================
void TrackFitDialog::onToggleCurrentInclude()
{
    if (m_selectedPeakIndex >= 0 && m_selectedPeakIndex < static_cast<int>(m_peakResults.size())) {
        onTileClicked(m_selectedPeakIndex);
    }
}

//==============================================================================
// refreshGridTiles
//==============================================================================
void TrackFitDialog::refreshGridTiles()
{
    // Clear existing layout
    for (auto *tile : m_gridTiles) {
        m_gridLayout->removeWidget(tile);
        delete tile;
    }
    m_gridTiles.clear();

    const int nPeaks = static_cast<int>(m_peakResults.size());
    const int cols = 3; // 3 columns grid matching Xtrackn

    int includedCount = 0;
    for (int i = 0; i < nPeaks; ++i) {
        PeakFitTileWidget *tile = new PeakFitTileWidget(i, true, m_gridContainer);
        tile->setPeakData(m_peakResults[i], i);
        connect(tile, &PeakFitTileWidget::tileClicked, this, &TrackFitDialog::onTileClicked);

        int row = i / cols;
        int col = i % cols;
        m_gridLayout->addWidget(tile, row, col);
        m_gridTiles.push_back(tile);

        if (m_peakResults[i].isIncluded) includedCount++;
    }

    m_lblGridSummary->setText(
        QString("All Fitted Peaks Grid (Xtrackn View) &mdash; %1 peaks loaded (%2 included in fit). Click any tile to toggle:")
            .arg(nPeaks).arg(includedCount));
}

//==============================================================================
// onTileClicked
//==============================================================================
void TrackFitDialog::onTileClicked(int peakIndex)
{
    if (peakIndex < 0 || peakIndex >= static_cast<int>(m_peakResults.size())) return;

    m_peakResults[peakIndex].isIncluded = !m_peakResults[peakIndex].isIncluded;
    if (!m_peakResults[peakIndex].isIncluded) {
        m_peakResults[peakIndex].status = "Excluded";
    } else if (m_peakResults[peakIndex].fittedCentroid > 0.0) {
        m_peakResults[peakIndex].status = "✓ Matched";
    }

    refitCoupledAfterEdit();
    performPolynomialFit();
    storeSessionState();       // AT follows the Use selection
    refreshTableDisplay();
    updateInspectorView(peakIndex);

    // Update the specific tile in the grid
    if (peakIndex < static_cast<int>(m_gridTiles.size())) {
        m_gridTiles[peakIndex]->setPeakData(m_peakResults[peakIndex], peakIndex);
    }
}

//==============================================================================
// fitPeakAtChannel
//==============================================================================
// Independent fit of one peak (Gaussian + linear background) near expectedCh.
// expectedCh and every returned position are x-axis coordinates (bin b spans
// [b-1, b] on a 0..N axis, so its centre is b - 0.5).
//==============================================================================
bool TrackFitDialog::fitPeakAtChannel(double expectedCh, double searchTolCh, double fitWindowFwhm,
                                      TrackFitPeakResult &outRes)
{
    if (!m_activeHist) return false;

    const TAxis *ax = m_activeHist->GetXaxis();
    const int nBins = m_activeHist->GetNbinsX();
    const int minScan = std::max(1, ax->FindFixBin(expectedCh - searchTolCh));
    const int maxScan = std::min(nBins, ax->FindFixBin(expectedCh + searchTolCh));
    if (minScan >= maxScan) return false;

    // 1. Locate local maximum bin within search window
    int peakBin = minScan;
    double maxVal = m_activeHist->GetBinContent(peakBin);
    for (int b = minScan + 1; b <= maxScan; ++b) {
        double val = m_activeHist->GetBinContent(b);
        if (val > maxVal) {
            maxVal = val;
            peakBin = b;
        }
    }

    if (maxVal <= 0.0) return false;

    double leftVal = m_activeHist->GetBinContent(minScan);
    double rightVal = m_activeHist->GetBinContent(maxScan);
    double baseline = std::min(leftVal, rightVal);
    double amplitude = maxVal - baseline;
    if (amplitude < 5.0) return false;

    // 2. Estimate the peak width from its half-maximum crossings (above the window
    //    baseline), then size the fit window from it: half-width max(6, 1.5 * FitWidth * sigma).
    //    For sigma = 2.5 ch this is the historical fixed window.
    const double peakX = ax->GetBinCenter(peakBin);
    const double halfMax = baseline + 0.5 * amplitude;
    int lHm = peakBin, rHm = peakBin;
    while (lHm > 1 && m_activeHist->GetBinContent(lHm) > halfMax && peakBin - lHm < 200) --lHm;
    while (rHm < nBins && m_activeHist->GetBinContent(rHm) > halfMax && rHm - peakBin < 200) ++rHm;
    const double fwhmEst = std::clamp(static_cast<double>(rHm - lHm), 1.5, 120.0) * ax->GetBinWidth(peakBin);
    double initialSigma = fwhmEst / 2.354820;
    double halfFitWidth = std::max(6.0, fitWindowFwhm * initialSigma * 1.5);

    const double xLow = std::max(ax->GetXmin(), peakX - halfFitWidth);
    const double xHigh = std::min(ax->GetXmax(), peakX + halfFitWidth);
    if (xHigh - xLow < 6.0) return false;

    // Display slice: show 3 times more bins in the visual inspection dialog & inspector
    double halfDispWidth = halfFitWidth * 3.0;
    int dispLow = std::max(1, ax->FindFixBin(peakX - halfDispWidth));
    int dispHigh = std::min(nBins, ax->FindFixBin(peakX + halfDispWidth));

    outRes.fitStartBin = dispLow;
    outRes.fitEndBin = dispHigh;
    outRes.localCounts.clear();
    for (int b = dispLow; b <= dispHigh; ++b) {
        outRes.localCounts.push_back(m_activeHist->GetBinContent(b));
    }

    // 3. Construct TF1 Gaussian + linear background centered at the peak bin
    // Formula: [0]*exp(-0.5*((x-[1])/[2])^2) + [3] + [4]*(x-[1])
    // Parameter [3] is the baseline level directly AT centroid [1].
    TF1 gfit("trackfit_gaus", "[0]*exp(-0.5*((x-[1])/[2])^2) + [3] + [4]*(x-[1])", xLow, xHigh);
    const double ampLow = 0.0;
    const double ampHigh = std::max(10.0, maxVal * 2.5);
    gfit.SetParameter(0, std::clamp(amplitude, ampLow, ampHigh));
    gfit.SetParLimits(0, ampLow, ampHigh);

    gfit.SetParameter(1, std::clamp(peakX, xLow, xHigh));
    gfit.SetParLimits(1, xLow, xHigh);

    const double sigLow = 0.2;
    const double sigHigh = std::max(25.0, 4.0 * initialSigma);
    gfit.SetParameter(2, std::clamp(initialSigma, sigLow, sigHigh));
    gfit.SetParLimits(2, sigLow, sigHigh);

    const double bkgLow = 0.0;
    const double bkgHigh = std::max(10.0, std::max(maxVal, baseline * 2.0));
    gfit.SetParameter(3, std::clamp(baseline, bkgLow, bkgHigh));
    gfit.SetParLimits(3, bkgLow, bkgHigh);

    double initSlope = (rightVal - leftVal) / static_cast<double>(std::max(1, maxScan - minScan));
    const double maxSlopeMag = std::max<double>({ 2.0, maxVal * 0.05, std::abs(initSlope) * 1.5 });
    gfit.SetParameter(4, std::clamp(initSlope, -maxSlopeMag, maxSlopeMag));
    gfit.SetParLimits(4, -maxSlopeMag, maxSlopeMag);

    int fitStatus = m_activeHist->Fit(&gfit, "QRN0");
    if (fitStatus != 0) {
        // Fallback to pure Gaussian
        TF1 pureGaus("trackfit_pure_gaus", "gaus", xLow, xHigh);
        pureGaus.SetParameter(0, std::clamp(amplitude, ampLow, ampHigh));
        pureGaus.SetParameter(1, std::clamp(peakX, xLow, xHigh));
        pureGaus.SetParameter(2, std::clamp(initialSigma, sigLow, sigHigh));
        pureGaus.SetParLimits(2, sigLow, sigHigh);
        if (m_activeHist->Fit(&pureGaus, "QRN0") != 0) {
            return false;
        }
        outRes.fittedCentroid = pureGaus.GetParameter(1);
        outRes.centroidErr = pureGaus.GetParError(1);
        double sig = std::abs(pureGaus.GetParameter(2));
        outRes.fwhmChannel = sig * 2.354820;
        outRes.netArea = pureGaus.GetParameter(0) * sig * std::sqrt(2.0 * M_PI);
        outRes.netAreaErr = std::sqrt(std::max(1.0, outRes.netArea));
        outRes.fitAmplitude = pureGaus.GetParameter(0);
        outRes.fitSigma = sig;
        outRes.fitBaselineOffset = baseline;
        outRes.fitBaselineSlope = 0.0;
        return (outRes.fittedCentroid >= xLow && outRes.fittedCentroid <= xHigh);
    }

    outRes.fittedCentroid = gfit.GetParameter(1);
    outRes.centroidErr = gfit.GetParError(1);
    double sig = std::abs(gfit.GetParameter(2));
    outRes.fwhmChannel = sig * 2.354820;
    outRes.netArea = gfit.GetParameter(0) * sig * std::sqrt(2.0 * M_PI);
    outRes.netAreaErr = std::sqrt(std::max(1.0, outRes.netArea));

    outRes.fitAmplitude = gfit.GetParameter(0);
    outRes.fitSigma = sig;
    outRes.fitBaselineOffset = gfit.GetParameter(3);
    outRes.fitBaselineSlope = gfit.GetParameter(4);

    return (outRes.fittedCentroid >= xLow && outRes.fittedCentroid <= xHigh &&
            outRes.fwhmChannel > 0.8 && outRes.fwhmChannel < 50.0);
}

//==============================================================================
// predictChannel
//==============================================================================
// Expected x-axis position of a reference line: the spectrum's own calibration
// (inverted, so quadratic terms count) until an explicit gain / offset is set.
//==============================================================================
double TrackFitDialog::predictChannel(double energy) const
{
    if (m_seedFromHistCalib && m_activeHist && m_activeHist->IsCalibrated()) {
        return m_activeHist->EnergyToChannel(energy);
    }
    const double gain = m_spinInitGain->value();
    const double offset = m_spinInitOffset->value();
    return (gain > 1e-9) ? (energy - offset) / gain : 0.0;
}

//==============================================================================
// runTrace
//==============================================================================
// Pass 1: fit every enabled line near its predicted channel.
// Pass 2: re-predict missed lines from a linear fit of the found ones.
// Then, with the coupled engine, refit all found peaks together (boundfit),
// and fit the calibration polynomial. No dialogs; returns the matched count
// and sets `warning` when fewer than 2 peaks were found.
//==============================================================================
int TrackFitDialog::runTrace(QString &warning)
{
    warning.clear();
    m_lastCoupled = false;
    m_coupledFailure.clear();
    if (!m_activeHist) {
        warning = "No active spectrum loaded.";
        return 0;
    }

    const TAxis *ax = m_activeHist->GetXaxis();
    const double tolCh = m_spinSearchWindow->value();
    const double fitWidth = m_spinFitWidth->value();

    auto clearFit = [](TrackFitPeakResult &res) {
        res.fittedCentroid = 0.0;
        res.centroidErr = 0.0;
        res.fwhmChannel = 0.0;
        res.fwhmEnergy = 0.0;
        res.netArea = 0.0;
        res.netAreaErr = 0.0;
        res.calcEnergy = 0.0;
        res.residualEnergy = 0.0;
        res.localCounts.clear();
    };
    auto countMatched = [this]() {
        int n = 0;
        for (const auto &res : m_peakResults) {
            if (res.isIncluded && res.fittedCentroid > 0.0) n++;
        }
        return n;
    };
    // Two lines fitted to the same peak: only the line predicted closer to it keeps the fit.
    auto resolveSharedPeaks = [&]() {
        bool changed = true;
        while (changed) {
            changed = false;
            for (size_t i = 0; i < m_peakResults.size() && !changed; ++i) {
                auto &a = m_peakResults[i];
                if (!a.isIncluded || a.fittedCentroid <= 0.0) continue;
                for (size_t j = i + 1; j < m_peakResults.size(); ++j) {
                    auto &b = m_peakResults[j];
                    if (!b.isIncluded || b.fittedCentroid <= 0.0) continue;
                    const double sep = 0.5 * std::max(a.fwhmChannel, b.fwhmChannel);
                    if (std::abs(a.fittedCentroid - b.fittedCentroid) >= sep) continue;
                    auto &loser = (std::abs(a.fittedCentroid - a.expectedChannel) <=
                                   std::abs(b.fittedCentroid - b.expectedChannel)) ? b : a;
                    clearFit(loser);
                    loser.status = "Shared peak";
                    changed = true;
                    break;
                }
            }
        }
    };

    // Pass 1: Search around the predicted channels (highest bin within the window)
    for (auto &res : m_peakResults) {
        clearFit(res);
        res.expectedChannel = predictChannel(res.refEnergy);
        if (!res.isIncluded) {
            res.status = "Excluded";
            continue;
        }
        if (res.expectedChannel < ax->GetXmin() || res.expectedChannel > ax->GetXmax()) {
            res.status = "Out of Range";
            continue;
        }

        if (fitPeakAtChannel(res.expectedChannel, tolCh, fitWidth, res)) {
            res.status = "✓ Matched";
        } else {
            clearFit(res);
            res.status = "Low Counts";
        }
    }
    resolveSharedPeaks();

    // Pass 2: re-predict every line from the peaks found (quadratic with >= 4 of them) and
    // search again in a narrow window scaled to the peak width. This recovers missed lines
    // and lines that lost a shared peak, e.g. a weak line next to a strong one.
    int matchedCount = countMatched();
    if (matchedCount >= 2) {
        std::vector<double> chs, ens, fwhms, coeffs;
        for (const auto &res : m_peakResults) {
            if (res.isIncluded && res.fittedCentroid > 0.0) {
                chs.push_back(res.fittedCentroid);
                ens.push_back(res.refEnergy);
                fwhms.push_back(res.fwhmChannel);
            }
        }
        const int order = (matchedCount >= 4) ? 2 : 1;
        if (TrackFitMath::solvePolynomial(chs, ens, order, coeffs) && coeffs[1] > 0.0) {
            std::nth_element(fwhms.begin(), fwhms.begin() + fwhms.size() / 2, fwhms.end());
            const double fwhmTyp = fwhms[fwhms.size() / 2];
            const double pass2Tol = std::min(tolCh, std::max(3.0, 0.75 * fwhmTyp));
            auto invert = [&](double energy) {
                double ch = (energy - coeffs[0]) / coeffs[1];
                for (int it = 0; it < 20; ++it) {
                    double e = 0.0, de = 0.0, cp = 1.0;
                    for (int k = 0; k < static_cast<int>(coeffs.size()); ++k) {
                        e += coeffs[k] * cp;
                        if (k + 1 < static_cast<int>(coeffs.size())) de += (k + 1) * coeffs[k + 1] * cp;
                        cp *= ch;
                    }
                    if (std::abs(de) < 1e-12) break;
                    const double step = (e - energy) / de;
                    ch -= step;
                    if (std::abs(step) < 1e-6) break;
                }
                return ch;
            };

            for (auto &res : m_peakResults) {
                if (!res.isIncluded) continue;
                const double refinedCh = invert(res.refEnergy);
                if (refinedCh < ax->GetXmin() || refinedCh > ax->GetXmax()) continue;
                res.expectedChannel = refinedCh;
                TrackFitPeakResult trial = res;
                if (fitPeakAtChannel(refinedCh, pass2Tol, fitWidth, trial)) {
                    res = trial;
                    res.status = "✓ Matched";
                }
            }
            resolveSharedPeaks();
            matchedCount = countMatched();
        }
    }

    if (matchedCount < 2) {
        warning = QString("Only %1 peak(s) were successfully matched. At least 2 are required for calibration.\n"
                          "Try adjusting the Initial Gain or Search Window tolerance.")
                      .arg(matchedCount);
        m_engineNote.clear();
    } else if (m_comboEngine->currentIndex() == 0) {
        QString note;
        m_lastCoupled = runCoupledRefit(note);
        if (m_lastCoupled) {
            m_engineNote = "coupled fit";
        } else {
            m_coupledFailure = note;
            m_engineNote = "independent fits (coupled fit failed)";
        }
    } else {
        m_engineNote = "independent fits";
    }

    performPolynomialFit();
    storeSessionState();
    return matchedCount;
}

//==============================================================================
// runCoupledRefit
//==============================================================================
// Legacy Xtrackn boundfit, through the AR engine (RunByRunEngine::fitSpectrumBound):
// one Poisson-likelihood fit over all found peaks, in which the peak positions
// follow a shared inverse calibration polynomial, sigma^2 a shared linear
// function of energy, and each region has a flat (SNIP-shaped) background.
// Two passes: widths frozen, then released. The results replace the independent
// fits; on failure they are kept and `note` says why.
//==============================================================================
bool TrackFitDialog::runCoupledRefit(QString &note)
{
    std::vector<int> idx;
    for (int i = 0; i < static_cast<int>(m_peakResults.size()); ++i) {
        const auto &r = m_peakResults[i];
        if (r.isIncluded && r.fittedCentroid > 0.0 && r.fwhmChannel > 0.0) idx.push_back(i);
    }
    if (idx.size() < 2) {
        note = "fewer than 2 fitted peaks";
        return false;
    }
    if (idx.size() > 32) {
        note = QString("%1 peaks exceed the coupled fit's limit of 32").arg(idx.size());
        return false;
    }

    // The engine works on a plain vector in which element k is centred at k + 0.5.
    // Convert to / from x-axis coordinates (identical for the usual 0..N unit-width axis).
    const TAxis *ax = m_activeHist->GetXaxis();
    const double x0 = ax->GetXmin();
    const double bw = (ax->GetNbins() > 0) ? (ax->GetXmax() - x0) / ax->GetNbins() : 1.0;
    auto toVec = [&](double x) { return (x - x0) / bw; };
    auto toAxis = [&](double c) { return x0 + c * bw; };

    // Linear seed; its gain is the engine's nominal dispersion (the coupled fit
    // then solves for a relative gain near 1 plus offset / curvature).
    std::vector<double> chs, ens, lin;
    double maxFwhm = 0.0;
    for (int i : idx) {
        chs.push_back(toVec(m_peakResults[i].fittedCentroid));
        ens.push_back(m_peakResults[i].refEnergy);
        maxFwhm = std::max(maxFwhm, m_peakResults[i].fwhmChannel / bw);
    }
    if (!TrackFitMath::solvePolynomial(chs, ens, 1, lin) || lin[1] <= 0.0) {
        note = "could not seed the coupled fit";
        return false;
    }
    const double disp = lin[1];
    const double maxDrift = std::max(5.0, 2.0 * maxFwhm);

    std::vector<AnchorPeakDef> anchors;
    std::vector<double> expCh;
    for (size_t k = 0; k < idx.size(); ++k) {
        const auto &r = m_peakResults[idx[k]];
        AnchorPeakDef a;
        a.physicalEnergy = r.refEnergy;
        a.energyError = (r.refEnergyErr > 0.0) ? r.refEnergyErr : 0.05;
        a.initialChannel = chs[k];
        a.searchWindowCh = std::max(3.0, r.fwhmChannel / bw);
        a.minCounts = 5.0;
        a.expectedFwhmCh = std::max(1.0, r.fwhmChannel / bw);
        anchors.push_back(a);
        expCh.push_back(chs[k]);
    }

    // Same order rule as fitCalibration: quadratic needs a spare point unless an exact fit is allowed.
    const int order = m_comboPolyOrder->currentIndex() + 1;
    const size_t minForQuadratic = m_chkAllowExact->isChecked() ? 3 : 4;
    const bool useQuadratic = (order >= 2 && idx.size() >= minForQuadratic);

    RunCalibResult rr;
    const std::vector<double> spectrum = m_activeHist->GetBinData();
    const bool ok = RunByRunEngine::fitSpectrumBound(spectrum, anchors, expCh, expCh, useQuadratic,
                                                     disp, maxDrift, 1e9, rr);
    if (!ok || rr.fittedAnchors.size() != anchors.size()) {
        note = rr.failureReason.isEmpty() ? QString("coupled fit did not converge") : rr.failureReason;
        return false;
    }
    for (const auto &fa : rr.fittedAnchors) {
        if (fa.centroidCh <= 0.0 || fa.fwhmCh <= 0.0) {
            note = "coupled fit returned an empty peak";
            return false;
        }
    }

    for (size_t k = 0; k < idx.size(); ++k) {
        auto &r = m_peakResults[idx[k]];
        const FittedAnchor &fa = rr.fittedAnchors[k];
        r.fittedCentroid = toAxis(fa.centroidCh);
        r.centroidErr = fa.centroidErrCh * bw;
        r.fwhmChannel = fa.fwhmCh * bw;
        r.netArea = fa.area;
        r.netAreaErr = std::sqrt(std::max(1.0, fa.area + 2.0 * fa.background * fa.fwhmCh));
        r.fitAmplitude = fa.amplitude;
        r.fitSigma = r.fwhmChannel / 2.354820;
        r.fitBaselineOffset = fa.background;
        r.fitBaselineSlope = 0.0;
        r.status = "✓ Matched";
    }
    return true;
}

//==============================================================================
// refitCoupledAfterEdit
//==============================================================================
// After a peak is included / excluded or the order changes, redoes the coupled
// fit over the peaks now included (seeded by their current centroids), so the
// shared position and width model no longer feels an excluded line. Only when
// the Coupled engine is selected and a trace has produced fits.
//==============================================================================
void TrackFitDialog::refitCoupledAfterEdit()
{
    if (m_comboEngine->currentIndex() != 0 || m_engineNote.isEmpty()) return;
    QString note;
    m_lastCoupled = runCoupledRefit(note);
    if (m_lastCoupled) {
        m_coupledFailure.clear();
        m_engineNote = "coupled fit";
    } else {
        m_coupledFailure = note;
        m_engineNote = "coupled refit failed; previous fits kept";
        CommandPrompt::logWarning("DT", QString("Coupled refit failed (%1); keeping the previous peak fits.").arg(note));
    }
}

//==============================================================================
// storeSessionState
//==============================================================================
// Records the reference list (with the current include flags) and the trace
// settings, so AT can repeat this refit without a dialog (see CalibSources.h).
//==============================================================================
void TrackFitDialog::storeSessionState() const
{
    if (m_currentRefLines.empty()) return;   // never clear a session with an empty list
    CalibSession &session = calibSession();
    session.lines.clear();
    for (size_t i = 0; i < m_currentRefLines.size(); ++i) {
        const bool enabled = (i < m_peakResults.size()) ? m_peakResults[i].isIncluded : m_currentRefLines[i].enabled;
        session.lines.push_back({m_currentRefLines[i].energy, m_currentRefLines[i].uncertainty, enabled});
    }
    const int idx = m_comboPreset->currentIndex();
    const auto &cat = calibSourceCatalog();
    session.sourceName = (idx >= 0 && idx < m_customPresetIndex && idx < static_cast<int>(cat.size()))
                         ? cat[idx].name : QString();
    session.searchWindow = m_spinSearchWindow->value();
    session.fitWidth = m_spinFitWidth->value();
    session.polyOrder = m_comboPolyOrder->currentIndex() + 1;
    session.coupledFit = (m_comboEngine->currentIndex() == 0);
}

//==============================================================================
// onAutoTraceClicked
//==============================================================================
void TrackFitDialog::onAutoTraceClicked()
{
    if (!m_activeHist) {
        QMessageBox::warning(this, "AutoTrace", "No active spectrum loaded.");
        return;
    }

    QString warning;
    const int matchedCount = runTrace(warning);

    refreshTableDisplay();
    refreshGridTiles();
    updateInspectorView(m_selectedPeakIndex);

    if (!m_coupledFailure.isEmpty()) {
        CommandPrompt::logWarning("DT", QString("Coupled fit failed (%1); using independent peak fits.")
                                            .arg(m_coupledFailure));
    }
    if (!warning.isEmpty()) {
        QMessageBox::warning(this, "AutoTrace", warning);
    }

    // Automatically pop up the dedicated All-Fits Visual Inspection Dialog!
    if (matchedCount > 0) {
        onViewAllFitsClicked();
    }
}

//==============================================================================
// setReferenceLines / setTraceSettings / runAutomatic (AT)
//==============================================================================
void TrackFitDialog::setReferenceLines(const std::vector<ReferenceGamma> &lines, const QString &sourceName)
{
    const int idx = sourceName.isEmpty() ? -1 : findCalibSource(sourceName);
    m_comboPreset->blockSignals(true);
    m_comboPreset->setCurrentIndex(idx >= 0 ? idx : m_customPresetIndex);
    m_comboPreset->blockSignals(false);
    updateReferenceList(lines);
}

void TrackFitDialog::setTraceSettings(int searchWindow, double fitWidth, int polyOrder, bool coupledFit)
{
    m_spinSearchWindow->setValue(searchWindow);
    m_spinFitWidth->setValue(fitWidth);
    m_comboPolyOrder->blockSignals(true);
    m_comboPolyOrder->setCurrentIndex(std::clamp(polyOrder, 1, 3) - 1);
    m_comboPolyOrder->blockSignals(false);
    m_comboEngine->setCurrentIndex(coupledFit ? 0 : 1);
}

TrackFitAutoResult TrackFitDialog::runAutomatic()
{
    TrackFitAutoResult out;
    for (const auto &r : m_peakResults) {
        if (r.isIncluded) out.requested++;
    }

    QString warning;
    out.matched = runTrace(warning);
    out.engine = m_lastCoupled ? "coupled" : "independent";
    out.note = m_coupledFailure;

    if (!m_fitSuccess || m_calibCoeffs.empty()) {
        out.error = warning.isEmpty() ? QString("calibration polynomial fit failed") : warning.section('\n', 0, 0);
        return out;
    }
    for (const auto &r : m_peakResults) {
        if (r.isIncluded && r.fittedCentroid > 0.0) out.used++;
    }
    out.order = static_cast<int>(m_calibCoeffs.size()) - 1;
    out.rmsKeV = m_rmsResidualKeV;
    out.coeffs = m_calibCoeffs;

    // Unattended quality gates. With 3+ lines requested, at least 3 must be fitted so
    // the calibration is over-determined; and no line may sit more than half a FWHM
    // from its reference energy, which is what a wrong peak assignment looks like.
    if (out.requested >= 3 && out.used < 3) {
        out.error = QString("only %1 of %2 lines were fitted; at least 3 are needed to check the calibration")
                        .arg(out.used).arg(out.requested);
        return out;
    }
    if (out.used >= 3) {
        for (const auto &r : m_peakResults) {
            if (!r.isIncluded || r.fittedCentroid <= 0.0) continue;
            const double fwhm = (r.fwhmEnergy > 0.0) ? r.fwhmEnergy : 1.0;
            if (std::abs(r.residualEnergy) > 0.5 * fwhm) {
                out.error = QString("the %1 keV line is %2 keV off the fitted calibration (more than half its "
                                    "%3 keV FWHM): likely a wrong peak")
                                .arg(r.refEnergy, 0, 'f', 2).arg(r.residualEnergy, 0, 'f', 2).arg(fwhm, 0, 'f', 2);
                return out;
            }
        }
    }

    if (!applyToActiveSpectrum(false)) {
        out.error = "could not apply the calibration";
        return out;
    }
    out.ok = true;
    return out;
}

//==============================================================================
// onSeedFromAKClicked
//==============================================================================
// DT -> AK hand-off: pattern-match every line of the current list (checked or not;
// more lines make the match more distinctive) against a TSpectrum peak search, with
// the search settings last used in AK. An unambiguous match seeds the gain / offset
// directly; an ambiguous or 2-line match is shown first and used only on request.
// Auto-Trace then runs from the new seed.
//==============================================================================
void TrackFitDialog::onSeedFromAKClicked()
{
    if (!m_activeHist) return;

    const CalibSession &session = calibSession();
    AutoCalibParams params;
    for (const auto &l : m_currentRefLines) {
        if (l.energy > 0.0) params.energies.push_back(l.energy);
    }
    std::sort(params.energies.begin(), params.energies.end());
    params.energies.erase(std::unique(params.energies.begin(), params.energies.end()), params.energies.end());
    if (params.energies.size() < 2) {
        QMessageBox::warning(this, "Seed from AK", "The reference list needs at least 2 lines.");
        return;
    }
    params.minSlope      = session.minSlope;
    params.maxSlope      = session.maxSlope;
    params.maxOffset     = session.maxOffset;
    params.peakSigma     = session.peakSigma;
    params.peakThreshold = session.peakThreshold;

    AutoCalibMatch match;
    if (!AutoCalibDialog::matchPeaks(m_activeHist, params, match)) {
        QMessageBox::warning(this, "Seed from AK",
                             QString("AK found no match: %1\n\nThe seed is unchanged. Open AK to adjust the "
                                     "peak search or slope limits.").arg(match.error));
        return;
    }

    const QString found = QString("E = %1 + %2 * Ch, %3 of %4 lines matched (RMS %5 ch).")
                              .arg(match.a0, 0, 'f', 3).arg(match.a1, 0, 'f', 5)
                              .arg(match.matched).arg(match.linesInRange).arg(match.rmsCh, 0, 'f', 2);
    QString verdict = "unambiguous";
    if (!match.isUnambiguous()) {
        QString why;
        if (!match.isVerifiable()) {
            verdict = "unverified";
            why = "Only 2 lines matched, and 2 points always fit a straight line, so the match cannot be cross-checked.";
        } else {
            verdict = "ambiguous";
            why = QString("A different calibration (E = %1 + %2 * Ch) matches %3 lines, so this match is not "
                          "clearly the right one.")
                      .arg(match.runnerUpA0, 0, 'f', 3).arg(match.runnerUpA1, 0, 'f', 5).arg(match.runnerUpMatched);
        }
        const auto answer = QMessageBox::question(
            this, "Seed from AK",
            QString("AK found %1\n\n%2\n\nUse it as the seed and run Auto-Trace?").arg(found, why),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
    }

    setInitialCalibration(match.a0, match.a1);
    CommandPrompt::logInfo("DT", QString("Seeded from AK (%1): %2").arg(verdict, found));
    onAutoTraceClicked();
}

//==============================================================================
// onViewAllFitsClicked
//==============================================================================
void TrackFitDialog::onViewAllFitsClicked()
{
    int polyOrder = m_comboPolyOrder->currentIndex() + 1;
    TrackFitInspectionDialog dlg(m_peakResults, polyOrder, m_chkAllowExact->isChecked(), this);
    const bool accepted = (dlg.exec() == QDialog::Accepted);
    {
        // Take over the include flags and order; the order change must not trigger
        // a second coupled refit before the include flags are in place.
        QSignalBlocker block(m_comboPolyOrder);
        m_peakResults = dlg.getResults();
        m_comboPolyOrder->setCurrentIndex(dlg.getPolyOrder() - 1);
    }
    refitCoupledAfterEdit();
    storeSessionState();
    if (accepted) {
        performPolynomialFit();
        refreshTableDisplay();
        refreshGridTiles();
        updateInspectorView(m_selectedPeakIndex);

        if (dlg.isAccepted()) {
            onApplyActiveClicked();
        }
    } else {
        performPolynomialFit();
        refreshTableDisplay();
        refreshGridTiles();
        updateInspectorView(m_selectedPeakIndex);
    }
}

//==============================================================================
// performPolynomialFit
//==============================================================================
void TrackFitDialog::performPolynomialFit()
{
    const int reqOrder = m_comboPolyOrder->currentIndex() + 1; // 1, 2, or 3
    int N = 0;
    int order = 1;
    const bool allowExact = m_chkAllowExact->isChecked();
    const bool ok = TrackFitMath::fitCalibration(m_peakResults, reqOrder, m_calibCoeffs, N, order, allowExact);

    if (N < 2) {
        m_calibCoeffs.clear();
        m_lblEquation->setText("<b>Energy Calibration:</b> <i>Need at least 2 valid matched peaks.</i>");
        m_lblRmsResidual->setText("RMS Residual: -");
        m_lblFwhmEquation->setText("<b>Energy Resolution (FWHM):</b> <i>FWHM(E) = -</i>");
        m_fitSuccess = false;
        return;
    }

    if (!ok) {
        m_calibCoeffs.clear();
        m_lblEquation->setText("<span style='color:#f48771;'>Fit Error: Singular matrix.</span>");
        m_lblRmsResidual->setText("RMS Residual: -");
        m_lblFwhmEquation->setText("<b>Energy Resolution (FWHM):</b> <i>FWHM(E) = -</i>");
        m_fitSuccess = false;
        return;
    }

    m_fitSuccess = true;
    TrackFitMath::evaluateResiduals(m_peakResults, m_calibCoeffs, m_rmsResidualKeV);
    TrackFitMath::fitFwhmRelation(m_peakResults, m_fwhmIntercept, m_fwhmSlope);

    m_lblEquation->setText(TrackFitMath::formatEquation(m_calibCoeffs, order, N) +
                           TrackFitMath::orderNote(reqOrder, order, N, allowExact));
    QString rmsText = QString("RMS Residual: %1 keV").arg(m_rmsResidualKeV, 0, 'f', 4);
    if (!m_engineNote.isEmpty()) rmsText += QString("   (%1)").arg(m_engineNote);
    m_lblRmsResidual->setText(rmsText);
    m_lblFwhmEquation->setText(
        QString("<b>Energy Resolution (FWHM):</b> <i>FWHM(E) = %1 + %2 &middot; E (keV)</i>")
            .arg(m_fwhmIntercept, 0, 'f', 3).arg(m_fwhmSlope, 0, 'g', 4));
}

//==============================================================================
// onPolyOrderChanged
//==============================================================================
void TrackFitDialog::onPolyOrderChanged(int)
{
    refitCoupledAfterEdit();   // the coupled fit's position model follows the order
    performPolynomialFit();
    if (!m_peakResults.empty()) storeSessionState();
    refreshTableDisplay();
    refreshGridTiles();
    updateInspectorView(m_selectedPeakIndex);
}

//==============================================================================
// onTableItemChanged
//==============================================================================
void TrackFitDialog::onTableItemChanged(QTableWidgetItem *item)
{
    if (!item || item->column() != 0) return;
    int row = item->row();
    if (row < 0 || row >= static_cast<int>(m_peakResults.size())) return;

    bool checked = (item->checkState() == Qt::Checked);
    m_peakResults[row].isIncluded = checked;
    if (!checked) {
        m_peakResults[row].status = "Excluded";
    } else if (m_peakResults[row].fittedCentroid > 0.0) {
        m_peakResults[row].status = "✓ Matched";
    }

    refitCoupledAfterEdit();
    performPolynomialFit();
    storeSessionState();       // AT follows the Use selection
    refreshTableDisplay();
    refreshGridTiles();
    updateInspectorView(row);
}

//==============================================================================
// onApplyActiveClicked
//==============================================================================
void TrackFitDialog::onApplyActiveClicked()
{
    if (!applyToActiveSpectrum()) {
        QMessageBox::warning(this, "Apply Calibration", "No valid calibration parameters available to apply.");
    }
}

bool TrackFitDialog::applyToActiveSpectrum(bool logMessage)
{
    if (!m_fitSuccess || m_calibCoeffs.empty() || !m_activeHist) {
        return false;
    }

    CalibSegment seg;
    seg.maxChannel = 1e9;
    seg.coeffs = m_calibCoeffs;

    m_activeHist->SetSegmentedCalibration({seg});

    const int sel_i = m_mainCanvas->SelectedElement_i;
    const int sel_j = m_mainCanvas->SelectedElement_j;
    m_mainCanvas->renderPeakLabels(sel_i, sel_j);
    m_mainCanvas->renderPeakSearchLabels(sel_i, sel_j);
    m_mainCanvas->updateAxisStatusLabels();
    m_mainCanvas->getRootCanvas()->getCanvas()->Update();

    if (logMessage) {
        QString logMsg = QString("AutoTrace / TrackFit recalibration applied to pad (%1, %2): RMS error = %3 keV\n")
                             .arg(sel_i).arg(sel_j).arg(m_rmsResidualKeV, 0, 'f', 4);
        CommandPrompt::getInstance()->appendPlainText(logMsg);
        std::cout << logMsg.toStdString();
    }
    return true;
}

//==============================================================================
// onApplyAllClicked
//==============================================================================
void TrackFitDialog::onApplyAllClicked()
{
    if (!m_fitSuccess || m_calibCoeffs.empty()) {
        QMessageBox::warning(this, "Apply Calibration", "No valid calibration parameters available to apply.");
        return;
    }

    CalibSegment seg;
    seg.maxChannel = 1e9;
    seg.coeffs = m_calibCoeffs;

    for (int z = 1; z <= m_mainCanvas->maxElement_i; ++z) {
        for (int g = 1; g <= m_mainCanvas->maxElement_j; ++g) {
            TracknHistogram *h = dynamic_cast<TracknHistogram*>(m_mainCanvas->HijF[z][g]);
            if (!h) continue;
            h->SetSegmentedCalibration({seg});
            m_mainCanvas->renderPeakLabels(z, g);
            m_mainCanvas->renderPeakSearchLabels(z, g);
        }
    }

    m_mainCanvas->updateAxisStatusLabels();
    m_mainCanvas->getRootCanvas()->getCanvas()->Update();

    CommandPrompt::getInstance()->appendPlainText("AutoTrace / TrackFit calibration applied to all open spectra.\n");
    QMessageBox::information(this, "AutoTrace / TrackFit", "Calibration successfully applied to all open spectra.");
}

//==============================================================================
// onSaveClicked
//==============================================================================
void TrackFitDialog::onSaveClicked()
{
    if (!m_fitSuccess || m_calibCoeffs.empty()) {
        QMessageBox::warning(this, "Save Calibration", "No valid calibration parameters to save.");
        return;
    }

    QString remotePath;
    bool isRemote = false;
    QString savePath = NuFileDialog::getSaveFileName(
        this, "Save Calibration File", "trackfit_calibration.cal",
        "Calibration Table (*.cal);;GASP Multi-detector (*.mcal);;All Files (*)",
        nullptr, &remotePath, &isRemote, -1, false);   // existing files: SaveCalibrationWithPrompt asks
    if (savePath.isEmpty()) return;

    CalibDetector det;
    det.group = 1;
    det.detectorId = m_currentDetId;
    CalibSegment seg;
    seg.maxChannel = 1e9;
    seg.coeffs = m_calibCoeffs;
    det.segments.push_back(seg);

    QString summary;
    if (SaveCalibrationWithPrompt(this, savePath, remotePath, isRemote, {det}, &summary)) {
        const QString shown = isRemote ? remotePath : savePath;
        CommandPrompt::logInfo("DT", QString("Calibration file %1: %2.").arg(shown, summary));
        QMessageBox::information(this, "Save Calibration",
                                 QString("Calibration saved to:\n%1\n\n%2.").arg(shown, summary));
    }
}
