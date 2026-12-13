#include "RunByRunManager.h"
#include "canvas.h"
#include "Design.h"
#include "calib.h"
#include "tracknhistogram.h"

#include "TH1F.h"
#include "TF1.h"
#include "TLine.h"
#include "TFitResult.h"
#include "TVirtualPad.h"
#include "TLatex.h"
#include "TColor.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QSplitter>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QProgressBar>
#include <QFileDialog>
#include <QMessageBox>
#include "NuFileDialog.h"
#include <QThread>
#include <QTimer>
#include <QDir>
#include <QFileInfo>
#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QCollator>
#include <QToolTip>
#include <QMenu>
#include <QAction>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QEvent>
#include <QRegularExpression>
#include <QLocale>
#include <QTextStream>
#include <cmath>

//==============================================================================
// RunDownloadWorker Implementation
//==============================================================================
RunDownloadWorker::RunDownloadWorker(const std::vector<QString> &remotePaths,
                                     const std::vector<QString> &localPaths,
                                     QObject *parent)
    : QObject(parent), m_remotePaths(remotePaths), m_localPaths(localPaths)
{
}

void RunDownloadWorker::start()
{
    m_stopRequested.store(false);
    auto session = RemoteSession::globalSession();
    if (!session || !session->isConnected()) {
        emit allFinished(0, static_cast<int>(m_remotePaths.size()), false);
        return;
    }

    const int total = static_cast<int>(m_remotePaths.size());
    int success = 0;
    int fails = 0;

    for (int i = 0; i < total; ++i) {
        if (m_stopRequested.load()) {
            emit allFinished(success, fails, true);
            return;
        }

        const QString &remote = m_remotePaths[i];
        QString fName = QFileInfo(remote).fileName();

        emit runStarted(i, total, fName);

        QString cachedPath;
        QString err;
        bool ok = session->syncRemoteFileToCache(
            remote, cachedPath,
            [this, i, total](qint64 done, qint64 totalBytes) {
                emit runProgress(i, total, done, totalBytes);
            },
            &err,
            [this]() { return m_stopRequested.load(); },
            false,
            true
        );

        if (ok) {
            m_localPaths[i] = cachedPath;
            success++;
        } else {
            fails++;
        }

        emit runFinished(i, total, fName, ok, err);
    }

    emit allFinished(success, fails, m_stopRequested.load());
}

//==============================================================================
// DetectorDriftPlotWidget Implementation
//==============================================================================
DetectorDriftPlotWidget::DetectorDriftPlotWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void DetectorDriftPlotWidget::setData(int detectorId, const std::vector<DriftPlotPoint> &points)
{
    m_detectorId = detectorId;
    m_points = points;
    m_hoveredIndex = -1;
    update();
}

void DetectorDriftPlotWidget::clearData()
{
    m_detectorId = -1;
    m_points.clear();
    m_hoveredIndex = -1;
    update();
}

void DetectorDriftPlotWidget::setSmoothingEnabled(bool enabled)
{
    if (m_smoothingEnabled != enabled) {
        m_smoothingEnabled = enabled;
        update();
    }
}

void DetectorDriftPlotWidget::setSmoothingWindow(int window)
{
    if (m_smoothingWindow != window) {
        m_smoothingWindow = window;
        update();
    }
}

void DetectorDriftPlotWidget::setPreserveJumps(bool preserve)
{
    if (m_preserveJumps != preserve) {
        m_preserveJumps = preserve;
        update();
    }
}

void DetectorDriftPlotWidget::setJumpThreshold(double threshold)
{
    if (std::abs(m_jumpThreshold - threshold) > 1e-7) {
        m_jumpThreshold = threshold;
        update();
    }
}

void DetectorDriftPlotWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event);
    m_hoveredIndex = -1;
    QToolTip::hideText();
    update();
}

void DetectorDriftPlotWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_points.empty()) {
        m_hoveredIndex = -1;
        QWidget::mouseMoveEvent(event);
        return;
    }

    const int w = width();
    const int ml = 65, mr = 20;
    const double plotW = std::max(10.0, static_cast<double>(w - ml - mr));
    const int nPts = static_cast<int>(m_points.size());

    int closestIdx = -1;
    double minDx = 1e9;

    for (int i = 0; i < nPts; ++i) {
        double px = (nPts > 1) ? (ml + (static_cast<double>(i) / (nPts - 1)) * plotW)
                               : (ml + plotW / 2.0);
        double dx = std::abs(px - event->pos().x());
        if (dx < minDx) {
            minDx = dx;
            closestIdx = i;
        }
    }

    const double hoverTol = std::max(10.0, plotW / std::max(1.0, 2.0 * nPts));
    if (closestIdx >= 0 && minDx <= hoverTol) {
        if (m_hoveredIndex != closestIdx) {
            m_hoveredIndex = closestIdx;
            update();
        }

        const auto &pt = m_points[m_hoveredIndex];
        QString statusHtml;
        if (pt.isFallback) {
            statusHtml = QString("<font color='#ffa726'><b>Fallback from Run %1</b></font>").arg(pt.fallbackSourceRun);
        } else if (pt.isValid) {
            statusHtml = "<font color='#4caf50'><b>Fit Success</b></font>";
        } else if (pt.status == RunCalibStatus::BadChi2) {
            statusHtml = "<font color='#f57c00'><b>Requires Intervention (High &chi;&sup2;)</b></font>";
        } else {
            statusHtml = "<font color='#ef5350'><b>Failed / Uncalibrated</b></font>";
        }

        QString gainDetailsHtml;
        if (pt.isChunked && pt.hasRawGain) {
            double curFinalA1 = (m_smoothingEnabled && pt.hasSmoothedGain) ? pt.smoothedGain : pt.gain;
            gainDetailsHtml = QString("<b>Pass 1 Raw a1:</b> %1<br/>"
                                      "<b>Finalized a1:</b> <font color='#ffd54f'><b>%2</b></font>%3<br/>"
                                      "<b>Chunk:</b> #%4%5<br/>")
                                  .arg(pt.rawGain, 0, 'f', 6)
                                  .arg(curFinalA1, 0, 'f', 6)
                                  .arg(m_smoothingEnabled ? " <i>(smoothed)</i>" : "")
                                  .arg(pt.chunkId >= 0 ? QString::number(pt.chunkId) : "-")
                                  .arg(pt.isChunkBoundary ? " (Chunk Boundary)" : "");
        } else if (m_smoothingEnabled && pt.hasSmoothedGain) {
            gainDetailsHtml = QString("<b>Fitted Gain a1:</b> %1<br/>"
                                      "<b>Smoothed Gain a1:</b> <font color='#ffd54f'><b>%2</b></font><br/>")
                                  .arg(pt.isValid ? QString::number(pt.gain, 'f', 6) : "-")
                                  .arg(pt.smoothedGain, 0, 'f', 6);
        } else {
            gainDetailsHtml = QString("<b>Fitted Gain a1:</b> %1<br/>")
                                  .arg(pt.isValid ? QString::number(pt.gain, 'f', 6) : "-");
        }

        QString tip = QString("<b>Run #%1:</b> %2<br/>"
                             "<b>Detector:</b> #%3<br/>"
                             "<b>Nominal Dispersion:</b> %4 keV/ch<br/>"
                             "%5"
                             "<b>Reduced &chi;&sup2;/ndf:</b> %6<br/>"
                             "<b>Status:</b> %7<br/>"
                             "<span style='color:#90caf9;'><i>Double-click to inspect spectrum and peak fits</i></span>")
                         .arg(pt.runNumber)
                         .arg(pt.runFileName)
                         .arg(m_detectorId)
                         .arg(QString::number(pt.nominalGain, 'f', 3))
                         .arg(gainDetailsHtml)
                         .arg((pt.chi2ndf > 0.0) ? QString::number(pt.chi2ndf, 'f', 2) : "-")
                         .arg(statusHtml);

        QToolTip::showText(event->globalPos(), tip, this);
    } else {
        if (m_hoveredIndex != -1) {
            m_hoveredIndex = -1;
            QToolTip::hideText();
            update();
        }
    }

    QWidget::mouseMoveEvent(event);
}

void DetectorDriftPlotWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_points.empty()) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }

    const int w = width();
    const int ml = 65, mr = 20;
    const double plotW = std::max(10.0, static_cast<double>(w - ml - mr));
    const int nPts = static_cast<int>(m_points.size());

    int closestIdx = -1;
    double minDx = 1e9;

    for (int i = 0; i < nPts; ++i) {
        double px = (nPts > 1) ? (ml + (static_cast<double>(i) / (nPts - 1)) * plotW)
                               : (ml + plotW / 2.0);
        double dx = std::abs(px - event->pos().x());
        if (dx < minDx) {
            minDx = dx;
            closestIdx = i;
        }
    }

    if (closestIdx >= 0 && closestIdx < nPts) {
        emit runPointDoubleClicked(m_points[closestIdx].runIndex);
    }

    QWidget::mouseDoubleClickEvent(event);
}

void DetectorDriftPlotWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();

    // Background
    p.fillRect(rect(), QColor("#1e2227"));

    if (m_points.empty()) {
        p.setPen(QColor("#78909c"));
        p.setFont(QFont("Arial", 10));
        p.drawText(rect(), Qt::AlignCenter, tr("No drift data available. Load sequence runs above."));
        return;
    }

    const int ml = 65, mr = 20, mt = 22, mb = 28, gap = 24;
    const double availH = h - mt - mb - gap;
    if (availH < 40.0) return;

    const double subH = availH / 2.0;
    const QRectF rGain(ml, mt, w - ml - mr, subH);
    const QRectF rChi(ml, mt + subH + gap, w - ml - mr, subH);

    // Subplot backgrounds & frames
    p.fillRect(rGain, QColor("#14181c"));
    p.fillRect(rChi, QColor("#14181c"));
    p.setPen(QPen(QColor("#37474f"), 1));
    p.drawRect(rGain);
    p.drawRect(rChi);

    // Determine Gain & Chi2 ranges
    double minGain = 1e9, maxGain = -1e9;
    double minChi = 0.0, maxChi = 0.0;
    int validCount = 0;
    bool anyChunked = false;

    for (const auto &pt : m_points) {
        if (pt.isChunked) anyChunked = true;
        if (pt.isValid) {
            minGain = std::min(minGain, pt.gain);
            maxGain = std::max(maxGain, pt.gain);
            validCount++;
        }
        if (pt.isChunked && pt.hasRawGain) {
            minGain = std::min(minGain, pt.rawGain);
            maxGain = std::max(maxGain, pt.rawGain);
        }
        if (m_smoothingEnabled && pt.hasSmoothedGain) {
            minGain = std::min(minGain, pt.smoothedGain);
            maxGain = std::max(maxGain, pt.smoothedGain);
        }
        if (pt.chi2ndf > 0.0) {
            maxChi = std::max(maxChi, pt.chi2ndf);
        }
    }

    if (validCount == 0) {
        minGain = 0.0;
        maxGain = 1.0;
        maxChi = 5.0;
    } else {
        if (maxGain <= minGain || (maxGain - minGain) < 1e-6) {
            double center = (minGain > 0.0) ? minGain : 1.0;
            minGain = center * 0.95;
            maxGain = center * 1.05;
        } else {
            double span = maxGain - minGain;
            minGain -= span * 0.12;
            maxGain += span * 0.12;
        }
        maxChi = std::max(maxChi * 1.25, 2.5);
    }

    // Grid lines & labels for Gain (Top Plot)
    QFont tickFont("Monospace", 8);
    p.setFont(tickFont);

    const int numTicks = 3;
    for (int t = 0; t <= numTicks; ++t) {
        double frac = static_cast<double>(t) / numTicks;
        double y = rGain.bottom() - frac * rGain.height();
        double val = minGain + frac * (maxGain - minGain);

        p.setPen(QPen(QColor("#263238"), 1, Qt::DashLine));
        p.drawLine(QPointF(rGain.left(), y), QPointF(rGain.right(), y));

        p.setPen(QColor("#90a4ae"));
        p.drawText(QRectF(0, y - 8, ml - 6, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(val, 'f', 5));
    }

    // Grid lines & labels for Chi2/ndf (Bottom Plot)
    for (int t = 0; t <= numTicks; ++t) {
        double frac = static_cast<double>(t) / numTicks;
        double y = rChi.bottom() - frac * rChi.height();
        double val = minChi + frac * (maxChi - minChi);

        p.setPen(QPen(QColor("#263238"), 1, Qt::DashLine));
        p.drawLine(QPointF(rChi.left(), y), QPointF(rChi.right(), y));

        p.setPen(QColor("#90a4ae"));
        p.drawText(QRectF(0, y - 8, ml - 6, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(val, 'f', 2));
    }

    // Title for Gain Plot
    QFont titleFont("Arial", 9, QFont::Bold);
    p.setFont(titleFont);
    p.setPen(QColor("#81c784")); // Light green
    p.drawText(rGain.left() + 4, rGain.top() - 6,
               QString("Gain a1 — Detector #%1").arg(m_detectorId >= 0 ? QString::number(m_detectorId) : "-"));

    if (anyChunked && validCount > 1) {
        QFont legFont("Arial", 8, QFont::Bold);
        p.setFont(legFont);

        QString chunkLegend = m_smoothingEnabled
                                  ? QString("— Smoothed Chunked a1 (W=%1)").arg(m_smoothingWindow)
                                  : "— Finalized a1 (Chunked)";
        int chunkW = p.fontMetrics().horizontalAdvance(chunkLegend);

        QString rawLegend = "— Raw Pass 1 a1   ";
        int rawW = p.fontMetrics().horizontalAdvance(rawLegend);

        double legX = rGain.right() - chunkW - rawW - 4;
        p.setPen(QColor(76, 175, 80, 180));
        p.drawText(legX, rGain.top() - 6, rawLegend);

        p.setPen(QColor("#ffd54f"));
        p.drawText(legX + rawW, rGain.top() - 6, chunkLegend);
    } else if (m_smoothingEnabled && validCount > 1) {
        QFont legFont("Arial", 8, QFont::Bold);
        p.setFont(legFont);

        QString smoothLegend = QString("— Smoothed a1 (W=%1%2)")
                                   .arg(m_smoothingWindow)
                                   .arg(m_preserveJumps ? QString(", jumps > %1%").arg(m_jumpThreshold * 100.0, 0, 'f', 3) : "");
        int smoothW = p.fontMetrics().horizontalAdvance(smoothLegend);

        QString rawLegend = "— Raw a1   ";
        int rawW = p.fontMetrics().horizontalAdvance(rawLegend);

        double legX = rGain.right() - smoothW - rawW - 4;
        p.setPen(QColor(76, 175, 80, 180));
        p.drawText(legX, rGain.top() - 6, rawLegend);

        p.setPen(QColor("#ffd54f"));
        p.drawText(legX + rawW, rGain.top() - 6, smoothLegend);
    }

    // Title for Chi2 Plot
    p.setPen(QColor("#4fc3f7")); // Light cyan
    p.drawText(rChi.left() + 4, rChi.top() - 6, "Reduced \u03c7\u00b2 / ndf");

    if (validCount == 0) {
        p.setPen(QColor("#b0bec5"));
        p.setFont(QFont("Arial", 9, QFont::Normal));
        p.drawText(rGain, Qt::AlignCenter, tr("Calibration pending. Click 'Start Calibration' or double-click to test fit."));
        p.drawText(rChi, Qt::AlignCenter, tr("No \u03c7\u00b2 metrics calculated yet."));
    }

    const int nPts = static_cast<int>(m_points.size());
    const double plotW = rGain.width();

    auto getX = [&](int idx) -> double {
        if (nPts <= 1) return rGain.left() + plotW / 2.0;
        return rGain.left() + (static_cast<double>(idx) / (nPts - 1)) * plotW;
    };

    auto getYGain = [&](double val) -> double {
        double norm = (val - minGain) / (maxGain - minGain);
        return rGain.bottom() - norm * rGain.height();
    };

    auto getYChi = [&](double val) -> double {
        double norm = (val - minChi) / (maxChi - minChi);
        return rChi.bottom() - norm * rChi.height();
    };

    // Draw chunk boundary vertical dashed lines across rGain
    if (anyChunked && nPts > 1) {
        p.setPen(QPen(QColor("#37474f"), 1, Qt::DashLine));
        for (int i = 1; i < nPts; ++i) {
            if (m_points[i].isChunkBoundary) {
                double cx = (getX(i - 1) + getX(i)) / 2.0;
                p.drawLine(QPointF(cx, rGain.top()), QPointF(cx, rGain.bottom()));
            }
        }
    }

    // Draw connecting lines for Gain
    if (validCount > 1) {
        if (anyChunked) {
            // Draw Pass 1 raw Gain curve
            QPainterPath rawPath;
            bool inRawSeg = false;
            for (int i = 0; i < nPts; ++i) {
                const auto &pt = m_points[i];
                if (pt.hasRawGain) {
                    double px = getX(i);
                    double py = getYGain(pt.rawGain);
                    if (!inRawSeg) {
                        rawPath.moveTo(px, py);
                        inRawSeg = true;
                    } else {
                        rawPath.lineTo(px, py);
                    }
                } else {
                    inRawSeg = false;
                }
            }
            p.setPen(QPen(QColor(76, 175, 80, 140), 1.5));
            p.drawPath(rawPath);

            // Draw Finalized chunked Gain curve (breaking at hardware jumps)
            QPainterPath finalPath;
            bool inFinalSeg = false;
            for (int i = 0; i < nPts; ++i) {
                const auto &pt = m_points[i];
                if (pt.isValid) {
                    if (pt.isJumpBoundary && inFinalSeg) {
                        inFinalSeg = false; // Break path across hardware jumps!
                    }
                    double px = getX(i);
                    double curGain = (m_smoothingEnabled && pt.hasSmoothedGain) ? pt.smoothedGain : pt.gain;
                    double py = getYGain(curGain);
                    if (!inFinalSeg) {
                        finalPath.moveTo(px, py);
                        inFinalSeg = true;
                    } else {
                        finalPath.lineTo(px, py);
                    }
                } else {
                    inFinalSeg = false;
                }
            }
            p.setPen(QPen(QColor("#ffd54f"), 2.5)); // Amber/gold finalized curve
            p.drawPath(finalPath);
        } else {
            // Normal (Pass 1) Gain curve
            QPainterPath gainPath;
            bool inSegment = false;
            for (int i = 0; i < nPts; ++i) {
                const auto &pt = m_points[i];
                if (pt.isValid) {
                    double px = getX(i);
                    double py = getYGain(pt.gain);
                    if (!inSegment) {
                        gainPath.moveTo(px, py);
                        inSegment = true;
                    } else {
                        gainPath.lineTo(px, py);
                    }
                } else {
                    inSegment = false;
                }
            }
            p.setPen(QPen(QColor(76, 175, 80, m_smoothingEnabled ? 140 : 255), m_smoothingEnabled ? 1.5 : 2.0));
            p.drawPath(gainPath);

            // Draw smoothed Gain curve
            if (m_smoothingEnabled) {
                QPainterPath smoothPath;
                bool inSmoothSeg = false;
                for (int i = 0; i < nPts; ++i) {
                    const auto &pt = m_points[i];
                    if (pt.hasSmoothedGain) {
                        if (pt.isJumpBoundary && inSmoothSeg) {
                            inSmoothSeg = false; // Break path across hardware jumps!
                        }
                        double px = getX(i);
                        double py = getYGain(pt.smoothedGain);
                        if (!inSmoothSeg) {
                            smoothPath.moveTo(px, py);
                            inSmoothSeg = true;
                        } else {
                            smoothPath.lineTo(px, py);
                        }
                    } else {
                        inSmoothSeg = false;
                    }
                }
                p.setPen(QPen(QColor("#ffd54f"), 2.5)); // Amber/gold smooth curve
                p.drawPath(smoothPath);
            }
        }

        // Draw connecting lines for Chi2
        QPainterPath chiPath;
        bool inSegment = false;
        for (int i = 0; i < nPts; ++i) {
            const auto &pt = m_points[i];
            if (pt.isValid) {
                double px = getX(i);
                double py = getYChi(pt.chi2ndf);
                if (!inSegment) {
                    chiPath.moveTo(px, py);
                    inSegment = true;
                } else {
                    chiPath.lineTo(px, py);
                }
            } else {
                inSegment = false;
            }
        }
        p.setPen(QPen(QColor("#00e5ff"), 2));
        p.drawPath(chiPath);
    }

    // Hover crosshair line
    if (m_hoveredIndex >= 0 && m_hoveredIndex < nPts) {
        double hx = getX(m_hoveredIndex);
        p.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine));
        p.drawLine(QPointF(hx, rGain.top()), QPointF(hx, rChi.bottom()));
    }

    // Draw data points
    for (int i = 0; i < nPts; ++i) {
        const auto &pt = m_points[i];
        double px = getX(i);
        bool isHovered = (i == m_hoveredIndex);

        if (anyChunked) {
            // Draw raw Pass 1 dot
            if (pt.hasRawGain) {
                double pyRaw = getYGain(pt.rawGain);
                p.setPen(QPen(QColor(76, 175, 80, 200), 1.0));
                p.setBrush(QColor(76, 175, 80, 160));
                p.drawEllipse(QPointF(px, pyRaw), 3.0, 3.0);
            }

            // Draw finalized chunked dot
            QColor ptColor;
            if (pt.isValid) {
                ptColor = QColor("#ffd54f"); // Gold
            } else if (pt.status == RunCalibStatus::BadChi2) {
                ptColor = QColor("#f57c00");
            } else {
                ptColor = QColor("#ef5350");
            }

            double curGain = (m_smoothingEnabled && pt.hasSmoothedGain) ? pt.smoothedGain : pt.gain;
            double pyGain = pt.isValid ? getYGain(curGain) : (rGain.bottom() - 10.0);
            double rad = isHovered ? 6.0 : 4.0;
            p.setPen(QPen(ptColor.lighter(130), 1.5));
            p.setBrush(ptColor);
            p.drawEllipse(QPointF(px, pyGain), rad, rad);

            if (isHovered && pt.isValid) {
                p.setPen(QPen(QColor("#ffffff"), 2.0));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(px, pyGain), 7.5, 7.5);
            }
        } else {
            double rad = isHovered ? 6.0 : 4.0;
            QColor ptColor;
            if (pt.isFallback) {
                ptColor = QColor("#ffa726"); // Amber
            } else if (pt.isValid) {
                ptColor = QColor("#4caf50"); // Green
            } else if (pt.status == RunCalibStatus::BadChi2) {
                ptColor = QColor("#f57c00"); // Orange for Intervene
            } else {
                ptColor = QColor("#ef5350"); // Red for Fail
            }

            // Gain point
            double pyGain = pt.isValid ? getYGain(pt.gain) : (rGain.bottom() - 10.0);
            p.setPen(QPen(ptColor.lighter(130), 1.5));
            p.setBrush(ptColor);
            p.drawEllipse(QPointF(px, pyGain), rad, rad);

            // Highlight smoothed gain point when hovered
            if (m_smoothingEnabled && pt.hasSmoothedGain && isHovered) {
                double pySmooth = getYGain(pt.smoothedGain);
                p.setPen(QPen(QColor("#ffd54f"), 2.0));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(px, pySmooth), 6.5, 6.5);
            }
        }

        // Chi2 point
        QColor chiColor = pt.isValid ? QColor("#00e5ff") : QColor("#ef5350");
        double pyChi = (pt.chi2ndf > 0.0) ? getYChi(pt.chi2ndf) : (rChi.bottom() - 10.0);
        p.setPen(QPen(chiColor.lighter(130), 1.5));
        p.setBrush(chiColor);
        p.drawEllipse(QPointF(px, pyChi), isHovered ? 5.5 : 3.5, isHovered ? 5.5 : 3.5);
    }

    // X-axis Run ticks & labels at bottom of rChi
    p.setFont(tickFont);
    p.setPen(QColor("#78909c"));
    const int step = std::max(1, nPts / 12);
    for (int i = 0; i < nPts; i += step) {
        double px = getX(i);
        p.drawLine(QPointF(px, rChi.bottom()), QPointF(px, rChi.bottom() + 4));
        p.drawText(QRectF(px - 25, rChi.bottom() + 6, 50, 16), Qt::AlignCenter,
                   QString("R%1").arg(m_points[i].runNumber));
    }
}

//==============================================================================
// RunByRunManager Constructor & Destructor
//==============================================================================
RunByRunManager::RunByRunManager(QMainCanvas *mainCanvas, QWidget *parent)
    : QDialog(parent), m_mainCanvas(mainCanvas)
{
    setWindowTitle(tr("Run-by-Run Energy Calibration Manager (In-Beam Drift Alignment)"));
    resize(1120, 760);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    // Default reference anchors for in-beam HPGe arrays
    m_anchors = {
        { 238.97,  0.05, 239.0, 5.0, 25.0, 2.5 },
        { 511.00,  0.05, 511.0, 5.0, 20.0, 3.5 },
        { 1055.00, 0.10, 1055.0, 5.0, 20.0, 2.5 }
    };

    // Register custom types for Qt cross-thread queued signal delivery
    qRegisterMetaType<RunCalibResult>("RunCalibResult");
    qRegisterMetaType<RunCalibStatus>("RunCalibStatus");
    qRegisterMetaType<std::vector<RunCalibResult>>("std::vector<RunCalibResult>");

    discoverRuns();
    setupUI();
}

RunByRunManager::~RunByRunManager()
{
    cleanupDownloadThread();
    if (m_workerThread && m_workerThread->isRunning()) {
        if (m_engine) m_engine->requestStop();
        m_workerThread->quit();
        m_workerThread->wait(3000);
        m_workerThread->deleteLater();
    }
}

//==============================================================================
// discoverRuns
//==============================================================================
void RunByRunManager::discoverRuns()
{
    m_runFilePaths.clear();
    QString baseDir;
    QString currentFile;

    if (m_mainCanvas) {
        currentFile = m_mainCanvas->getCurrentSpectrumFile();
    }

    if (!currentFile.isEmpty() && QFile::exists(currentFile)) {
        baseDir = QFileInfo(currentFile).dir().path();
    } else if (QDir("seqRuns").exists()) {
        baseDir = "seqRuns";
    } else if (QDir("NuTrackN/seqRuns").exists()) {
        baseDir = "NuTrackN/seqRuns";
    } else {
        baseDir = QDir::currentPath();
    }

    QDir dir(baseDir);
    QString currentFileName = QFileInfo(currentFile).fileName();
    if (currentFileName.isEmpty()) currentFileName = "G0.0001";

    int lastDot = currentFileName.lastIndexOf('.');
    QString prefix = (lastDot > 0) ? currentFileName.left(lastDot + 1) : "G0.";
    m_commonPrefix = prefix;

    QStringList entries = dir.entryList(QDir::Files | QDir::Readable, QDir::NoSort);
    struct RunSortItem { QString path; int runNum; };
    std::vector<RunSortItem> foundRuns;

    for (const auto &entry : entries) {
        if (entry.startsWith(prefix, Qt::CaseInsensitive)) {
            QString rest = entry.mid(prefix.length());
            bool ok = false;
            int r = rest.toInt(&ok);
            if (ok) {
                foundRuns.push_back({dir.filePath(entry), r});
            }
        }
    }

    std::sort(foundRuns.begin(), foundRuns.end(), [](const RunSortItem &a, const RunSortItem &b) {
        return a.runNum < b.runNum;
    });

    for (const auto &item : foundRuns) {
        m_runFilePaths.push_back(item.path);
    }
}

//==============================================================================
// setupUI
//==============================================================================
void RunByRunManager::setupUI()
{
    const QFont dlgFont = Design::getDialogFont();
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(10, 10, 10, 10);

    // TOP: Setup Panel
    QGroupBox *grpSetup = new QGroupBox(tr("1. Run Sequence && Detector Configuration"), this);
    QGridLayout *setupGrid = new QGridLayout(grpSetup);
    setupGrid->setSpacing(6);

    // Runs Summary and Browse button
    m_lblRunsSummary = new QLabel(this);
    if (!m_runFilePaths.empty()) {
        m_lblRunsSummary->setText(tr("Found <b>%1</b> runs matching prefix '<b>%2</b>' in %3 (%4 to %5)")
                                      .arg(m_runFilePaths.size())
                                      .arg(m_commonPrefix)
                                      .arg(QFileInfo(m_runFilePaths.front()).dir().dirName())
                                      .arg(QFileInfo(m_runFilePaths.front()).fileName())
                                      .arg(QFileInfo(m_runFilePaths.back()).fileName()));
    } else {
        m_lblRunsSummary->setText(tr("<font color='red'>No sequence run files detected.</font>"));
    }
    setupGrid->addWidget(m_lblRunsSummary, 0, 0, 1, 3);

    QPushButton *btnBrowseRuns = new QPushButton(tr("📁 Browse Runs..."), this);
    connect(btnBrowseRuns, &QPushButton::clicked, this, &RunByRunManager::onBrowseRunsClicked);
    setupGrid->addWidget(btnBrowseRuns, 0, 3);

    // Spectrum Channel Length
    setupGrid->addWidget(new QLabel(tr("Spectrum Channels:"), this), 1, 0);
    m_comboChannelLength = new QComboBox(this);
    m_comboChannelLength->addItem("65536 (64k channels - HPGe standard)", 65536);
    m_comboChannelLength->addItem("16384 (16k channels)", 16384);
    m_comboChannelLength->addItem("8192 (8k channels)", 8192);
    m_comboChannelLength->addItem("4096 (4k channels)", 4096);
    m_comboChannelLength->addItem("2048 (2k channels)", 2048);
    setupGrid->addWidget(m_comboChannelLength, 1, 1);

    // Calibration Model & Drift Tolerance
    setupGrid->addWidget(new QLabel(tr("Calibration Model:"), this), 1, 2);
    QHBoxLayout *modelLayout = new QHBoxLayout();
    m_chkQuadratic = new QCheckBox(tr("Quadratic (a0 + a1*ch + a2*ch^2)"), this);
    m_chkQuadratic->setChecked(false); // Linear is standard for HPGe
    modelLayout->addWidget(m_chkQuadratic);

    m_spinDriftTolerance = new QDoubleSpinBox(this);
    m_spinDriftTolerance->setRange(2.0, 100.0);
    m_spinDriftTolerance->setValue(20.0);
    m_spinDriftTolerance->setSuffix(" ch");
    modelLayout->addWidget(new QLabel(tr("Max Drift:"), this));
    modelLayout->addWidget(m_spinDriftTolerance);
    setupGrid->addLayout(modelLayout, 1, 3);

    // Detector range
    setupGrid->addWidget(new QLabel(tr("Detector Range:"), this), 2, 0);
    QHBoxLayout *detLayout = new QHBoxLayout();
    m_spinDetStart = new QSpinBox(this);
    m_spinDetStart->setRange(0, 255);
    m_spinDetStart->setValue(0);
    m_spinDetEnd = new QSpinBox(this);
    m_spinDetEnd->setRange(0, 255);

    m_spinDetEnd->setValue(24);

    detLayout->addWidget(new QLabel(tr("From:"), this));
    detLayout->addWidget(m_spinDetStart);
    detLayout->addWidget(new QLabel(tr("To:"), this));
    detLayout->addWidget(m_spinDetEnd);
    setupGrid->addLayout(detLayout, 2, 1);

    setupGrid->addWidget(new QLabel(tr("Max \u03c7\u00b2/ndf:"), this), 2, 2);
    m_spinMaxChi2 = new QDoubleSpinBox(this);
    m_spinMaxChi2->setRange(0.5, 100.0);
    m_spinMaxChi2->setSingleStep(0.5);
    m_spinMaxChi2->setValue(5.0);
    m_spinMaxChi2->setDecimals(1);
    m_spinMaxChi2->setToolTip(tr("Maximum allowed reduced chi-square (\u03c7\u00b2/ndf) for automatic calibration acceptance. Fits exceeding this value will be flagged for review."));
    setupGrid->addWidget(m_spinMaxChi2, 2, 3);

    // Row 3: Nominal Dispersion (keV/ch)
    setupGrid->addWidget(new QLabel(tr("Nominal Dispersion:"), this), 3, 0);
    QHBoxLayout *dispLayout = new QHBoxLayout();
    m_spinDispersion = new QDoubleSpinBox(this);
    m_spinDispersion->setRange(0.0001, 100.0);
    m_spinDispersion->setDecimals(4);
    m_spinDispersion->setSingleStep(0.1);
    m_spinDispersion->setValue(1.0);
    m_spinDispersion->setSuffix(" keV/ch");
    m_spinDispersion->setToolTip(tr("Nominal dispersion of the run spectrum (e.g. 1.0 keV/ch or 0.5 keV/ch). Initial peak channels scale uniformly with this value."));
    connect(m_spinDispersion, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &RunByRunManager::onDispersionChanged);

    QPushButton *btnDisp10 = new QPushButton(tr("1.0 keV/ch"), this);
    btnDisp10->setToolTip(tr("Set nominal dispersion to standard 1.0 keV/ch"));
    connect(btnDisp10, &QPushButton::clicked, this, [this]() {
        if (m_spinDispersion) m_spinDispersion->setValue(1.0);
    });

    QPushButton *btnDisp05 = new QPushButton(tr("0.5 keV/ch"), this);
    btnDisp05->setToolTip(tr("Set nominal dispersion to 0.5 keV/ch (doubled channel numbers)"));
    connect(btnDisp05, &QPushButton::clicked, this, [this]() {
        if (m_spinDispersion) m_spinDispersion->setValue(0.5);
    });

    dispLayout->addWidget(m_spinDispersion);
    dispLayout->addWidget(btnDisp10);
    dispLayout->addWidget(btnDisp05);
    setupGrid->addLayout(dispLayout, 3, 1);

    QLabel *lblDispInfo = new QLabel(tr("<i>Initial search centroids scale as E / dispersion for all anchor lines</i>"), this);
    lblDispInfo->setStyleSheet("color: #78909c;");
    setupGrid->addWidget(lblDispInfo, 3, 2, 1, 2);

    // Row 4: file layout implied by the file size and the chosen channel length
    m_lblFileLayout = new QLabel(this);
    m_lblFileLayout->setWordWrap(true);
    setupGrid->addWidget(m_lblFileLayout, 4, 0, 1, 4);

    // A file of N spectra x L channels x 4 bytes cannot be told apart from one of 2N x L/2:
    // take the channel length from the canvas spectrum when it belongs to this run series
    // (its length was detected on import), then derive the detector count from the file size.
    if (!m_runFilePaths.empty()) {
        m_firstRunSize = QFileInfo(m_runFilePaths.front()).size();
        if (m_mainCanvas) {
            const QString canvasFile = m_mainCanvas->getCurrentSpectrumFile();
            const int canvasLen = m_mainCanvas->getCurrentSpectrumLength();
            const bool sameSeries = !canvasFile.isEmpty() &&
                QFileInfo(canvasFile).dir() == QFileInfo(m_runFilePaths.front()).dir() &&
                QFileInfo(canvasFile).fileName().startsWith(m_commonPrefix, Qt::CaseInsensitive);
            const int idx = sameSeries ? m_comboChannelLength->findData(canvasLen) : -1;
            if (idx >= 0) m_comboChannelLength->setCurrentIndex(idx);
        }
    }
    connect(m_comboChannelLength, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateDetectorRangeFromFileSize(); });
    updateDetectorRangeFromFileSize();

    mainLayout->addWidget(grpSetup);

    // MIDDLE: Anchors Table & Configuration
    QGroupBox *grpAnchors = new QGroupBox(tr("2. In-Beam Anchor Lines (Centroid Trajectory Tracking)"), this);
    QVBoxLayout *anchorVBox = new QVBoxLayout(grpAnchors);
    anchorVBox->setSpacing(6);

    // Top action bar above table
    QHBoxLayout *topActionBar = new QHBoxLayout();
    QPushButton *btnAddCustom = new QPushButton(tr("➕ Add Line"), this);
    QPushButton *btnReadFromFile = new QPushButton(tr("📂 Read from File..."), this);
    QPushButton *btnRemoveAnchor = new QPushButton(tr("➖ Remove Selected"), this);
    QPushButton *btnClearAnchors = new QPushButton(tr("🗑️ Clear All"), this);

    connect(btnAddCustom, &QPushButton::clicked, this, &RunByRunManager::onAddAnchorClicked);
    connect(btnReadFromFile, &QPushButton::clicked, this, &RunByRunManager::onReadPeaksFromFileClicked);
    connect(btnRemoveAnchor, &QPushButton::clicked, this, &RunByRunManager::onRemoveAnchorClicked);
    connect(btnClearAnchors, &QPushButton::clicked, this, &RunByRunManager::onClearAnchorsClicked);

    topActionBar->addWidget(btnAddCustom);
    topActionBar->addWidget(btnReadFromFile);
    topActionBar->addWidget(btnRemoveAnchor);
    topActionBar->addWidget(btnClearAnchors);
    topActionBar->addStretch(1);
    anchorVBox->addLayout(topActionBar);

    m_tableAnchors = new QTableWidget(this);
    m_tableAnchors->setColumnCount(6);
    m_tableAnchors->setHorizontalHeaderLabels({
        tr("Physical Energy (keV) [Edit]"),
        tr("Energy Error (keV) [Edit]"),
        tr("Initial Channel (ch)"),
        tr("Search Window (± ch) [Edit]"),
        tr("Min Peak Counts"),
        tr("Expected FWHM (ch)")
    });
    m_tableAnchors->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tableAnchors->setMaximumHeight(130);
    anchorVBox->addWidget(m_tableAnchors);
    populateAnchorTable();

    connect(m_tableAnchors, &QTableWidget::currentCellChanged, this, [this](int r, int, int, int) {
        if (r < 0 || r >= static_cast<int>(m_anchors.size())) return;
        if (!m_mainCanvas || !m_mainCanvas->getRootCanvas()) return;
        syncAnchorsFromTable();
        const auto &anc = m_anchors[r];
        double disp = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;
        double ch = (anc.initialChannel > 0.0) ? anc.initialChannel : (anc.physicalEnergy / disp);
        if (ch <= 0.0) return;
        int halfR = std::max(25, static_cast<int>(std::round(anc.searchWindowCh * 1.5)));
        QString header = QString("🔍 Anchor Line #%1 (%2 keV)").arg(r + 1).arg(anc.physicalEnergy, 0, 'f', 1);
        if (m_mainCanvas->getRootCanvas()->getZoomHUD()) {
            m_mainCanvas->getRootCanvas()->getZoomHUD()->setHeaderTitle(header);
        }
        QString info = QString("FWHM %1 ch  •  Win \u00b1%2 ch")
                           .arg(anc.expectedFwhmCh, 0, 'f', 1)
                           .arg(anc.searchWindowCh, 0, 'f', 1);
        m_mainCanvas->getRootCanvas()->showZoomHUDAtChannel(ch, info, halfR);
    });

    // Bottom action bar below table (Separate dedicated button)
    QHBoxLayout *bottomActionBar = new QHBoxLayout();
    QPushButton *btnGrabParams = new QPushButton(tr("🎯 Grab Parameters from Reference Run / Detector..."), this);
    btnGrabParams->setStyleSheet("font-weight: bold; background-color: #0277bd; color: white; padding: 6px 14px;");
    btnGrabParams->setToolTip(tr("Automatically fits each anchor line in a selected reference spectrum to measure peak channel, FWHM, 2.5× search window, and 1/20th count threshold."));
    connect(btnGrabParams, &QPushButton::clicked, this, &RunByRunManager::onGrabParametersClicked);

    bottomActionBar->addWidget(btnGrabParams);
    bottomActionBar->addStretch(1);
    anchorVBox->addLayout(bottomActionBar);

    mainLayout->addWidget(grpAnchors);

    // EXECUTION BAR
    QHBoxLayout *execBar = new QHBoxLayout();
    m_btnStart = new QPushButton(tr("▶ Start Run-by-Run Calibration"), this);
    m_btnStart->setStyleSheet("font-weight: bold; background-color: #2e7d32; color: white; padding: 6px 14px;");
    m_btnCancel = new QPushButton(tr("⬛ Cancel"), this);
    m_btnCancel->setEnabled(false);

    m_spinChunkSize = new QSpinBox(this);
    m_spinChunkSize->setRange(2, 50);
    m_spinChunkSize->setValue(5);
    m_spinChunkSize->setSuffix(tr(" runs"));
    m_spinChunkSize->setToolTip(tr("Number of consecutive runs to sum into high-statistics chunks (strictly bounded by hardware jumps)."));

    m_spinChunkMaxChi2 = new QDoubleSpinBox(this);
    m_spinChunkMaxChi2->setRange(1.0, 200.0);
    m_spinChunkMaxChi2->setValue(25.0);
    m_spinChunkMaxChi2->setSingleStep(5.0);
    m_spinChunkMaxChi2->setDecimals(1);
    m_spinChunkMaxChi2->setToolTip(tr("Acceptable reduced Chi2/ndf cutoff for high-statistics composite chunk spectra (default 25.0)."));

    m_btnChunkCalib = new QPushButton(tr("⚡ Re-Calibrate with Chunks"), this);
    m_btnChunkCalib->setStyleSheet("font-weight: bold; background-color: #0277bd; color: white; padding: 6px 14px;");
    m_btnChunkCalib->setToolTip(tr("Pass 2: Sum raw spectra across chunk runs (without crossing jumps) and re-fit peaks with high statistics."));
    m_btnChunkCalib->setEnabled(false);

    m_btnExportCal = new QPushButton(tr("💾 Export Legacy Xtrackn .cal"), this);
    m_btnExportCal->setEnabled(false);
    m_btnExportUcal = new QPushButton(tr("📊 Export Extended .ucal (Uncertainties)"), this);
    m_btnExportUcal->setEnabled(false);

    connect(m_btnStart, &QPushButton::clicked, this, &RunByRunManager::onStartCalibrationClicked);
    connect(m_btnChunkCalib, &QPushButton::clicked, this, &RunByRunManager::onChunkCalibClicked);
    connect(m_btnCancel, &QPushButton::clicked, this, &RunByRunManager::onCancelCalibrationClicked);
    connect(m_btnExportCal, &QPushButton::clicked, this, &RunByRunManager::onExportCalClicked);
    connect(m_btnExportUcal, &QPushButton::clicked, this, &RunByRunManager::onExportUcalClicked);

    execBar->addWidget(m_btnStart);
    execBar->addWidget(m_btnCancel);
    execBar->addSpacing(15);
    execBar->addWidget(new QLabel(tr("Chunk:"), this));
    execBar->addWidget(m_spinChunkSize);
    execBar->addSpacing(6);
    execBar->addWidget(new QLabel(tr("Chunk Max χ²:"), this));
    execBar->addWidget(m_spinChunkMaxChi2);
    execBar->addWidget(m_btnChunkCalib);
    execBar->addSpacing(20);
    execBar->addWidget(m_btnExportCal);
    execBar->addWidget(m_btnExportUcal);
    execBar->addStretch(1);
    mainLayout->addLayout(execBar);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_lblStatusText = new QLabel(tr("Ready. Configure anchor lines and click 'Start Run-by-Run Calibration'."), this);
    mainLayout->addWidget(m_progressBar);
    mainLayout->addWidget(m_lblStatusText);

    // SPLITTER: 2D Grid (Left) + Drift Trends Table & View (Right)
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);

    // Left: 2D Status Grid
    QGroupBox *grpMatrix = new QGroupBox(tr("3. 2D Run × Detector Alignment Matrix (Double-click cell to inspect)"), this);
    QVBoxLayout *matLayout = new QVBoxLayout(grpMatrix);
    m_gridMatrix = new QTableWidget(this);
    m_gridMatrix->setSelectionMode(QAbstractItemView::SingleSelection);
    m_gridMatrix->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_gridMatrix->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_gridMatrix, &QTableWidget::cellDoubleClicked, this, &RunByRunManager::onCellDoubleClicked);
    connect(m_gridMatrix, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTableWidgetItem *item = m_gridMatrix->itemAt(pos);
        if (!item) return;
        int r = item->row();
        int c = item->column();
        QMenu menu(this);
        QAction *actInspect = menu.addAction(tr("🔍 Inspect Spectrum on Canvas"));
        QAction *actIntervene = menu.addAction(tr("🛠️ Intervene && Discriminate Fits..."));
        QAction *chosen = menu.exec(m_gridMatrix->viewport()->mapToGlobal(pos));
        if (chosen == actInspect) {
            inspectSpectrumOnCanvas(r, c);
        } else if (chosen == actIntervene) {
            openInterventionDialog(r, c);
        }
    });
    matLayout->addWidget(m_gridMatrix);
    splitter->addWidget(grpMatrix);

    // Right: Detector Drift Inspector (Plot on top, Diagnostics Table on bottom)
    QGroupBox *grpPlot = new QGroupBox(tr("4. Detector Drift Inspection (Graph && Diagnostics)"), this);
    QVBoxLayout *plotLayout = new QVBoxLayout(grpPlot);

    QHBoxLayout *plotSelectBar = new QHBoxLayout();
    plotSelectBar->addWidget(new QLabel(tr("Inspect Detector:"), this));
    m_comboPlotDet = new QComboBox(this);
    connect(m_comboPlotDet, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &RunByRunManager::onDetectorPlotSelectionChanged);
    plotSelectBar->addWidget(m_comboPlotDet, 1);

    plotSelectBar->addSpacing(15);
    m_chkSmoothGain = new QCheckBox(tr("Smooth a1:"), this);
    m_chkSmoothGain->setChecked(false);
    m_chkSmoothGain->setToolTip(tr("Enable moving smoothing filter to suppress statistical jitter across runs."));
    plotSelectBar->addWidget(m_chkSmoothGain);

    plotSelectBar->addWidget(new QLabel(tr("Window:"), this));
    m_spinSmoothWindow = new QSpinBox(this);
    m_spinSmoothWindow->setRange(3, 31);
    m_spinSmoothWindow->setSingleStep(2);
    m_spinSmoothWindow->setValue(5);
    m_spinSmoothWindow->setSuffix(tr(" runs"));
    m_spinSmoothWindow->setToolTip(tr("Moving average window size (in runs). Odd values recommended."));
    m_spinSmoothWindow->setEnabled(false);
    plotSelectBar->addWidget(m_spinSmoothWindow);

    m_chkPreserveJumps = new QCheckBox(tr("Preserve Jumps"), this);
    m_chkPreserveJumps->setChecked(true);
    m_chkPreserveJumps->setToolTip(tr("Detect hardware amplifier gain jumps (|Δa1| > cutoff) and prevent smoothing across discontinuity boundaries."));
    m_chkPreserveJumps->setEnabled(false);
    plotSelectBar->addWidget(m_chkPreserveJumps);

    plotSelectBar->addWidget(new QLabel(tr("Cut:"), this));
    m_spinJumpThreshold = new QDoubleSpinBox(this);
    m_spinJumpThreshold->setRange(0.005, 1.000);
    m_spinJumpThreshold->setSingleStep(0.005);
    m_spinJumpThreshold->setDecimals(3);
    m_spinJumpThreshold->setValue(0.035);
    m_spinJumpThreshold->setSuffix(" %");
    m_spinJumpThreshold->setToolTip(tr("Gain step cutoff in percent (|Δa1| / a1 × 100%) for detecting hardware jumps.\nDefault: 0.035% (~1.4 channels shift at 4000 ch, ~0.7 keV).\nSmaller values catch subtle baseline steps; larger values only catch major jumps."));
    m_spinJumpThreshold->setEnabled(false);
    plotSelectBar->addWidget(m_spinJumpThreshold);

    auto refreshSmoothingUI = [this]() {
        bool enabled = m_chkSmoothGain->isChecked();
        bool keepJumps = m_chkPreserveJumps->isChecked();
        m_spinSmoothWindow->setEnabled(enabled);
        m_chkPreserveJumps->setEnabled(enabled);
        m_spinJumpThreshold->setEnabled(enabled && keepJumps);
        if (m_plotWidget) {
            m_plotWidget->setSmoothingEnabled(enabled);
            m_plotWidget->setSmoothingWindow(m_spinSmoothWindow->value());
            m_plotWidget->setPreserveJumps(keepJumps);
            m_plotWidget->setJumpThreshold(m_spinJumpThreshold->value() / 100.0);
        }
        int curDet = m_comboPlotDet->currentData().toInt();
        updatePlot(curDet);
    };

    connect(m_chkSmoothGain, &QCheckBox::toggled, this, refreshSmoothingUI);
    connect(m_spinSmoothWindow, QOverload<int>::of(&QSpinBox::valueChanged), this, refreshSmoothingUI);
    connect(m_chkPreserveJumps, &QCheckBox::toggled, this, refreshSmoothingUI);
    connect(m_spinJumpThreshold, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, refreshSmoothingUI);

    plotLayout->addLayout(plotSelectBar);

    QSplitter *vSplitter = new QSplitter(Qt::Vertical, grpPlot);

    m_plotWidget = new DetectorDriftPlotWidget(grpPlot);
    connect(m_plotWidget, &DetectorDriftPlotWidget::runPointDoubleClicked, this, [this](int runIdx) {
        int detCol = m_comboPlotDet->currentIndex();
        if (detCol >= 0 && runIdx >= 0) {
            onCellDoubleClicked(runIdx, detCol);
        }
    });
    vSplitter->addWidget(m_plotWidget);

    m_tablePlotData = new QTableWidget(this);
    m_tablePlotData->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tablePlotData->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tablePlotData->setColumnCount(9);
    m_tablePlotData->setHorizontalHeaderLabels({
        tr("Run #"), tr("Run File"), tr("Nominal (keV/ch)"), tr("Gain a1"), tr("Smoothed a1"),
        tr("Offset a0 (ch)"), tr("Residual (keV)"), tr("Chi2/ndf"), tr("Status")
    });
    m_tablePlotData->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    connect(m_tablePlotData, &QTableWidget::cellDoubleClicked, this, [this](int r, int /*col*/) {
        int detCol = m_comboPlotDet->currentIndex();
        if (detCol >= 0 && r >= 0) {
            QTableWidgetItem *item = m_tablePlotData->item(r, 0);
            int runIdx = item ? item->data(Qt::UserRole).toInt() : r;
            onCellDoubleClicked(runIdx, detCol);
        }
    });
    connect(m_tablePlotData, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTableWidgetItem *item = m_tablePlotData->itemAt(pos);
        if (!item) return;
        int r = item->row();
        int detCol = m_comboPlotDet->currentIndex();
        if (detCol < 0 || r < 0) return;
        QTableWidgetItem *rItem = m_tablePlotData->item(r, 0);
        int runIdx = rItem ? rItem->data(Qt::UserRole).toInt() : r;
        QMenu menu(this);
        QAction *actInspect = menu.addAction(tr("🔍 Inspect Spectrum on Canvas"));
        QAction *actIntervene = menu.addAction(tr("🛠️ Intervene && Discriminate Fits..."));
        QAction *chosen = menu.exec(m_tablePlotData->viewport()->mapToGlobal(pos));
        if (chosen == actInspect) {
            inspectSpectrumOnCanvas(runIdx, detCol);
        } else if (chosen == actIntervene) {
            openInterventionDialog(runIdx, detCol);
        }
    });
    vSplitter->addWidget(m_tablePlotData);
    vSplitter->setStretchFactor(0, 3);
    vSplitter->setStretchFactor(1, 2);

    plotLayout->addWidget(vSplitter, 1);
    splitter->addWidget(grpPlot);

    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    mainLayout->addWidget(splitter, 1);

    // Initial population of detector inspector dropdown
    for (int d = m_spinDetStart->value(); d <= m_spinDetEnd->value(); ++d) {
        m_comboPlotDet->addItem(QString("Detector #%1").arg(d), d);
    }
    if (m_comboPlotDet->count() > 0) {
        updatePlot(m_comboPlotDet->currentData().toInt());
    }

    auto updateDetCombo = [this]() {
        int curDet = m_comboPlotDet->currentData().toInt();
        m_comboPlotDet->blockSignals(true);
        m_comboPlotDet->clear();
        for (int d = m_spinDetStart->value(); d <= m_spinDetEnd->value(); ++d) {
            m_comboPlotDet->addItem(QString("Detector #%1").arg(d), d);
        }
        int idx = m_comboPlotDet->findData(curDet);
        if (idx >= 0) {
            m_comboPlotDet->setCurrentIndex(idx);
        } else if (m_comboPlotDet->count() > 0) {
            m_comboPlotDet->setCurrentIndex(0);
        }
        m_comboPlotDet->blockSignals(false);
        if (m_comboPlotDet->count() > 0) {
            updatePlot(m_comboPlotDet->currentData().toInt());
        }
    };
    connect(m_spinDetStart, QOverload<int>::of(&QSpinBox::valueChanged), this, updateDetCombo);
    connect(m_spinDetEnd, QOverload<int>::of(&QSpinBox::valueChanged), this, updateDetCombo);
}

void RunByRunManager::closeEvent(QCloseEvent *e)
{
    if (m_mainCanvas && m_mainCanvas->getRootCanvas()) {
        m_mainCanvas->getRootCanvas()->hideZoomHUD();
        if (m_mainCanvas->getRootCanvas()->getZoomHUD()) {
            m_mainCanvas->getRootCanvas()->getZoomHUD()->setHeaderTitle("🎯 AutoFit Target");
        }
    }
    QDialog::closeEvent(e);
}

//==============================================================================
// populateAnchorTable & syncAnchorsFromTable
//==============================================================================
void RunByRunManager::syncAnchorsFromTable()
{
    if (!m_tableAnchors) return;
    std::vector<AnchorPeakDef> updated;
    for (int r = 0; r < m_tableAnchors->rowCount(); ++r) {
        AnchorPeakDef a;
        a.physicalEnergy = m_tableAnchors->item(r, 0) ? m_tableAnchors->item(r, 0)->text().toDouble() : 0.0;
        a.energyError    = m_tableAnchors->item(r, 1) ? m_tableAnchors->item(r, 1)->text().toDouble() : 0.05;
        a.initialChannel = m_tableAnchors->item(r, 2) ? m_tableAnchors->item(r, 2)->text().toDouble() : 0.0;
        a.searchWindowCh = m_tableAnchors->item(r, 3) ? m_tableAnchors->item(r, 3)->text().toDouble() : 5.0;
        a.minCounts      = m_tableAnchors->item(r, 4) ? m_tableAnchors->item(r, 4)->text().toDouble() : 15.0;
        a.expectedFwhmCh = m_tableAnchors->item(r, 5) ? m_tableAnchors->item(r, 5)->text().toDouble() : 5.0;
        if (a.physicalEnergy > 0.0) {
            updated.push_back(a);
        }
    }
    m_anchors = updated;
}

void RunByRunManager::populateAnchorTable()
{
    if (!m_tableAnchors) return;
    m_tableAnchors->setRowCount(static_cast<int>(m_anchors.size()));
    for (int i = 0; i < static_cast<int>(m_anchors.size()); ++i) {
        const auto &a = m_anchors[i];

        // Column 0: Physical Energy (keV) - User-editable
        QTableWidgetItem *itemEnergy = new QTableWidgetItem(QString::number(a.physicalEnergy, 'f', 2));
        itemEnergy->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable);
        itemEnergy->setTextAlignment(Qt::AlignCenter);
        m_tableAnchors->setItem(i, 0, itemEnergy);

        // Column 1: Energy Error (keV) - User-editable
        QTableWidgetItem *itemErr = new QTableWidgetItem(QString::number(a.energyError, 'f', 3));
        itemErr->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable);
        itemErr->setTextAlignment(Qt::AlignCenter);
        m_tableAnchors->setItem(i, 1, itemErr);

        // Column 2: Initial Channel (ch) - Non-editable (grabbed from run)
        QTableWidgetItem *itemCh = new QTableWidgetItem(a.initialChannel > 0.0 ? QString::number(a.initialChannel, 'f', 1) : tr("(auto)"));
        itemCh->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        itemCh->setTextAlignment(Qt::AlignCenter);
        itemCh->setForeground(QBrush(QColor("#64b5f6"))); // Cyan/Blue hint
        m_tableAnchors->setItem(i, 2, itemCh);

        // Column 3: Search Window (± ch) - User-editable
        QTableWidgetItem *itemWin = new QTableWidgetItem(QString::number(a.searchWindowCh, 'f', 1));
        itemWin->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable);
        itemWin->setTextAlignment(Qt::AlignCenter);
        m_tableAnchors->setItem(i, 3, itemWin);

        // Column 4: Min Peak Counts - Non-editable
        QTableWidgetItem *itemCounts = new QTableWidgetItem(QString::number(a.minCounts, 'f', 0));
        itemCounts->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        itemCounts->setTextAlignment(Qt::AlignCenter);
        m_tableAnchors->setItem(i, 4, itemCounts);

        // Column 5: Expected FWHM (ch) - Non-editable
        QTableWidgetItem *itemFwhm = new QTableWidgetItem(QString::number(a.expectedFwhmCh, 'f', 1));
        itemFwhm->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        itemFwhm->setTextAlignment(Qt::AlignCenter);
        m_tableAnchors->setItem(i, 5, itemFwhm);
    }
}

//==============================================================================
// onDispersionChanged
//==============================================================================
void RunByRunManager::onDispersionChanged(double val)
{
    if (val <= 0.0) return;
    // Anchor channels, widths and windows are in channels: rescale them with the dispersion
    // (keeping values measured by Grab Parameters or read from a file) instead of resetting
    // them to defaults. The canvas spectrum's own calibration is never touched.
    const double scale = (m_lastDispersion > 0.0) ? m_lastDispersion / val : 1.0;
    m_lastDispersion = val;
    syncAnchorsFromTable();
    for (auto &anc : m_anchors) {
        if (anc.initialChannel > 0.0) anc.initialChannel *= scale;
        anc.expectedFwhmCh *= scale;
        anc.searchWindowCh *= scale;
    }
    populateAnchorTable();
}

//==============================================================================
// updateDetectorRangeFromFileSize
//==============================================================================
// Run files hold one spectrum per detector (32-bit channels). The detector count
// follows from the file size and the CHOSEN channel length; the size alone cannot
// tell 16 x 8k from 2 x 64k, so the channel length is never guessed from it.
void RunByRunManager::updateDetectorRangeFromFileSize()
{
    if (!m_lblFileLayout || !m_comboChannelLength || !m_spinDetEnd) return;
    const int len = m_comboChannelLength->currentData().toInt();
    if (m_firstRunSize <= 0 || len <= 0) {
        m_lblFileLayout->clear();
        return;
    }
    const qint64 perSpectrum = static_cast<qint64>(len) * 4;
    const QString sizeText = QLocale(QLocale::C).toString(m_firstRunSize);
    if (m_firstRunSize % perSpectrum != 0) {
        m_lblFileLayout->setText(tr("<font color='#e57373'>The first run file (%1 bytes) is not a whole number of "
                                    "%2-channel spectra: check Spectrum Channels.</font>").arg(sizeText).arg(len));
        return;
    }
    const int nSpectra = static_cast<int>(m_firstRunSize / perSpectrum);
    m_spinDetEnd->setValue(std::max(0, nSpectra - 1));
    m_lblFileLayout->setText(tr("<i>First run file: %1 bytes = %2 detector%3 × %4 channels (32-bit). "
                                "If the detector count looks wrong, change Spectrum Channels.</i>")
                                 .arg(sizeText).arg(nSpectra).arg(nSpectra == 1 ? "" : "s").arg(len));
}

void RunByRunManager::onBrowseRunsClicked()
{
    if (m_isDownloading) {
        cancelAsyncDownload();
    }

    QStringList remotePaths;
    bool isRemote = false;
    QStringList selectedFiles = NuFileDialog::getOpenFileNames(this, tr("Select Sequence Run Files"),
                                                               m_runFilePaths.empty() ? QString() : m_runFilePaths.front(),
                                                               tr("All Files (*);;Run Files (*.*)"),
                                                               nullptr, &remotePaths, &isRemote);
    if (selectedFiles.isEmpty()) return;

    m_runFilePaths.clear();
    m_remoteRunPaths.clear();
    m_isRemoteRuns = isRemote;

    if (selectedFiles.size() == 1 && !isRemote) {
        // Single local file selected: check if it belongs to a sequence prefix in that folder
        QFileInfo fi(selectedFiles.front());
        QDir dir = fi.dir();
        QString fileName = fi.fileName();
        int lastDot = fileName.lastIndexOf('.');
        QString prefix = (lastDot > 0) ? fileName.left(lastDot + 1) : fileName;
        m_commonPrefix = prefix;

        QStringList entries = dir.entryList(QDir::Files | QDir::Readable, QDir::NoSort);
        struct RunSortItem { QString path; int runNum; };
        std::vector<RunSortItem> foundRuns;

        for (const auto &entry : entries) {
            if (entry.startsWith(prefix, Qt::CaseInsensitive)) {
                QString rest = entry.mid(prefix.length());
                bool ok = false;
                int r = rest.toInt(&ok);
                if (ok) {
                    foundRuns.push_back({dir.filePath(entry), r});
                }
            }
        }

        if (foundRuns.size() > 1) {
            std::sort(foundRuns.begin(), foundRuns.end(), [](const RunSortItem &a, const RunSortItem &b) {
                return a.runNum < b.runNum;
            });
            for (const auto &item : foundRuns) {
                m_runFilePaths.push_back(item.path);
            }
        } else {
            m_runFilePaths.push_back(selectedFiles.front());
        }
    } else if (selectedFiles.size() == 1 && isRemote && !remotePaths.isEmpty()) {
        // Single remote file selected: auto-discover sibling run sequence on remote host
        QString singleRemote = remotePaths.front();
        QFileInfo rfi(singleRemote);
        QString remoteDir = rfi.dir().path();
        QString fileName = rfi.fileName();
        int lastDot = fileName.lastIndexOf('.');
        m_commonPrefix = (lastDot > 0) ? fileName.left(lastDot + 1) : fileName;

        auto sess = RemoteSession::globalSession();
        std::vector<RemoteFileInfo> remoteSiblings;
        if (sess && sess->isConnected() && sess->listRunFiles(remoteDir, fileName, remoteSiblings) && remoteSiblings.size() > 1) {
            for (const auto &info : remoteSiblings) {
                m_remoteRunPaths.push_back(info.fullPath);
                m_runFilePaths.push_back(sess->getLocalCachePath(info.fullPath));
            }
        } else {
            m_remoteRunPaths.push_back(singleRemote);
            m_runFilePaths.push_back(selectedFiles.front());
        }
    } else {
        // Multiple files selected (or remote runs): sort naturally by numeric file order
        struct RunSortItem {
            QString localPath;
            QString remotePath;
        };
        std::vector<RunSortItem> sortItems;
        for (int i = 0; i < selectedFiles.size(); ++i) {
            QString rPath = (isRemote && i < remotePaths.size()) ? remotePaths[i] : QString();
            sortItems.push_back({selectedFiles[i], rPath});
        }

        QCollator collator;
        collator.setNumericMode(true);
        std::sort(sortItems.begin(), sortItems.end(), [&collator](const RunSortItem &a, const RunSortItem &b) {
            return collator.compare(QFileInfo(a.localPath).fileName(), QFileInfo(b.localPath).fileName()) < 0;
        });

        for (const auto &item : sortItems) {
            m_runFilePaths.push_back(item.localPath);
            if (isRemote) {
                m_remoteRunPaths.push_back(item.remotePath);
            }
        }

        QFileInfo fi(m_runFilePaths.front());
        int lastDot = fi.fileName().lastIndexOf('.');
        m_commonPrefix = (lastDot > 0) ? fi.fileName().left(lastDot + 1) : "";
    }

    if (!m_runFilePaths.empty()) {
        QString dirName = isRemote && !m_remoteRunPaths.empty()
            ? tr("Remote [%1]").arg(QFileInfo(m_remoteRunPaths.front()).dir().dirName())
            : QFileInfo(m_runFilePaths.front()).dir().dirName();
        m_lblRunsSummary->setText(tr("Loaded <b>%1</b> runs from %2 (%3 to %4)")
                                      .arg(m_runFilePaths.size())
                                      .arg(dirName)
                                      .arg(QFileInfo(m_runFilePaths.front()).fileName())
                                      .arg(QFileInfo(m_runFilePaths.back()).fileName()));

        qint64 fSize = QFileInfo(m_runFilePaths.front()).size();
        if (fSize == 0 && isRemote && !m_remoteRunPaths.empty()) {
            RemoteFileInfo rInfo;
            auto sess = RemoteSession::globalSession();
            if (sess && sess->fileExists(m_remoteRunPaths.front(), &rInfo)) {
                fSize = rInfo.size;
            }
        }

        m_firstRunSize = fSize;
        updateDetectorRangeFromFileSize();   // keeps the chosen channel length

        // Initialize 2D grid matrix immediately so user sees all runs & detectors
        const int dStart = m_spinDetStart->value();
        const int dEnd = m_spinDetEnd->value();
        const int numDets = std::max(1, dEnd - dStart + 1);
        const int numRuns = static_cast<int>(m_runFilePaths.size());

        m_gridMatrix->clear();
        m_gridMatrix->setRowCount(numRuns);
        m_gridMatrix->setColumnCount(numDets);

        QStringList colHeaders;
        for (int d = dStart; d <= dEnd; ++d) {
            colHeaders << QString("Det #%1").arg(d);
        }
        m_gridMatrix->setHorizontalHeaderLabels(colHeaders);

        for (int r = 0; r < numRuns; ++r) {
            for (int c = 0; c < numDets; ++c) {
                QTableWidgetItem *item = new QTableWidgetItem(isRemote ? "Pending (Remote)" : "Pending");
                item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                item->setTextAlignment(Qt::AlignCenter);
                item->setBackground(QBrush(QColor("#37474f")));
                m_gridMatrix->setItem(r, c, item);
            }
        }

        // Initialize matrix vertical row headers
        QStringList rowHeaders;
        for (int r = 0; r < numRuns; ++r) {
            rowHeaders << QString("%1").arg(QFileInfo(m_runFilePaths[r]).fileName());
        }
        m_gridMatrix->setVerticalHeaderLabels(rowHeaders);

        // Populate detector inspector combobox
        m_comboPlotDet->clear();
        for (int d = dStart; d <= dEnd; ++d) {
            m_comboPlotDet->addItem(QString("Detector #%1").arg(d), d);
        }

        if (m_comboPlotDet && m_comboPlotDet->count() > 0) {
            updatePlot(m_comboPlotDet->currentData().toInt());
        }

        // If runs are remote, begin asynchronous background download!
        if (isRemote && !m_remoteRunPaths.empty()) {
            startAsyncDownload();
        }
    } else {
        m_lblRunsSummary->setText(tr("<font color='red'>No files selected.</font>"));
    }
}

//==============================================================================
// Asynchronous Background Run Downloading
//==============================================================================
void RunByRunManager::cleanupDownloadThread()
{
    if (m_downloadThread) {
        if (m_downloadWorker) {
            m_downloadWorker->requestStop();
        }
        m_downloadThread->quit();
        m_downloadThread->wait(3000);
        m_downloadThread->deleteLater();
        m_downloadThread = nullptr;
    }
    m_downloadWorker.reset();
}

void RunByRunManager::cancelAsyncDownload()
{
    if (m_downloadWorker) {
        m_downloadWorker->requestStop();
    }
    cleanupDownloadThread();
    m_isDownloading = false;
    m_startCalibrationPending = false;
    m_btnCancel->setText(tr("🛑 Cancel"));
    m_lblStatusText->setText(tr("Download stopped."));
}

void RunByRunManager::startAsyncDownload()
{
    if (m_remoteRunPaths.empty() || !m_isRemoteRuns) return;

    cleanupDownloadThread();

    m_isDownloading = true;
    m_downloadedSuccessCount = 0;
    m_downloadedFailureCount = 0;
    m_startCalibrationPending = false;

    m_progressBar->setValue(0);
    m_lblStatusText->setText(tr("⬇️ Downloading %1 remote runs in background...").arg(m_remoteRunPaths.size()));
    m_btnCancel->setEnabled(true);
    m_btnCancel->setText(tr("🛑 Cancel Download"));

    m_downloadWorker = std::make_unique<RunDownloadWorker>(m_remoteRunPaths, m_runFilePaths);
    m_downloadThread = new QThread(this);
    m_downloadWorker->moveToThread(m_downloadThread);

    connect(m_downloadThread, &QThread::started, m_downloadWorker.get(), &RunDownloadWorker::start);
    connect(m_downloadWorker.get(), &RunDownloadWorker::runStarted, this, &RunByRunManager::onDownloadRunStarted);
    connect(m_downloadWorker.get(), &RunDownloadWorker::runProgress, this, &RunByRunManager::onDownloadRunProgress);
    connect(m_downloadWorker.get(), &RunDownloadWorker::runFinished, this, &RunByRunManager::onDownloadRunFinished);
    connect(m_downloadWorker.get(), &RunDownloadWorker::allFinished, this, &RunByRunManager::onDownloadAllFinished);
    connect(m_downloadWorker.get(), &RunDownloadWorker::allFinished, m_downloadThread, &QThread::quit);

    m_downloadThread->start();
}

void RunByRunManager::onDownloadRunStarted(int runIndex, int totalRuns, const QString &fileName)
{
    m_lblStatusText->setText(tr("⬇️ Downloading run (%1/%2): %3 ...")
                                 .arg(runIndex + 1).arg(totalRuns).arg(fileName));
}

void RunByRunManager::onDownloadRunProgress(int runIndex, int totalRuns, qint64 bytesDone, qint64 bytesTotal)
{
    if (totalRuns > 0) {
        int filePct = (bytesTotal > 0) ? static_cast<int>((bytesDone * 100) / bytesTotal) : 0;
        int overallPct = (runIndex * 100 + filePct) / totalRuns;
        m_progressBar->setValue(overallPct);
    }
}

void RunByRunManager::onDownloadRunFinished(int runIndex, int totalRuns, const QString &fileName, bool success, const QString &errorMsg)
{
    Q_UNUSED(totalRuns);
    if (success) {
        m_downloadedSuccessCount++;
        if (m_gridMatrix && runIndex >= 0 && runIndex < m_gridMatrix->rowCount()) {
            for (int col = 0; col < m_gridMatrix->columnCount(); ++col) {
                QTableWidgetItem *item = m_gridMatrix->item(runIndex, col);
                if (item && item->text() == "Pending (Remote)") {
                    item->setText("Ready");
                    item->setBackground(QBrush(QColor("#263238")));
                }
            }
        }
    } else {
        m_downloadedFailureCount++;
        if (!m_downloadWorker || !m_downloadWorker->isStopRequested()) {
            CommandPrompt::getInstance()->appendPlainText(
                QString("⚠️ Remote run download error (%1): %2\n").arg(fileName, errorMsg));
        }
    }
}

void RunByRunManager::onDownloadAllFinished(int successCount, int failCount, bool wasCancelled)
{
    m_isDownloading = false;
    m_btnCancel->setText(tr("🛑 Cancel"));
    if (!m_isRunning) {
        m_btnCancel->setEnabled(false);
    }
    cleanupDownloadThread();

    if (wasCancelled) {
        m_lblStatusText->setText(tr("Download cancelled by user (%1 of %2 runs cached).")
                                     .arg(successCount).arg(m_remoteRunPaths.size()));
        m_startCalibrationPending = false;
        m_btnStart->setEnabled(true);
        return;
    }

    if (failCount > 0) {
        m_lblStatusText->setText(tr("Download complete: %1 runs cached, %2 failed.")
                                     .arg(successCount).arg(failCount));
    } else {
        m_lblStatusText->setText(tr("✅ All %1 remote runs cached and ready for calibration.")
                                     .arg(successCount));
        m_progressBar->setValue(100);
    }

    m_btnStart->setEnabled(true);

    if (m_startCalibrationPending) {
        m_startCalibrationPending = false;
        m_lblStatusText->setText(tr("Starting queued calibration..."));
        onStartCalibrationClicked();
    }
}

void RunByRunManager::onAddAnchorClicked()
{
    syncAnchorsFromTable();
    double disp = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;
    m_anchors.push_back({ 1000.0, 0.05, 1000.0 / disp, 5.0 / disp, 15.0, 3.5 / disp });
    populateAnchorTable();
    if (m_tableAnchors->rowCount() > 0) {
        int lastRow = m_tableAnchors->rowCount() - 1;
        m_tableAnchors->setCurrentCell(lastRow, 0);
        m_tableAnchors->editItem(m_tableAnchors->item(lastRow, 0));
    }
}

void RunByRunManager::onReadPeaksFromFileClicked()
{
    QString filePath = NuFileDialog::getOpenFileName(
        this, tr("Read Anchor Peaks from File"),
        QString(),
        tr("Peak Files (*.txt *.dat *.peaks *.csv);;All Files (*.*)"));
    if (filePath.isEmpty()) return;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("File Open Error"),
                              tr("Could not open file for reading:\n%1").arg(filePath));
        return;
    }

    QTextStream in(&file);
    std::vector<AnchorPeakDef> parsedPeaks;

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        // Comments starting with #, //, !, ;, %
        if (line.startsWith('#') || line.startsWith("//") || line.startsWith('!') ||
            line.startsWith(';') || line.startsWith('%')) {
            continue;
        }

        // Split by whitespace or comma/semicolon delimiters
        QStringList tokens = line.split(QRegularExpression("[\\s,;]+"), Qt::SkipEmptyParts);
        if (tokens.empty()) continue;

        bool okE = false;
        double energy = tokens[0].toDouble(&okE);
        if (!okE || energy <= 0.0) continue;

        double energyErr = 0.05; // Default error
        if (tokens.size() >= 2) {
            bool okErr = false;
            double errVal = tokens[1].toDouble(&okErr);
            if (okErr && errVal >= 0.0) {
                energyErr = errVal;
            }
        }

        double disp = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;
        AnchorPeakDef a;
        a.physicalEnergy = energy;
        a.energyError    = energyErr;
        a.initialChannel = energy / disp;
        a.searchWindowCh = 5.0 / disp;
        a.minCounts      = 20.0;
        a.expectedFwhmCh = 3.5 / disp;
        parsedPeaks.push_back(a);
    }

    file.close();

    if (parsedPeaks.empty()) {
        QMessageBox::warning(this, tr("No Valid Peaks Found"),
                             tr("No valid peaks could be parsed from:\n%1\n\nExpected simple format (one per line):\n<Energy_keV> [Energy_Error_keV]").arg(filePath));
        return;
    }

    syncAnchorsFromTable();
    if (!m_anchors.empty()) {
        QMessageBox promptBox(this);
        promptBox.setWindowTitle(tr("Load Peaks from File"));
        promptBox.setText(tr("Found %1 peak line(s) in file.\nExisting table currently contains %2 peak(s).")
                              .arg(parsedPeaks.size()).arg(m_anchors.size()));
        promptBox.setInformativeText(tr("Do you want to replace existing peaks or append these peaks?"));
        QPushButton *btnReplace = promptBox.addButton(tr("Replace Existing"), QMessageBox::ActionRole);
        QPushButton *btnAppend = promptBox.addButton(tr("Append"), QMessageBox::ActionRole);
        QPushButton *btnCancel = promptBox.addButton(QMessageBox::Cancel);
        promptBox.exec();

        if (promptBox.clickedButton() == btnCancel) {
            return;
        } else if (promptBox.clickedButton() == btnReplace) {
            m_anchors = parsedPeaks;
        } else if (promptBox.clickedButton() == btnAppend) {
            m_anchors.insert(m_anchors.end(), parsedPeaks.begin(), parsedPeaks.end());
        }
    } else {
        m_anchors = parsedPeaks;
    }

    populateAnchorTable();

    QMessageBox::information(this, tr("Peaks Loaded"),
                             tr("Successfully loaded %1 anchor peak(s) from:\n%2\n\nYou can now click 'Grab Parameters from Reference Run' to auto-measure channels and FWHM.")
                                 .arg(parsedPeaks.size()).arg(QFileInfo(filePath).fileName()));
}

void RunByRunManager::onRemoveAnchorClicked()
{
    syncAnchorsFromTable();
    int row = m_tableAnchors->currentRow();
    if (row >= 0 && row < static_cast<int>(m_anchors.size())) {
        m_anchors.erase(m_anchors.begin() + row);
        populateAnchorTable();
    }
}

void RunByRunManager::onClearAnchorsClicked()
{
    m_anchors.clear();
    populateAnchorTable();
}

void RunByRunManager::onGrabParametersClicked()
{
    syncAnchorsFromTable();
    if (m_anchors.empty()) {
        QMessageBox::information(this, tr("No Anchors"), tr("Please add at least one anchor line to the table first."));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Grab Parameters from Reference Spectrum"));
    dlg.setFont(Design::getDialogFont());
    dlg.setStyleSheet(Design::getDialogStyleSheet());
    dlg.resize(540, 240);

    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    layout->setSpacing(8);

    QGridLayout *grid = new QGridLayout();
    grid->setSpacing(6);

    // 1. Reference Run File
    grid->addWidget(new QLabel(tr("Reference Run:"), &dlg), 0, 0);
    QComboBox *comboRun = new QComboBox(&dlg);
    for (size_t i = 0; i < m_runFilePaths.size(); ++i) {
        comboRun->addItem(QString("[%1] %2").arg(i + 1).arg(QFileInfo(m_runFilePaths[i]).fileName()), m_runFilePaths[i]);
    }
    if (m_mainCanvas && !m_mainCanvas->getCurrentSpectrumFile().isEmpty()) {
        QString cur = m_mainCanvas->getCurrentSpectrumFile();
        comboRun->insertItem(0, QString("Canvas Spectrum (%1)").arg(QFileInfo(cur).fileName()), cur);
        comboRun->setCurrentIndex(0);
    }
    grid->addWidget(comboRun, 0, 1);

    // 2. Reference Detector
    grid->addWidget(new QLabel(tr("Reference Detector ID:"), &dlg), 1, 0);
    QSpinBox *spinDet = new QSpinBox(&dlg);
    spinDet->setRange(0, 255);
    spinDet->setValue(m_spinDetStart ? m_spinDetStart->value() : 0);
    grid->addWidget(spinDet, 1, 1);

    // 3. Min Counts Fraction
    grid->addWidget(new QLabel(tr("Min Counts Threshold:"), &dlg), 2, 0);
    QDoubleSpinBox *spinCountFrac = new QDoubleSpinBox(&dlg);
    spinCountFrac->setRange(0.5, 100.0);
    spinCountFrac->setValue(5.0); // 5% = 1/20th
    spinCountFrac->setSuffix(" % of peak area (1/20th)");
    grid->addWidget(spinCountFrac, 2, 1);

    // 4. Search Window Multiplier
    grid->addWidget(new QLabel(tr("Search Window:"), &dlg), 3, 0);
    QDoubleSpinBox *spinWinMult = new QDoubleSpinBox(&dlg);
    spinWinMult->setRange(1.0, 10.0);
    spinWinMult->setValue(2.5);
    spinWinMult->setSuffix(" × FWHM");
    grid->addWidget(spinWinMult, 3, 1);

    layout->addLayout(grid);

    QLabel *lblHelp = new QLabel(tr("<i>Measures centroid channel, FWHM, search window (2.5× FWHM), and count threshold (1/20th area) "
                                    "for each anchor line in the reference spectrum.</i>"), &dlg);
    lblHelp->setWordWrap(true);
    layout->addWidget(lblHelp);

    QHBoxLayout *btnBox = new QHBoxLayout();
    QPushButton *btnExec = new QPushButton(tr("🎯 Measure && Apply to Table"), &dlg);
    btnExec->setStyleSheet("font-weight: bold; background-color: #1976d2; color: white;");
    QPushButton *btnCancel = new QPushButton(tr("Cancel"), &dlg);
    btnBox->addStretch(1);
    btnBox->addWidget(btnExec);
    btnBox->addWidget(btnCancel);
    layout->addLayout(btnBox);

    connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnExec, &QPushButton::clicked, &dlg, &QDialog::accept);

    if (dlg.exec() != QDialog::Accepted) return;

    QString refPath = comboRun->currentData().toString();
    int refDet = spinDet->value();
    double countFrac = spinCountFrac->value() / 100.0;
    double winMult = spinWinMult->value();

    if (refPath.isEmpty()) {
        QMessageBox::warning(this, tr("No File"), tr("Please select a valid reference run spectrum."));
        return;
    }

    // Ensure reference file is cached if remote
    if (m_isRemoteRuns && !QFile::exists(refPath)) {
        for (size_t i = 0; i < m_runFilePaths.size(); ++i) {
            if (m_runFilePaths[i] == refPath && i < m_remoteRunPaths.size()) {
                m_lblStatusText->setText(tr("Downloading reference run %1...").arg(QFileInfo(refPath).fileName()));
                qApp->processEvents();
                auto sess = RemoteSession::globalSession();
                QString syncErr;
                if (sess) {
                    sess->syncRemoteFileToCache(m_remoteRunPaths[i], refPath, nullptr, &syncErr);
                }
                break;
            }
        }
    }

    std::vector<double> refSpectrum;
    QString err, readWarn;
    int channels = m_comboChannelLength ? m_comboChannelLength->currentData().toInt() : 65536;

    if (!ReadSpectrumData(refPath.toStdString(), SpectrumFormat::LongInt32, channels, refDet, refSpectrum, &err, &readWarn) || refSpectrum.empty()) {
        QMessageBox::critical(this, tr("Spectrum Read Failed"),
                              tr("Could not read spectrum from:\n%1\nError: %2").arg(refPath).arg(err.isEmpty() ? "Empty spectrum" : err));
        return;
    }
    if (!readWarn.isEmpty()) CommandPrompt::logWarning("Run-by-Run", readWarn);

    const double dispersion = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;

    int updatedCount = 0;
    for (auto &anchor : m_anchors) {
        double searchCenter = (anchor.initialChannel > 0.0) ? anchor.initialChannel : (anchor.physicalEnergy / dispersion);
        double searchWin = std::max(25.0, anchor.searchWindowCh);
        FittedAnchor fa = RunByRunEngine::fitAnchorPeak(refSpectrum, searchCenter, searchWin, 5.0, anchor.physicalEnergy);
        if (fa.isValid) {
            anchor.initialChannel = std::round(fa.centroidCh * 10.0) / 10.0;
            anchor.expectedFwhmCh = std::max(0.8, std::round(fa.fwhmCh * 10.0) / 10.0);
            anchor.searchWindowCh = std::max(5.0, std::round(fa.fwhmCh * winMult * 10.0) / 10.0);
            anchor.minCounts = std::max(5.0, std::round(fa.area * countFrac));
            updatedCount++;
        }
    }

    populateAnchorTable();

    QMessageBox::information(this, tr("Parameters Updated"),
                             tr("Successfully grabbed and updated parameters for %1 of %2 anchor lines using %3 (Detector #%4, %5 keV/ch nominal).")
                                 .arg(updatedCount).arg(m_anchors.size()).arg(QFileInfo(refPath).fileName()).arg(refDet).arg(dispersion, 0, 'f', 2));
}

//==============================================================================
// onStartCalibrationClicked
//==============================================================================
void RunByRunManager::onStartCalibrationClicked()
{
    if (m_runFilePaths.empty()) {
        QMessageBox::warning(this, tr("No Runs"), tr("No sequence run files were detected."));
        return;
    }

    // Read back anchors from table
    syncAnchorsFromTable();

    if (m_anchors.size() < 2) {
        QMessageBox::warning(this, tr("Insufficient Anchors"),
                             tr("Please specify at least 2 anchor lines to calculate energy calibration slope and offset."));
        return;
    }

    const int dStart = m_spinDetStart->value();
    const int dEnd = m_spinDetEnd->value();
    if (dStart > dEnd) {
        QMessageBox::warning(this, tr("Invalid Detectors"), tr("Start detector cannot be greater than end detector."));
        return;
    }

    const int numDets = dEnd - dStart + 1;
    const int numRuns = static_cast<int>(m_runFilePaths.size());

    // Initialize 2D Grid
    m_gridMatrix->clear();
    m_gridMatrix->setRowCount(numRuns);
    m_gridMatrix->setColumnCount(numDets);

    QStringList colHeaders;
    for (int d = dStart; d <= dEnd; ++d) {
        colHeaders << QString("Det #%1").arg(d);
    }
    m_gridMatrix->setHorizontalHeaderLabels(colHeaders);

    QStringList rowHeaders;
    for (int r = 0; r < numRuns; ++r) {
        rowHeaders << QString("%1").arg(QFileInfo(m_runFilePaths[r]).fileName());
    }
    m_gridMatrix->setVerticalHeaderLabels(rowHeaders);

    for (int r = 0; r < numRuns; ++r) {
        for (int c = 0; c < numDets; ++c) {
            QTableWidgetItem *item = new QTableWidgetItem("Pending");
            item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            item->setTextAlignment(Qt::AlignCenter);
            item->setBackground(QBrush(QColor("#37474f")));
            m_gridMatrix->setItem(r, c, item);
        }
    }

    // Populate detector inspector combobox
    m_comboPlotDet->clear();
    for (int d = dStart; d <= dEnd; ++d) {
        m_comboPlotDet->addItem(QString("Detector #%1").arg(d), d);
    }

    // Configure Engine
    RunByRunConfig cfg;
    cfg.runFilePaths = m_runFilePaths;
    cfg.detectorStart = dStart;
    cfg.detectorEnd = dEnd;
    cfg.spectrumChannels = m_comboChannelLength->currentData().toInt();
    cfg.spectrumFormat = SpectrumFormat::LongInt32;
    cfg.anchors = m_anchors;
    cfg.useQuadratic = m_chkQuadratic->isChecked();
    cfg.maxAllowedDriftCh = m_spinDriftTolerance->value();
    cfg.maxAllowedChi2NDF = m_spinMaxChi2 ? m_spinMaxChi2->value() : 5.0;

    cfg.nominalDispersion = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;

    // If runs are currently downloading in background, queue auto-calibration!
    if (m_isDownloading) {
        m_startCalibrationPending = true;
        m_btnStart->setEnabled(false);
        m_lblStatusText->setText(tr("⏳ Calibration queued: will automatically begin once runs finish downloading (%1/%2 ready)...")
                                     .arg(m_downloadedSuccessCount).arg(m_remoteRunPaths.size()));
        return;
    }

    m_completedTrajectories.clear();
    m_pass1Trajectories.clear();
    m_isRunning = true;
    m_btnStart->setEnabled(false);
    m_btnChunkCalib->setEnabled(false);
    m_btnCancel->setEnabled(true);
    m_btnExportCal->setEnabled(false);
    m_btnExportUcal->setEnabled(false);
    m_progressBar->setValue(0);

    if (m_workerThread && m_workerThread->isRunning()) {
        if (m_engine) m_engine->requestStop();
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }

    m_engine = std::make_unique<RunByRunEngine>();
    m_engine->setConfig(cfg);

    m_workerThread = new QThread(this);
    m_engine->moveToThread(m_workerThread);

    connect(m_engine.get(), &RunByRunEngine::detectorStarted, this, &RunByRunManager::onDetectorStarted);
    connect(m_engine.get(), &RunByRunEngine::runProcessed, this, &RunByRunManager::onRunProcessed);
    connect(m_engine.get(), &RunByRunEngine::detectorFinished, this, &RunByRunManager::onDetectorFinished);
    connect(m_engine.get(), &RunByRunEngine::progressUpdated, this, &RunByRunManager::onProgressUpdated);
    connect(m_engine.get(), &RunByRunEngine::batchFinished, this, &RunByRunManager::onBatchFinished);

    connect(m_workerThread, &QThread::started, m_engine.get(), &RunByRunEngine::run);
    connect(m_engine.get(), &RunByRunEngine::batchFinished, m_workerThread, &QThread::quit);

    m_workerThread->start();
}

void RunByRunManager::onChunkCalibClicked()
{
    if (m_runFilePaths.empty() || m_completedTrajectories.empty()) {
        QMessageBox::warning(this, tr("No Data"), tr("Please perform initial single-run calibration first before running chunked calibration."));
        return;
    }

    // Read back anchors from table
    syncAnchorsFromTable();

    if (m_anchors.size() < 2) {
        QMessageBox::warning(this, tr("Insufficient Anchors"),
                             tr("Please specify at least 2 anchor lines to calculate energy calibration slope and offset."));
        return;
    }

    const int dStart = m_spinDetStart->value();
    const int dEnd = m_spinDetEnd->value();
    if (dStart > dEnd) {
        QMessageBox::warning(this, tr("Invalid Detectors"), tr("Start detector cannot be greater than end detector."));
        return;
    }

    const int chunkSize = m_spinChunkSize ? m_spinChunkSize->value() : 5;
    const double jumpCut = (m_spinJumpThreshold ? m_spinJumpThreshold->value() : 0.035) / 100.0;
    const bool applySmoothing = m_chkSmoothGain ? m_chkSmoothGain->isChecked() : true;
    const double chunkMaxChi2 = m_spinChunkMaxChi2 ? m_spinChunkMaxChi2->value() : 25.0;

    // Configure Engine
    RunByRunConfig cfg;
    cfg.runFilePaths = m_runFilePaths;
    cfg.detectorStart = dStart;
    cfg.detectorEnd = dEnd;
    cfg.spectrumChannels = m_comboChannelLength->currentData().toInt();
    cfg.spectrumFormat = SpectrumFormat::LongInt32;
    cfg.anchors = m_anchors;
    cfg.useQuadratic = m_chkQuadratic->isChecked();
    cfg.maxAllowedDriftCh = m_spinDriftTolerance->value();
    cfg.maxAllowedChi2NDF = m_spinMaxChi2 ? m_spinMaxChi2->value() : 5.0;
    cfg.nominalDispersion = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;

    m_isRunning = true;
    m_btnStart->setEnabled(false);
    m_btnChunkCalib->setEnabled(false);
    m_btnCancel->setEnabled(true);
    m_btnExportCal->setEnabled(false);
    m_btnExportUcal->setEnabled(false);
    m_progressBar->setValue(0);
    m_lblStatusText->setText(tr("Starting Pass 2: High-statistics chunked calibration (K=%1, jump cut=%2%, max χ²=%3)...")
                                 .arg(chunkSize).arg(jumpCut * 100.0, 0, 'f', 3).arg(chunkMaxChi2, 0, 'f', 1));

    if (m_workerThread && m_workerThread->isRunning()) {
        if (m_engine) m_engine->requestStop();
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }

    m_engine = std::make_unique<RunByRunEngine>();
    m_engine->setConfig(cfg);
    const auto &baseTraj = !m_pass1Trajectories.empty() ? m_pass1Trajectories : m_completedTrajectories;
    m_engine->setChunkedMode(true, chunkSize, jumpCut, applySmoothing, chunkMaxChi2, baseTraj);

    m_workerThread = new QThread(this);
    m_engine->moveToThread(m_workerThread);

    connect(m_engine.get(), &RunByRunEngine::detectorStarted, this, &RunByRunManager::onDetectorStarted);
    connect(m_engine.get(), &RunByRunEngine::runProcessed, this, &RunByRunManager::onRunProcessed);
    connect(m_engine.get(), &RunByRunEngine::detectorFinished, this, &RunByRunManager::onDetectorFinished);
    connect(m_engine.get(), &RunByRunEngine::progressUpdated, this, &RunByRunManager::onProgressUpdated);
    connect(m_engine.get(), &RunByRunEngine::batchFinished, this, &RunByRunManager::onBatchFinished);

    connect(m_workerThread, &QThread::started, m_engine.get(), &RunByRunEngine::run);
    connect(m_engine.get(), &RunByRunEngine::batchFinished, m_workerThread, &QThread::quit);

    m_workerThread->start();
}

void RunByRunManager::onCancelCalibrationClicked()
{
    if (m_isDownloading) {
        if (m_downloadWorker) {
            m_downloadWorker->requestStop();
            m_lblStatusText->setText(tr("Cancelling background run download..."));
        }
        return;
    }

    if (m_engine) {
        m_engine->requestStop();
        m_lblStatusText->setText(tr("Cancelling calibration run..."));
    }
}

void RunByRunManager::onDetectorStarted(int detId, int totalDetectors)
{
    if (m_engine && m_engine->isStopRequested()) return;
    const int nThreads = m_engine ? m_engine->activeThreadCount() : 1;
    if (nThreads > 1) {
        // Detectors run in parallel: only announce the batch once, before the first progress update
        if (m_progressBar->value() == 0) {
            m_lblStatusText->setText(tr("Processing %1 detectors in parallel on %2 threads...").arg(totalDetectors).arg(nThreads));
        }
        return;
    }
    m_lblStatusText->setText(tr("Processing Detector #%1 of %2 through all runs...").arg(detId).arg(totalDetectors));
}

void RunByRunManager::onRunProcessed(int detId, int runIndex, int totalRuns, const RunCalibResult &result)
{
    Q_UNUSED(totalRuns);
    const int col = detId - m_spinDetStart->value();
    const int row = runIndex;
    if (row < 0 || row >= m_gridMatrix->rowCount() || col < 0 || col >= m_gridMatrix->columnCount()) return;

    QTableWidgetItem *item = m_gridMatrix->item(row, col);
    if (!item) {
        item = new QTableWidgetItem();
        m_gridMatrix->setItem(row, col, item);
    }

    double nomG = (result.nominalGain > 0.0) ? result.nominalGain : ((m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0);

    if (result.status == RunCalibStatus::Success && !result.isFallbackFromPrevious) {
        item->setText("GOOD");
        item->setBackground(QBrush(QColor("#2e7d32"))); // Green
        item->setForeground(QBrush(Qt::white));

        QString tipText;
        if (result.hasRawA1) {
            tipText = QString("Run: %1 | Det: %2 [CHUNK #%3%4]\nNominal: %5 keV/ch\nPass 1 Raw a1: %6\nFinalized a1: %7\na0: %8 ch\ns_res: %9 keV\nchi2/ndf: %10")
                          .arg(result.runFileName).arg(detId)
                          .arg(result.chunkId >= 0 ? QString::number(result.chunkId) : "-")
                          .arg(result.isChunkBoundary ? " (Boundary)" : "")
                          .arg(nomG, 0, 'f', 2)
                          .arg(result.rawA1, 0, 'f', 6)
                          .arg(result.a1, 0, 'f', 6)
                          .arg(result.a0, 0, 'f', 4)
                          .arg(result.sRes, 0, 'f', 4)
                          .arg(result.chi2NDF, 0, 'f', 2);
        } else {
            tipText = QString("Run: %1 | Det: %2\nNominal: %3 keV/ch\na0: %4 ch\na1: %5\ns_res: %6 keV\nchi2/ndf: %7")
                          .arg(result.runFileName).arg(detId)
                          .arg(nomG, 0, 'f', 2)
                          .arg(result.a0, 0, 'f', 4)
                          .arg(result.a1, 0, 'f', 6)
                          .arg(result.sRes, 0, 'f', 4)
                          .arg(result.chi2NDF, 0, 'f', 2);
        }
        item->setToolTip(tipText);
    } else if (result.isFallbackFromPrevious) {
        item->setText(QString("~%1 (R%2)").arg(result.a1, 0, 'f', 4).arg(result.fallbackSourceRun));
        item->setBackground(QBrush(QColor("#e65100"))); // Amber / Orange
        item->setForeground(QBrush(Qt::white));
        item->setToolTip(QString("Run: %1 | Det: %2 [FALLBACK: Adopted Run %3]\nNominal: %4 keV/ch\na0: %5 ch\na1: %6\nNote: %7")
                             .arg(result.runFileName).arg(detId).arg(result.fallbackSourceRun)
                             .arg(nomG, 0, 'f', 2)
                             .arg(result.a0, 0, 'f', 4)
                             .arg(result.a1, 0, 'f', 6)
                             .arg(result.failureReason));
    } else if (result.status == RunCalibStatus::BadChi2) {
        item->setText(tr("INTERVENE"));
        item->setBackground(QBrush(QColor("#f57c00"))); // Vibrant Amber / Orange
        item->setForeground(QBrush(Qt::white));
        item->setToolTip(QString("Run: %1 | Det: %2 [INTERVENE]\nNominal: %3 keV/ch\nReason: %4\n\u03c7\u00b2/ndf: %5\nDouble-click to open spectrum and intervene.")
                             .arg(result.runFileName).arg(detId)
                             .arg(nomG, 0, 'f', 2)
                             .arg(result.failureReason)
                             .arg(result.chi2NDF > 0.0 ? QString::number(result.chi2NDF, 'f', 2) : "-"));
    } else {
        item->setText(tr("FAIL"));
        item->setBackground(QBrush(QColor("#c62828"))); // Red for genuine failures (no peaks found, low stats, etc.)
        item->setForeground(QBrush(Qt::white));
        item->setToolTip(QString("Run: %1 | Det: %2 [FAIL]\nNominal: %3 keV/ch\nReason: %4\nDouble-click to inspect spectrum.")
                             .arg(result.runFileName).arg(detId)
                             .arg(nomG, 0, 'f', 2)
                             .arg(result.failureReason.isEmpty() ? "No peaks found or fit failed" : result.failureReason));
    }

    m_gridMatrix->viewport()->update();
}

void RunByRunManager::onDetectorFinished(int detId, int successCount, int failureCount)
{
    Q_UNUSED(detId);
    Q_UNUSED(successCount);
    Q_UNUSED(failureCount);
}

void RunByRunManager::onProgressUpdated(int percent, const QString &statusText)
{
    // With parallel detectors, updates can arrive slightly out of order: never move the bar backwards
    // (it is reset to 0 when a pass starts), and keep "Cancelling..." visible while workers wind down.
    if (percent < m_progressBar->value()) return;
    m_progressBar->setValue(percent);
    if (m_engine && m_engine->isStopRequested()) return;
    m_lblStatusText->setText(statusText);
}

void RunByRunManager::onBatchFinished(bool cancelled, int totalSuccess, int totalFailures)
{
    Q_UNUSED(totalSuccess);
    Q_UNUSED(totalFailures);
    m_isRunning = false;
    m_btnStart->setEnabled(true);
    m_btnCancel->setEnabled(false);
    m_btnExportCal->setEnabled(true);
    m_btnExportUcal->setEnabled(true);

    if (m_engine) {
        m_completedTrajectories = m_engine->getTrajectories();
        if (!m_engine->isChunkedMode()) {
            m_pass1Trajectories = m_completedTrajectories;
        }
    }
    m_btnChunkCalib->setEnabled(!m_completedTrajectories.empty());

    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait();
        m_workerThread->deleteLater();
        m_workerThread = nullptr;
    }

    if (cancelled) {
        m_lblStatusText->setText(tr("Calibration cancelled by user. Partial results saved."));
    } else {
        int totalSuccess = 0;
        int totalIntervene = 0;
        int totalFailures = 0;
        for (const auto &traj : m_completedTrajectories) {
            for (const auto &r : traj.runResults) {
                if (r.status == RunCalibStatus::Success) {
                    totalSuccess++;
                } else if (r.status == RunCalibStatus::BadChi2) {
                    totalIntervene++;
                } else {
                    totalFailures++;
                }
            }
        }

        QString summaryMsg;
        if (totalIntervene == 0 && totalFailures == 0) {
            summaryMsg = tr("Batch completed! Successfully calibrated: %1 (All OK)").arg(totalSuccess);
        } else {
            summaryMsg = tr("Batch completed! Successfully calibrated: %1, Requiring intervention: %2, Failed fits: %3.")
                             .arg(totalSuccess).arg(totalIntervene).arg(totalFailures);
        }
        m_lblStatusText->setText(summaryMsg);
        m_progressBar->setValue(100);

        // Update plot for currently selected detector
        if (m_comboPlotDet->count() > 0) {
            updatePlot(m_comboPlotDet->currentData().toInt());
        }

        // PROMPT USER AT THE END IF ANY ISSUES OCCURRED
        if (totalIntervene > 0 || totalFailures > 0) {
            showIssueReportModal(totalSuccess, totalIntervene, totalFailures);
        }
    }
}

//==============================================================================
// showIssueReportModal: Prompts the user when runs/detectors have issues
//==============================================================================
void RunByRunManager::showIssueReportModal(int totalSuccess, int totalIntervene, int totalFailures)
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Run-by-Run Calibration Issues Report"));
    dlg.resize(800, 500);
    dlg.setFont(Design::getDialogFont());
    dlg.setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *vbox = new QVBoxLayout(&dlg);
    vbox->setSpacing(8);

    QLabel *lblHeader = new QLabel(&dlg);
    QString headerText;
    if (totalIntervene > 0 && totalFailures > 0) {
        headerText = QString("<h3>⚠️ Calibration Completed: %1 Successful, %2 Requiring Intervention, %3 Failed Fits</h3>"
                             "<p>The following run/detector spectra require attention (no silent interpolation was performed):</p>")
                         .arg(totalSuccess).arg(totalIntervene).arg(totalFailures);
    } else if (totalIntervene > 0) {
        headerText = QString("<h3>⚠️ Calibration Completed: %1 Successful, %2 Requiring Intervention</h3>"
                             "<p>The following run/detector spectra exceeded the &chi;&sup2;/ndf cutoff and require inspection/intervention:</p>")
                         .arg(totalSuccess).arg(totalIntervene);
    } else {
        headerText = QString("<h3>⚠️ Calibration Completed: %1 Successful, %2 Failed Fits</h3>"
                             "<p>The following run/detector spectra encountered fit failures:</p>")
                         .arg(totalSuccess).arg(totalFailures);
    }
    lblHeader->setText(headerText);
    vbox->addWidget(lblHeader);

    QTableWidget *tableIssues = new QTableWidget(&dlg);
    tableIssues->setColumnCount(5);
    tableIssues->setHorizontalHeaderLabels({ tr("Detector"), tr("Run #"), tr("Run File"), tr("Status"), tr("Diagnostic Reason") });
    tableIssues->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tableIssues->horizontalHeader()->setStretchLastSection(true);

    int row = 0;
    for (const auto &traj : m_completedTrajectories) {
        for (const auto &r : traj.runResults) {
            if (r.status != RunCalibStatus::Success) {
                tableIssues->insertRow(row);
                tableIssues->setItem(row, 0, new QTableWidgetItem(QString::number(r.detectorId)));
                tableIssues->setItem(row, 1, new QTableWidgetItem(QString::number(r.runNumber)));
                tableIssues->setItem(row, 2, new QTableWidgetItem(r.runFileName));

                QTableWidgetItem *statusItem = new QTableWidgetItem();
                statusItem->setTextAlignment(Qt::AlignCenter);
                if (r.status == RunCalibStatus::BadChi2) {
                    statusItem->setText(tr("INTERVENE"));
                    statusItem->setBackground(QBrush(QColor("#f57c00"))); // Orange
                    statusItem->setForeground(QBrush(Qt::white));
                } else {
                    statusItem->setText(tr("FAIL"));
                    statusItem->setBackground(QBrush(QColor("#c62828"))); // Red
                    statusItem->setForeground(QBrush(Qt::white));
                }
                tableIssues->setItem(row, 3, statusItem);

                QTableWidgetItem *rItem = new QTableWidgetItem(r.failureReason);
                rItem->setForeground(QBrush(r.status == RunCalibStatus::BadChi2 ? QColor("#ffb74d") : QColor("#ff5252")));
                tableIssues->setItem(row, 4, rItem);
                row++;
            }
        }
    }
    vbox->addWidget(tableIssues, 1);

    QHBoxLayout *btnBox = new QHBoxLayout();
    QPushButton *btnIntervene = new QPushButton(tr("🛠️ Intervene && Fix Fits..."), &dlg);
    btnIntervene->setStyleSheet("font-weight: bold; background-color: #0277bd; color: white; padding: 6px 14px;");
    QPushButton *btnInspect = new QPushButton(tr("🔍 Inspect on Matrix"), &dlg);
    QPushButton *btnClose = new QPushButton(tr("Close Report"), &dlg);
    btnBox->addWidget(btnIntervene);
    btnBox->addWidget(btnInspect);
    btnBox->addStretch(1);
    btnBox->addWidget(btnClose);
    vbox->addLayout(btnBox);

    auto triggerInterventionForSelectedRow = [&]() {
        int r = tableIssues->currentRow();
        if (r >= 0) {
            int detId = tableIssues->item(r, 0)->text().toInt();
            QString runName = tableIssues->item(r, 2)->text();
            for (int rowIdx = 0; rowIdx < static_cast<int>(m_runFilePaths.size()); ++rowIdx) {
                if (QFileInfo(m_runFilePaths[rowIdx]).fileName() == runName) {
                    int colIdx = detId - (m_spinDetStart ? m_spinDetStart->value() : 0);
                    openInterventionDialog(rowIdx, colIdx);
                    // Check if issue was successfully resolved and update report row
                    for (const auto &traj : m_completedTrajectories) {
                        if (traj.detectorId == detId && rowIdx < static_cast<int>(traj.runResults.size())) {
                            if (traj.runResults[rowIdx].status == RunCalibStatus::Success) {
                                QTableWidgetItem *itemStatus = tableIssues->item(r, 3);
                                if (itemStatus) {
                                    itemStatus->setText(tr("ACCEPTED"));
                                    itemStatus->setBackground(QBrush(QColor("#2e7d32")));
                                }
                                QTableWidgetItem *itemDiag = tableIssues->item(r, 4);
                                if (itemDiag) {
                                    itemDiag->setText(tr("RESOLVED / ACCEPTED (Gain = %1)").arg(traj.runResults[rowIdx].a1, 0, 'f', 6));
                                    itemDiag->setForeground(QBrush(QColor("#4caf50")));
                                }
                            }
                            break;
                        }
                    }
                    break;
                }
            }
        }
    };

    connect(btnIntervene, &QPushButton::clicked, triggerInterventionForSelectedRow);
    connect(tableIssues, &QTableWidget::cellDoubleClicked, [=](int, int) {
        triggerInterventionForSelectedRow();
    });

    connect(btnClose, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(btnInspect, &QPushButton::clicked, [&]() {
        int r = tableIssues->currentRow();
        if (r >= 0) {
            int detId = tableIssues->item(r, 0)->text().toInt();
            QString runName = tableIssues->item(r, 2)->text();
            for (int rowIdx = 0; rowIdx < m_gridMatrix->rowCount(); ++rowIdx) {
                if (m_gridMatrix->verticalHeaderItem(rowIdx)->text() == runName) {
                    int colIdx = detId - (m_spinDetStart ? m_spinDetStart->value() : 0);
                    m_gridMatrix->setCurrentCell(rowIdx, colIdx);
                    m_gridMatrix->scrollToItem(m_gridMatrix->item(rowIdx, colIdx));
                    break;
                }
            }
        }
        dlg.accept();
    });

    connect(&dlg, &QDialog::finished, this, [&]() {
        int sCount = 0, iCount = 0, fCount = 0;
        for (const auto &traj : m_completedTrajectories) {
            for (const auto &r : traj.runResults) {
                if (r.status == RunCalibStatus::Success) sCount++;
                else if (r.status == RunCalibStatus::BadChi2) iCount++;
                else fCount++;
            }
        }
        if (iCount == 0 && fCount == 0) {
            m_lblStatusText->setText(tr("Batch completed! Successfully calibrated: %1 (All OK)").arg(sCount));
        } else {
            m_lblStatusText->setText(tr("Batch completed! Successfully calibrated: %1, Requiring intervention: %2, Failed fits: %3.")
                                         .arg(sCount).arg(iCount).arg(fCount));
        }
    });

    dlg.exec();
}

//==============================================================================
// computeSmoothedGains: Moving window smoothing with jump-boundary preservation
//==============================================================================
void RunByRunManager::computeSmoothedGains(std::vector<DriftPlotPoint> &points, int windowSize, bool preserveJumps, double jumpThreshold)
{
    const int n = static_cast<int>(points.size());
    if (n == 0) return;

    if (windowSize < 3) windowSize = 3;
    if (windowSize % 2 == 0) windowSize += 1;
    const int halfW = windowSize / 2;

    // Detect hardware amplifier jumps across consecutive valid runs
    std::vector<bool> isJumpBefore(n, false);
    if (preserveJumps) {
        int prevValidIdx = -1;
        for (int i = 0; i < n; ++i) {
            if (!points[i].isValid) continue;
            if (prevValidIdx >= 0) {
                double dGain = std::abs(points[i].gain - points[prevValidIdx].gain);
                if (dGain >= jumpThreshold) {
                    isJumpBefore[i] = true;
                    points[i].isJumpBoundary = true;
                }
            }
            prevValidIdx = i;
        }
    }

    // Segment partition bounded by hardware jumps
    std::vector<int> segmentId(n, 0);
    int curSeg = 0;
    for (int i = 0; i < n; ++i) {
        if (isJumpBefore[i]) curSeg++;
        segmentId[i] = curSeg;
    }

    const double sigma = std::max(1.0, halfW / 1.5);
    const double twoSigSq = 2.0 * sigma * sigma;

    for (int i = 0; i < n; ++i) {
        if (!points[i].isValid) {
            points[i].hasSmoothedGain = false;
            continue;
        }

        const int seg = segmentId[i];
        double sumW = 0.0;
        double sumWG = 0.0;

        const int jMin = std::max(0, i - halfW);
        const int jMax = std::min(n - 1, i + halfW);

        for (int j = jMin; j <= jMax; ++j) {
            if (!points[j].isValid) continue;
            if (segmentId[j] != seg) continue; // Respect hardware jump boundary

            double dist = static_cast<double>(j - i);
            double w = std::exp(-(dist * dist) / twoSigSq);
            sumW += w;
            sumWG += w * points[j].gain;
        }

        if (sumW > 0.0) {
            points[i].smoothedGain = sumWG / sumW;
            points[i].hasSmoothedGain = true;
        } else {
            points[i].smoothedGain = points[i].gain;
            points[i].hasSmoothedGain = true;
        }
    }
}

//==============================================================================
// getSmoothedTrajectory: Applies jump-aware smoothing to trajectory calibration
//==============================================================================
DetectorTrajectory RunByRunManager::getSmoothedTrajectory(const DetectorTrajectory &traj, int windowSize, bool preserveJumps, double jumpThreshold) const
{
    DetectorTrajectory outTraj = traj;
    const int n = static_cast<int>(outTraj.runResults.size());
    if (n == 0) return outTraj;

    if (windowSize < 3) windowSize = 3;
    if (windowSize % 2 == 0) windowSize += 1;
    const int halfW = windowSize / 2;

    std::vector<bool> isJumpBefore(n, false);
    if (preserveJumps) {
        int prevValidIdx = -1;
        for (int i = 0; i < n; ++i) {
            const auto &res = outTraj.runResults[i];
            if (res.status != RunCalibStatus::Success || res.a1 <= 0.0) continue;
            if (prevValidIdx >= 0) {
                double dGain = std::abs(res.a1 - outTraj.runResults[prevValidIdx].a1);
                if (dGain >= jumpThreshold) {
                    isJumpBefore[i] = true;
                }
            }
            prevValidIdx = i;
        }
    }

    std::vector<int> segmentId(n, 0);
    int curSeg = 0;
    for (int i = 0; i < n; ++i) {
        if (isJumpBefore[i]) curSeg++;
        segmentId[i] = curSeg;
    }

    const double sigma = std::max(1.0, halfW / 1.5);
    const double twoSigSq = 2.0 * sigma * sigma;

    for (int i = 0; i < n; ++i) {
        auto &res = outTraj.runResults[i];
        if (res.status != RunCalibStatus::Success || res.a1 <= 0.0) continue;

        const int seg = segmentId[i];
        double sumW = 0.0;
        double sumWA1 = 0.0;
        double sumWA0 = 0.0;

        const int jMin = std::max(0, i - halfW);
        const int jMax = std::min(n - 1, i + halfW);

        for (int j = jMin; j <= jMax; ++j) {
            const auto &other = outTraj.runResults[j];
            if (other.status != RunCalibStatus::Success || other.a1 <= 0.0) continue;
            if (segmentId[j] != seg) continue;

            double dist = static_cast<double>(j - i);
            double w = std::exp(-(dist * dist) / twoSigSq);
            sumW += w;
            sumWA1 += w * other.a1;
            sumWA0 += w * other.a0;
        }

        if (sumW > 0.0) {
            res.a1 = sumWA1 / sumW;
            res.a0 = sumWA0 / sumW;
        }
    }

    return outTraj;
}

//==============================================================================
// updatePlot
//==============================================================================
void RunByRunManager::updatePlot(int detId)
{
    m_tablePlotData->setRowCount(0);

    const DetectorTrajectory *targetTraj = nullptr;
    for (const auto &traj : m_completedTrajectories) {
        if (traj.detectorId == detId) {
            targetTraj = &traj;
            break;
        }
    }

    if (!targetTraj) {
        // Calibration not yet run, but show all discovered runs for inspection
        const int numRuns = static_cast<int>(m_runFilePaths.size());
        m_tablePlotData->setRowCount(numRuns);
        std::vector<DriftPlotPoint> uncalibPoints;
        uncalibPoints.reserve(numRuns);

        for (int r = 0; r < numRuns; ++r) {
            QFileInfo fi(m_runFilePaths[r]);
            QTableWidgetItem *itemRun = new QTableWidgetItem(QString::number(r + 1));
            itemRun->setData(Qt::UserRole, r);
            itemRun->setTextAlignment(Qt::AlignCenter);
            m_tablePlotData->setItem(r, 0, itemRun);

            QTableWidgetItem *itemFile = new QTableWidgetItem(fi.fileName());
            m_tablePlotData->setItem(r, 1, itemFile);

            double nomG = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;
            QTableWidgetItem *itemNom = new QTableWidgetItem(QString("%1").arg(nomG, 0, 'f', (std::abs(nomG - 0.5) < 0.001 || std::abs(nomG - 1.0) < 0.001) ? 1 : 2));
            itemNom->setTextAlignment(Qt::AlignCenter);
            itemNom->setForeground(QBrush(QColor("#64b5f6")));
            m_tablePlotData->setItem(r, 2, itemNom);

            for (int c = 3; c <= 7; ++c) {
                QTableWidgetItem *it = new QTableWidgetItem("-");
                it->setTextAlignment(Qt::AlignCenter);
                m_tablePlotData->setItem(r, c, it);
            }

            QTableWidgetItem *st = new QTableWidgetItem(tr("Ready (Uncalibrated)"));
            st->setForeground(QBrush(QColor("#90a4ae")));
            st->setTextAlignment(Qt::AlignCenter);
            m_tablePlotData->setItem(r, 8, st);

            DriftPlotPoint pt;
            pt.runIndex = r;
            pt.runNumber = r + 1;
            pt.runFileName = fi.fileName();
            pt.nominalGain = nomG;
            pt.gain = 0.0;
            pt.chi2ndf = 0.0;
            pt.status = RunCalibStatus::Success;
            pt.isFallback = false;
            pt.isValid = false;
            uncalibPoints.push_back(pt);
        }

        if (m_plotWidget) {
            m_plotWidget->setData(detId, uncalibPoints);
        }
        return;
    }

    const int numRuns = static_cast<int>(targetTraj->runResults.size());
    m_tablePlotData->setRowCount(numRuns);
    std::vector<DriftPlotPoint> plotPoints;
    plotPoints.reserve(numRuns);

    const bool isChunkedTraj = targetTraj->isChunked;

    for (int r = 0; r < numRuns; ++r) {
        const auto &res = targetTraj->runResults[r];
        double runNomGain = (res.nominalGain > 0.0) ? res.nominalGain : ((m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0);

        DriftPlotPoint pt;
        pt.runIndex = r;
        pt.runNumber = res.runNumber;
        pt.runFileName = res.runFileName;
        pt.nominalGain = runNomGain;
        pt.gain = res.a1;
        pt.isChunked = isChunkedTraj;

        if (isChunkedTraj && res.hasRawA1) {
            pt.rawGain = res.rawA1;
            pt.hasRawGain = true;
            pt.chunkId = res.chunkId;
            pt.isChunkBoundary = res.isChunkBoundary;
        } else if (r < static_cast<int>(targetTraj->rawRunResults.size())) {
            pt.rawGain = targetTraj->rawRunResults[r].a1;
            pt.hasRawGain = (targetTraj->rawRunResults[r].status == RunCalibStatus::Success);
        }

        pt.chi2ndf = res.chi2NDF;
        pt.status = res.status;
        pt.isFallback = res.isFallbackFromPrevious;
        pt.fallbackSourceRun = res.fallbackSourceRun;
        pt.isValid = (res.status == RunCalibStatus::Success);
        pt.isJumpBoundary = res.isJumpBoundary;
        plotPoints.push_back(pt);
    }

    // Compute smoothed gains if option is checked
    bool doSmooth = m_chkSmoothGain && m_chkSmoothGain->isChecked();
    int win = m_spinSmoothWindow ? m_spinSmoothWindow->value() : 5;
    bool keepJumps = m_chkPreserveJumps ? m_chkPreserveJumps->isChecked() : true;
    double cut = (m_spinJumpThreshold ? m_spinJumpThreshold->value() : 0.035) / 100.0;
    if (doSmooth) {
        computeSmoothedGains(plotPoints, win, keepJumps, cut);
    } else if (isChunkedTraj) {
        for (auto &pt : plotPoints) {
            pt.smoothedGain = pt.gain;
            pt.hasSmoothedGain = pt.isValid;
        }
    }

    for (int r = 0; r < numRuns; ++r) {
        const auto &res = targetTraj->runResults[r];
        const auto &pt = plotPoints[r];

        QTableWidgetItem *itemRun = new QTableWidgetItem(QString::number(res.runNumber));
        itemRun->setData(Qt::UserRole, r);
        itemRun->setTextAlignment(Qt::AlignCenter);
        m_tablePlotData->setItem(r, 0, itemRun);

        m_tablePlotData->setItem(r, 1, new QTableWidgetItem(res.runFileName));

        double runNomGain = pt.nominalGain;
        QTableWidgetItem *itemNom = new QTableWidgetItem(QString("%1").arg(runNomGain, 0, 'f', (std::abs(runNomGain - 0.5) < 0.001 || std::abs(runNomGain - 1.0) < 0.001) ? 1 : 2));
        itemNom->setTextAlignment(Qt::AlignCenter);
        itemNom->setForeground(QBrush(QColor("#64b5f6")));
        m_tablePlotData->setItem(r, 2, itemNom);

        if (res.status == RunCalibStatus::Success && !res.isFallbackFromPrevious) {
            double pass1Gain = pt.hasRawGain ? pt.rawGain : res.a1;
            m_tablePlotData->setItem(r, 3, new QTableWidgetItem(QString::number(pass1Gain, 'f', 6)));

            double finalGainVal = (doSmooth && pt.hasSmoothedGain) ? pt.smoothedGain : res.a1;
            QTableWidgetItem *itemSmooth = new QTableWidgetItem(QString::number(finalGainVal, 'f', 6));
            itemSmooth->setTextAlignment(Qt::AlignCenter);
            itemSmooth->setForeground(QBrush(QColor("#ffd54f")));
            m_tablePlotData->setItem(r, 4, itemSmooth);

            m_tablePlotData->setItem(r, 5, new QTableWidgetItem(QString::number(res.a0, 'f', 4)));
            m_tablePlotData->setItem(r, 6, new QTableWidgetItem(QString::number(res.sRes, 'f', 4)));
            m_tablePlotData->setItem(r, 7, new QTableWidgetItem(QString::number(res.chi2NDF, 'f', 2)));
            QTableWidgetItem *st = new QTableWidgetItem(isChunkedTraj ? QString("CHUNK #%1").arg(pt.chunkId >= 0 ? QString::number(pt.chunkId) : "-") : "OK");
            st->setForeground(QBrush(QColor("#4caf50")));
            st->setTextAlignment(Qt::AlignCenter);
            m_tablePlotData->setItem(r, 8, st);
        } else if (res.isFallbackFromPrevious) {
            double pass1Gain = pt.hasRawGain ? pt.rawGain : res.a1;
            m_tablePlotData->setItem(r, 3, new QTableWidgetItem(QString::number(pass1Gain, 'f', 6)));

            double finalGainVal = (doSmooth && pt.hasSmoothedGain) ? pt.smoothedGain : res.a1;
            QTableWidgetItem *itemSmooth = new QTableWidgetItem(QString::number(finalGainVal, 'f', 6));
            itemSmooth->setTextAlignment(Qt::AlignCenter);
            itemSmooth->setForeground(QBrush(QColor("#ffd54f")));
            m_tablePlotData->setItem(r, 4, itemSmooth);

            m_tablePlotData->setItem(r, 5, new QTableWidgetItem(QString::number(res.a0, 'f', 4)));
            m_tablePlotData->setItem(r, 6, new QTableWidgetItem(QString::number(res.sRes, 'f', 4)));
            m_tablePlotData->setItem(r, 7, new QTableWidgetItem(QString::number(res.chi2NDF, 'f', 2)));
            QTableWidgetItem *st = new QTableWidgetItem(QString("FALLBACK (R%1)").arg(res.fallbackSourceRun));
            st->setForeground(QBrush(QColor("#ffa726")));
            st->setTextAlignment(Qt::AlignCenter);
            st->setToolTip(res.failureReason);
            m_tablePlotData->setItem(r, 8, st);
        } else if (res.status == RunCalibStatus::BadChi2) {
            m_tablePlotData->setItem(r, 3, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 4, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 5, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 6, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 7, new QTableWidgetItem(res.chi2NDF > 0.0 ? QString::number(res.chi2NDF, 'f', 2) : "-"));
            QTableWidgetItem *st = new QTableWidgetItem("INTERVENE");
            st->setForeground(QBrush(QColor("#ffa726")));
            st->setTextAlignment(Qt::AlignCenter);
            st->setToolTip(res.failureReason.isEmpty() ? tr("Double-click to inspect and intervene") : res.failureReason);
            m_tablePlotData->setItem(r, 8, st);
        } else {
            m_tablePlotData->setItem(r, 3, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 4, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 5, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 6, new QTableWidgetItem("-"));
            m_tablePlotData->setItem(r, 7, new QTableWidgetItem("-"));
            QTableWidgetItem *st = new QTableWidgetItem("FAIL");
            st->setForeground(QBrush(QColor("#ef5350")));
            st->setTextAlignment(Qt::AlignCenter);
            st->setToolTip(res.failureReason.isEmpty() ? tr("No peaks found or fit failed") : res.failureReason);
            m_tablePlotData->setItem(r, 8, st);
        }
    }

    if (m_plotWidget) {
        m_plotWidget->setData(detId, plotPoints);
    }
}

void RunByRunManager::onDetectorPlotSelectionChanged(int detIdx)
{
    Q_UNUSED(detIdx);
    if (m_comboPlotDet->count() > 0) {
        updatePlot(m_comboPlotDet->currentData().toInt());
    }
}

//==============================================================================
// inspectSpectrumOnCanvas: Loads spectrum into active pad, fits peaks & auto-zooms
//==============================================================================
void RunByRunManager::inspectSpectrumOnCanvas(int row, int col)
{
    if (row < 0 || row >= static_cast<int>(m_runFilePaths.size())) return;
    const int detStart = m_spinDetStart ? m_spinDetStart->value() : 0;
    const int detId = col + detStart;
    const QString filePath = m_runFilePaths[row];
    if (!m_mainCanvas) return;

    // Ensure file is cached locally if remote
    if (m_isRemoteRuns && !QFile::exists(filePath) && row < static_cast<int>(m_remoteRunPaths.size())) {
        auto sess = RemoteSession::globalSession();
        QString syncErr;
        QString syncPath = filePath;
        if (sess) {
            sess->syncRemoteFileToCache(m_remoteRunPaths[row], syncPath, nullptr, &syncErr);
        }
    }

    syncAnchorsFromTable();

    // 1. Read spectrum data for target run and detector
    std::vector<double> specData;
    QString err, readWarn;
    const int chLen = m_comboChannelLength->currentData().toInt();
    if (!ReadSpectrumData(filePath.toStdString(), SpectrumFormat::LongInt32, chLen, detId, specData, &err, &readWarn) || specData.empty()) {
        QMessageBox::warning(this, tr("Spectrum Read Error"),
                             tr("Could not read spectrum for detector %1 from:\n%2\n\n%3")
                                 .arg(detId).arg(filePath).arg(err));
        return;
    }
    if (!readWarn.isEmpty()) CommandPrompt::logWarning("Run-by-Run", readWarn);

    // 2. Load spectrum into active pad
    const QString specTitle = QString("%1#%2").arg(QFileInfo(filePath).fileName()).arg(detId);
    m_mainCanvas->loadSpectrumDataToPad(specData, specTitle, false);

    const int sel_i = m_mainCanvas->SelectedElement_i;
    const int sel_j = m_mainCanvas->SelectedElement_j;
    TH1F *hist = m_mainCanvas->HijF[sel_i][sel_j];
    if (!hist) return;

    const double dispersion = (m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0;

    TracknHistogram *tHist = dynamic_cast<TracknHistogram*>(hist);
    if (tHist) {
        // If this run/detector already has an accepted calibration, apply it
        const RunCalibResult *savedRunRes = nullptr;
        for (const auto &traj : m_completedTrajectories) {
            if (traj.detectorId == detId) {
                if (row >= 0 && row < static_cast<int>(traj.runResults.size())) {
                    const auto &res = traj.runResults[row];
                    if (res.status == RunCalibStatus::Success && res.a1 > 0.0) {
                        savedRunRes = &res;
                    }
                }
                break;
            }
        }

        if (savedRunRes) {
            tHist->SetCalibration(savedRunRes->a0 * dispersion,
                                  savedRunRes->a1 * dispersion,
                                  savedRunRes->a2 * dispersion);
        } else {
            // Apply nominal dispersion as initial calibration: E(ch) = 0.0 + dispersion * ch
            tHist->SetCalibration(0.0, dispersion, 0.0);
        }
    }

    TVirtualPad *pad = nullptr;
    if (m_mainCanvas->canvas && m_mainCanvas->canvas->getCanvas()) {
        pad = (m_mainCanvas->maxElement_i > 1 || m_mainCanvas->maxElement_j > 1)
            ? m_mainCanvas->canvas->getCanvas()->GetPad((sel_i - 1) * m_mainCanvas->maxElement_j + sel_j)
            : m_mainCanvas->canvas->getCanvas();
    }
    if (!pad) pad = gPad;

    // 3. Clear previous visual markers, fit functions, and labels on this pad
    m_mainCanvas->clearDrawnObjects();
    if (pad && pad->GetListOfPrimitives()) {
        for (auto *obj : m_mainCanvas->autoFitMarkers[sel_i][sel_j]) {
            if (obj) {
                pad->GetListOfPrimitives()->Remove(obj);
            }
        }
    }
    std::vector<TObject*> deletedObjs;
    for (auto *obj : m_mainCanvas->autoFitMarkers[sel_i][sel_j]) {
        if (!obj) continue;
        if (obj == m_mainCanvas->gaussianWithBackgroundFunction) {
            m_mainCanvas->gaussianWithBackgroundFunction = nullptr;
        }
        if (obj == m_mainCanvas->backgroundFunction) {
            m_mainCanvas->backgroundFunction = nullptr;
        }
        if (std::find(deletedObjs.begin(), deletedObjs.end(), obj) == deletedObjs.end()) {
            deletedObjs.push_back(obj);
            delete obj;
        }
    }
    m_mainCanvas->autoFitMarkers[sel_i][sel_j].clear();
    m_mainCanvas->gaussCenters[sel_i][sel_j].clear();
    m_mainCanvas->gaussCentersHeight[sel_i][sel_j].clear();

    // 4. Compute SNIP Compton continuum background across the spectrum and draw it on the canvas
    std::vector<double> peakPositions;
    int fitCount = 0;
    const int totalBins = static_cast<int>(specData.size());

    double sumExpFwhm = 0.0;
    for (const auto &a : m_anchors) {
        sumExpFwhm += std::max(1.5, (a.expectedFwhmCh > 0.0) ? a.expectedFwhmCh : (3.5 / dispersion));
    }
    const double avgExpFwhm = m_anchors.empty() ? 4.0 : (sumExpFwhm / static_cast<double>(m_anchors.size()));
    const int snipIters = std::clamp(static_cast<int>(std::round(4.0 * avgExpFwhm)), 20, 60);
    auto snipPtr = std::make_shared<std::vector<double>>(RunByRunEngine::computeSnipContinuum(specData, snipIters));

    if (pad && totalBins > 4 && snipPtr->size() == specData.size()) {
        pad->cd();
        TH1F *hSnip = new TH1F(Form("rbr_snip_continuum_%d", detId),
                               "SNIP Background Continuum",
                               totalBins, 0.0, static_cast<double>(totalBins));
        hSnip->SetDirectory(nullptr);
        hSnip->SetBit(TH1::kNoStats);
        for (int b = 0; b < totalBins; ++b) {
            hSnip->SetBinContent(b + 1, (*snipPtr)[b]);
        }
        hSnip->SetLineColor(kCyan + 2);
        hSnip->SetLineStyle(7);
        hSnip->SetLineWidth(2);
        hSnip->Draw("HIST L same");
        m_mainCanvas->autoFitMarkers[sel_i][sel_j].push_back(hSnip);
    }

    auto computeSnipChordSlope = [snipPtr](double xMin, double xMax) -> double {
        if (!snipPtr || snipPtr->empty() || xMax <= xMin + 1.0) return 0.0;
        const int c1 = std::clamp(static_cast<int>(std::floor(xMin)), 0, static_cast<int>(snipPtr->size()) - 1);
        const int c2 = std::clamp(static_cast<int>(std::floor(xMax)) - 1, c1, static_cast<int>(snipPtr->size()) - 1);
        if (c2 <= c1) return 0.0;
        const double xMid = 0.5 * static_cast<double>(c1 + c2) + 0.5;
        double sumS = 0.0, sumXS = 0.0, sumXX = 0.0;
        int nB = 0;
        for (int c = c1; c <= c2; ++c) {
            const double dx = (static_cast<double>(c) + 0.5) - xMid;
            const double sVal = std::max(0.0, (*snipPtr)[c]);
            sumS += sVal;
            sumXS += dx * sVal;
            sumXX += dx * dx;
            nB++;
        }
        const double meanS = (nB > 0) ? (sumS / nB) : 0.0;
        const double slopeS = (sumXX > 1e-9) ? (sumXS / sumXX) : 0.0;
        const double maxAbsSlope = 0.05 * std::max(0.25, meanS);
        return (meanS > 0.25) ? std::clamp(slopeS, -maxAbsSlope, maxAbsSlope) : 0.0;
    };

    auto makeSnipFitTF1 = [computeSnipChordSlope](const char *name, double xMin, double xMax) -> TF1* {
        const double slopeS = computeSnipChordSlope(xMin, xMax);
        TF1 *f = new TF1(name,
                         [slopeS](double *x, double *p) -> double {
                             const double sig = std::max(1e-4, std::abs(p[2]));
                             const double dx = (x[0] - p[1]) / sig;
                             const double gaus = (std::abs(dx) < 9.0) ? (p[0] * std::exp(-0.5 * dx * dx)) : 0.0;
                             const double bkg = std::max(0.0, p[3] + slopeS * (x[0] - p[1]));
                             return gaus + bkg;
                         },
                         xMin, xMax, 4);
        f->SetNpx(std::max(150, static_cast<int>((xMax - xMin) * 6.0)));
        return f;
    };

    auto makeSnipBkgTF1 = [computeSnipChordSlope](const char *name, double xMin, double xMax) -> TF1* {
        const double slopeS = computeSnipChordSlope(xMin, xMax);
        TF1 *f = new TF1(name,
                         [slopeS](double *x, double *p) -> double {
                             return std::max(0.0, p[0] + slopeS * (x[0] - p[1]));
                         },
                         xMin, xMax, 2);
        f->SetNpx(std::max(100, static_cast<int>((xMax - xMin) * 4.0)));
        return f;
    };

    for (size_t aIdx = 0; aIdx < m_anchors.size(); ++aIdx) {
        const auto &a = m_anchors[aIdx];

        // Determine best search center: check if this run already has trajectory calibration
        double centerCh = (a.initialChannel > 0.0) ? a.initialChannel : (a.physicalEnergy / dispersion);
        const FittedAnchor *savedFa = nullptr;
        for (const auto &traj : m_completedTrajectories) {
            if (traj.detectorId == detId) {
                if (row >= 0 && row < static_cast<int>(traj.runResults.size())) {
                    const auto &runRes = traj.runResults[row];
                    for (const auto &fa : runRes.fittedAnchors) {
                        if (std::abs(fa.energy - a.physicalEnergy) < 1.0) {
                            if (fa.centroidCh > 0.0) {
                                centerCh = fa.centroidCh;
                                savedFa = &fa;
                            }
                            break;
                        }
                    }
                }
                break;
            }
        }

        bool fitSuccess = false;
        double fittedCentroid = centerCh;

        // If this run already has a saved/accepted fit from intervention or calibration,
        // faithfully draw the accepted fit curve and SNIP-shaped baseline directly on canvas!
        if (savedFa && savedFa->centroidCh > 0.0) {
            fitSuccess = savedFa->isValid;
            fittedCentroid = savedFa->centroidCh;
            const double meanVal = savedFa->centroidCh;
            const double fwhmVal = (savedFa->fwhmCh > 0.2) ? savedFa->fwhmCh : (((a.expectedFwhmCh > 0.0) ? a.expectedFwhmCh : 3.5) / dispersion);
            const double sigmaVal = fwhmVal / 2.35482;
            const double bkgVal = savedFa->background;

            const double windowCh = (a.searchWindowCh > 0.0) ? a.searchWindowCh : std::clamp(fwhmVal * 3.5, 12.0, 45.0);
            const int maxHalfWin = std::max(6, static_cast<int>(std::round(windowCh * 1.5)));
            const int fitHalfWidth = (savedFa->fitWinCh > 1.0)
                ? static_cast<int>(std::round(savedFa->fitWinCh))
                : std::clamp(static_cast<int>(std::round(2.5 * fwhmVal)), 5, maxHalfWin);
            const int fitMin = std::max(1, static_cast<int>(std::floor(meanVal)) - fitHalfWidth);
            const int fitMax = std::min(totalBins - 1, static_cast<int>(std::floor(meanVal)) + fitHalfWidth);

            int binC = hist->FindBin(meanVal);
            double binCounts = (binC >= 1 && binC <= hist->GetNbinsX()) ? hist->GetBinContent(binC) : 0.0;
            double amplVal = (savedFa->amplitude > 0.0) ? savedFa->amplitude : std::max(1.0, binCounts - bkgVal);

            if (pad) pad->cd();

            // Fit function (Gaussian + SNIP-shaped background) in vibrant red (or gray if excluded)
            TF1 *fFit = makeSnipFitTF1(Form("rbr_fit_%d_%d", detId, static_cast<int>(aIdx)), fitMin, fitMax + 1.0);
            fFit->SetParameter(0, amplVal);
            fFit->SetParameter(1, meanVal);
            fFit->SetParameter(2, sigmaVal);
            fFit->SetParameter(3, bkgVal);
            fFit->SetLineColor(savedFa->isValid ? kRed : kGray);
            fFit->SetLineStyle(savedFa->isValid ? 1 : 3);
            fFit->SetLineWidth(savedFa->isValid ? 2 : 1);
            fFit->Draw("same");
            m_mainCanvas->autoFitMarkers[sel_i][sel_j].push_back(fFit);

            // Local SNIP-shaped background function in dashed blue
            TF1 *fBkg = makeSnipBkgTF1(Form("rbr_background_%d_%d", detId, static_cast<int>(aIdx)), fitMin, fitMax + 1.0);
            fBkg->SetParameter(0, bkgVal);
            fBkg->SetParameter(1, meanVal);
            fBkg->SetLineColor(savedFa->isValid ? kBlue : (kGray + 1));
            fBkg->SetLineWidth(2);
            fBkg->SetLineStyle(savedFa->isValid ? 2 : 3);
            fBkg->Draw("same");
            m_mainCanvas->autoFitMarkers[sel_i][sel_j].push_back(fBkg);

            if (savedFa->isValid) {
                const double peakHeight = hist->GetBinContent(hist->FindBin(meanVal));
                m_mainCanvas->gaussCenters[sel_i][sel_j].push_back(meanVal);
                m_mainCanvas->gaussCentersHeight[sel_i][sel_j].push_back(peakHeight);
                fitCount++;
            }
            peakPositions.push_back(fittedCentroid);
            continue;
        }

        const double windowCh = (a.searchWindowCh > 0.0) ? a.searchWindowCh : (5.0 / dispersion);
        const double minCounts = (a.minCounts > 0.0) ? a.minCounts : 20.0;
        FittedAnchor fa = RunByRunEngine::fitAnchorPeak(specData, centerCh, windowCh, minCounts, a.physicalEnergy);
        double baseCentroid = (a.initialChannel > 0.0) ? a.initialChannel : (a.physicalEnergy / dispersion);
        if (!fa.isValid && std::abs(centerCh - baseCentroid) > 0.5) {
            fa = RunByRunEngine::fitAnchorPeak(specData, baseCentroid, windowCh, minCounts, a.physicalEnergy);
        }

        if (fa.isValid) {
            fitSuccess = true;
            fittedCentroid = fa.centroidCh;
            const double meanVal = fa.centroidCh;
            const double sigmaVal = std::max(0.1, fa.fwhmCh / 2.35482);
            const int maxHalfWin = std::max(6, static_cast<int>(std::round(windowCh * 1.5)));
            const int fitHalfWidth = (fa.fitWinCh > 1.0)
                ? static_cast<int>(std::round(fa.fitWinCh))
                : std::clamp(static_cast<int>(std::round(2.5 * fa.fwhmCh)), 5, maxHalfWin);
            const int fitMin = std::max(1, static_cast<int>(std::floor(meanVal)) - fitHalfWidth);
            const int fitMax = std::min(totalBins - 1, static_cast<int>(std::floor(meanVal)) + fitHalfWidth);

            if (pad) pad->cd();

            // Fit function (Gaussian + SNIP-shaped background) in vibrant red
            TF1 *fFit = makeSnipFitTF1(Form("rbr_fit_%d_%d", detId, static_cast<int>(aIdx)), fitMin, fitMax + 1.0);
            fFit->SetParameter(0, fa.amplitude);
            fFit->SetParameter(1, fa.centroidCh);
            fFit->SetParameter(2, sigmaVal);
            fFit->SetParameter(3, fa.background);
            fFit->SetLineColor(kRed);
            fFit->SetLineWidth(2);
            fFit->Draw("same");
            m_mainCanvas->autoFitMarkers[sel_i][sel_j].push_back(fFit);

            // Local SNIP-shaped background function in dashed blue
            TF1 *fBkg = makeSnipBkgTF1(Form("rbr_background_%d_%d", detId, static_cast<int>(aIdx)), fitMin, fitMax + 1.0);
            fBkg->SetParameter(0, fa.background);
            fBkg->SetParameter(1, fa.centroidCh);
            fBkg->SetLineColor(kBlue);
            fBkg->SetLineWidth(2);
            fBkg->SetLineStyle(2);
            fBkg->Draw("same");
            m_mainCanvas->autoFitMarkers[sel_i][sel_j].push_back(fBkg);

            const double peakHeight = hist->GetBinContent(hist->FindBin(meanVal));
            m_mainCanvas->gaussCenters[sel_i][sel_j].push_back(meanVal);
            m_mainCanvas->gaussCentersHeight[sel_i][sel_j].push_back(peakHeight);
            fitCount++;
        }

        peakPositions.push_back(fitSuccess ? fittedCentroid : centerCh);
    }

    // 5. Auto-zoom to the area of our peaks +-10% to the sides
    if (!peakPositions.empty()) {
        const double minPeakX = *std::min_element(peakPositions.begin(), peakPositions.end());
        const double maxPeakX = *std::max_element(peakPositions.begin(), peakPositions.end());
        const double span = maxPeakX - minPeakX;
        // +-10% to the sides of peak span (or 10% of peak position for single peak)
        const double margin = (span > 20.0) ? (0.10 * span) : std::max(30.0, 0.10 * maxPeakX);
        const double totalBinsD = static_cast<double>(hist->GetNbinsX());
        const double zLow = std::max(0.0, minPeakX - margin);
        const double zHigh = std::min(totalBinsD, maxPeakX + margin);

        if (zLow < zHigh) {
            hist->GetXaxis()->SetRangeUser(zLow, zHigh);
            m_mainCanvas->adjustYAxisToVisibleMax(hist);
        }
    }

    // 6. Render peak centroid labels (in raw channels) and update canvas
    m_mainCanvas->renderPeakLabels(sel_i, sel_j);
    m_mainCanvas->updateAxisStatusLabels();

    if (pad) {
        pad->Modified();
        pad->Update();
    }
    if (m_mainCanvas->canvas && m_mainCanvas->canvas->getCanvas()) {
        m_mainCanvas->canvas->getCanvas()->Modified();
        m_mainCanvas->canvas->getCanvas()->Update();
    }



    CommandPrompt::getInstance()->appendPlainText(
        QString("Inspecting run %1 [Detector #%2]: auto-zoomed to peak region, displayed %3 peak fit(s)\n")
            .arg(QFileInfo(filePath).fileName()).arg(detId).arg(fitCount));
}

//==============================================================================
// onCellDoubleClicked: Inspects spectrum on canvas and opens intervention dialog
//==============================================================================
void RunByRunManager::onCellDoubleClicked(int row, int col)
{
    if (row < 0 || row >= static_cast<int>(m_runFilePaths.size())) return;
    openInterventionDialog(row, col);
}

//==============================================================================
// onExportCalClicked: Strict legacy Xtrackn format
//==============================================================================
void RunByRunManager::onExportCalClicked()
{
    if (m_completedTrajectories.empty()) {
        QMessageBox::warning(this, tr("No Data"), tr("No calibration results to export."));
        return;
    }

    bool applySmoothing = m_chkSmoothGain && m_chkSmoothGain->isChecked();
    int smoothWin = m_spinSmoothWindow ? m_spinSmoothWindow->value() : 5;
    bool keepJumps = m_chkPreserveJumps ? m_chkPreserveJumps->isChecked() : true;
    double jumpCut = (m_spinJumpThreshold ? m_spinJumpThreshold->value() : 0.035) / 100.0;

    std::vector<RunCalibResult> allResults;
    for (const auto &traj : m_completedTrajectories) {
        if (applySmoothing) {
            DetectorTrajectory smoothedTraj = getSmoothedTrajectory(traj, smoothWin, keepJumps, jumpCut);
            for (const auto &r : smoothedTraj.runResults) {
                allResults.push_back(r);
            }
        } else {
            for (const auto &r : traj.runResults) {
                allResults.push_back(r);
            }
        }
    }

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("Export Legacy Xtrackn .cal"));
    msgBox.setText(tr("How would you like to export the legacy Xtrackn .cal files?"));
    QPushButton *btnMaster = msgBox.addButton(tr("Single Master .cal File"), QMessageBox::ActionRole);
    QPushButton *btnPerRun = msgBox.addButton(tr("Directory of Per-Run Files (<run>.cal)"), QMessageBox::ActionRole);
    QPushButton *btnCancel = msgBox.addButton(QMessageBox::Cancel);
    msgBox.exec();

    if (msgBox.clickedButton() == btnCancel) return;

    if (msgBox.clickedButton() == btnMaster) {
        QString remotePath;
        bool isRemote = false;
        QString savePath = NuFileDialog::getSaveFileName(this, tr("Save Master Xtrackn Calibration File"),
                                                        "run_calibrations.cal", tr("Xtrackn Calibration (*.cal);;All Files (*.*)"),
                                                        nullptr, &remotePath, &isRemote);
        if (!savePath.isEmpty()) {
            QString err;
            if (SaveXtracknCalFile(savePath, allResults, &err)) {
                if (isRemote && !remotePath.isEmpty()) {
                    if (!NuFileDialog::finishRemoteSave(savePath, remotePath, &err, this)) {
                        return;
                    }
                }
                QString smoothNote = applySmoothing ? tr(" (using smoothed gain, W=%1)").arg(smoothWin) : "";
                QMessageBox::information(this, tr("Export Successful"),
                                         tr("Successfully saved %1 calibration records%2 to:\n%3")
                                             .arg(allResults.size()).arg(smoothNote).arg(isRemote ? remotePath : savePath));
            } else {
                QMessageBox::critical(this, tr("Export Error"), err);
            }
        }
    } else if (msgBox.clickedButton() == btnPerRun) {
        QString remotePath;
        bool isRemote = false;
        QString dirPath = NuFileDialog::getExistingDirectory(this, tr("Select Output Directory for Per-Run .cal Files"),
                                                            QString(), &remotePath, &isRemote);
        if (!dirPath.isEmpty()) {
            QString err;
            if (SaveXtracknPerRunCalFiles(dirPath, allResults, &err)) {
                if (isRemote && !remotePath.isEmpty()) {
                    auto session = RemoteSession::globalSession();
                    if (!session || !session->isConnected()) {
                        QMessageBox::critical(this, tr("SFTP Upload Error"),
                                              tr("Cannot upload per-run files: SSH session is not active."));
                        return;
                    }
                    QString mkdirErr;
                    if (!session->createDirectory(remotePath, &mkdirErr)) {
                        QMessageBox::critical(this, tr("SFTP Upload Error"), mkdirErr);
                        return;
                    }
                    QDir localD(dirPath);
                    for (const QString &f : localD.entryList(QStringList() << "*.cal", QDir::Files)) {
                        QString upErr;
                        if (!session->uploadFile(localD.filePath(f), remotePath + "/" + f, nullptr, &upErr)) {
                            QMessageBox::critical(this, tr("SFTP Upload Error"),
                                                  tr("Failed to upload '%1':\n%2").arg(f, upErr));
                            return;
                        }
                    }
                }
                QString smoothNote = applySmoothing ? tr(" (using smoothed gain, W=%1)").arg(smoothWin) : "";
                QMessageBox::information(this, tr("Export Successful"),
                                         tr("Successfully generated per-run .cal files%1 in directory:\n%2")
                                             .arg(smoothNote).arg(isRemote ? remotePath : dirPath));
            } else {
                QMessageBox::critical(this, tr("Export Error"), err);
            }
        }
    }
}

//==============================================================================
// onExportUcalClicked: NuTrackN Extended format with uncertainties
//==============================================================================
void RunByRunManager::onExportUcalClicked()
{
    if (m_completedTrajectories.empty()) {
        QMessageBox::warning(this, tr("No Data"), tr("No calibration results to export."));
        return;
    }

    bool applySmoothing = m_chkSmoothGain && m_chkSmoothGain->isChecked();
    int smoothWin = m_spinSmoothWindow ? m_spinSmoothWindow->value() : 5;
    bool keepJumps = m_chkPreserveJumps ? m_chkPreserveJumps->isChecked() : true;
    double jumpCut = (m_spinJumpThreshold ? m_spinJumpThreshold->value() : 0.035) / 100.0;

    std::vector<RunCalibResult> allResults;
    for (const auto &traj : m_completedTrajectories) {
        if (applySmoothing) {
            DetectorTrajectory smoothedTraj = getSmoothedTrajectory(traj, smoothWin, keepJumps, jumpCut);
            for (const auto &r : smoothedTraj.runResults) {
                allResults.push_back(r);
            }
        } else {
            for (const auto &r : traj.runResults) {
                allResults.push_back(r);
            }
        }
    }

    QString remotePath;
    bool isRemote = false;
    QString savePath = NuFileDialog::getSaveFileName(this, tr("Save NuTrackN Extended Calibration (.ucal)"),
                                                    "run_calibrations.ucal", tr("NuTrackN Uncertainty Calib (*.ucal);;All Files (*.*)"),
                                                    nullptr, &remotePath, &isRemote);
    if (!savePath.isEmpty()) {
        QString err;
        if (SaveNuTrackNUcalFile(savePath, allResults, &err)) {
            if (isRemote && !remotePath.isEmpty()) {
                if (!NuFileDialog::finishRemoteSave(savePath, remotePath, &err, this)) {
                    return;
                }
            }
            QString smoothNote = applySmoothing ? tr(" (using smoothed gain, W=%1)").arg(smoothWin) : "";
            QMessageBox::information(this, tr("Export Successful"),
                                     tr("Successfully saved %1 uncertainty calibration records%2 to:\n%3")
                                         .arg(allResults.size()).arg(smoothNote).arg(isRemote ? remotePath : savePath));
        } else {
            QMessageBox::critical(this, tr("Export Error"), err);
        }
    }
}

//==============================================================================
// openInterventionDialog: Modal for manual peak inspection, tuning, refitting,
// independent baseline/slope background tuning, parameter locking, and discrimination.
//==============================================================================
void RunByRunManager::openInterventionDialog(int row, int col)
{
    if (row < 0 || row >= static_cast<int>(m_runFilePaths.size())) return;
    const int detStart = m_spinDetStart ? m_spinDetStart->value() : 0;
    const int detId = col + detStart;
    const QString filePath = m_runFilePaths[row];
    const QString runName = QFileInfo(filePath).fileName();

    syncAnchorsFromTable();
    if (m_anchors.empty()) {
        QMessageBox::warning(this, tr("No Anchors"), tr("No anchor lines are defined. Please set up anchor lines first."));
        return;
    }

    // Find current trajectory and result if they exist
    DetectorTrajectory *targetTraj = nullptr;
    for (auto &traj : m_completedTrajectories) {
        if (traj.detectorId == detId) {
            targetTraj = &traj;
            break;
        }
    }

    RunCalibResult curRes;
    if (targetTraj && row < static_cast<int>(targetTraj->runResults.size())) {
        curRes = targetTraj->runResults[row];
    } else {
        curRes.detectorId = detId;
        curRes.runNumber = row + 1;
        curRes.runFileName = runName;
        curRes.fullFilePath = filePath;
        curRes.status = RunCalibStatus::BadChi2;
    }

    const bool isChunkIntervention = (curRes.chunkId >= 0 &&
                                      curRes.chunkStartRun >= 0 &&
                                      curRes.chunkEndRun >= curRes.chunkStartRun &&
                                      curRes.chunkEndRun < static_cast<int>(m_runFilePaths.size()));

    const int chLen = m_comboChannelLength ? m_comboChannelLength->currentData().toInt() : 65536;
    std::vector<double> specData;
    QString err, readWarn;

    if (isChunkIntervention) {
        // Read and composite all runs belonging to this chunk
        for (int rIdx = curRes.chunkStartRun; rIdx <= curRes.chunkEndRun; ++rIdx) {
            const QString rPath = m_runFilePaths[rIdx];
            if (m_isRemoteRuns && !QFile::exists(rPath) && rIdx < static_cast<int>(m_remoteRunPaths.size())) {
                auto sess = RemoteSession::globalSession();
                QString syncErr;
                QString syncPath = rPath;
                if (sess) {
                    sess->syncRemoteFileToCache(m_remoteRunPaths[rIdx], syncPath, nullptr, &syncErr);
                }
            }

            std::vector<double> singleSpec;
            if (ReadSpectrumData(rPath.toStdString(), SpectrumFormat::LongInt32, chLen, detId, singleSpec, &err, &readWarn) && !singleSpec.empty()) {
                if (!readWarn.isEmpty()) CommandPrompt::logWarning("Run-by-Run", readWarn);
                if (specData.empty()) {
                    specData = std::move(singleSpec);
                } else {
                    const size_t nBins = std::min(specData.size(), singleSpec.size());
                    for (size_t b = 0; b < nBins; ++b) {
                        specData[b] += singleSpec[b];
                    }
                }
            }
        }

        if (specData.empty()) {
            QMessageBox::warning(this, tr("Chunk Spectrum Read Error"),
                                 tr("Could not read composite chunk spectrum for detector %1 across runs %2..%3:\n%4")
                                     .arg(detId).arg(curRes.chunkStartRun + 1).arg(curRes.chunkEndRun + 1).arg(err));
            return;
        }

        // Display chunk composite spectrum on main canvas with distinct header
        if (m_mainCanvas) {
            const QString chunkSpecTitle = QString("Chunk #%1 (Runs %2..%3)#%4")
                                               .arg(curRes.chunkId)
                                               .arg(curRes.chunkStartRun + 1)
                                               .arg(curRes.chunkEndRun + 1)
                                               .arg(detId);
            m_mainCanvas->loadSpectrumDataToPad(specData, chunkSpecTitle, false);
        }
    } else {
        // Automatically load single run spectrum and auto-zoom to peak area on main canvas
        inspectSpectrumOnCanvas(row, col);

        if (!ReadSpectrumData(filePath.toStdString(), SpectrumFormat::LongInt32, chLen, detId, specData, &err, &readWarn) || specData.empty()) {
            QMessageBox::warning(this, tr("Spectrum Read Error"),
                                 tr("Could not read spectrum for detector %1 from:\n%2\n\n%3")
                                     .arg(detId).arg(filePath).arg(err));
            return;
        }
        if (!readWarn.isEmpty()) CommandPrompt::logWarning("Run-by-Run", readWarn);
    }

    const double dispersion = (curRes.nominalGain > 0.0) ? curRes.nominalGain : ((m_spinDispersion && m_spinDispersion->value() > 0.0) ? m_spinDispersion->value() : 1.0);
    curRes.nominalGain = dispersion;
    const double runNomGain = dispersion;

    const double maxChi2 = isChunkIntervention
                               ? (m_spinChunkMaxChi2 ? m_spinChunkMaxChi2->value() : 25.0)
                               : (m_spinMaxChi2 ? m_spinMaxChi2->value() : 5.0);
    const bool useQuadratic = m_chkQuadratic ? m_chkQuadratic->isChecked() : false;

    // Make the big calibration manager bugger off so the user has an unobstructed view of the spectrum on the main canvas!
    // RAII Restorer ensures the calibration manager reliably restores to normal and raises to front when inspection ends.
    struct ManagerRestorer {
        QWidget *manager;
        QMainCanvas *mainCanvas;
        ~ManagerRestorer() {
            if (mainCanvas && mainCanvas->getRootCanvas()) {
                mainCanvas->getRootCanvas()->hideZoomHUD();
                if (mainCanvas->getRootCanvas()->getZoomHUD()) {
                    mainCanvas->getRootCanvas()->getZoomHUD()->setHeaderTitle("🎯 AutoFit Target");
                }
            }
            if (manager) {
                manager->showNormal();
                manager->raise();
                manager->activateWindow();
            }
        }
    } restorer{this, m_mainCanvas};

    this->showMinimized();

    // Create Modal Intervention Dialog with the main canvas window as parent
    QWidget *parentWnd = m_mainCanvas ? static_cast<QWidget*>(m_mainCanvas) : this->parentWidget();
    QDialog dlg(parentWnd);
    if (isChunkIntervention) {
        dlg.setWindowTitle(tr("Inspect & Tune Chunk #%1 (Runs %2–%3) — Detector #%4 (%5 keV/ch)")
                               .arg(curRes.chunkId)
                               .arg(curRes.chunkStartRun + 1)
                               .arg(curRes.chunkEndRun + 1)
                               .arg(detId)
                               .arg(runNomGain, 0, 'f', 2));
    } else {
        dlg.setWindowTitle(tr("Inspect & Tune Fit — Run: %1, Detector #%2 (%3 keV/ch)").arg(runName).arg(detId).arg(runNomGain, 0, 'f', 2));
    }
    dlg.setWindowFlags(dlg.windowFlags() | Qt::WindowMinMaxButtonsHint);
    dlg.resize(1020, 620);
    dlg.setFont(Design::getDialogFont());
    dlg.setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainVBox = new QVBoxLayout(&dlg);
    mainVBox->setSpacing(10);

    // 1. Header info banner
    QGroupBox *grpInfo = new QGroupBox(tr("Current Status && Metrics"), &dlg);
    QHBoxLayout *infoLayout = new QHBoxLayout(grpInfo);
    QLabel *lblCurStatus = new QLabel(&dlg);
    QString statusColor = (curRes.status == RunCalibStatus::Success && !curRes.isFallbackFromPrevious) ? "#4caf50"
                         : (curRes.isFallbackFromPrevious ? "#ff9800"
                         : (curRes.status == RunCalibStatus::BadChi2 ? "#ffa726" : "#f44336"));
    QString statusName = (curRes.status == RunCalibStatus::Success && !curRes.isFallbackFromPrevious) ? "GOOD"
                        : (curRes.isFallbackFromPrevious ? QString("FALLBACK (Adopted R%1)").arg(curRes.fallbackSourceRun)
                        : (curRes.status == RunCalibStatus::BadChi2 ? "INTERVENE (High \u03c7\u00b2)" : "FAILED (No Peak / Stats)"));
    lblCurStatus->setText(QString("<b>Current Status:</b> <span style='color:%1; font-weight:bold;'>%2</span> &nbsp;|&nbsp; "
                                  "<b>Nominal:</b> %3 keV/ch &nbsp;|&nbsp; "
                                  "<b>Gain (a1):</b> %4 &nbsp;|&nbsp; "
                                  "<b>Offset (a0):</b> %5 ch &nbsp;|&nbsp; "
                                  "<b>Calibration Line \u03c7\u00b2/ndf:</b> %6 &nbsp;|&nbsp; "
                                  "<b>Cutoff:</b> \u2264 %7")
                              .arg(statusColor)
                              .arg(statusName)
                              .arg(QString::number(runNomGain, 'f', 2))
                              .arg(curRes.a1 > 0.0 ? QString::number(curRes.a1, 'f', 6) : "-")
                              .arg(curRes.a0 != 0.0 ? QString::number(curRes.a0, 'f', 4) : "-")
                              .arg(curRes.chi2NDF > 0.0 ? QString::number(curRes.chi2NDF, 'f', 2) : "-")
                              .arg(QString::number(maxChi2, 'f', 1)));
    infoLayout->addWidget(lblCurStatus);
    mainVBox->addWidget(grpInfo);

    // 2. Interactive Peak Table with Flat Baseline Background and Parameter Locks
    QGroupBox *grpPeaks = new QGroupBox(tr("Peak Anchors, Flat Background Baseline && Parameter Locks"), &dlg);
    QVBoxLayout *peaksVBox = new QVBoxLayout(grpPeaks);

    QTableWidget *tbl = new QTableWidget(&dlg);
    tbl->setColumnCount(8);
    tbl->setHorizontalHeaderLabels({
        tr("Action"),
        tr("Use"),
        tr("Energy (keV)"),
        tr("Centroid (ch) 🔒"),
        tr("Shift (\u0394 ch)"),
        tr("Window (\u00b1 ch)"),
        tr("FWHM (ch) 🔒"),
        tr("Baseline (cts) 🔒")
    });
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setStretchLastSection(true);

    const int nAnchors = static_cast<int>(m_anchors.size());
    tbl->setRowCount(nAnchors);

    struct PeakRowWidgets {
        QPushButton *btnRefit{nullptr};
        QCheckBox *chkUse{nullptr};
        double energy{0.0};
        double energyError{0.05};
        double nominalCentroid{0.0};
        double centroidErrCh{0.05};
        double peakChi2{1.0};
        double amplitude{0.0};
        double lastFittedCentroid{0.0};

        QDoubleSpinBox *spinCentroid{nullptr};
        QPushButton *btnFixCentroid{nullptr};

        QLabel *lblShift{nullptr};

        QDoubleSpinBox *spinWindow{nullptr};

        QDoubleSpinBox *spinFwhm{nullptr};
        QPushButton *btnFixFwhm{nullptr};

        QDoubleSpinBox *spinBkg{nullptr};
        QPushButton *btnFixBkg{nullptr};

        TLine *guideLine{nullptr};
        TF1 *fitFunc{nullptr};
        TF1 *bkgFunc{nullptr};
        TLatex *peakLabel{nullptr};
    };
    std::vector<PeakRowWidgets> rowWidgets(nAnchors);

    auto makeLockButton = [](const QString &paramName, QWidget *parent) -> QPushButton* {
        QPushButton *btn = new QPushButton("🔓", parent);
        btn->setCheckable(true);
        btn->setFixedWidth(28);
        btn->setFixedHeight(24);
        btn->setToolTip(QString(QObject::tr("Lock/Fix %1 during peak refit")).arg(paramName));
        btn->setStyleSheet(
            "QPushButton { background-color: #37474f; color: #cfd8dc; border-radius: 3px; font-size: 10pt; padding: 0px; border: 1px solid #455a64; }"
            "QPushButton:hover { background-color: #455a64; }"
            "QPushButton:checked { background-color: #f57c00; color: #ffffff; border: 1px solid #ffb74d; }"
        );
        QObject::connect(btn, &QPushButton::toggled, btn, [btn](bool checked) {
            btn->setText(checked ? "🔒" : "🔓");
        });
        return btn;
    };

    for (int i = 0; i < nAnchors; ++i) {
        const auto &anc = m_anchors[i];
        rowWidgets[i].energy = anc.physicalEnergy;
        rowWidgets[i].energyError = anc.energyError;

        double nominalCh = (anc.initialChannel > 0.0) ? anc.initialChannel : (anc.physicalEnergy / dispersion);
        rowWidgets[i].nominalCentroid = nominalCh;

        double initCentroid = nominalCh;
        double initCentroidErr = 0.05;
        double initPeakChi2 = 1.0;
        double initFwhm = (anc.expectedFwhmCh > 0.0) ? anc.expectedFwhmCh : (3.5 / dispersion);
        const double searchWinCh = (anc.searchWindowCh > 0.0) ? anc.searchWindowCh : (5.0 / dispersion);
        double initWin = std::clamp(std::round(2.5 * initFwhm), 5.0, std::max(6.0, std::round(searchWinCh * 1.5)));
        double initBkg = 10.0;
        double initAmpl = 0.0;
        bool isUsed = true;
        bool foundSaved = false;

        for (const auto &fa : curRes.fittedAnchors) {
            if (std::abs(fa.energy - anc.physicalEnergy) < 1.0) {
                foundSaved = true;
                if (fa.centroidCh > 0.0) {
                    initCentroid = fa.centroidCh;
                    if (fa.fwhmCh > 0.2) initFwhm = fa.fwhmCh;
                    initWin = (fa.fitWinCh > 1.0)
                        ? fa.fitWinCh
                        : std::clamp(std::round(2.5 * initFwhm), 5.0, std::max(6.0, std::round(searchWinCh * 1.5)));
                    initBkg = fa.background;
                    initAmpl = fa.amplitude;
                    if (fa.centroidErrCh > 0.0) {
                        initCentroidErr = fa.centroidErrCh;
                    }
                    if (fa.chi2 > 0.0) {
                        initPeakChi2 = fa.chi2;
                    }
                }
                isUsed = fa.isValid;
                break;
            }
        }

        if (!foundSaved && !specData.empty()) {
            double centerCh = nominalCh;
            double windowCh = searchWinCh;
            double minCounts = (anc.minCounts > 0.0) ? anc.minCounts : 20.0;
            FittedAnchor fa = RunByRunEngine::fitAnchorPeak(specData, centerCh, windowCh, minCounts, anc.physicalEnergy);
            if (!fa.isValid && std::abs(centerCh - nominalCh) > 0.5) {
                fa = RunByRunEngine::fitAnchorPeak(specData, nominalCh, windowCh, minCounts, anc.physicalEnergy);
            }
            if (fa.isValid && fa.centroidCh > 0.0) {
                initCentroid = fa.centroidCh;
                if (fa.fwhmCh > 0.2) initFwhm = fa.fwhmCh;
                initWin = (fa.fitWinCh > 1.0)
                    ? fa.fitWinCh
                    : std::clamp(std::round(2.5 * initFwhm), 5.0, std::max(6.0, std::round(searchWinCh * 1.5)));
                initBkg = fa.background;
                initAmpl = fa.amplitude;
                if (fa.centroidErrCh > 0.0) initCentroidErr = fa.centroidErrCh;
                if (fa.chi2 > 0.0) initPeakChi2 = fa.chi2;
                isUsed = true;
                foundSaved = true;
            }
        }
        rowWidgets[i].centroidErrCh = initCentroidErr;
        rowWidgets[i].peakChi2 = initPeakChi2;
        rowWidgets[i].amplitude = initAmpl;
        rowWidgets[i].lastFittedCentroid = initCentroid;

        // Estimate flat background from 3-bin window edge minimum if no saved anchor was found
        if (!foundSaved && !specData.empty()) {
            const int totalB = static_cast<int>(specData.size());
            const int cBin = std::clamp(static_cast<int>(std::round(initCentroid)), 1, totalB - 2);
            const int hw = std::clamp(static_cast<int>(std::round(1.5 * initFwhm)), 4, std::max(5, static_cast<int>(std::round(initWin))));
            const int c1 = std::max(1, cBin - hw);
            const int c2 = std::min(totalB - 2, cBin + hw);
            double lSum = 0.0, rSum = 0.0;
            int nL = 0, nR = 0;
            for (int c = c1; c <= std::min(c2, c1 + 2); ++c) { lSum += specData[c]; nL++; }
            for (int c = std::max(c1, c2 - 2); c <= c2; ++c) { rSum += specData[c]; nR++; }
            initBkg = std::max(0.0, std::min(nL > 0 ? lSum / nL : specData[c1], nR > 0 ? rSum / nR : specData[c2]));
        }

        // Col 0: Refit Peak button at the start of the row with explicit text and generous width
        QPushButton *btnRefit = new QPushButton(tr("🔄 Refit Peak"), tbl);
        btnRefit->setMinimumWidth(110);
        btnRefit->setStyleSheet(
            "QPushButton {"
            "  background-color: #0277bd;"
            "  color: #ffffff;"
            "  font-weight: bold;"
            "  border-radius: 3px;"
            "  padding: 4px 10px;"
            "  border: 1px solid #0288d1;"
            "}"
            "QPushButton:hover { background-color: #039be5; }"
            "QPushButton:pressed { background-color: #01579b; }"
        );
        btnRefit->setToolTip(tr("Refit this anchor peak (respecting any locked parameters 🔒)"));
        rowWidgets[i].btnRefit = btnRefit;
        tbl->setCellWidget(i, 0, btnRefit);

        // Col 1: Checkbox
        QWidget *chkWidget = new QWidget(tbl);
        QHBoxLayout *chkLayout = new QHBoxLayout(chkWidget);
        chkLayout->setContentsMargins(0, 0, 0, 0);
        chkLayout->setAlignment(Qt::AlignCenter);
        QCheckBox *chk = new QCheckBox(chkWidget);
        chk->setChecked(isUsed);
        chkLayout->addWidget(chk);
        rowWidgets[i].chkUse = chk;
        tbl->setCellWidget(i, 1, chkWidget);

        // Col 2: Energy label
        QTableWidgetItem *eItem = new QTableWidgetItem(QString("%1 \u00b1 %2").arg(anc.physicalEnergy, 0, 'f', 2).arg(anc.energyError, 0, 'f', 2));
        eItem->setFlags(Qt::ItemIsEnabled);
        eItem->setTextAlignment(Qt::AlignCenter);
        tbl->setItem(i, 2, eItem);

        // Col 3: Centroid SpinBox + Lock Button
        QWidget *wCentroid = new QWidget(tbl);
        QHBoxLayout *lCentroid = new QHBoxLayout(wCentroid);
        lCentroid->setContentsMargins(2, 2, 2, 2);
        lCentroid->setSpacing(4);
        QDoubleSpinBox *spinC = new QDoubleSpinBox(wCentroid);
        spinC->setRange(1.0, chLen - 1);
        spinC->setDecimals(2);
        spinC->setSingleStep(0.1);
        spinC->setValue(initCentroid);
        QPushButton *btnFixC = makeLockButton(tr("Centroid"), wCentroid);
        lCentroid->addWidget(spinC, 1);
        lCentroid->addWidget(btnFixC);
        rowWidgets[i].spinCentroid = spinC;
        rowWidgets[i].btnFixCentroid = btnFixC;
        tbl->setCellWidget(i, 3, wCentroid);

        // Col 4: Shift Indicator Badge
        QLabel *lblShift = new QLabel(tbl);
        lblShift->setAlignment(Qt::AlignCenter);
        double delta = initCentroid - nominalCh;
        QString sign = (delta > 0.005) ? "+" : "";
        lblShift->setText(QString("\u0394 %1%2 ch").arg(sign).arg(delta, 0, 'f', 2));
        lblShift->setStyleSheet("color: #90a4ae; font-weight: bold; padding: 2px 6px;");
        rowWidgets[i].lblShift = lblShift;
        tbl->setCellWidget(i, 4, lblShift);

        // Col 5: Search Window SpinBox
        QDoubleSpinBox *spinW = new QDoubleSpinBox(tbl);
        spinW->setRange(2.0, 200.0);
        spinW->setDecimals(1);
        spinW->setSingleStep(1.0);
        spinW->setValue(initWin);
        spinW->setToolTip(tr("Search and fit half-window in channels (\u00b1 \u0394ch) around centroid."));
        rowWidgets[i].spinWindow = spinW;
        tbl->setCellWidget(i, 5, spinW);

        // Col 6: FWHM SpinBox + Lock Button
        QWidget *wFwhm = new QWidget(tbl);
        QHBoxLayout *lFwhm = new QHBoxLayout(wFwhm);
        lFwhm->setContentsMargins(2, 2, 2, 2);
        lFwhm->setSpacing(4);
        QDoubleSpinBox *spinF = new QDoubleSpinBox(wFwhm);
        spinF->setRange(0.2, 50.0);
        spinF->setDecimals(2);
        spinF->setSingleStep(0.1);
        spinF->setValue(initFwhm);
        QPushButton *btnFixF = makeLockButton(tr("FWHM"), wFwhm);
        lFwhm->addWidget(spinF, 1);
        lFwhm->addWidget(btnFixF);
        rowWidgets[i].spinFwhm = spinF;
        rowWidgets[i].btnFixFwhm = btnFixF;
        tbl->setCellWidget(i, 6, wFwhm);

        // Col 7: Baseline Background SpinBox + Lock Button
        QWidget *wBkg = new QWidget(tbl);
        QHBoxLayout *lBkg = new QHBoxLayout(wBkg);
        lBkg->setContentsMargins(2, 2, 2, 2);
        lBkg->setSpacing(4);
        QDoubleSpinBox *spinB = new QDoubleSpinBox(wBkg);
        spinB->setRange(0.0, 10000000.0);
        spinB->setDecimals(1);
        spinB->setSingleStep(1.0);
        spinB->setValue(initBkg);
        spinB->setToolTip(tr("Flat baseline offset (cts) across peak fitting region."));
        QPushButton *btnFixB = makeLockButton(tr("Baseline"), wBkg);
        lBkg->addWidget(spinB, 1);
        lBkg->addWidget(btnFixB);
        rowWidgets[i].spinBkg = spinB;
        rowWidgets[i].btnFixBkg = btnFixB;
        tbl->setCellWidget(i, 7, wBkg);
    }

    peaksVBox->addWidget(tbl);
    mainVBox->addWidget(grpPeaks);

    // 3. Live Recalibration & Preview Panel
    QGroupBox *grpPreview = new QGroupBox(tr("Live Recalibration Preview"), &dlg);
    QHBoxLayout *prevLayout = new QHBoxLayout(grpPreview);
    QLabel *lblPreviewStatus = new QLabel(&dlg);
    lblPreviewStatus->setFont(QFont("Arial", 10, QFont::Bold));
    prevLayout->addWidget(lblPreviewStatus);
    mainVBox->addWidget(grpPreview);

    QPushButton *btnOptionB = new QPushButton(tr("✅ Apply Adjusted Fit (Mark GOOD)"), &dlg);
    btnOptionB->setStyleSheet("font-weight: bold; background-color: #2e7d32; color: white; padding: 6px 14px;");

    QPushButton *btnOptionA = new QPushButton(tr("⚠️ Force Accept As-Is"), &dlg);
    btnOptionA->setStyleSheet("font-weight: bold; background-color: #f57c00; color: white; padding: 6px 12px;");

    QPushButton *btnOptionC = new QPushButton(tr("❌ Reject (Make it FAIL)"), &dlg);
    btnOptionC->setStyleSheet("font-weight: bold; background-color: #c62828; color: white; padding: 6px 12px;");

    QPushButton *btnCancel = new QPushButton(tr("Done / Cancel"), &dlg);
    btnCancel->setStyleSheet("font-weight: bold; background-color: #455a64; color: white; padding: 6px 12px;");

    RunCalibResult liveCalibResult;

    const int s_i = m_mainCanvas ? m_mainCanvas->SelectedElement_i : 1;
    const int s_j = m_mainCanvas ? m_mainCanvas->SelectedElement_j : 1;
    TVirtualPad *activePad = nullptr;
    if (m_mainCanvas && m_mainCanvas->canvas && m_mainCanvas->canvas->getCanvas()) {
        activePad = (m_mainCanvas->maxElement_i > 1 || m_mainCanvas->maxElement_j > 1)
            ? m_mainCanvas->canvas->getCanvas()->GetPad((s_i - 1) * m_mainCanvas->maxElement_j + s_j)
            : m_mainCanvas->canvas->getCanvas();
    }
    if (!activePad) activePad = gPad;

    // Clean up generic PeakLabels from inspectSpectrumOnCanvas so dedicated rbr_peak_label annotations take over
    if (activePad && activePad->GetListOfPrimitives()) {
        std::vector<TObject*> toRemove;
        TIter next(activePad->GetListOfPrimitives());
        while (TObject *obj = next()) {
            if (obj && obj->InheritsFrom(TLatex::Class())) {
                TNamed *named = dynamic_cast<TNamed*>(obj);
                if (named && strcmp(named->GetName(), "PeakLabel") == 0) {
                    toRemove.push_back(obj);
                }
            }
        }
        for (TObject *obj : toRemove) {
            activePad->GetListOfPrimitives()->Remove(obj);
            delete obj;
        }
    }

    // Helper to update on-screen visual ROOT canvas marker guideline, fit curve, baseline, and centroid label
    int currentInspectedPeak = 0;

    auto updatePeakInspectorHUD = [&](int peakIdx) {
        if (peakIdx < 0 || peakIdx >= nAnchors) return;
        if (!m_mainCanvas || !m_mainCanvas->getRootCanvas()) return;

        double cCh = rowWidgets[peakIdx].spinCentroid ? rowWidgets[peakIdx].spinCentroid->value() : rowWidgets[peakIdx].nominalCentroid;
        double fCh = rowWidgets[peakIdx].spinFwhm ? rowWidgets[peakIdx].spinFwhm->value() : 3.0;
        double wCh = rowWidgets[peakIdx].spinWindow ? rowWidgets[peakIdx].spinWindow->value() : std::clamp(fCh * 3.5, 12.0, 45.0);
        double en = rowWidgets[peakIdx].energy;
        double chi2 = rowWidgets[peakIdx].peakChi2;

        int halfRange = std::max(25, static_cast<int>(std::round(wCh * 1.3)));

        QString fitInfo = (chi2 > 0.0)
            ? QString("FWHM %1 ch  •  \u03c7\u00b2 %2").arg(fCh, 0, 'f', 1).arg(chi2, 0, 'f', 2)
            : QString("FWHM %1 ch").arg(fCh, 0, 'f', 1);

        QString headerTitle = QString("🔍 Anchor Peak #%1 (%2 keV)")
                                  .arg(peakIdx + 1)
                                  .arg(en, 0, 'f', 1);

        if (m_mainCanvas->getRootCanvas()->getZoomHUD()) {
            m_mainCanvas->getRootCanvas()->getZoomHUD()->setHeaderTitle(headerTitle);
        }

        // Smart screen positioning: place HUD adjacent to dlg
        QScreen *screen = dlg.screen();
        if (!screen) screen = QGuiApplication::primaryScreen();
        QRect screenGeo = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

        int hudW = 360;
        int hudH = 230;
        if (m_mainCanvas->getRootCanvas()->getZoomHUD()) {
            hudW = m_mainCanvas->getRootCanvas()->getZoomHUD()->width();
            hudH = m_mainCanvas->getRootCanvas()->getZoomHUD()->height();
        }

        int targetX = dlg.geometry().right() + 10;
        int targetY = dlg.geometry().top() + 30;

        if (targetX + hudW > screenGeo.right() - 10) {
            targetX = dlg.geometry().left() - hudW - 10;
        }
        if (targetX < screenGeo.left() + 10) {
            targetX = screenGeo.right() - hudW - 20;
        }
        if (targetY + hudH > screenGeo.bottom() - 10) {
            targetY = std::max(screenGeo.top() + 10, screenGeo.bottom() - hudH - 10);
        }
        QPoint hudPos(targetX, targetY);

        m_mainCanvas->getRootCanvas()->showZoomHUDAtChannel(cCh, fitInfo, halfRange, &hudPos);
    };

    auto updateCanvasPeakOverlay = [&](int peakIdx) {
        if (peakIdx < 0 || peakIdx >= nAnchors) return;
        if (!m_mainCanvas) return;

        double cCh = rowWidgets[peakIdx].spinCentroid->value();
        double fCh = rowWidgets[peakIdx].spinFwhm->value();
        double bkgVal = rowWidgets[peakIdx].spinBkg->value();
        double nomCh = rowWidgets[peakIdx].nominalCentroid;
        double wCh = rowWidgets[peakIdx].spinWindow ? rowWidgets[peakIdx].spinWindow->value() : std::clamp(fCh * 3.5, 12.0, 45.0);

        bool isUsed = rowWidgets[peakIdx].chkUse ? rowWidgets[peakIdx].chkUse->isChecked() : true;

        // 1. Update table shift badge
        if (isUsed) {
            double delta = cCh - nomCh;
            QString sign = (delta > 0.005) ? "+" : "";
            rowWidgets[peakIdx].lblShift->setText(QString("\u0394 %1%2 ch").arg(sign).arg(delta, 0, 'f', 2));
            if (std::abs(delta) < 0.01) {
                rowWidgets[peakIdx].lblShift->setStyleSheet("color: #90a4ae; font-weight: bold; padding: 2px 6px;");
            } else if (std::abs(delta) < 2.0) {
                rowWidgets[peakIdx].lblShift->setStyleSheet("color: #81c784; font-weight: bold; padding: 2px 6px; background-color: rgba(76, 175, 80, 0.18); border-radius: 3px;");
            } else if (std::abs(delta) < 5.0) {
                rowWidgets[peakIdx].lblShift->setStyleSheet("color: #ffb74d; font-weight: bold; padding: 2px 6px; background-color: rgba(255, 152, 0, 0.18); border-radius: 3px;");
            } else {
                rowWidgets[peakIdx].lblShift->setStyleSheet("color: #ef5350; font-weight: bold; padding: 2px 6px; background-color: rgba(244, 67, 54, 0.18); border-radius: 3px;");
            }
        } else {
            rowWidgets[peakIdx].lblShift->setText(tr("(Excluded)"));
            rowWidgets[peakIdx].lblShift->setStyleSheet("color: #78909c; font-style: italic; padding: 2px 6px;");
        }

        // 2. Active ROOT pad & spectrum histogram
        TH1F *h = m_mainCanvas->HijF[s_i][s_j];
        if (!h) return;

        if (activePad) activePad->cd();

        // 3. Visual Guideline TLine at current centroid
        TLine *guideLine = rowWidgets[peakIdx].guideLine;
        const auto &padMarkers = m_mainCanvas->autoFitMarkers[s_i][s_j];
        if (guideLine && (std::find(padMarkers.begin(), padMarkers.end(), static_cast<TObject*>(guideLine)) == padMarkers.end()
                          || (activePad && activePad->GetListOfPrimitives() && !activePad->GetListOfPrimitives()->FindObject(guideLine)))) {
            guideLine = nullptr;
            rowWidgets[peakIdx].guideLine = nullptr;
        }
        if (!guideLine) {
            guideLine = new TLine();
            guideLine->SetLineColor(kYellow + 1);
            guideLine->SetLineWidth(2);
            guideLine->SetLineStyle(7); // Dashed bright yellow line
            guideLine->Draw();
            rowWidgets[peakIdx].guideLine = guideLine;
            m_mainCanvas->autoFitMarkers[s_i][s_j].push_back(guideLine);
        }
        double yMax = h->GetMaximum();
        guideLine->SetX1(cCh);
        guideLine->SetX2(cCh);
        guideLine->SetY1(0.0);
        guideLine->SetY2(yMax * 1.05);

        // 4. Gaussian + Straight-Chord SNIP Background Fit Function TF1
        int binC = h->FindBin(cCh);
        double binCounts = (binC >= 1 && binC <= h->GetNbinsX()) ? h->GetBinContent(binC) : 0.0;
        double ampl = std::max(1.0, binCounts - bkgVal);
        rowWidgets[peakIdx].amplitude = ampl;
        double sigma = std::max(0.2, fCh / 2.35482);
        const int fitHalfW = std::max(3, static_cast<int>(std::round(wCh)));
        const int fitMin = std::max(1, static_cast<int>(std::floor(cCh)) - fitHalfW);
        const int fitMax = std::min(h->GetNbinsX() - 1, static_cast<int>(std::floor(cCh)) + fitHalfW);
        double xMin = static_cast<double>(fitMin);
        double xMax = static_cast<double>(fitMax) + 1.0;

        TH1F *hSnipPad = activePad ? dynamic_cast<TH1F*>(activePad->GetPrimitive(Form("rbr_snip_continuum_%d", detId))) : nullptr;
        auto evalPadChordSlope = [hSnipPad](double xLeft, double xRight) -> double {
            if (!hSnipPad || xRight <= xLeft + 1.0) return 0.0;
            const int b1 = std::clamp(hSnipPad->FindBin(xLeft), 1, hSnipPad->GetNbinsX());
            const int b2 = std::clamp(hSnipPad->FindBin(xRight - 1e-4), b1, hSnipPad->GetNbinsX());
            if (b2 <= b1) return 0.0;
            const double xMid = 0.5 * (hSnipPad->GetBinCenter(b1) + hSnipPad->GetBinCenter(b2));
            double sumS = 0.0, sumXS = 0.0, sumXX = 0.0;
            int nB = 0;
            for (int b = b1; b <= b2; ++b) {
                const double dx = hSnipPad->GetBinCenter(b) - xMid;
                const double sVal = std::max(0.0, hSnipPad->GetBinContent(b));
                sumS += sVal;
                sumXS += dx * sVal;
                sumXX += dx * dx;
                nB++;
            }
            const double meanS = (nB > 0) ? (sumS / nB) : 0.0;
            const double slopeS = (sumXX > 1e-9) ? (sumXS / sumXX) : 0.0;
            const double maxAbsSlope = 0.05 * std::max(0.25, meanS);
            return (meanS > 0.25) ? std::clamp(slopeS, -maxAbsSlope, maxAbsSlope) : 0.0;
        };

        TF1 *fFit = rowWidgets[peakIdx].fitFunc;
        if (fFit && (std::find(m_mainCanvas->autoFitMarkers[s_i][s_j].begin(),
                               m_mainCanvas->autoFitMarkers[s_i][s_j].end(),
                               static_cast<TObject*>(fFit)) == m_mainCanvas->autoFitMarkers[s_i][s_j].end()
                     || (activePad && activePad->GetListOfPrimitives() && !activePad->GetListOfPrimitives()->FindObject(fFit)))) {
            fFit = nullptr;
            rowWidgets[peakIdx].fitFunc = nullptr;
        }
        if (!fFit && activePad) {
            fFit = dynamic_cast<TF1*>(activePad->GetPrimitive(Form("rbr_fit_%d_%d", detId, peakIdx)));
        }
        if (!fFit) {
            fFit = new TF1(Form("rbr_fit_%d_%d", detId, peakIdx),
                           [evalPadChordSlope, fitHalfW](double *x, double *p) -> double {
                               const double sig = std::max(1e-4, std::abs(p[2]));
                               const double dx = (x[0] - p[1]) / sig;
                               const double gaus = (std::abs(dx) < 9.0) ? (p[0] * std::exp(-0.5 * dx * dx)) : 0.0;
                               const double slopeS = evalPadChordSlope(p[1] - fitHalfW, p[1] + fitHalfW + 1.0);
                               const double bkg = std::max(0.0, p[3] + slopeS * (x[0] - p[1]));
                               return gaus + bkg;
                           },
                           xMin, xMax, 4);
            fFit->SetNpx(std::max(150, static_cast<int>((xMax - xMin) * 6.0)));
            fFit->SetLineColor(kRed);
            fFit->SetLineWidth(2);
            fFit->Draw("same");
            m_mainCanvas->autoFitMarkers[s_i][s_j].push_back(fFit);
        }
        rowWidgets[peakIdx].fitFunc = fFit;
        fFit->SetRange(xMin, xMax);
        fFit->SetParameter(0, ampl);
        fFit->SetParameter(1, cCh);
        fFit->SetParameter(2, sigma);
        fFit->SetParameter(3, bkgVal);

        // 5. Local Straight-Chord SNIP Baseline Background Function TF1
        TF1 *fBkg = rowWidgets[peakIdx].bkgFunc;
        if (fBkg && (std::find(m_mainCanvas->autoFitMarkers[s_i][s_j].begin(),
                               m_mainCanvas->autoFitMarkers[s_i][s_j].end(),
                               static_cast<TObject*>(fBkg)) == m_mainCanvas->autoFitMarkers[s_i][s_j].end()
                     || (activePad && activePad->GetListOfPrimitives() && !activePad->GetListOfPrimitives()->FindObject(fBkg)))) {
            fBkg = nullptr;
            rowWidgets[peakIdx].bkgFunc = nullptr;
        }
        if (!fBkg && activePad) {
            fBkg = dynamic_cast<TF1*>(activePad->GetPrimitive(Form("rbr_background_%d_%d", detId, peakIdx)));
        }
        if (!fBkg) {
            fBkg = new TF1(Form("rbr_background_%d_%d", detId, peakIdx),
                           [evalPadChordSlope, fitHalfW](double *x, double *p) -> double {
                               const double slopeS = evalPadChordSlope(p[1] - fitHalfW, p[1] + fitHalfW + 1.0);
                               return std::max(0.0, p[0] + slopeS * (x[0] - p[1]));
                           },
                           xMin, xMax, 2);
            fBkg->SetNpx(std::max(100, static_cast<int>((xMax - xMin) * 4.0)));
            fBkg->SetLineColor(kBlue);
            fBkg->SetLineWidth(2);
            fBkg->SetLineStyle(2);
            fBkg->Draw("same");
            m_mainCanvas->autoFitMarkers[s_i][s_j].push_back(fBkg);
        }
        rowWidgets[peakIdx].bkgFunc = fBkg;
        fBkg->SetRange(xMin, xMax);
        fBkg->SetParameter(0, bkgVal);
        if (fBkg->GetNpar() >= 2) {
            fBkg->SetParameter(1, cCh);
        }

        // 6. Centroid Text Label TLatex directly over peak
        TLatex *peakLabel = rowWidgets[peakIdx].peakLabel;
        if (peakLabel && (std::find(m_mainCanvas->autoFitMarkers[s_i][s_j].begin(),
                                    m_mainCanvas->autoFitMarkers[s_i][s_j].end(),
                                    static_cast<TObject*>(peakLabel)) == m_mainCanvas->autoFitMarkers[s_i][s_j].end()
                          || (activePad && activePad->GetListOfPrimitives() && !activePad->GetListOfPrimitives()->FindObject(peakLabel)))) {
            peakLabel = nullptr;
            rowWidgets[peakIdx].peakLabel = nullptr;
        }
        if (!peakLabel && activePad) {
            peakLabel = dynamic_cast<TLatex*>(activePad->GetPrimitive(Form("rbr_peak_label_%d_%d", detId, peakIdx)));
        }
        if (!peakLabel) {
            peakLabel = new TLatex();
            peakLabel->SetName(Form("rbr_peak_label_%d_%d", detId, peakIdx));
            peakLabel->SetTextFont(Design::getRootGraphFont(3));
            peakLabel->SetTextSize(20);
            peakLabel->SetTextAlign(21); // Centered horizontally at peak center, bottom-aligned
            peakLabel->Draw();
            rowWidgets[peakIdx].peakLabel = peakLabel;
            m_mainCanvas->autoFitMarkers[s_i][s_j].push_back(peakLabel);
        }
        rowWidgets[peakIdx].peakLabel = peakLabel;
        const double peakHeight = (binC >= 1 && binC <= h->GetNbinsX()) ? h->GetBinContent(binC) : 0.0;
        peakLabel->SetX(cCh);
        peakLabel->SetY(peakHeight);
        TracknHistogram *tHist = dynamic_cast<TracknHistogram*>(h);
        double dispEnergy = (tHist && tHist->IsCalibrated()) ? tHist->ChannelToEnergy(cCh) : (cCh * dispersion);
        if (isUsed) {
            const Color_t textCol = (Design::getGraphBackgroundColor().lightness() > 130) ? kBlack : kWhite;
            peakLabel->SetTextColor(textCol);
            peakLabel->SetTitle(Form("%.2f", dispEnergy));
        } else {
            peakLabel->SetTextColor(kGray);
            peakLabel->SetTitle(Form("(%.2f)", dispEnergy));
        }

        // 7. Keep mainCanvas gaussCenters in sync with active peak centroids
        m_mainCanvas->gaussCenters[s_i][s_j].clear();
        m_mainCanvas->gaussCentersHeight[s_i][s_j].clear();
        for (int k = 0; k < nAnchors; ++k) {
            if (rowWidgets[k].chkUse && rowWidgets[k].chkUse->isChecked()) {
                double cent = rowWidgets[k].spinCentroid ? rowWidgets[k].spinCentroid->value() : rowWidgets[k].nominalCentroid;
                int b = h->FindBin(cent);
                double ht = (b >= 1 && b <= h->GetNbinsX()) ? h->GetBinContent(b) : 0.0;
                m_mainCanvas->gaussCenters[s_i][s_j].push_back(cent);
                m_mainCanvas->gaussCentersHeight[s_i][s_j].push_back(ht);
            }
        }

        if (!isUsed) {
            guideLine->SetLineColor(kGray);
            guideLine->SetLineStyle(3);
            fFit->SetLineColor(kGray);
            fFit->SetLineStyle(3);
            fFit->SetLineWidth(1);
            fBkg->SetLineColor(kGray + 1);
            fBkg->SetLineStyle(3);
        } else {
            guideLine->SetLineColor(kYellow + 1);
            guideLine->SetLineStyle(7);
            fFit->SetLineColor(kRed);
            fFit->SetLineStyle(1);
            fFit->SetLineWidth(2);
            fBkg->SetLineColor(kBlue);
            fBkg->SetLineStyle(2);
        }

        if (activePad) {
            activePad->Modified();
            activePad->Update();
        }
        if (m_mainCanvas->canvas && m_mainCanvas->canvas->getCanvas()) {
            m_mainCanvas->canvas->getCanvas()->Modified();
            m_mainCanvas->canvas->getCanvas()->Update();
        }

        if (peakIdx == currentInspectedPeak) {
            updatePeakInspectorHUD(peakIdx);
        }
    };

    auto recalcLivePreview = [&]() {
        std::vector<FittedAnchor> allAnchors;
        std::vector<FittedAnchor> activeAnchors;
        for (int i = 0; i < nAnchors; ++i) {
            FittedAnchor fa;
            fa.energy = rowWidgets[i].energy;
            fa.energyErr = rowWidgets[i].energyError;
            fa.centroidCh = rowWidgets[i].spinCentroid->value();
            fa.centroidErrCh = std::max(0.01, rowWidgets[i].centroidErrCh);
            fa.fwhmCh = rowWidgets[i].spinFwhm->value();
            fa.background = rowWidgets[i].spinBkg->value();
            fa.amplitude = rowWidgets[i].amplitude;
            fa.chi2 = rowWidgets[i].peakChi2;
            fa.fitWinCh = rowWidgets[i].spinWindow ? rowWidgets[i].spinWindow->value() : std::clamp(std::round(2.5 * fa.fwhmCh), 5.0, 45.0);
            fa.isValid = (rowWidgets[i].chkUse && rowWidgets[i].chkUse->isChecked());
            allAnchors.push_back(fa);
            if (fa.isValid) {
                activeAnchors.push_back(fa);
            }
        }

        if (activeAnchors.size() < 2) {
            lblCurStatus->setText(QString("<b>Current Status:</b> <span style='color:#f44336; font-weight:bold;'>INSUFFICIENT PEAKS (%1 &lt; 2)</span> &nbsp;|&nbsp; "
                                          "<b>Gain (a1):</b> - &nbsp;|&nbsp; "
                                          "<b>Offset (a0):</b> - &nbsp;|&nbsp; "
                                          "<b>Residual (s_res):</b> - &nbsp;|&nbsp; "
                                          "<b>Calibration Line \u03c7\u00b2/ndf:</b> - &nbsp;|&nbsp; "
                                          "<b>Cutoff:</b> \u2264 %2")
                                      .arg(activeAnchors.size())
                                      .arg(QString::number(maxChi2, 'f', 1)));
            lblPreviewStatus->setText(tr("<span style='color:#f44336;'>⚠️ Insufficient peaks selected (%1). At least 2 required for energy calibration.</span>").arg(activeAnchors.size()));
            if (btnOptionB) {
                btnOptionB->setEnabled(false);
                btnOptionB->setText(tr("⚠️ Insufficient Peaks"));
                btnOptionB->setStyleSheet("font-weight: bold; background-color: #78909c; color: white; padding: 6px 14px;");
            }

            liveCalibResult = RunCalibResult();
            liveCalibResult.detectorId = detId;
            liveCalibResult.runNumber = row + 1;
            liveCalibResult.runFileName = runName;
            liveCalibResult.fullFilePath = filePath;
            liveCalibResult.nominalGain = runNomGain;
            liveCalibResult.fittedAnchors = allAnchors;
            liveCalibResult.status = RunCalibStatus::NoPeakInWindow;
            return;
        }

        if (btnOptionB) btnOptionB->setEnabled(true);

        RunCalibResult res;
        res.detectorId = detId;
        res.runNumber = row + 1;
        res.runFileName = runName;
        res.fullFilePath = filePath;
        res.nominalGain = runNomGain;

        bool ok = RunByRunEngine::computeCalibration(activeAnchors, useQuadratic, res, maxChi2, runNomGain);
        // computeCalibration populates outResult.fittedAnchors with valid only;
        // preserve all anchors including isValid flags for accurate state persistence
        res.fittedAnchors = allAnchors;
        liveCalibResult = res;

        QString chi2Str = QString::number(res.chi2NDF, 'f', 2);
        QString gainStr = QString::number(res.a1, 'f', 6);
        QString offStr = QString::number(res.a0, 'f', 4);
        QString resStr = QString::number(res.sRes, 'f', 4);

        QString statusColor = (ok && res.status == RunCalibStatus::Success) ? "#4caf50" : "#ffa726";
        QString statusName = (ok && res.status == RunCalibStatus::Success) ? "GOOD (Acceptable \u03c7\u00b2)" : "INTERVENE (High \u03c7\u00b2)";

        QString batchFlagNotice;
        if (curRes.status != RunCalibStatus::Success || !curRes.failureReason.isEmpty()) {
            const QString reasonText = curRes.failureReason.isEmpty()
                ? tr("Flagged during batch run")
                : curRes.failureReason;
            batchFlagNotice = QString("<br><b>Batch Flag / Failure Reason:</b> <span style='color:#ff8a80; font-weight:bold;'>%1</span>")
                                  .arg(reasonText);
        }

        lblCurStatus->setText(QString("<b>Live Preview Status:</b> <span style='color:%1; font-weight:bold;'>%2</span> &nbsp;|&nbsp; "
                                      "<b>Gain (a1):</b> %3 &nbsp;|&nbsp; "
                                      "<b>Offset (a0):</b> %4 ch &nbsp;|&nbsp; "
                                      "<b>Residual (s_res):</b> %5 keV &nbsp;|&nbsp; "
                                      "<b>Calibration \u03c7\u00b2/ndf:</b> <span style='color:%1; font-weight:bold;'>%6</span> &nbsp;|&nbsp; "
                                      "<b>Cutoff:</b> \u2264 %7%8")
                                  .arg(statusColor)
                                  .arg(statusName)
                                  .arg(gainStr)
                                  .arg(offStr)
                                  .arg(resStr)
                                  .arg(chi2Str)
                                  .arg(QString::number(maxChi2, 'f', 1))
                                  .arg(batchFlagNotice));

        if (ok && res.status == RunCalibStatus::Success) {
            lblPreviewStatus->setText(QString("<span style='color:#4caf50;'>✅ ACCEPTABLE CALIBRATION: Gain (a1) = %1 | Offset (a0) = %2 ch | Residual (s_res) = %3 keV | <b>Energy Calibration Line \u03c7\u00b2/ndf = %4</b> (\u2264 %5 cutoff)</span>"
                                              "<br><span style='color:#90a4ae; font-size:9pt; font-weight:normal;'>Calibration successfully recomputed using %6 anchor(s).</span>")
                                          .arg(gainStr).arg(offStr).arg(resStr).arg(chi2Str).arg(maxChi2, 0, 'f', 1).arg(activeAnchors.size()));
            if (btnOptionB) {
                btnOptionB->setText(tr("✅ Apply Adjusted Fit (Mark GOOD)"));
                btnOptionB->setStyleSheet("font-weight: bold; background-color: #2e7d32; color: white; padding: 6px 14px;");
            }
        } else {
            lblPreviewStatus->setText(QString("<span style='color:#ff9800;'>⚠️ HIGH \u03c7\u00b2 CALIBRATION: Gain (a1) = %1 | Offset (a0) = %2 ch | Residual (s_res) = %3 keV | <b>Energy Calibration Line \u03c7\u00b2/ndf = %4</b> (> %5 cutoff)</span>"
                                              "<br><span style='color:#90a4ae; font-size:9pt; font-weight:normal;'>Calibration recomputed with %6 anchor(s), but \u03c7\u00b2/ndf exceeds threshold.</span>")
                                          .arg(gainStr).arg(offStr).arg(resStr).arg(chi2Str).arg(maxChi2, 0, 'f', 1).arg(activeAnchors.size()));
            if (btnOptionB) {
                btnOptionB->setText(tr("⚠️ Apply Fit (High \u03c7\u00b2)"));
                btnOptionB->setStyleSheet("font-weight: bold; background-color: #f57c00; color: white; padding: 6px 14px;");
            }
        }

        TracknHistogram *tHist = (s_i >= 1 && s_i < 12 && s_j >= 1 && s_j < 12)
            ? dynamic_cast<TracknHistogram*>(m_mainCanvas->HijF[s_i][s_j]) : nullptr;
        if (tHist) {
            if (ok && res.a1 > 0.0) {
                tHist->SetCalibration(res.a0 * dispersion, res.a1 * dispersion, res.a2 * dispersion);
            } else {
                tHist->SetCalibration(0.0, dispersion, 0.0);
            }
            m_mainCanvas->updateAxisStatusLabels();
        }

        // Live update the displayed energy text on existing peak labels for all anchors
        for (int k = 0; k < nAnchors; ++k) {
            TLatex *lbl = rowWidgets[k].peakLabel;
            const auto &markers = m_mainCanvas->autoFitMarkers[s_i][s_j];
            if (lbl && std::find(markers.begin(), markers.end(), static_cast<TObject*>(lbl)) == markers.end()) {
                rowWidgets[k].peakLabel = nullptr;
                lbl = nullptr;
            }
            if (lbl && activePad && activePad->GetListOfPrimitives() && activePad->GetListOfPrimitives()->FindObject(lbl)) {
                double cent = rowWidgets[k].spinCentroid ? rowWidgets[k].spinCentroid->value() : rowWidgets[k].nominalCentroid;
                double dispEnergy = (tHist && tHist->IsCalibrated()) ? tHist->ChannelToEnergy(cent) : (cent * dispersion);
                bool isUsed = rowWidgets[k].chkUse ? rowWidgets[k].chkUse->isChecked() : true;
                if (isUsed) {
                    const Color_t textCol = (Design::getGraphBackgroundColor().lightness() > 130) ? kBlack : kWhite;
                    lbl->SetTextColor(textCol);
                    lbl->SetTitle(Form("%.2f", dispEnergy));
                } else {
                    lbl->SetTextColor(kGray);
                    lbl->SetTitle(Form("(%.2f)", dispEnergy));
                }
            }
        }

        if (activePad) {
            activePad->Modified();
            activePad->Update();
        }
        if (m_mainCanvas && m_mainCanvas->canvas && m_mainCanvas->canvas->getCanvas()) {
            m_mainCanvas->canvas->getCanvas()->Modified();
            m_mainCanvas->canvas->getCanvas()->Update();
        }
    };

    // Helper to perform Gaussian refit for a given peak index when user clicks "🔄 Refit Peak"
    auto executeRefit = [&](int peakIdx) {
        if (peakIdx < 0 || peakIdx >= nAnchors) return;
        currentInspectedPeak = peakIdx;
        double cCh = rowWidgets[peakIdx].spinCentroid->value();
        double fCh = rowWidgets[peakIdx].spinFwhm->value();
        double bkgVal = rowWidgets[peakIdx].spinBkg->value();
        double wCh = rowWidgets[peakIdx].spinWindow ? rowWidgets[peakIdx].spinWindow->value() : std::clamp(fCh * 3.5, 12.0, 45.0);
        double en = rowWidgets[peakIdx].energy;
        const double prevCentroidErr = rowWidgets[peakIdx].centroidErrCh;

        FitFixedParams fixed;
        fixed.fixCentroid = rowWidgets[peakIdx].btnFixCentroid && rowWidgets[peakIdx].btnFixCentroid->isChecked();
        fixed.fixedCentroid = cCh;

        fixed.fixFwhm = rowWidgets[peakIdx].btnFixFwhm && rowWidgets[peakIdx].btnFixFwhm->isChecked();
        fixed.fixedFwhm = fCh;

        fixed.fixBaseline = rowWidgets[peakIdx].btnFixBkg && rowWidgets[peakIdx].btnFixBkg->isChecked();
        fixed.fixedBaseline = bkgVal;
        fixed.useExactFitWin = true;

        // Refit directly using the user's chosen fitting half-window wCh from the Window (±ch) spinbox
        FittedAnchor fa = RunByRunEngine::fitAnchorPeakWithFixed(specData, cCh, wCh, 5.0, en, fixed);
        if (fa.isValid) {
            if (!fixed.fixCentroid) {
                rowWidgets[peakIdx].spinCentroid->blockSignals(true);
                rowWidgets[peakIdx].spinCentroid->setValue(fa.centroidCh);
                rowWidgets[peakIdx].spinCentroid->blockSignals(false);
            }
            if (!fixed.fixFwhm) {
                rowWidgets[peakIdx].spinFwhm->blockSignals(true);
                rowWidgets[peakIdx].spinFwhm->setValue(std::max(0.4, fa.fwhmCh));
                rowWidgets[peakIdx].spinFwhm->blockSignals(false);
            }
            if (!fixed.fixBaseline && fa.background > 0.0) {
                rowWidgets[peakIdx].spinBkg->blockSignals(true);
                rowWidgets[peakIdx].spinBkg->setValue(fa.background);
                rowWidgets[peakIdx].spinBkg->blockSignals(false);
            }
            rowWidgets[peakIdx].amplitude = fa.amplitude;
            rowWidgets[peakIdx].lastFittedCentroid = fa.centroidCh;

            if (fixed.fixCentroid && prevCentroidErr >= 0.02) {
                rowWidgets[peakIdx].centroidErrCh = prevCentroidErr;
            } else {
                rowWidgets[peakIdx].centroidErrCh = std::max(0.02, fa.centroidErrCh);
            }
            rowWidgets[peakIdx].peakChi2 = fa.chi2;

            rowWidgets[peakIdx].chkUse->setChecked(true);
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);

            QString lockMsg;
            if (fixed.fixCentroid || fixed.fixFwhm || fixed.fixBaseline) {
                lockMsg = tr(" (respecting locked parameters)");
            }
            QToolTip::showText(rowWidgets[peakIdx].btnRefit->mapToGlobal(QPoint(0, 0)),
                               tr("Fitted successfully%1:\nCentroid = %2 \u00b1 %3 ch\nPeak Fit \u03c7\u00b2/ndf = %4\nFWHM = %5 ch\nBaseline = %6 cts")
                                   .arg(lockMsg)
                                   .arg(rowWidgets[peakIdx].spinCentroid->value(), 0, 'f', 2)
                                   .arg(rowWidgets[peakIdx].centroidErrCh, 0, 'f', 3)
                                   .arg(rowWidgets[peakIdx].peakChi2 > 0.0 ? QString::number(rowWidgets[peakIdx].peakChi2, 'f', 2) : "-")
                                   .arg(rowWidgets[peakIdx].spinFwhm->value(), 0, 'f', 2)
                                   .arg(rowWidgets[peakIdx].spinBkg->value(), 0, 'f', 1));
        } else {
            QMessageBox::information(&dlg, tr("Refit Notice"),
                                     tr("Could not converge Gaussian fit around channel %1. You can nudge parameters manually or lock specific values.")
                                         .arg(cCh, 0, 'f', 1));
        }
    };

    // Connect peak table selection to inspect peak on the floating HUD
    connect(tbl, &QTableWidget::currentCellChanged, &dlg, [&](int r, int, int, int) {
        if (r >= 0 && r < nAnchors) {
            currentInspectedPeak = r;
            updatePeakInspectorHUD(r);
        }
    });
    connect(tbl, &QTableWidget::cellClicked, &dlg, [&](int r, int) {
        if (r >= 0 && r < nAnchors) {
            currentInspectedPeak = r;
            updatePeakInspectorHUD(r);
        }
    });

    // Connect spinboxes, checkboxes, and refit buttons to live recalc and on-screen canvas feedback
    for (int i = 0; i < nAnchors; ++i) {
        int peakIdx = i;

        connect(rowWidgets[i].chkUse, &QCheckBox::toggled, &dlg, [&, peakIdx](bool checked) {
            currentInspectedPeak = peakIdx;
            if (!checked) {
                rowWidgets[peakIdx].lblShift->setText(tr("(Excluded)"));
                rowWidgets[peakIdx].lblShift->setStyleSheet("color: #78909c; font-style: italic; padding: 2px 6px;");
            }
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);
        });

        connect(rowWidgets[i].spinCentroid, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&, peakIdx](double) {
            currentInspectedPeak = peakIdx;
            if (rowWidgets[peakIdx].centroidErrCh <= 0.02) {
                rowWidgets[peakIdx].centroidErrCh = std::clamp(rowWidgets[peakIdx].spinFwhm->value() / 20.0, 0.03, 0.5);
            }
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);
        });

        connect(rowWidgets[i].spinWindow, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&, peakIdx](double) {
            currentInspectedPeak = peakIdx;
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);
        });

        connect(rowWidgets[i].spinFwhm, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&, peakIdx](double) {
            currentInspectedPeak = peakIdx;
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);
        });

        connect(rowWidgets[i].spinBkg, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&, peakIdx](double) {
            currentInspectedPeak = peakIdx;
            recalcLivePreview();
            updateCanvasPeakOverlay(peakIdx);
        });

        // Refit button action: manual immediate refit
        connect(rowWidgets[i].btnRefit, &QPushButton::clicked, &dlg, [&, peakIdx]() {
            currentInspectedPeak = peakIdx;
            executeRefit(peakIdx);
        });
    }

    recalcLivePreview();
    // Synchronize canvas peak overlays with current table values immediately upon opening
    for (int i = 0; i < nAnchors; ++i) {
        updateCanvasPeakOverlay(i);
    }
    if (nAnchors > 0) {
        currentInspectedPeak = 0;
        tbl->selectRow(0);
        updatePeakInspectorHUD(0);
    }

    // 4. Action Buttons (Option A, Option B, Option C, Inspect on Canvas, Cancel)
    QHBoxLayout *actionLayout = new QHBoxLayout();

    QPushButton *btnCanvas = new QPushButton(tr("🔄 Redraw Canvas"), &dlg);
    btnCanvas->setStyleSheet("font-weight: bold; background-color: #0277bd; color: white; padding: 6px 12px;");
    btnCanvas->setToolTip(tr("Redraw the spectrum histogram and peak fit curves on the main canvas."));
    connect(btnCanvas, &QPushButton::clicked, &dlg, [&]() {
        for (int i = 0; i < nAnchors; ++i) {
            rowWidgets[i].guideLine = nullptr;
            rowWidgets[i].fitFunc = nullptr;
            rowWidgets[i].bkgFunc = nullptr;
            rowWidgets[i].peakLabel = nullptr;
        }
        inspectSpectrumOnCanvas(row, col);
        if (activePad && activePad->GetListOfPrimitives()) {
            std::vector<TObject*> toRemove;
            TIter next(activePad->GetListOfPrimitives());
            while (TObject *obj = next()) {
                if (obj && obj->InheritsFrom(TLatex::Class())) {
                    TNamed *named = dynamic_cast<TNamed*>(obj);
                    if (named && strcmp(named->GetName(), "PeakLabel") == 0) {
                        toRemove.push_back(obj);
                    }
                }
            }
            for (TObject *obj : toRemove) {
                activePad->GetListOfPrimitives()->Remove(obj);
                delete obj;
            }
        }
        for (int i = 0; i < nAnchors; ++i) {
            updateCanvasPeakOverlay(i);
        }
    });
    actionLayout->addWidget(btnCanvas);

    QPushButton *btnPeek = new QPushButton(tr("👁️ Minimize to View Canvas"), &dlg);
    btnPeek->setStyleSheet("font-weight: bold; background-color: #37474f; color: white; padding: 6px 12px;");
    btnPeek->setToolTip(tr("Temporarily minimize this dialog to the taskbar to inspect the full ROOT canvas without obstruction. Click its taskbar icon to restore."));
    connect(btnPeek, &QPushButton::clicked, &dlg, [&dlg, this]() {
        if (m_mainCanvas && m_mainCanvas->getRootCanvas()) {
            m_mainCanvas->getRootCanvas()->hideZoomHUD();
        }
        dlg.showMinimized();
    });
    actionLayout->addWidget(btnPeek);

    actionLayout->addStretch(1);

    actionLayout->addWidget(btnOptionB);
    actionLayout->addWidget(btnOptionA);
    actionLayout->addWidget(btnOptionC);
    actionLayout->addWidget(btnCancel);
    mainVBox->addLayout(actionLayout);

    connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);

    class DialogMoveFilter : public QObject {
    public:
        std::function<void()> onMoved;
        DialogMoveFilter(QObject *parent, std::function<void()> cb) : QObject(parent), onMoved(std::move(cb)) {}
    protected:
        bool eventFilter(QObject *obj, QEvent *ev) override {
            if (ev->type() == QEvent::Move || ev->type() == QEvent::Resize) {
                if (onMoved) onMoved();
            } else if (ev->type() == QEvent::WindowStateChange) {
                QWidget *w = qobject_cast<QWidget*>(obj);
                if (w && !w->isMinimized() && onMoved) {
                    onMoved();
                }
            }
            return QObject::eventFilter(obj, ev);
        }
    };
    dlg.installEventFilter(new DialogMoveFilter(&dlg, [&]() {
        if (!dlg.isMinimized()) {
            updatePeakInspectorHUD(currentInspectedPeak);
        }
    }));

    connect(&dlg, &QDialog::finished, &dlg, [&]() {
        if (m_mainCanvas && m_mainCanvas->getRootCanvas()) {
            m_mainCanvas->getRootCanvas()->hideZoomHUD();
            if (m_mainCanvas->getRootCanvas()->getZoomHUD()) {
                m_mainCanvas->getRootCanvas()->getZoomHUD()->setHeaderTitle("🎯 AutoFit Target");
            }
        }
    });

    // Apply Option B: Apply Adjusted Fit
    connect(btnOptionB, &QPushButton::clicked, &dlg, [&]() {
        recalcLivePreview();
        int validCount = 0;
        for (const auto &fa : liveCalibResult.fittedAnchors) {
            if (fa.isValid) validCount++;
        }
        if (validCount < 2 || liveCalibResult.a1 <= 0.0) {
            QMessageBox::warning(&dlg, tr("Invalid Calibration"),
                                 tr("Cannot apply calibration: at least 2 valid peak fits with positive slope are required."));
            return;
        }

        liveCalibResult.status = (liveCalibResult.chi2NDF <= maxChi2 && !std::isnan(liveCalibResult.chi2NDF))
                                 ? RunCalibStatus::Success : RunCalibStatus::BadChi2;
        liveCalibResult.isFallbackFromPrevious = false;
        liveCalibResult.nominalGain = runNomGain;
        liveCalibResult.failureReason = (liveCalibResult.status == RunCalibStatus::BadChi2)
                                        ? QString("Reduced Chi2/ndf (%1) exceeds cutoff of %2").arg(liveCalibResult.chi2NDF, 0, 'f', 2).arg(maxChi2, 0, 'f', 1)
                                        : "";

        // Update or insert into trajectories
        if (!targetTraj) {
            DetectorTrajectory newTraj;
            newTraj.detectorId = detId;
            newTraj.runResults.resize(m_runFilePaths.size());
            for (size_t rIdx = 0; rIdx < m_runFilePaths.size(); ++rIdx) {
                newTraj.runResults[rIdx].runNumber = static_cast<int>(rIdx + 1);
                newTraj.runResults[rIdx].runFileName = QFileInfo(m_runFilePaths[rIdx]).fileName();
                newTraj.runResults[rIdx].fullFilePath = m_runFilePaths[rIdx];
                newTraj.runResults[rIdx].detectorId = detId;
                newTraj.runResults[rIdx].status = RunCalibStatus::BadChi2;
            }
            m_completedTrajectories.push_back(newTraj);
            targetTraj = &m_completedTrajectories.back();
        }

        const int startApplyRow = isChunkIntervention ? curRes.chunkStartRun : row;
        const int endApplyRow = isChunkIntervention ? curRes.chunkEndRun : row;

        for (int applyR = startApplyRow; applyR <= endApplyRow; ++applyR) {
            if (applyR < 0 || applyR >= static_cast<int>(targetTraj->runResults.size())) continue;
            // When intervening on a chunk, do not overwrite runs that were excluded from the chunk
            if (isChunkIntervention && targetTraj->runResults[applyR].chunkId != curRes.chunkId) continue;

            const bool wasFailure = (targetTraj->runResults[applyR].status != RunCalibStatus::Success);
            RunCalibResult runCal = liveCalibResult;
            runCal.runNumber = applyR + 1;
            runCal.runFileName = QFileInfo(m_runFilePaths[applyR]).fileName();
            runCal.fullFilePath = m_runFilePaths[applyR];
            runCal.detectorId = detId;
            runCal.chunkId = curRes.chunkId;
            runCal.chunkStartRun = curRes.chunkStartRun;
            runCal.chunkEndRun = curRes.chunkEndRun;
            runCal.isChunkBoundary = (applyR == curRes.chunkStartRun);

            targetTraj->runResults[applyR] = runCal;

            if (wasFailure && liveCalibResult.status == RunCalibStatus::Success) {
                targetTraj->successCount++;
                if (targetTraj->failureCount > 0) targetTraj->failureCount--;
            } else if (!wasFailure && liveCalibResult.status != RunCalibStatus::Success) {
                if (targetTraj->successCount > 0) targetTraj->successCount--;
                targetTraj->failureCount++;
            }

            // Update Matrix Cell
            QTableWidgetItem *item = m_gridMatrix->item(applyR, col);
            if (!item) {
                item = new QTableWidgetItem();
                m_gridMatrix->setItem(applyR, col, item);
            }
            if (liveCalibResult.status == RunCalibStatus::Success) {
                item->setText("GOOD");
                item->setBackground(QBrush(QColor("#2e7d32")));
            } else {
                item->setText("INTERVENE");
                item->setBackground(QBrush(QColor("#ffa726")));
            }
            item->setForeground(QBrush(Qt::white));
            item->setToolTip(QString("Run: %1 | Det: %2%3 [MANUALLY ADJUSTED]\na0: %4 ch\na1: %5\ns_res: %6 keV\nchi2/ndf: %7")
                                 .arg(runCal.runFileName).arg(detId)
                                 .arg(isChunkIntervention ? QString(" [CHUNK #%1]").arg(curRes.chunkId) : "")
                                 .arg(liveCalibResult.a0, 0, 'f', 4)
                                 .arg(liveCalibResult.a1, 0, 'f', 6)
                                 .arg(liveCalibResult.sRes, 0, 'f', 4)
                                 .arg(liveCalibResult.chi2NDF, 0, 'f', 2));
        }

        // Update last valid centroids
        targetTraj->lastValidCentroids.clear();
        for (const auto &fa : liveCalibResult.fittedAnchors) {
            if (fa.isValid) {
                targetTraj->lastValidCentroids.push_back(fa.centroidCh);
            }
        }

        // Refresh canvas with updated calibration & peak fits
        inspectSpectrumOnCanvas(row, col);

        // Refresh plot and table in main window
        if (m_comboPlotDet) {
            int dIdx = m_comboPlotDet->findData(detId);
            if (dIdx >= 0 && m_comboPlotDet->currentIndex() != dIdx) {
                m_comboPlotDet->setCurrentIndex(dIdx);
            }
            updatePlot(detId);
        }

        dlg.accept();
    });

    // Apply Option A: Force accept
    connect(btnOptionA, &QPushButton::clicked, &dlg, [&]() {
        if (!targetTraj) {
            DetectorTrajectory newTraj;
            newTraj.detectorId = detId;
            newTraj.runResults.resize(m_runFilePaths.size());
            for (size_t rIdx = 0; rIdx < m_runFilePaths.size(); ++rIdx) {
                newTraj.runResults[rIdx].runNumber = static_cast<int>(rIdx + 1);
                newTraj.runResults[rIdx].runFileName = QFileInfo(m_runFilePaths[rIdx]).fileName();
                newTraj.runResults[rIdx].fullFilePath = m_runFilePaths[rIdx];
                newTraj.runResults[rIdx].detectorId = detId;
                newTraj.runResults[rIdx].status = RunCalibStatus::BadChi2;
            }
            m_completedTrajectories.push_back(newTraj);
            targetTraj = &m_completedTrajectories.back();
        }

        recalcLivePreview();

        int validCount = 0;
        for (const auto &fa : liveCalibResult.fittedAnchors) {
            if (fa.isValid) validCount++;
        }

        const int startApplyRow = isChunkIntervention ? curRes.chunkStartRun : row;
        const int endApplyRow = isChunkIntervention ? curRes.chunkEndRun : row;

        if (validCount >= 2 && liveCalibResult.a1 > 0.0) {
            liveCalibResult.status = RunCalibStatus::Success;
            liveCalibResult.isFallbackFromPrevious = false;
            liveCalibResult.nominalGain = runNomGain;
            liveCalibResult.failureReason = "Force accepted by user";

            for (int applyR = startApplyRow; applyR <= endApplyRow; ++applyR) {
                if (applyR < 0 || applyR >= static_cast<int>(targetTraj->runResults.size())) continue;
                if (isChunkIntervention && targetTraj->runResults[applyR].chunkId != curRes.chunkId) continue;
                const bool wasFailure = (targetTraj->runResults[applyR].status != RunCalibStatus::Success);
                RunCalibResult runCal = liveCalibResult;
                runCal.runNumber = applyR + 1;
                runCal.runFileName = QFileInfo(m_runFilePaths[applyR]).fileName();
                runCal.fullFilePath = m_runFilePaths[applyR];
                runCal.detectorId = detId;
                runCal.chunkId = curRes.chunkId;
                runCal.chunkStartRun = curRes.chunkStartRun;
                runCal.chunkEndRun = curRes.chunkEndRun;
                runCal.isChunkBoundary = (applyR == curRes.chunkStartRun);

                targetTraj->runResults[applyR] = runCal;
                if (wasFailure) {
                    targetTraj->successCount++;
                    if (targetTraj->failureCount > 0) targetTraj->failureCount--;
                }

                QTableWidgetItem *item = m_gridMatrix->item(applyR, col);
                if (!item) {
                    item = new QTableWidgetItem();
                    m_gridMatrix->setItem(applyR, col, item);
                }
                item->setText("GOOD");
                item->setBackground(QBrush(QColor("#2e7d32")));
                item->setForeground(QBrush(Qt::white));
                item->setToolTip(QString("Run: %1 | Det: %2%3 [FORCE ACCEPTED]\na0: %4 ch\na1: %5\ns_res: %6 keV\nchi2/ndf: %7")
                                     .arg(runCal.runFileName).arg(detId)
                                     .arg(isChunkIntervention ? QString(" [CHUNK #%1]").arg(curRes.chunkId) : "")
                                     .arg(runCal.a0, 0, 'f', 4)
                                     .arg(runCal.a1, 0, 'f', 6)
                                     .arg(runCal.sRes, 0, 'f', 4)
                                     .arg(runCal.chi2NDF, 0, 'f', 2));
            }
            targetTraj->lastValidCentroids.clear();
            for (const auto &fa : liveCalibResult.fittedAnchors) {
                if (fa.isValid) targetTraj->lastValidCentroids.push_back(fa.centroidCh);
            }
        } else {
            for (int applyR = startApplyRow; applyR <= endApplyRow; ++applyR) {
                if (applyR < 0 || applyR >= static_cast<int>(targetTraj->runResults.size())) continue;
                if (isChunkIntervention && targetTraj->runResults[applyR].chunkId != curRes.chunkId) continue;
                targetTraj->runResults[applyR].nominalGain = runNomGain;
                targetTraj->runResults[applyR].status = RunCalibStatus::Success;
                targetTraj->runResults[applyR].isFallbackFromPrevious = false;
                targetTraj->runResults[applyR].failureReason = "Force accepted by user";

                QTableWidgetItem *item = m_gridMatrix->item(applyR, col);
                if (!item) {
                    item = new QTableWidgetItem();
                    m_gridMatrix->setItem(applyR, col, item);
                }
                item->setText("GOOD");
                item->setBackground(QBrush(QColor("#2e7d32")));
                item->setForeground(QBrush(Qt::white));
                item->setToolTip(QString("Run: %1 | Det: %2%3 [FORCE ACCEPTED]\na0: %4 ch\na1: %5\ns_res: %6 keV\nchi2/ndf: %7")
                                     .arg(QFileInfo(m_runFilePaths[applyR]).fileName()).arg(detId)
                                     .arg(isChunkIntervention ? QString(" [CHUNK #%1]").arg(curRes.chunkId) : "")
                                     .arg(targetTraj->runResults[applyR].a0, 0, 'f', 4)
                                     .arg(targetTraj->runResults[applyR].a1, 0, 'f', 6)
                                     .arg(targetTraj->runResults[applyR].sRes, 0, 'f', 4)
                                     .arg(targetTraj->runResults[applyR].chi2NDF, 0, 'f', 2));
            }
        }

        // Refresh canvas with updated calibration & peak fits
        inspectSpectrumOnCanvas(row, col);

        if (m_comboPlotDet) {
            int dIdx = m_comboPlotDet->findData(detId);
            if (dIdx >= 0 && m_comboPlotDet->currentIndex() != dIdx) {
                m_comboPlotDet->setCurrentIndex(dIdx);
            }
            updatePlot(detId);
        }

        dlg.accept();
    });

    // Apply Option C: Reject entirely
    connect(btnOptionC, &QPushButton::clicked, &dlg, [&]() {
        if (targetTraj && row < static_cast<int>(targetTraj->runResults.size())) {
            targetTraj->runResults[row].status = RunCalibStatus::NoPeakInWindow;
            targetTraj->runResults[row].failureReason = "Manually rejected by user";
            targetTraj->runResults[row].a0 = 0.0;
            targetTraj->runResults[row].a1 = 0.0;
            targetTraj->runResults[row].a2 = 0.0;

            QTableWidgetItem *item = m_gridMatrix->item(row, col);
            if (!item) {
                item = new QTableWidgetItem();
                m_gridMatrix->setItem(row, col, item);
            }
            item->setText("FAIL");
            item->setBackground(QBrush(QColor("#c62828")));
            item->setForeground(QBrush(Qt::white));
            item->setToolTip(QString("Run: %1 | Det: %2\nFAILURE: Manually rejected by user (Chi2/ndf was %3)")
                                 .arg(runName).arg(detId).arg(curRes.chi2NDF, 0, 'f', 2));

            if (m_comboPlotDet) {
                int dIdx = m_comboPlotDet->findData(detId);
                if (dIdx >= 0 && m_comboPlotDet->currentIndex() != dIdx) {
                    m_comboPlotDet->setCurrentIndex(dIdx);
                }
                updatePlot(detId);
            }
        }
        dlg.accept();
    });

    dlg.exec();

    // Ensure canvas displays the saved trajectory fit state when the intervention dialog closes
    inspectSpectrumOnCanvas(row, col);
}

