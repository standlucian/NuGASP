#include "EfficiencyDialog.h"
#include "PeakFit.h"
#include "canvas.h"
#include "Design.h"
#include "Integral.h"
#include "tracknhistogram.h"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <vector>
#include <string>

#include <QString>
#include <QtMath>
#include <QDialog>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QPoint>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLabel>
#include <QGridLayout>
#include <QTimer>
#include <QPainter>
#include <QDir>
#include <QFile>
#include <QPolygon>

#include <TF1.h>
#include <TFormula.h>
#include <TFitResult.h>
#include <TFitResultPtr.h>
#include <TMatrixD.h>
#include <TMatrixDSym.h>
#include <TLine.h>
#include <TGraph.h>
#include <TLatex.h>
#include <TSpectrum.h>
#include <TList.h>
#include <Math/MinimizerOptions.h>

namespace {
//==============================================================================
// AxisRangeGuard
//==============================================================================
// TH1::Fit only uses the bins inside the x axis zoom range. The guard clears that
// range for the duration of a fit, so the result depends on the markers alone,
// and puts the user's zoom back afterwards (on restore() or destruction).
//==============================================================================
class AxisRangeGuard {
public:
    explicit AxisRangeGuard(TH1 *h) : m_axis(h ? h->GetXaxis() : nullptr) {
        if (m_axis && m_axis->TestBit(TAxis::kAxisRange)) {
            m_first = m_axis->GetFirst();
            m_last = m_axis->GetLast();
            m_active = true;
            m_axis->SetRange(0, 0);
        }
    }
    ~AxisRangeGuard() { restore(); }
    void restore() {
        if (m_active) {
            m_axis->SetRange(m_first, m_last);
            m_active = false;
        }
    }
    AxisRangeGuard(const AxisRangeGuard &) = delete;
    AxisRangeGuard &operator=(const AxisRangeGuard &) = delete;
private:
    TAxis *m_axis = nullptr;
    Int_t m_first = 0;
    Int_t m_last = 0;
    bool m_active = false;
};
}

// Dynamic hatched polygon spanning from a fitted curve y(x) up to the active pad's
// top frame (yMax), leaving the area underneath the fit curve completely unhatched.
// Clamps both X and Y to gPad's visible frame on every Paint() to prevent X11 overflow.
class AboveCurveHatchPolygon : public TGraph {
public:
    AboveCurveHatchPolygon(const std::vector<Double_t> &xs, const std::vector<Double_t> &ys)
        : TGraph(), fOrigX(xs), fOrigY(ys) {}

    void Paint(Option_t *option = "") override {
        if (!gPad || fOrigX.size() < 2) return;
        const bool isLogX = (gPad->GetLogx() != 0);
        const bool isLogY = (gPad->GetLogy() != 0);
        const Double_t xMin = isLogX ? std::pow(10.0, gPad->GetUxmin()) : gPad->GetUxmin();
        const Double_t xMax = isLogX ? std::pow(10.0, gPad->GetUxmax()) : gPad->GetUxmax();
        const Double_t yMin = isLogY ? std::pow(10.0, gPad->GetUymin()) : gPad->GetUymin();
        const Double_t yMax = isLogY ? std::pow(10.0, gPad->GetUymax()) : gPad->GetUymax();

        const Double_t segStart = std::max(fOrigX.front(), xMin);
        const Double_t segEnd   = std::min(fOrigX.back(),  xMax);
        if (segEnd <= segStart) return;

        auto evalClampedY = [&](Double_t x) -> Double_t {
            auto it = std::lower_bound(fOrigX.begin(), fOrigX.end(), x);
            Double_t y = fOrigY.back();
            if (it == fOrigX.begin()) {
                y = fOrigY.front();
            } else if (it != fOrigX.end()) {
                const std::size_t idx = static_cast<std::size_t>(it - fOrigX.begin());
                const Double_t x0 = fOrigX[idx - 1];
                const Double_t x1 = fOrigX[idx];
                const Double_t t = (x1 > x0) ? ((x - x0) / (x1 - x0)) : 0.0;
                y = fOrigY[idx - 1] + t * (fOrigY[idx] - fOrigY[idx - 1]);
            }
            return std::clamp(y, yMin, yMax);
        };

        std::vector<Double_t> px;
        std::vector<Double_t> py;
        px.reserve(fOrigX.size() + 5);
        py.reserve(fOrigX.size() + 5);

        px.push_back(segStart);
        py.push_back(evalClampedY(segStart));
        for (std::size_t i = 0; i < fOrigX.size(); ++i) {
            if (fOrigX[i] > segStart && fOrigX[i] < segEnd) {
                px.push_back(fOrigX[i]);
                py.push_back(std::clamp(fOrigY[i], yMin, yMax));
            }
        }
        px.push_back(segEnd);
        py.push_back(evalClampedY(segEnd));
        px.push_back(segEnd);
        py.push_back(yMax);
        px.push_back(segStart);
        py.push_back(yMax);
        px.push_back(segStart);
        py.push_back(py.front());

        Set(static_cast<Int_t>(px.size()));
        for (Int_t i = 0; i < static_cast<Int_t>(px.size()); ++i) {
            SetPoint(i, px[i], py[i]);
        }
        TGraph::Paint(option);
    }

private:
    std::vector<Double_t> fOrigX;
    std::vector<Double_t> fOrigY;
};


//==============================================================================
// findMinValueInInterval
//==============================================================================
// Finds and returns the minimum bin content within the specified channel range.
// Clamps interval to [1, hist->GetNbinsX()].
//==============================================================================
Double_t findMinValueInInterval(TH1F *hist, int intervalStart, int intervalFinish)
{
    if (!hist) return 0.0;

    if (intervalStart > intervalFinish) {
        std::swap(intervalStart, intervalFinish);
    }
    const int nBins = hist->GetNbinsX();
    intervalStart  = std::max(1, std::min(nBins, intervalStart));
    intervalFinish = std::max(1, std::min(nBins, intervalFinish));

    Double_t minValue = hist->GetBinContent(intervalStart);
    for (int i = intervalStart + 1; i <= intervalFinish; ++i) {
        const Double_t val = hist->GetBinContent(i);
        if (val < minValue) {
            minValue = val;
        }
    }
    return minValue;
}

//==============================================================================
// findMaxValueInInterval
//==============================================================================
// Finds and returns the maximum bin content within the specified channel range.
// Clamps interval to [1, hist->GetNbinsX()].
//==============================================================================
Double_t findMaxValueInInterval(TH1F *hist, int intervalStart, int intervalFinish)
{
    if (!hist) return 0.0;

    if (intervalStart > intervalFinish) {
        std::swap(intervalStart, intervalFinish);
    }
    const int nBins = hist->GetNbinsX();
    intervalStart  = std::max(1, std::min(nBins, intervalStart));
    intervalFinish = std::max(1, std::min(nBins, intervalFinish));

    Double_t maxValue = hist->GetBinContent(intervalStart);
    for (int i = intervalStart + 1; i <= intervalFinish; ++i) {
        const Double_t val = hist->GetBinContent(i);
        if (val > maxValue) {
            maxValue = val;
        }
    }
    return maxValue;
}

//==============================================================================
// checkBackgrounds
//==============================================================================
// Validates background marker intervals:
// - Removes trailing unpaired marker if an odd count is provided.
// - Resolves overlapping regions by sorting markers into ordered pairs.
//==============================================================================
void checkBackgrounds(std::vector<Int_t> &background_markers)
{
    if (background_markers.empty()) {
        return;
    }

    // If an odd number of markers exists, remove the trailing unmatched marker
    if (background_markers.size() % 2 != 0) {
        const QString msg = QString("There is an odd number of background markers (%1), so the last one at %2 was removed.\n")
                                .arg(background_markers.size())
                                .arg(background_markers.back());
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        background_markers.pop_back();
    }

    // If background intervals overlap, sort them into non-overlapping pairs
    if (overlapping_markers(background_markers)) {
        std::cout << "The background markers produced overlapping regions.\n";
        CommandPrompt::getInstance()->appendPlainText("The background markers produced overlapping regions.\n");

        std::sort(background_markers.begin(), background_markers.end());

        std::cout << "Reordered into non-overlapping regions:\n";
        CommandPrompt::getInstance()->appendPlainText("Reordered into non-overlapping regions:\n");
        for (std::size_t i = 0; i < background_markers.size() / 2; ++i) {
            const QString region = QString("%1-%2\n")
                                       .arg(background_markers[2 * i])
                                       .arg(background_markers[2 * i + 1]);
            std::cout << region.toStdString();
            CommandPrompt::getInstance()->appendPlainText(region);
        }
    }
}

//==============================================================================
// checkRanges
//==============================================================================
// Validates that exactly two fit boundary markers are defined.
// If >2 markers are present, truncates to the first pair.
// Sorts the pair in ascending order.
//==============================================================================
bool checkRanges(std::vector<Double_t> &range_markers)
{
    if (range_markers.size() < 2) {
        const QString msg = QString("Fewer than 2 range markers defined (%1); fitting cannot proceed.\n")
                                .arg(range_markers.size());
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        return false;
    }

    if (range_markers.size() > 2) {
        const QString msg = QString("More than 2 range markers defined (%1). Using only the first pair: %2-%3.\n")
                                .arg(range_markers.size())
                                .arg(range_markers[0], 0, 'f', 0)
                                .arg(range_markers[1], 0, 'f', 0);
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        range_markers.resize(2);
    }

    std::sort(range_markers.begin(), range_markers.end());
    if (range_markers[1] - range_markers[0] < 2.0) {
        const QString msg = QString("Fit range [%1, %2] is too narrow (must span at least 2 channels).\n")
                                .arg(range_markers[0], 0, 'f', 0)
                                .arg(range_markers[1], 0, 'f', 0);
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        return false;
    }
    return true;
}

//==============================================================================
// checkGauss
//==============================================================================
// Validates that Gaussian centroid markers fall within [range_markers[0], range_markers[1]].
// Erases any out-of-bounds markers. Returns true if at least one centroid remains.
//==============================================================================
bool checkGauss(std::vector<Double_t> &gauss_markers, const std::vector<Double_t> &range_markers)
{
    if (range_markers.size() < 2) {
        return false;
    }

    const Double_t minRange = range_markers[0];
    const Double_t maxRange = range_markers[1];

    for (std::size_t i = 0; i < gauss_markers.size(); ) {
        if (gauss_markers[i] < minRange || gauss_markers[i] > maxRange) {
            const QString msg = QString("Peak centroid marker at %1 is outside designated fit range %2-%3 and has been removed.\n")
                                    .arg(gauss_markers[i], 0, 'f', 1)
                                    .arg(minRange, 0, 'f', 1)
                                    .arg(maxRange, 0, 'f', 1);
            std::cout << msg.toStdString();
            CommandPrompt::getInstance()->appendPlainText(msg);
            gauss_markers.erase(gauss_markers.begin() + i);
        } else {
            ++i;
        }
    }

    if (gauss_markers.empty()) {
        const QString msg = "No valid peak centroid markers remain within the fit range.\n";
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        return false;
    }

    return true;
}

//==============================================================================
// fitBackgroundHelper (Internal Helper)
//==============================================================================
// fitBackgroundHelper
//==============================================================================
// Accumulates selected background bins into a temporary histogram, fits,
// extracts covariance, computes background integral and error over the fit range,
// and draws the fitted baseline on the canvas.
//==============================================================================
void fitBackgroundHelper(QMainCanvas *mainCanvas, bool quiet, BackgroundFitMethod method, bool drawLine)
{
    TH1F *activeHist = mainCanvas ? mainCanvas->HijF[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j] : nullptr;
    if (!activeHist) return;
    if (mainCanvas->background_markers.size() < 2) {
        CommandPrompt::logWarning("Integration", "Background fit (CB) requires at least 2 background markers (B).");
        return;
    }

    Double_t varSlope = 0.0, varIntercept = 0.0, cov = 0.0;
    get_best_fitted_line(activeHist,
                         mainCanvas->background_markers,
                         mainCanvas->backgroundA1,
                         mainCanvas->backgroundA0,
                         method,
                         &varSlope,
                         &varIntercept,
                         &cov);

    if (mainCanvas->backgroundFunction) {
        // Erase from every pad's autoFitMarkers and pad primitive list before deleting
        // so clearing another pad or the screen never double-frees this TF1.
        for (int z = 0; z < 12; ++z) {
            for (int g = 0; g < 12; ++g) {
                auto &markers = mainCanvas->autoFitMarkers[z][g];
                markers.erase(
                    std::remove(markers.begin(), markers.end(),
                                static_cast<TObject*>(mainCanvas->backgroundFunction)),
                    markers.end());
            }
        }
        if (mainCanvas->canvas && mainCanvas->canvas->getCanvas()) {
            TCanvas *rootCanvas = mainCanvas->canvas->getCanvas();
            if (rootCanvas->GetListOfPrimitives()) {
                rootCanvas->GetListOfPrimitives()->Remove(mainCanvas->backgroundFunction);
            }
            const Int_t activePadIdx =
                (mainCanvas->SelectedElement_i - 1) * mainCanvas->maxElement_j + mainCanvas->SelectedElement_j;
            if (TVirtualPad *activePad = rootCanvas->GetPad(activePadIdx)) {
                if (activePad->GetListOfPrimitives()) {
                    activePad->GetListOfPrimitives()->Remove(mainCanvas->backgroundFunction);
                }
            }
            if (mainCanvas->maxElement_i > 1 || mainCanvas->maxElement_j > 1) {
                const Int_t totalPads = mainCanvas->maxElement_i * mainCanvas->maxElement_j;
                for (Int_t p = 1; p <= totalPads; ++p) {
                    if (TVirtualPad *subPad = rootCanvas->GetPad(p)) {
                        if (subPad->GetListOfPrimitives()) {
                            subPad->GetListOfPrimitives()->Remove(mainCanvas->backgroundFunction);
                        }
                    }
                }
            }
        }
        delete mainCanvas->backgroundFunction;
        mainCanvas->backgroundFunction = nullptr;
    }
    if (mainCanvas->background) {
        delete mainCanvas->background;
    }

    mainCanvas->background = new TFormula("background", "[0]*x+[1]");
    mainCanvas->backgroundFunction = new TF1("backgroundFunction", "background", 0.0, activeHist->GetNbinsX());
    mainCanvas->backgroundFunction->SetParameter(0, mainCanvas->backgroundA1);
    mainCanvas->backgroundFunction->SetParameter(1, mainCanvas->backgroundA0);

    delete mainCanvas->backgroundCovarianceMatrix;
    mainCanvas->backgroundCovarianceMatrix = new TMatrixD(2, 2);
    (*mainCanvas->backgroundCovarianceMatrix)(0, 0) = varSlope;
    (*mainCanvas->backgroundCovarianceMatrix)(1, 1) = varIntercept;
    (*mainCanvas->backgroundCovarianceMatrix)(0, 1) = cov;
    (*mainCanvas->backgroundCovarianceMatrix)(1, 0) = cov;

    if (mainCanvas->range_markers.size() >= 2) {
        const Double_t r0 = std::min(mainCanvas->range_markers[0], mainCanvas->range_markers[1]);
        const Double_t r1 = std::max(mainCanvas->range_markers[0], mainCanvas->range_markers[1]);
        mainCanvas->backgroundIntegral = mainCanvas->backgroundFunction->Integral(r0, r1 + 1.0);
        
        Double_t params[2] = {mainCanvas->backgroundA1, mainCanvas->backgroundA0};
        mainCanvas->backgroundIntegralError = mainCanvas->backgroundFunction->IntegralError(
            r0, r1 + 1.0, params, mainCanvas->backgroundCovarianceMatrix->GetMatrixArray());
    } else {
        mainCanvas->backgroundIntegral = 0.0;
        mainCanvas->backgroundIntegralError = 0.0;
    }

    // Draw background line on canvas (skip when caller such as runMultiPeakFit draws its own)
    const auto [minBgIt, maxBgIt] = std::minmax_element(
        mainCanvas->background_markers.begin(), mainCanvas->background_markers.end());
    const Double_t xStart = *minBgIt;
    const Double_t xEnd   = *maxBgIt;
    const Double_t yStart = mainCanvas->backgroundA1 * xStart + mainCanvas->backgroundA0;
    const Double_t yEnd   = mainCanvas->backgroundA1 * xEnd   + mainCanvas->backgroundA0;

    if (drawLine) {
        TVirtualPad *activePad = nullptr;
        if (mainCanvas->canvas && mainCanvas->canvas->getCanvas()) {
            activePad = mainCanvas->canvas->getCanvas()->cd(
                (mainCanvas->SelectedElement_i - 1) * mainCanvas->maxElement_j + mainCanvas->SelectedElement_j);
        }
        auto removePrevBkg = [&](TObject *obj) {
            if (!obj) return;
            if (activePad && activePad->GetListOfPrimitives()) {
                activePad->GetListOfPrimitives()->Remove(obj);
            }
            if (mainCanvas->canvas && mainCanvas->canvas->getCanvas() &&
                mainCanvas->canvas->getCanvas()->GetListOfPrimitives()) {
                mainCanvas->canvas->getCanvas()->GetListOfPrimitives()->Remove(obj);
            }
            if (mainCanvas->listOfObjectsDrawnOnScreen.FindObject(obj)) {
                mainCanvas->listOfObjectsDrawnOnScreen.Remove(obj);
                delete obj;
            }
        };
        if (mainCanvas->multiPeakBkgLine) {
            removePrevBkg(mainCanvas->multiPeakBkgLine);
            mainCanvas->multiPeakBkgLine = nullptr;
        }
        if (mainCanvas->multiPeakBkgFunc) {
            removePrevBkg(mainCanvas->multiPeakBkgFunc);
            mainCanvas->multiPeakBkgFunc = nullptr;
        }

        mainCanvas->multiPeakBkgLine = new TLine(xStart, yStart, xEnd, yEnd);
        mainCanvas->multiPeakBkgLine->SetLineColor(TColor::GetColor(Design::getBackgroundCurveColor().name().toUtf8().constData()));
        mainCanvas->multiPeakBkgLine->SetLineWidth(2);
        mainCanvas->multiPeakBkgLine->Draw("same");
        mainCanvas->listOfObjectsDrawnOnScreen.Add(mainCanvas->multiPeakBkgLine);

        mainCanvas->canvas->getCanvas()->Modified();
        mainCanvas->canvas->getCanvas()->Update();
    }

    const QString bkgMsg = QString("Linear background fit (CB): y = %1*x + %2 over [%3, %4].")
        .arg(mainCanvas->backgroundA1, 0, 'g', 5)
        .arg(mainCanvas->backgroundA0, 0, 'g', 5)
        .arg(xStart, 0, 'f', 0)
        .arg(xEnd, 0, 'f', 0);
    if (quiet) {
        CommandPrompt::logDebug("Integration", bkgMsg);
    } else {
        CommandPrompt::logInfo("Integration", bkgMsg);
    }
}

//==============================================================================
// findPeakBoundariesWithSmoothing
//==============================================================================
// Uses a 3-point triangular smoothing probe:
//   S(i) = (N_{i-1} + 2*N_i + N_{i+1}) / 4.0
// to:
// 1. Refine the clicked position to the local smoothed apex.
// 2. Walk down the left and right slopes to locate the valley floors/minima
//    (separating the peak from neighboring peaks or flat baseline noise).
// 3. Add background padding bins, returning the optimal [xMin, xMax] fit interval.
// NOTE: Smoothing is used ONLY for boundary detection; the underlying histogram
// is NOT modified and raw counts are fitted.
//==============================================================================
void findPeakBoundariesWithSmoothing(TH1F *hist, int clickedBin, int &outApex, Double_t &outXMin, Double_t &outXMax)
{
    if (!hist) {
        outApex = clickedBin;
        outXMin = clickedBin - 20;
        outXMax = clickedBin + 20;
        return;
    }

    const int nBins = hist->GetNbinsX();
    clickedBin = std::max(1, std::min(nBins, clickedBin));

    // 3-point triangular smoothing filter probe
    auto getSmoothed = [&](int b) -> Double_t {
        int bPrev = std::max(1, b - 1);
        int bNext = std::min(nBins, b + 1);
        return (hist->GetBinContent(bPrev) + 2.0 * hist->GetBinContent(b) + hist->GetBinContent(bNext)) / 4.0;
    };

    // 1. Refine clicked bin to true local apex within +/- 8 bins
    int apex = clickedBin;
    Double_t maxSmoothed = getSmoothed(clickedBin);
    const int searchMin = std::max(1, clickedBin - 8);
    const int searchMax = std::min(nBins, clickedBin + 8);
    for (int b = searchMin; b <= searchMax; ++b) {
        Double_t sm = getSmoothed(b);
        if (sm > maxSmoothed) {
            maxSmoothed = sm;
            apex = b;
        }
    }
    outApex = apex;

    // 2. Walk down the left slope to find the left valley minimum
    int leftValley = apex;
    const int maxWalkLeft = std::max(1, apex - 50);
    int riseCountLeft = 0;
    for (int b = apex - 1; b >= maxWalkLeft; --b) {
        Double_t curr = getSmoothed(b);
        Double_t prev = getSmoothed(b + 1);
        // If counts start increasing as we step left, we crossed the valley minimum
        if (curr >= prev) {
            riseCountLeft++;
            if (riseCountLeft >= 2) {
                // leftValley already holds the exact local minimum bin before the 2-bin rise
                break;
            }
        } else {
            riseCountLeft = 0;
            leftValley = b;
        }
    }

    // 3. Walk down the right slope to find the right valley minimum
    int rightValley = apex;
    const int maxWalkRight = std::min(nBins, apex + 50);
    int riseCountRight = 0;
    for (int b = apex + 1; b <= maxWalkRight; ++b) {
        Double_t curr = getSmoothed(b);
        Double_t prev = getSmoothed(b - 1);
        // If counts start increasing as we step right, we crossed the valley minimum
        if (curr >= prev) {
            riseCountRight++;
            if (riseCountRight >= 2) {
                // rightValley already holds the exact local minimum bin before the 2-bin rise
                break;
            }
        } else {
            riseCountRight = 0;
            rightValley = b;
        }
    }

    // 4. Background padding: add 3 to 4 channels beyond the valleys to anchor the baseline
    int leftBoundary = std::max(1, leftValley - 3);
    int rightBoundary = std::min(nBins, rightValley + 3);

    // Ensure adequate minimum window width (at least 10 bins total)
    if (rightBoundary - leftBoundary < 10) {
        int needed = 10 - (rightBoundary - leftBoundary);
        int padLeft = needed / 2;
        int padRight = needed - padLeft;
        leftBoundary = std::max(1, leftBoundary - padLeft);
        rightBoundary = std::min(nBins, rightBoundary + padRight);
    }

    // Fit range spanning from low edge of leftBoundary bin to high edge of rightBoundary bin
    outXMin = hist->GetXaxis()->GetBinLowEdge(leftBoundary);
    outXMax = hist->GetXaxis()->GetBinUpEdge(rightBoundary);
}

static inline Double_t analyticGaussianAreaError(
    Double_t amp, Double_t sigma,
    Double_t varAmp, Double_t varSigma, Double_t covAmpSigma)
{
    const Double_t sqrt2Pi = std::sqrt(2.0 * TMath::Pi());
    const Double_t dNdA = sqrt2Pi * std::abs(sigma);
    const Double_t dNdS = sqrt2Pi * std::abs(amp);
    const Double_t varN = dNdA * dNdA * varAmp
                        + dNdS * dNdS * varSigma
                        + 2.0 * dNdA * dNdS * covAmpSigma;
    return (varN > 0.0) ? std::sqrt(varN) : 0.0;
}

//==============================================================================
// runAutoFit
//==============================================================================
// Performs an automated single-peak Gaussian fit around the clicked channel.
//
// Model function:
//   y(x) = [0] * exp( -0.5 * ((x - [1]) / [2])^2 ) + [3] * x + [4]
//
// Dynamically discovers the peak boundaries [fitMin, fitMax] via 3-point smoothing
// walkdown (valley detection) and fits raw data with Minuit.
// Outputs results to CommandPrompt console and registers centroid into puncte_calib2p.
//==============================================================================
void runAutoFit(QMainCanvas *mainCanvas, int x, int y)
{
    if (!mainCanvas) return;

    TH1F *hist = mainCanvas->HijF[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j];
    if (!hist) return;

    // When refitting from AutoFit Parameters, reuse the original bin so zooming or panning
    // after the initial click does not shift the fit target to a different channel.
    int binX = (mainCanvas->m_isRefitting && mainCanvas->m_lastAutoFitBin > 0)
                   ? mainCanvas->m_lastAutoFitBin
                   : mainCanvas->getBinFromClick(x, y);
    mainCanvas->m_lastAutoFitBin = binX;

    // Use 3-point smoothing probe to find local apex and valley boundaries
    int apexBin = binX;
    Double_t fitMin = 0.0, fitMax = 0.0;
    findPeakBoundariesWithSmoothing(hist, binX, apexBin, fitMin, fitMax);

    const int iFitMin = std::max(1, hist->FindBin(fitMin + 1e-6));
    const int iFitMax = std::min(hist->GetNbinsX(), hist->FindBin(fitMax - 1e-6));

    // Estimate initial background from boundary flanks using robust median sidebands
    const int sbWidth = std::clamp((iFitMax - iFitMin) / 4, 2, 5);
    std::vector<Double_t> leftSide;
    for (int b = iFitMin; b < std::min(iFitMin + sbWidth, iFitMax); ++b) {
        leftSide.push_back(hist->GetBinContent(b));
    }
    std::vector<Double_t> rightSide;
    for (int b = std::max(iFitMin, iFitMax - sbWidth + 1); b <= iFitMax; ++b) {
        rightSide.push_back(hist->GetBinContent(b));
    }
    Double_t bkgLeft = 0.0, bkgRight = 0.0;
    if (!leftSide.empty()) {
        std::sort(leftSide.begin(), leftSide.end());
        bkgLeft = leftSide[leftSide.size() / 2];
    } else {
        bkgLeft = hist->GetBinContent(iFitMin);
    }
    if (!rightSide.empty()) {
        std::sort(rightSide.begin(), rightSide.end());
        bkgRight = rightSide[rightSide.size() / 2];
    } else {
        bkgRight = hist->GetBinContent(iFitMax);
    }

    Double_t apexCounts = hist->GetBinContent(apexBin);
    // Compute true local bin maximum independent of Y-axis SetMaximum() and X-axis zoom
    Double_t windowMax = apexCounts;
    for (int b = std::max(1, iFitMin); b <= std::min(hist->GetNbinsX(), iFitMax); ++b) {
        windowMax = std::max(windowMax, static_cast<Double_t>(hist->GetBinContent(b)));
    }
    Double_t gaussianCenter = hist->GetBinCenter(apexBin);
    Double_t estBase = (bkgLeft + bkgRight) / 2.0;
    Double_t rawAmp = std::max(1.0, apexCounts - estBase);
    Double_t estSigma = std::max(0.4, (fitMax - fitMin) / 6.0);

    Double_t nSig = std::clamp(std::sqrt(2.0 * std::log(std::max(10.0, rawAmp))), 2.0, 3.5);
    Int_t pkHalf = std::clamp(static_cast<int>(std::ceil(nSig * estSigma)), 3, static_cast<int>((fitMax - fitMin) * 0.45));

    // Search outward from peak exclusion boundaries for true local background valleys
    Int_t lValley = std::max(iFitMin, apexBin - pkHalf);
    for (Int_t b = apexBin - pkHalf; b >= iFitMin; --b) {
        if (hist->GetBinContent(b) < hist->GetBinContent(lValley)) lValley = b;
    }
    Int_t rValley = std::min(iFitMax, apexBin + pkHalf);
    for (Int_t b = apexBin + pkHalf; b <= iFitMax; ++b) {
        if (hist->GetBinContent(b) < hist->GetBinContent(rValley)) rValley = b;
    }

    std::vector<Double_t> lVals, rVals;
    for (Int_t b = std::max(1, lValley - 1); b <= std::min(hist->GetNbinsX(), lValley + 1); ++b) lVals.push_back(hist->GetBinContent(b));
    for (Int_t b = std::max(1, rValley - 1); b <= std::min(hist->GetNbinsX(), rValley + 1); ++b) rVals.push_back(hist->GetBinContent(b));
    std::sort(lVals.begin(), lVals.end());
    std::sort(rVals.begin(), rVals.end());
    bkgLeft = !lVals.empty() ? lVals[lVals.size() / 2] : hist->GetBinContent(lValley);
    bkgRight = !rVals.empty() ? rVals[rVals.size() / 2] : hist->GetBinContent(rValley);

    if (!mainCanvas->m_isRefitting) {
        mainCanvas->m_bkgFixed = false;
        mainCanvas->m_autoFitStepOverride = false;
        mainCanvas->m_peakFixedStates.assign(1, PeakParamState{});
    }

    Double_t rawStep = std::max(0.0, bkgLeft - bkgRight);
    Double_t maxPhysStep = std::max(0.0, 0.05 * rawAmp);
    Double_t estStep = std::min(rawStep, maxPhysStep);
    const bool autoUseStep = (!mainCanvas->m_bkgFixed && estStep >= 1.5 && rawAmp >= 25.0);
    const bool useStep = mainCanvas->m_autoFitStepOverride
                             ? (!mainCanvas->m_bkgFixed && mainCanvas->m_autoFitUseStep)
                             : autoUseStep;
    mainCanvas->m_autoFitUseStep = useStep;
    const Double_t xLeft = hist->GetBinCenter(lValley);
    const Double_t xRight = hist->GetBinCenter(rValley);
    Double_t bkgSlope = useStep ? 0.0 : ((xRight != xLeft) ? ((bkgRight - bkgLeft) / (xRight - xLeft)) : 0.0);
    Double_t bkg0 = useStep ? bkgRight : (bkgLeft - bkgSlope * xLeft);

    Double_t estBkgAtApex = useStep ? (bkg0 + 0.5 * estStep) : (bkgSlope * gaussianCenter + bkg0);
    Double_t gaussianHeight = std::max(1.0, apexCounts - estBkgAtApex);
    Double_t gaussianSigma = estSigma;
    Double_t gaussianFWHM = 0.0;
    Double_t gaussianCenterError = 0.0, gaussianIntegral = 0.0;
    Double_t gaussianIntegralError = 0.0, gaussianFWHMError = 0.0;

    // When refitting from AutoFit Parameters, remove the previous fit and background curves
    // so toggling Compton step or editing parameters doesn't overdraw stale curves/labels.
    if (mainCanvas->m_isRefitting) {
        const Int_t selI = mainCanvas->SelectedElement_i;
        const Int_t selJ = mainCanvas->SelectedElement_j;
        TVirtualPad *activePad = (mainCanvas->canvas && mainCanvas->canvas->getCanvas())
            ? mainCanvas->canvas->getCanvas()->GetPad((selI - 1) * mainCanvas->maxElement_j + selJ)
            : nullptr;
        if (!activePad && mainCanvas->canvas) activePad = mainCanvas->canvas->getCanvas();

        auto removeAndDelete = [&](TObject *obj) {
            if (!obj) return;
            if (activePad && activePad->GetListOfPrimitives()) {
                activePad->GetListOfPrimitives()->Remove(obj);
            }
            if (mainCanvas->canvas && mainCanvas->canvas->getCanvas() &&
                mainCanvas->canvas->getCanvas()->GetListOfPrimitives()) {
                mainCanvas->canvas->getCanvas()->GetListOfPrimitives()->Remove(obj);
            }
            auto &vec = mainCanvas->autoFitMarkers[selI][selJ];
            vec.erase(std::remove(vec.begin(), vec.end(), obj), vec.end());
            delete obj;
        };

        if (mainCanvas->gaussianWithBackgroundFunction) {
            removeAndDelete(mainCanvas->gaussianWithBackgroundFunction);
            mainCanvas->gaussianWithBackgroundFunction = nullptr;
        }
        if (mainCanvas->backgroundFunction) {
            removeAndDelete(mainCanvas->backgroundFunction);
            mainCanvas->backgroundFunction = nullptr;
        }
        if (!mainCanvas->gaussCenters[selI][selJ].empty()) {
            mainCanvas->gaussCenters[selI][selJ].pop_back();
        }
        if (!mainCanvas->gaussCentersHeight[selI][selJ].empty()) {
            mainCanvas->gaussCentersHeight[selI][selJ].pop_back();
        }
    }

    // Advanced Gaussian + Linear Background + Compton Step model:
    // [0] = Amplitude, [1] = Centroid, [2] = Sigma, [3] = Background Slope, [4] = Background Intercept, [5] = Compton Step Height
    // Pass formula strings directly into TF1 to avoid leaking TFormula objects on repeated fits.
    mainCanvas->gaussianWithBackgroundFunction = new TF1(
        "gaussianWithBackgroundFunction",
        "[0]*exp(-0.5*((x-[1])/[2])^2) + [3]*x + [4] + [5]*0.5*TMath::Erfc((x-[1])/(sqrt(2.0)*[2]))",
        fitMin, fitMax);
    mainCanvas->gaussianWithBackgroundFunction->SetNpx(500);

    mainCanvas->backgroundFunction = new TF1(
        "backgroundFunction",
        "[0]*x + [1] + [2]*0.5*TMath::Erfc((x-[3])/(sqrt(2.0)*[4]))",
        fitMin, fitMax);
    mainCanvas->backgroundFunction->SetNpx(500);

    mainCanvas->m_lastFitType = 1;
    mainCanvas->m_lastAutoFitX = x;
    mainCanvas->m_lastAutoFitY = y;

    TracknHistogram *trackHist = dynamic_cast<TracknHistogram*>(hist);
    const bool isCalib = (trackHist && trackHist->IsCalibrated());

    const bool fixCent0 = (!mainCanvas->m_peakFixedStates.empty() && mainCanvas->m_peakFixedStates[0].fixCentroid);
    const bool fixAmp0  = (!mainCanvas->m_peakFixedStates.empty() && mainCanvas->m_peakFixedStates[0].fixAmp);
    const bool fixW0    = (!mainCanvas->m_peakFixedStates.empty() && mainCanvas->m_peakFixedStates[0].fixWidth);

    // Initial parameter estimates / fixed constraints
    if (fixAmp0) {
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(0, mainCanvas->m_peakFixedStates[0].ampVal);
    } else {
        const double ampLow = 0.0;
        const double ampHigh = std::max(10.0, windowMax * 2.0);
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(0, std::clamp(gaussianHeight, ampLow, ampHigh));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(0, ampLow, ampHigh);
    }

    if (fixCent0) {
        double fixedCenterCh = mainCanvas->m_peakFixedStates[0].centroidVal;
        if (isCalib) {
            fixedCenterCh = trackHist->EnergyToChannel(fixedCenterCh);
        }
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(1, fixedCenterCh);
    } else {
        const double centLow = fitMin;
        const double centHigh = fitMax;
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(1, std::clamp(gaussianCenter, centLow, centHigh));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(1, centLow, centHigh);
    }

    if (fixW0) {
        const double fixedW = mainCanvas->m_peakFixedStates[0].widthVal;
        double fixedSigmaCh = 0.0;
        if (isCalib) {
            double cE = trackHist->ChannelToEnergy(gaussianCenter);
            if (fixCent0) {
                cE = mainCanvas->m_peakFixedStates[0].centroidVal;
            }
            const Double_t ch1 = trackHist->EnergyToChannel(cE - fixedW * 0.5);
            const Double_t ch2 = trackHist->EnergyToChannel(cE + fixedW * 0.5);
            fixedSigmaCh = std::abs(ch2 - ch1) / 2.35482;
        } else {
            fixedSigmaCh = fixedW / 2.35482;
        }
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(2, fixedSigmaCh);
    } else {
        const double sigLow = 0.2;
        const double sigHigh = std::max(sigLow + 0.5, fitMax - fitMin);
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(2, std::clamp(gaussianSigma, sigLow, sigHigh));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(2, sigLow, sigHigh);
    }

    if (mainCanvas->m_bkgFixed) {
        bkgSlope = mainCanvas->m_bkgSlopeVal;
        bkg0     = mainCanvas->m_bkgInterceptVal;
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(3, bkgSlope);
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(4, bkg0);
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(5, mainCanvas->m_bkgStepVal);
    } else if (useStep) {
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(3, 0.0);
        const double bkgLow = 0.0;
        const double bkgHigh = std::max(10.0, std::max(windowMax * 2.0, bkg0 * 2.0));
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(4, std::clamp(bkg0, bkgLow, bkgHigh));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(4, bkgLow, bkgHigh);
        const double stepLow = 0.0;
        const double stepHigh = std::max(2.0, maxPhysStep * 1.5 + 2.0);
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(5, std::clamp(estStep, stepLow, stepHigh));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(5, stepLow, stepHigh);
    } else {
        const double maxSlopeMag = std::max({ 2.0, windowMax * 0.02, std::abs(bkgSlope) * 1.5 });
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(3, std::clamp(bkgSlope, -maxSlopeMag, maxSlopeMag));
        mainCanvas->gaussianWithBackgroundFunction->SetParLimits(3, -maxSlopeMag, maxSlopeMag);
        const double bkgLow = 0.0;
        const double bkgHigh = std::max(10.0, std::max(windowMax * 2.0, bkg0 * 2.0));
        mainCanvas->gaussianWithBackgroundFunction->SetParameter(4, std::clamp(bkg0, bkgLow, bkgHigh));
        mainCanvas->gaussianWithBackgroundFunction->FixParameter(5, 0.0);
    }

    // Fit with Poisson Likelihood + Bin Integration ("Q R S I L N"), fallback to standard Chi2 ("Q M R S N")
    // Option "N" prevents ROOT from attaching/drawing duplicate cloned TF1 copies onto hist->GetListOfFunctions().
    AxisRangeGuard zoomGuard(hist);   // fit independent of the current zoom
    TFitResultPtr fitResult = hist->Fit(mainCanvas->gaussianWithBackgroundFunction, "Q R S I L N", "");
    if (!fitResult.Get() || (!fitResult->IsValid() && fitResult->Status() != 0)) {
        fitResult = hist->Fit(mainCanvas->gaussianWithBackgroundFunction, "Q M R S N", "");
    }
    zoomGuard.restore();

    bkgSlope = mainCanvas->gaussianWithBackgroundFunction->GetParameter(3);
    bkg0     = mainCanvas->gaussianWithBackgroundFunction->GetParameter(4);
    Double_t bkgStep = mainCanvas->gaussianWithBackgroundFunction->GetParameter(5);
    mainCanvas->backgroundA1 = bkgSlope;
    mainCanvas->backgroundA0 = bkg0;
    mainCanvas->m_bkgStepVal = bkgStep;
    if (!mainCanvas->m_bkgFixed) {
        mainCanvas->m_bkgSlopeVal = bkgSlope;
        mainCanvas->m_bkgInterceptVal = bkg0;
    }

    gaussianSigma = std::abs(mainCanvas->gaussianWithBackgroundFunction->GetParameter(2));
    gaussianCenter = mainCanvas->gaussianWithBackgroundFunction->GetParameter(1);

    mainCanvas->backgroundFunction->SetRange(fitMin, fitMax);
    mainCanvas->backgroundFunction->SetParameter(0, bkgSlope);
    mainCanvas->backgroundFunction->SetParameter(1, bkg0);
    mainCanvas->backgroundFunction->SetParameter(2, bkgStep);
    mainCanvas->backgroundFunction->SetParameter(3, gaussianCenter);
    mainCanvas->backgroundFunction->SetParameter(4, gaussianSigma);

    gaussianFWHM  = gaussianSigma * 2.35482;
    gaussianIntegral = mainCanvas->gaussianWithBackgroundFunction->Integral(fitMin, fitMax)
                     - mainCanvas->backgroundFunction->Integral(fitMin, fitMax);
    if (fitResult.Get()) {
        const TMatrixDSym &cov = fitResult->GetCovarianceMatrix();
        gaussianIntegralError = analyticGaussianAreaError(
            mainCanvas->gaussianWithBackgroundFunction->GetParameter(0),
            gaussianSigma,
            cov(0, 0), cov(2, 2), cov(0, 2));
    }

    // Adaptive refit if fitted peak is broader than the detected boundaries
    if (gaussianFWHM * 2.5 > (fitMax - fitMin)) {
        fitMin = std::max(0.0, gaussianCenter - gaussianFWHM * 3.0);
        fitMax = std::min(static_cast<Double_t>(hist->GetNbinsX()), gaussianCenter + gaussianFWHM * 3.0);
        mainCanvas->gaussianWithBackgroundFunction->SetRange(fitMin, fitMax);
        mainCanvas->backgroundFunction->SetRange(fitMin, fitMax);

        if (mainCanvas->m_bkgFixed) {
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(3, bkgSlope);
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(4, bkg0);
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(5, bkgStep);
        } else if (useStep) {
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(3, 0.0);
            const double bkgLow = 0.0;
            const double bkgHigh = std::max(10.0, std::max(windowMax * 2.0, bkg0 * 2.0));
            mainCanvas->gaussianWithBackgroundFunction->SetParameter(4, std::clamp(bkg0, bkgLow, bkgHigh));
            mainCanvas->gaussianWithBackgroundFunction->SetParLimits(4, bkgLow, bkgHigh);
            const double stepLow = 0.0;
            const double stepHigh = std::max(2.0, maxPhysStep * 1.5 + 2.0);
            mainCanvas->gaussianWithBackgroundFunction->SetParameter(5, std::clamp(bkgStep, stepLow, stepHigh));
            mainCanvas->gaussianWithBackgroundFunction->SetParLimits(5, stepLow, stepHigh);
        } else {
            const double maxSlopeMag = std::max({ 2.0, windowMax * 0.02, std::abs(bkgSlope) * 1.5 });
            mainCanvas->gaussianWithBackgroundFunction->SetParameter(3, std::clamp(bkgSlope, -maxSlopeMag, maxSlopeMag));
            mainCanvas->gaussianWithBackgroundFunction->SetParLimits(3, -maxSlopeMag, maxSlopeMag);
            const double bkgLow = 0.0;
            const double bkgHigh = std::max(10.0, std::max(windowMax * 2.0, bkg0 * 2.0));
            mainCanvas->gaussianWithBackgroundFunction->SetParameter(4, std::clamp(bkg0, bkgLow, bkgHigh));
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(5, 0.0);
        }
        if (fixAmp0) {
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(0, mainCanvas->m_peakFixedStates[0].ampVal);
        }
        if (fixCent0) {
            double fixedCenterCh = mainCanvas->m_peakFixedStates[0].centroidVal;
            if (isCalib) {
                fixedCenterCh = trackHist->EnergyToChannel(fixedCenterCh);
            }
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(1, fixedCenterCh);
        }
        if (fixW0) {
            const double fixedW = mainCanvas->m_peakFixedStates[0].widthVal;
            double fixedSigmaCh = 0.0;
            if (isCalib) {
                double cE = trackHist->ChannelToEnergy(gaussianCenter);
                if (fixCent0) {
                    cE = mainCanvas->m_peakFixedStates[0].centroidVal;
                }
                const Double_t ch1 = trackHist->EnergyToChannel(cE - fixedW * 0.5);
                const Double_t ch2 = trackHist->EnergyToChannel(cE + fixedW * 0.5);
                fixedSigmaCh = std::abs(ch2 - ch1) / 2.35482;
            } else {
                fixedSigmaCh = fixedW / 2.35482;
            }
            mainCanvas->gaussianWithBackgroundFunction->FixParameter(2, fixedSigmaCh);
        }

        AxisRangeGuard zoomGuard2(hist);
        fitResult = hist->Fit(mainCanvas->gaussianWithBackgroundFunction, "Q R S I L N", "");
        if (!fitResult.Get() || (!fitResult->IsValid() && fitResult->Status() != 0)) {
            fitResult = hist->Fit(mainCanvas->gaussianWithBackgroundFunction, "Q M R S N", "");
        }
        zoomGuard2.restore();

        gaussianSigma = std::abs(mainCanvas->gaussianWithBackgroundFunction->GetParameter(2));
        gaussianCenter = mainCanvas->gaussianWithBackgroundFunction->GetParameter(1);
        bkgSlope = mainCanvas->gaussianWithBackgroundFunction->GetParameter(3);
        bkg0     = mainCanvas->gaussianWithBackgroundFunction->GetParameter(4);
        bkgStep  = mainCanvas->gaussianWithBackgroundFunction->GetParameter(5);
        mainCanvas->backgroundA1 = bkgSlope;
        mainCanvas->backgroundA0 = bkg0;
        mainCanvas->m_bkgStepVal = bkgStep;
        if (!mainCanvas->m_bkgFixed) {
            mainCanvas->m_bkgSlopeVal = bkgSlope;
            mainCanvas->m_bkgInterceptVal = bkg0;
        }

        mainCanvas->backgroundFunction->SetParameter(0, bkgSlope);
        mainCanvas->backgroundFunction->SetParameter(1, bkg0);
        mainCanvas->backgroundFunction->SetParameter(2, bkgStep);
        mainCanvas->backgroundFunction->SetParameter(3, gaussianCenter);
        mainCanvas->backgroundFunction->SetParameter(4, gaussianSigma);

        gaussianFWHM  = gaussianSigma * 2.35482;
        gaussianIntegral = mainCanvas->gaussianWithBackgroundFunction->Integral(fitMin, fitMax)
                         - mainCanvas->backgroundFunction->Integral(fitMin, fitMax);
        if (fitResult.Get()) {
            const TMatrixDSym &cov = fitResult->GetCovarianceMatrix();
            gaussianIntegralError = analyticGaussianAreaError(
                mainCanvas->gaussianWithBackgroundFunction->GetParameter(0),
                gaussianSigma,
                cov(0, 0), cov(2, 2), cov(0, 2));
        }
    }

    gaussianHeight      = mainCanvas->gaussianWithBackgroundFunction->GetParameter(0);
    gaussianCenter      = mainCanvas->gaussianWithBackgroundFunction->GetParameter(1);
    gaussianCenterError = mainCanvas->gaussianWithBackgroundFunction->GetParError(1);
    gaussianFWHMError   = mainCanvas->gaussianWithBackgroundFunction->GetParError(2) * 2.35482;

    // Check if active histogram is calibrated to display physical energy (keV)
    Double_t dispEnergy = gaussianCenter;
    Double_t dispEnergyError = gaussianCenterError;
    Double_t dispFWHM = gaussianFWHM;
    Double_t dispFWHMError = gaussianFWHMError;
    if (isCalib) {
        dispEnergy = trackHist->ChannelToEnergy(gaussianCenter);
        dispEnergyError = std::abs(trackHist->ChannelToEnergy(gaussianCenter + gaussianCenterError) - dispEnergy);

        dispFWHM = std::abs(trackHist->ChannelToEnergy(gaussianCenter + gaussianFWHM * 0.5) -
                            trackHist->ChannelToEnergy(gaussianCenter - gaussianFWHM * 0.5));
        dispFWHMError = (gaussianFWHM > 0.0) ? (gaussianFWHMError * dispFWHM / gaussianFWHM) : 0.0;
    }

    const Double_t peakApexHeight = mainCanvas->gaussianWithBackgroundFunction->Eval(gaussianCenter);
    mainCanvas->gaussCenters[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(gaussianCenter);
    mainCanvas->gaussCentersHeight[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(peakApexHeight);

    // Draw fit curves
    mainCanvas->canvas->getCanvas()->cd(
        (mainCanvas->SelectedElement_i - 1) * mainCanvas->maxElement_j + mainCanvas->SelectedElement_j);
    mainCanvas->gaussianWithBackgroundFunction->SetLineColor(
        TColor::GetColor(Design::getFitCurveColor().name().toUtf8().constData()));
    mainCanvas->gaussianWithBackgroundFunction->Draw("same");

    mainCanvas->backgroundFunction->SetLineColor(
        TColor::GetColor(Design::getBackgroundCurveColor().name().toUtf8().constData()));
    mainCanvas->backgroundFunction->Draw("same");

    mainCanvas->autoFitMarkers[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(
        mainCanvas->backgroundFunction);
    mainCanvas->autoFitMarkers[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(
        mainCanvas->gaussianWithBackgroundFunction);

    if (mainCanvas->m_isRefitting && !mainCanvas->puncte_calib2p.empty()) {
        mainCanvas->puncte_calib2p.back() = gaussianCenter;
    } else {
        mainCanvas->puncte_calib2p.push_back(gaussianCenter);
    }
    mainCanvas->renderPeakLabels(mainCanvas->SelectedElement_i, mainCanvas->SelectedElement_j);

    // Calculate fit quality metrics: RMS residual, Mean Relative Residual (%), and Pearson chi2
    Double_t sumSqDiff = 0.0;
    Double_t sumRelDiff = 0.0;
    Double_t pearsonChi2 = 0.0;
    Int_t nBinsFit = 0;
    Int_t nNonZeroBins = 0;
    const Int_t bMin = std::max(1, hist->FindBin(fitMin + 1e-6));
    const Int_t bMax = std::min(hist->GetNbinsX(), hist->FindBin(fitMax - 1e-6));
    for (Int_t b = bMin; b <= bMax; ++b) {
        Double_t x = hist->GetBinCenter(b);
        Double_t y = hist->GetBinContent(b);
        Double_t fy = mainCanvas->gaussianWithBackgroundFunction->Eval(x);
        Double_t diff = y - fy;
        Double_t var = std::max(1.0, fy);
        pearsonChi2 += (diff * diff) / var;
        sumSqDiff += diff * diff;
        if (y > 0.0) {
            sumRelDiff += std::abs(diff) / y;
            nNonZeroBins++;
        }
        nBinsFit++;
    }
    Double_t rmsResidual = (nBinsFit > 0) ? std::sqrt(sumSqDiff / nBinsFit) : 0.0;
    Double_t meanRelResidualPct = (nNonZeroBins > 0) ? (sumRelDiff / nNonZeroBins * 100.0) : 0.0;

    // Report table output: if calibrated, show ONLY Energy; if uncalibrated, show ONLY Channels
    QString numberStr = QString::number(1).leftJustified(10, ' ');
    QString gaussianIntegralStr;
    if (std::isnan(gaussianIntegral) || std::isinf(gaussianIntegral)) {
        gaussianIntegralStr = "0(0)";
    } else {
        const long long roundedAreaErr = (std::isnan(gaussianIntegralError) || std::isinf(gaussianIntegralError))
            ? 0 : qRound(gaussianIntegralError);
        gaussianIntegralStr = QString("%1(%2)").arg(gaussianIntegral, 0, 'f', 0).arg(roundedAreaErr);
    }

    if (isCalib) {
        const bool showEff = efficiencyCorrectionActive();   // DE: extra Area/Eff column
        QString headerRow = QString("%1%2%3%4")
            .arg("Peak#",  -10, QChar(' '))
            .arg("Energy", -18, QChar(' '))
            .arg("Area",   -25, QChar(' '))
            .arg("Width",  -15, QChar(' '));
        if (showEff) headerRow += "Area/Eff";
        CommandPrompt::getInstance()->appendPlainText(headerRow);

        std::cout << std::left
                  << std::setw(10) << "Peak#"
                  << std::setw(18) << "Energy"
                  << std::setw(25) << "Area"
                  << std::setw(15) << "Width" << (showEff ? "Area/Eff" : "") << std::endl;

        const long long eErr = (std::isnan(dispEnergyError) || std::isinf(dispEnergyError)) ? 0 : qCeil(dispEnergyError * 100);
        const long long wErr = (std::isnan(dispFWHMError) || std::isinf(dispFWHMError)) ? 0 : qCeil(dispFWHMError * 100);
        QString energyStr   = QString("%1(%2)").arg(dispEnergy, 0, 'f', 2).arg(eErr);
        QString fwhmStr     = QString("%1(%2)").arg(dispFWHM, 0, 'f', 2).arg(wErr);

        const QString effStr = showEff
            ? efficiencyCorrectedAreaText(gaussianIntegral, gaussianIntegralError, dispEnergy) : QString();
        QString dataRow = QString("%1%2%3%4")
            .arg(numberStr)
            .arg(energyStr,           -18, QChar(' '))
            .arg(gaussianIntegralStr, -25, QChar(' '))
            .arg(fwhmStr,             -15, QChar(' '));
        dataRow += effStr;
        CommandPrompt::getInstance()->appendPlainText(dataRow + "\n");

        std::cout << std::left
                  << std::setw(10) << "1"
                  << std::setw(18) << energyStr.toStdString()
                  << std::setw(25) << gaussianIntegralStr.toStdString()
                  << std::setw(15) << fwhmStr.toStdString() << effStr.toStdString() << std::endl;

        CommandPrompt::logDebug("AutoFit",
            QString("AG fit: Energy=%1 keV, Area=%2, FWHM=%3 keV (step=%4)")
                .arg(energyStr, gaussianIntegralStr, fwhmStr)
                .arg(useStep ? QString::number(bkgStep, 'f', 2) : QString("off")));
    } else {
        QString headerRow = QString("%1%2%3%4")
            .arg("Peak#",   -10, QChar(' '))
            .arg("Channel", -18, QChar(' '))
            .arg("Area",    -25, QChar(' '))
            .arg("Width",   -15, QChar(' '));
        CommandPrompt::getInstance()->appendPlainText(headerRow);

        std::cout << std::left
                  << std::setw(10) << "Peak#"
                  << std::setw(18) << "Channel"
                  << std::setw(25) << "Area"
                  << std::setw(15) << "Width" << std::endl;

        const long long cErr = (std::isnan(gaussianCenterError) || std::isinf(gaussianCenterError)) ? 0 : qCeil(gaussianCenterError * 100);
        const long long wErr = (std::isnan(dispFWHMError) || std::isinf(dispFWHMError)) ? 0 : qCeil(dispFWHMError * 100);
        QString centerStr   = QString("%1(%2)").arg(gaussianCenter, 0, 'f', 2).arg(cErr);
        QString fwhmStr     = QString("%1(%2)").arg(dispFWHM, 0, 'f', 2).arg(wErr);

        QString dataRow = QString("%1%2%3%4")
            .arg(numberStr)
            .arg(centerStr,           -18, QChar(' '))
            .arg(gaussianIntegralStr, -25, QChar(' '))
            .arg(fwhmStr,             -15, QChar(' '));
        CommandPrompt::getInstance()->appendPlainText(dataRow + "\n");

        std::cout << std::left
                  << std::setw(10) << "1"
                  << std::setw(18) << centerStr.toStdString()
                  << std::setw(25) << gaussianIntegralStr.toStdString()
                  << std::setw(15) << fwhmStr.toStdString() << std::endl;

        CommandPrompt::logDebug("AutoFit",
            QString("AG fit: Channel=%1, Area=%2, FWHM=%3 ch (step=%4)")
                .arg(centerStr, gaussianIntegralStr, fwhmStr)
                .arg(useStep ? QString::number(bkgStep, 'f', 2) : QString("off")));
    }

    // Show unfocused dialog with parameters in top right corner
    Int_t nFreeParams = mainCanvas->gaussianWithBackgroundFunction->GetNumberFreeParameters();
    Int_t ndf = std::max(1, nBinsFit - nFreeParams);
    Double_t totalChi2 = pearsonChi2;
    Double_t redChi2 = (ndf > 0) ? (totalChi2 / ndf) : 0.0;

    QString redChi2Str = (redChi2 >= 1e4) ? QString::number(redChi2, 'g', 4) : QString::number(redChi2, 'f', 2);

    const Double_t maxPeakAmp = std::max(1.0, gaussianHeight);
    const Double_t rmsPctOfPeak = (rmsResidual / maxPeakAmp) * 100.0;

    const bool isDarkDlg = Design::getDialogBackgroundColor().lightness() < 128;
    const QString textCol = Design::getDialogTextColor().name();
    const QString accentCol = Design::getDialogAccentColor().name();
    const QString rmsCol = (rmsPctOfPeak <= 3.0)
        ? (isDarkDlg ? "#4ade80" : "#15803d")
        : ((rmsPctOfPeak <= 8.0)
            ? (isDarkDlg ? "#fbbf24" : "#b45309")
            : (isDarkDlg ? "#f87171" : "#b91c1c"));

    QString autoHtml = QString("<div style='color:%1; font-family: monospace; font-size:11px;'>").arg(textCol);
    autoHtml += "<div style='margin-bottom:2px;'>";
    autoHtml += QString("<span style='color:%1; font-weight:bold;'>&#9654; Fit Quality</span><br>").arg(accentCol);
    autoHtml += QString("&nbsp;&bull; Reduced &chi;&sup2; (&chi;&sup2;/NDF): <b>%1</b><br>").arg(redChi2Str);
    autoHtml += QString("&nbsp;&bull; RMS Residual: <b style='color:%1;'>%2% of peak</b> (%3 cts, Mean Rel: %4%)<br>")
                    .arg(rmsCol).arg(rmsPctOfPeak, 0, 'f', 1).arg(rmsResidual, 0, 'f', 0).arg(meanRelResidualPct, 0, 'f', 1);
    autoHtml += "</div>";
    autoHtml += "</div>";

    std::vector<FittedPeakData> peaks(1);
    peaks[0].peakIndex = 0;
    peaks[0].centroid = dispEnergy;
    peaks[0].centroidErr = dispEnergyError;
    peaks[0].amplitude = gaussianHeight;
    peaks[0].amplitudeErr = mainCanvas->gaussianWithBackgroundFunction->GetParError(0);
    peaks[0].width = dispFWHM;
    peaks[0].widthErr = dispFWHMError;
    peaks[0].netArea = gaussianIntegral;
    peaks[0].netAreaErr = gaussianIntegralError;
    peaks[0].isCalibrated = isCalib;

    showFitParametersDialog(mainCanvas, "AutoFit Parameters", autoHtml, peaks);

    if (mainCanvas->m_isAreaLoggingEnabled) {
        mainCanvas->writeAreaLogHeader(true);
        double bkgVal = mainCanvas->backgroundFunction ? mainCanvas->backgroundFunction->Integral(fitMin, fitMax) : 0.0;
        double grossVal = gaussianIntegral + bkgVal;
        mainCanvas->writeAreaLogData(dispEnergy, dispFWHM, grossVal, gaussianIntegral, bkgVal, gaussianIntegralError);
    }

    TList *funcList = hist->GetListOfFunctions();
    if (funcList) {
        TObject *fitFunc = funcList->FindObject(mainCanvas->gaussianWithBackgroundFunction->GetName());
        if (fitFunc) {
            funcList->Remove(fitFunc);
        }
    }

    mainCanvas->canvas->getCanvas()->Modified();
    mainCanvas->canvas->getCanvas()->Update();
}

//==============================================================================
//==============================================================================
// runMultiPeakFit
//==============================================================================
// Performs multi-peak Gaussian fitting with background over the designated range,
// adhering to legacy GASP / XTrackN standards:
//
// 1. Validates and sanitizes background, range, and Gaussian centroid markers.
// 2. If background markers ('B') are present (>=2) and the command is CV, pre-fits
//    a linear background over the background intervals and fixes it (GASP IFBGD=1).
//    For CG, or when no background markers are present, the background is fixed on
//    the straight line through the counts of the two R end channels (GASP IFBGD=0).
// 3. Links all Gaussian peaks in the range to a single COMMON width parameter
//    (sigma, par[2]), replicating the GASP GFFUN formulation.
// 4. Assembles composite function:
//      F(x) = BkgSlope*x + BkgConst + sum_i( Amp_i * exp( -0.5 * ((x - Mean_i)/Sigma)^2 ) )
// 5. Fits with Minuit (Q M R S), with adaptive strategy/tolerance retries if needed.
// 6. Post-fit: extracts individual peak integrals, sub-covariance matrices,
//    and combines peak error with background uncertainty. Peak areas are the full
//    Gaussian areas A*sigma*sqrt(2*pi), as Xtrackn reports them:
//      sigma_total = sqrt( sigma_fit^2 + sigma_bkg^2 )
// 7. Outputs monospace analysis table to CommandPrompt and stdout, and renders peak badges.
//==============================================================================
void runMultiPeakFit(QMainCanvas *mainCanvas)
{
    if (!mainCanvas) return;

    mainCanvas->m_lastFitType = 2;

    if (!mainCanvas->m_isRefitting) {
        mainCanvas->IdentifyLastClickedHistogram(mainCanvas->mousePilgrimX, mainCanvas->mousePilgrimY);
    }

    checkBackgrounds(mainCanvas->background_markers);

    if (!checkRanges(mainCanvas->range_markers)) {
        return;
    }

    if (!checkGauss(mainCanvas->gauss_markers, mainCanvas->range_markers)) {
        return;
    }

    TH1F *activeHist = mainCanvas->HijF[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j];
    if (!activeHist) return;

    TracknHistogram *trackHist = dynamic_cast<TracknHistogram*>(activeHist);
    const bool isCalib = (trackHist && trackHist->IsCalibrated());

    const Double_t r0 = std::min(mainCanvas->range_markers[0], mainCanvas->range_markers[1]);
    const Double_t r1 = std::max(mainCanvas->range_markers[0], mainCanvas->range_markers[1]);
    const Double_t maxValue = findMaxValueInInterval(activeHist, activeHist->FindBin(r0), activeHist->FindBin(r1));
    const std::size_t nPeaks = mainCanvas->gauss_markers.size();

    if (!mainCanvas->m_isRefitting) {
        mainCanvas->m_bkgFixed = false;
        mainCanvas->m_multiPeakUseStep = false;
        mainCanvas->m_bkgStepVal = 0.0;
        mainCanvas->m_peakFixedStates.assign(nPeaks, PeakParamState{});
    }

    // Check whether explicit background intervals were marked ('B' markers); CG ignores them
    const bool hasExplicitBkg = !mainCanvas->m_gaussFitIgnoreBkgMarkers &&
                                (mainCanvas->background_markers.size() >= 2);
    const bool useStep = (!mainCanvas->m_bkgFixed && mainCanvas->m_multiPeakUseStep) ||
                         (mainCanvas->m_bkgFixed && mainCanvas->m_bkgStepVal > 0.0);

    // Robust 3-bin medians at range endpoints (used for linear fallback and Compton step initialization)
    const Int_t bin0 = activeHist->FindBin(r0);
    const Int_t bin1 = activeHist->FindBin(r1);
    std::vector<Double_t> v0, v1;
    for (int b = std::max(1, bin0 - 1); b <= std::min(activeHist->GetNbinsX(), bin0 + 1); ++b) v0.push_back(activeHist->GetBinContent(b));
    for (int b = std::max(1, bin1 - 1); b <= std::min(activeHist->GetNbinsX(), bin1 + 1); ++b) v1.push_back(activeHist->GetBinContent(b));
    std::sort(v0.begin(), v0.end());
    std::sort(v1.begin(), v1.end());
    const Double_t y0 = !v0.empty() ? v0[v0.size() / 2] : activeHist->GetBinContent(bin0);
    const Double_t y1 = !v1.empty() ? v1[v1.size() / 2] : activeHist->GetBinContent(bin1);

    // If explicit 'B' intervals exist on both sides of the fit range, anchor step levels from them
    bool hasTwoSidedExplicitBkg = false;
    Double_t stepBkgLeft = y0;
    Double_t stepBkgRight = y1;
    if (hasExplicitBkg) {
        const Double_t midR = 0.5 * (r0 + r1);
        std::vector<Double_t> leftBVals, rightBVals;
        for (std::size_t k = 0; k + 1 < mainCanvas->background_markers.size(); k += 2) {
            const Double_t bLo = std::min(mainCanvas->background_markers[k], mainCanvas->background_markers[k + 1]);
            const Double_t bHi = std::max(mainCanvas->background_markers[k], mainCanvas->background_markers[k + 1]);
            const Double_t bMid = 0.5 * (bLo + bHi);
            const Int_t iLo = std::max(1, activeHist->FindBin(bLo));
            const Int_t iHi = std::min(activeHist->GetNbinsX(), activeHist->FindBin(bHi));
            auto &dst = (bMid < midR) ? leftBVals : rightBVals;
            for (Int_t b = iLo; b <= iHi; ++b) {
                dst.push_back(activeHist->GetBinContent(b));
            }
        }
        if (!leftBVals.empty() && !rightBVals.empty()) {
            std::sort(leftBVals.begin(), leftBVals.end());
            std::sort(rightBVals.begin(), rightBVals.end());
            stepBkgLeft = leftBVals[leftBVals.size() / 2];
            stepBkgRight = rightBVals[rightBVals.size() / 2];
            hasTwoSidedExplicitBkg = true;
        }
    }

    const Double_t rawStep = std::max(0.0, stepBkgLeft - stepBkgRight);
    const Double_t totalPeakAmpEst = std::max(1.0, maxValue - 0.5 * (stepBkgLeft + stepBkgRight));
    const Double_t maxPhysStep = std::max(0.0, 0.05 * totalPeakAmpEst);
    const Double_t stepHigh = hasTwoSidedExplicitBkg
        ? std::max(2.0, rawStep * 1.5 + 2.0)
        : std::max(2.0, std::min(rawStep * 1.5 + 2.0, maxPhysStep * 1.5 + 2.0));
    const Double_t estStep = std::clamp(rawStep, 0.0, stepHigh);

    if (mainCanvas->m_bkgFixed) {
        mainCanvas->backgroundA1 = mainCanvas->m_bkgSlopeVal;
        mainCanvas->backgroundA0 = mainCanvas->m_bkgInterceptVal;
    } else if (useStep) {
        // Flat baseline on right side + ERFC Compton step rising toward low energy
        mainCanvas->backgroundA1 = 0.0;
        mainCanvas->backgroundA0 = stepBkgRight;
        mainCanvas->m_bkgSlopeVal = 0.0;
        mainCanvas->m_bkgInterceptVal = stepBkgRight;
        mainCanvas->m_bkgStepVal = estStep;
    } else if (hasExplicitBkg) {
        // Fit linear background over marked background regions (runMultiPeakFit draws the baseline itself)
        fitBackgroundHelper(mainCanvas, true, mainCanvas->getBackgroundFitMethod(), false);
        mainCanvas->m_bkgSlopeVal = mainCanvas->backgroundA1;
        mainCanvas->m_bkgInterceptVal = mainCanvas->backgroundA0;
        mainCanvas->m_bkgStepVal = 0.0;
    } else {
        // GASP behavior without background markers (IFBGD=0): the background is the straight
        // line through the counts of the first and last channel of the R region, held fixed.
        const Double_t xe0 = activeHist->GetBinCenter(bin0);
        const Double_t xe1 = activeHist->GetBinCenter(bin1);
        const Double_t ye0 = activeHist->GetBinContent(bin0);
        const Double_t ye1 = activeHist->GetBinContent(bin1);
        const Double_t estSlope = (xe1 != xe0) ? (ye1 - ye0) / (xe1 - xe0) : 0.0;
        const Double_t estIntercept = ye0 - estSlope * xe0;

        mainCanvas->backgroundA0 = estIntercept;
        mainCanvas->backgroundA1 = estSlope;
        mainCanvas->backgroundIntegral = 0.5 * (ye0 + ye1) * (std::abs(r1 - r0) + 1.0);
        mainCanvas->backgroundIntegralError = 0.0;
        mainCanvas->m_bkgSlopeVal = mainCanvas->backgroundA1;
        mainCanvas->m_bkgInterceptVal = mainCanvas->backgroundA0;
        mainCanvas->m_bkgStepVal = 0.0;
    }

    const bool decoupleWidths = mainCanvas->m_uncoupleWidths;
    const int stepIdx = decoupleWidths ? (2 + 3 * static_cast<int>(nPeaks))
                                       : (3 + 2 * static_cast<int>(nPeaks));

    // Construct composite function:
    // Par 0: Background slope
    // Par 1: Background intercept
    // If NOT decoupled:
    //   Par 2: Common Gaussian width (Sigma) - shared by all peaks (GASP GFFUN model)
    //   Par 3 + 2*i: Amplitude of peak i
    //   Par 4 + 2*i: Centroid of peak i
    // If decoupled:
    //   Par 2 + 3*i: Amplitude of peak i
    //   Par 3 + 3*i: Centroid of peak i
    //   Par 4 + 3*i: Individual Gaussian width (Sigma) of peak i
    // If useStep:
    //   Par stepIdx: Total ERFC Compton step height S, distributed across peaks weighted by A_i / sum(A_j)
    std::string formulaStr = "[0]*x + [1]";
    if (!decoupleWidths) {
        for (std::size_t i = 0; i < nPeaks; ++i) {
            const int ampIdx  = 3 + 2 * static_cast<int>(i);
            const int meanIdx = 4 + 2 * static_cast<int>(i);
            formulaStr += " + [" + std::to_string(ampIdx) + "]*exp(-0.5*((x-["
                        + std::to_string(meanIdx) + "])/[2])^2)";
        }
    } else {
        for (std::size_t i = 0; i < nPeaks; ++i) {
            const int ampIdx  = 2 + 3 * static_cast<int>(i);
            const int meanIdx = 3 + 3 * static_cast<int>(i);
            const int sigIdx  = 4 + 3 * static_cast<int>(i);
            formulaStr += " + [" + std::to_string(ampIdx) + "]*exp(-0.5*((x-["
                        + std::to_string(meanIdx) + "])/[" + std::to_string(sigIdx) + "])^2)";
        }
    }

    if (useStep) {
        if (nPeaks == 1) {
            const int meanIdx = decoupleWidths ? 3 : 4;
            const int sigIdx  = decoupleWidths ? 4 : 2;
            formulaStr += " + [" + std::to_string(stepIdx) + "]*0.5*TMath::Erfc((x-["
                        + std::to_string(meanIdx) + "])/(sqrt(2.0)*[" + std::to_string(sigIdx) + "]))";
        } else {
            std::string numStr;
            std::string denStr;
            for (std::size_t i = 0; i < nPeaks; ++i) {
                const int ampIdx  = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
                const int meanIdx = decoupleWidths ? (3 + 3 * static_cast<int>(i)) : (4 + 2 * static_cast<int>(i));
                const int sigIdx  = decoupleWidths ? (4 + 3 * static_cast<int>(i)) : 2;
                if (i > 0) {
                    numStr += " + ";
                    denStr += " + ";
                }
                numStr += "[" + std::to_string(ampIdx) + "]*TMath::Erfc((x-["
                        + std::to_string(meanIdx) + "])/(sqrt(2.0)*[" + std::to_string(sigIdx) + "]))";
                denStr += "[" + std::to_string(ampIdx) + "]";
            }
            formulaStr += " + [" + std::to_string(stepIdx) + "]*0.5*((" + numStr + ")/((" + denStr + ") + 1e-9))";
        }
    }

    TF1 *fullFunction = new TF1("fullFunction", formulaStr.c_str(), r0, r1 + 1.0);
    fullFunction->SetNpx(500);
    fullFunction->SetLineColor(TColor::GetColor(Design::getFitCurveColor().name().toUtf8().constData()));
    fullFunction->SetParName(0, "BkgSlope");
    fullFunction->SetParName(1, "BkgConst");
    if (useStep) {
        fullFunction->SetParName(stepIdx, "BkgStep");
    }

    if (!decoupleWidths) {
        fullFunction->SetParName(2, "Sigma");
        bool isCommonWFixed = false;
        double commonWVal = 0.0;
        for (const auto &ps : mainCanvas->m_peakFixedStates) {
            if (ps.fixWidth) {
                isCommonWFixed = true;
                commonWVal = ps.widthVal;
                break;
            }
        }
        if (isCommonWFixed) {
            double fixedSigmaCh = 0.0;
            if (isCalib) {
                const Double_t midCenter = 0.5 * (r0 + r1);
                const Double_t midE = trackHist->ChannelToEnergy(midCenter);
                const Double_t ch1 = trackHist->EnergyToChannel(midE - commonWVal * 0.5);
                const Double_t ch2 = trackHist->EnergyToChannel(midE + commonWVal * 0.5);
                fixedSigmaCh = std::abs(ch2 - ch1) / 2.35482;
            } else {
                fixedSigmaCh = commonWVal / 2.35482;
            }
            fullFunction->FixParameter(2, fixedSigmaCh);
        } else {
            fullFunction->SetParameter(2, 3.0);
            fullFunction->SetParLimits(2, 0.4, std::abs(r1 - r0) * 2.0);
        }
        for (std::size_t i = 0; i < nPeaks; ++i) {
            fullFunction->SetParName(3 + 2 * i, Form("Amp%zu", i + 1));
            fullFunction->SetParName(4 + 2 * i, Form("Mean%zu", i + 1));
        }
    } else {
        for (std::size_t i = 0; i < nPeaks; ++i) {
            fullFunction->SetParName(2 + 3 * i, Form("Amp%zu", i + 1));
            fullFunction->SetParName(3 + 3 * i, Form("Mean%zu", i + 1));
            fullFunction->SetParName(4 + 3 * i, Form("Sigma%zu", i + 1));
        }
    }

    if (mainCanvas->m_bkgFixed) {
        fullFunction->FixParameter(0, mainCanvas->backgroundA1);
        fullFunction->FixParameter(1, mainCanvas->backgroundA0);
        if (useStep) {
            fullFunction->FixParameter(stepIdx, mainCanvas->m_bkgStepVal);
        }
    } else if (useStep) {
        fullFunction->FixParameter(0, 0.0);
        if (hasTwoSidedExplicitBkg) {
            // Anchor right-side level and step height directly to user's explicit left/right 'B' sidebands
            fullFunction->FixParameter(1, stepBkgRight);
            fullFunction->FixParameter(stepIdx, rawStep);
        } else {
            const double bkgLow = std::max(0.0, stepBkgRight * 0.5 - 5.0);
            const double bkgHigh = std::max(10.0, std::max(stepBkgRight, stepBkgLeft) * 1.5 + 5.0);
            fullFunction->SetParameter(1, std::clamp(stepBkgRight, bkgLow, bkgHigh));
            fullFunction->SetParLimits(1, bkgLow, bkgHigh);
            fullFunction->SetParameter(stepIdx, estStep);
            fullFunction->SetParLimits(stepIdx, 0.0, stepHigh);
        }
    } else if (hasExplicitBkg) {
        // Fix background parameters from pre-fitted background line
        fullFunction->FixParameter(0, mainCanvas->backgroundA1);
        fullFunction->FixParameter(1, mainCanvas->backgroundA0);
    } else {
        // Background fixed on the line through the R end channels (GASP IFBGD=0)
        fullFunction->FixParameter(0, mainCanvas->backgroundA1);
        fullFunction->FixParameter(1, mainCanvas->backgroundA0);
    }

    // Initialize individual peak amplitudes, centroids, and widths
    for (std::size_t i = 0; i < nPeaks; ++i) {
        const Double_t peakChannel = mainCanvas->gauss_markers[i];
        const Int_t peakBin = activeHist->FindBin(peakChannel);
        const Double_t rawCounts = activeHist->GetBinContent(peakBin);
        const Double_t estBkg = mainCanvas->backgroundA1 * peakChannel + mainCanvas->backgroundA0;
        const Double_t initAmp = std::max(1.0, rawCounts - estBkg);
        const int ampIdx  = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
        const int meanIdx = decoupleWidths ? (3 + 3 * static_cast<int>(i)) : (4 + 2 * static_cast<int>(i));

        // Amplitude
        if (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixAmp) {
            fullFunction->FixParameter(ampIdx, mainCanvas->m_peakFixedStates[i].ampVal);
        } else {
            fullFunction->SetParameter(ampIdx, initAmp);
            fullFunction->SetParLimits(ampIdx, 0.0, maxValue * 1.5);
        }

        // Centroid
        if (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixCentroid) {
            double fixedCenterCh = mainCanvas->m_peakFixedStates[i].centroidVal;
            if (isCalib) {
                fixedCenterCh = trackHist->EnergyToChannel(fixedCenterCh);
            }
            fullFunction->FixParameter(meanIdx, fixedCenterCh);
        } else {
            fullFunction->SetParameter(meanIdx, peakChannel);
            fullFunction->SetParLimits(meanIdx, r0, r1 + 1.0);
        }

        // Decoupled width
        if (decoupleWidths) {
            const int sigIdx = 4 + 3 * static_cast<int>(i);
            if (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixWidth) {
                double fixedW = mainCanvas->m_peakFixedStates[i].widthVal;
                double fixedSigmaCh = 0.0;
                if (isCalib) {
                    double peakE = trackHist->ChannelToEnergy(peakChannel);
                    if (mainCanvas->m_peakFixedStates[i].fixCentroid) {
                        peakE = mainCanvas->m_peakFixedStates[i].centroidVal;
                    }
                    const Double_t ch1 = trackHist->EnergyToChannel(peakE - fixedW * 0.5);
                    const Double_t ch2 = trackHist->EnergyToChannel(peakE + fixedW * 0.5);
                    fixedSigmaCh = std::abs(ch2 - ch1) / 2.35482;
                } else {
                    fixedSigmaCh = fixedW / 2.35482;
                }
                fullFunction->FixParameter(sigIdx, fixedSigmaCh);
            } else {
                fullFunction->SetParameter(sigIdx, 3.0);
                fullFunction->SetParLimits(sigIdx, 0.4, std::abs(r1 - r0) * 2.0);
            }
        }
    }

    // Run Minuit fit with Poisson Likelihood + Bin Integration ("Q R S I L N"), fallback to ("Q M R S N")
    // Option "N" avoids attaching duplicate cloned TF1 copies onto activeHist->GetListOfFunctions().
    // The zoom range is cleared during the fit so the result depends on the markers only.
    AxisRangeGuard zoomGuard(activeHist);
    TFitResultPtr fitResult = activeHist->Fit(fullFunction, "Q R S I L N", "");
    if (!fitResult.Get() || (!fitResult->IsValid() && fitResult->Status() != 0)) {
        fitResult = activeHist->Fit(fullFunction, "Q M R S N", "");
    }

    // Adaptive retry logic if fit failed to converge (status code 4)
    if (static_cast<int>(fitResult) == 4) {
        ROOT::Math::MinimizerOptions::SetDefaultStrategy(2);
        ROOT::Math::MinimizerOptions::SetDefaultTolerance(0.1);
        ROOT::Math::MinimizerOptions::SetDefaultMaxFunctionCalls(10000000);

        fitResult = activeHist->Fit(fullFunction, "Q M R S N", "");

        if (static_cast<int>(fitResult) == 4) {
            ROOT::Math::MinimizerOptions::SetDefaultTolerance(1.0);
            fitResult = activeHist->Fit(fullFunction, "Q M R S N", "");

            if (static_cast<int>(fitResult) == 4) {
                ROOT::Math::MinimizerOptions::SetDefaultTolerance(10.0);
                fitResult = activeHist->Fit(fullFunction, "Q M R S N", "");

                if (static_cast<int>(fitResult) == 4) {
                    const QString failMsg = "The fit has failed to converge despite adaptive retries. Some errors will not be calculated.\n";
                    std::cout << failMsg.toStdString();
                    CommandPrompt::getInstance()->appendPlainText(failMsg);
                }
            }
        }

        // Restore default minimizer settings
        ROOT::Math::MinimizerOptions::SetDefaultStrategy(1);
        ROOT::Math::MinimizerOptions::SetDefaultTolerance(0.01);
        ROOT::Math::MinimizerOptions::SetDefaultMaxFunctionCalls(1630);
    }
    zoomGuard.restore();

    // Post-fit background evaluation
    if (useStep) {
        mainCanvas->backgroundA1 = fullFunction->GetParameter(0);
        mainCanvas->backgroundA0 = fullFunction->GetParameter(1);
        mainCanvas->m_bkgStepVal = fullFunction->GetParameter(stepIdx);
        if (!mainCanvas->m_bkgFixed) {
            mainCanvas->m_bkgSlopeVal = mainCanvas->backgroundA1;
            mainCanvas->m_bkgInterceptVal = mainCanvas->backgroundA0;
        }
    } else {
        mainCanvas->m_bkgStepVal = 0.0;
        if (!hasExplicitBkg && !mainCanvas->m_bkgFixed) {
            mainCanvas->backgroundA1 = fullFunction->GetParameter(0);
            mainCanvas->backgroundA0 = fullFunction->GetParameter(1);
            mainCanvas->m_bkgSlopeVal = mainCanvas->backgroundA1;
            mainCanvas->m_bkgInterceptVal = mainCanvas->backgroundA0;
        }
    }

    // Build background-only TF1 (linear or amplitude-weighted ERFC step)
    std::string bkgFormulaStr = "[0]*x + [1]";
    std::vector<Double_t> bkgStepParams;
    if (useStep) {
        Double_t sumAmp = 0.0;
        for (std::size_t i = 0; i < nPeaks; ++i) {
            const int ampIdx = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
            sumAmp += std::max(0.0, fullFunction->GetParameter(ampIdx));
        }
        if (sumAmp <= 1e-9) sumAmp = static_cast<Double_t>(nPeaks);
        for (std::size_t i = 0; i < nPeaks; ++i) {
            const int ampIdx  = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
            const int meanIdx = decoupleWidths ? (3 + 3 * static_cast<int>(i)) : (4 + 2 * static_cast<int>(i));
            const int sigIdx  = decoupleWidths ? (4 + 3 * static_cast<int>(i)) : 2;
            const Double_t weight = (sumAmp > 1e-9) ? (std::max(0.0, fullFunction->GetParameter(ampIdx)) / sumAmp)
                                                    : (1.0 / static_cast<Double_t>(nPeaks));
            const int pW = 2 + 3 * static_cast<int>(i);
            const int pM = 3 + 3 * static_cast<int>(i);
            const int pS = 4 + 3 * static_cast<int>(i);
            bkgFormulaStr += " + [" + std::to_string(pW) + "]*0.5*TMath::Erfc((x-["
                           + std::to_string(pM) + "])/(sqrt(2.0)*[" + std::to_string(pS) + "]))";
            bkgStepParams.push_back(mainCanvas->m_bkgStepVal * weight);
            bkgStepParams.push_back(fullFunction->GetParameter(meanIdx));
            bkgStepParams.push_back(std::max(1e-6, std::abs(fullFunction->GetParameter(sigIdx))));
        }
    }

    TF1 bkgTF1("bkgTF1", bkgFormulaStr.c_str(), r0, r1 + 1.0);
    bkgTF1.SetParameter(0, mainCanvas->backgroundA1);
    bkgTF1.SetParameter(1, mainCanvas->backgroundA0);
    for (std::size_t k = 0; k < bkgStepParams.size(); ++k) {
        bkgTF1.SetParameter(static_cast<int>(2 + k), bkgStepParams[k]);
    }
    mainCanvas->backgroundIntegral = bkgTF1.Integral(r0, r1 + 1.0);

    // Only add backgroundIntegralError externally when the background was pre-fitted from explicit
    // 'B' sidebands. The R end-channel line (GASP IFBGD=0) carries no background error, as in Xtrackn;
    // a jointly fitted step background is already in the fit covariance matrix.
    if (!hasExplicitBkg || mainCanvas->m_bkgFixed || useStep) {
        mainCanvas->backgroundIntegralError = 0.0;
    }

    // Activate selected pad and clean up previous refit curves so toggling options never overdraws
    const Int_t selI = mainCanvas->SelectedElement_i;
    const Int_t selJ = mainCanvas->SelectedElement_j;
    TVirtualPad *activePad = (mainCanvas->canvas && mainCanvas->canvas->getCanvas())
        ? mainCanvas->canvas->getCanvas()->cd((selI - 1) * mainCanvas->maxElement_j + selJ)
        : nullptr;

    auto removeDrawnObj = [&](TObject *obj) {
        if (!obj) return;
        if (activePad && activePad->GetListOfPrimitives()) {
            activePad->GetListOfPrimitives()->Remove(obj);
        }
        if (mainCanvas->canvas && mainCanvas->canvas->getCanvas() &&
            mainCanvas->canvas->getCanvas()->GetListOfPrimitives()) {
            mainCanvas->canvas->getCanvas()->GetListOfPrimitives()->Remove(obj);
        }
        if (mainCanvas->listOfObjectsDrawnOnScreen.FindObject(obj)) {
            mainCanvas->listOfObjectsDrawnOnScreen.Remove(obj);
            delete obj;
        }
    };

    if (mainCanvas->m_isRefitting && mainCanvas->multiPeakFullFunc) {
        removeDrawnObj(mainCanvas->multiPeakFullFunc);
        mainCanvas->multiPeakFullFunc = nullptr;
    }
    if (mainCanvas->m_isRefitting) {
        for (TF1 *comp : mainCanvas->multiPeakComponentFuncs) {
            removeDrawnObj(comp);
        }
        mainCanvas->multiPeakComponentFuncs.clear();
    }
    if (mainCanvas->multiPeakBkgLine) {
        removeDrawnObj(mainCanvas->multiPeakBkgLine);
        mainCanvas->multiPeakBkgLine = nullptr;
    }
    if (mainCanvas->multiPeakBkgFunc) {
        removeDrawnObj(mainCanvas->multiPeakBkgFunc);
        mainCanvas->multiPeakBkgFunc = nullptr;
    }

    // Replace full-height R-range hatching box (fill style 3004) with an above-curve hatched polygon
    // spanning from fullFunction(x) up to the pad top frame, leaving the area under the fit curves clean.
    {
        std::vector<TObject*> rangeHatchObjs;
        TIter nextDrawn(&mainCanvas->listOfObjectsDrawnOnScreen);
        while (TObject *obj = nextDrawn()) {
            if (TBox *box = dynamic_cast<TBox*>(obj)) {
                if (box->GetFillStyle() == 3004) {
                    rangeHatchObjs.push_back(obj);
                }
            } else if (dynamic_cast<AboveCurveHatchPolygon*>(obj)) {
                rangeHatchObjs.push_back(obj);
            }
        }
        for (TObject *hObj : rangeHatchObjs) {
            removeDrawnObj(hObj);
        }

        const int nSamples = 160;
        std::vector<Double_t> hx(nSamples + 1), hy(nSamples + 1);
        for (int s = 0; s <= nSamples; ++s) {
            const Double_t sx = r0 + (r1 - r0) * (static_cast<Double_t>(s) / nSamples);
            hx[s] = sx;
            hy[s] = fullFunction->Eval(sx);
        }
        const Color_t rangeCol = TColor::GetColor(Design::getRangeMarkerColor().name().toUtf8().constData());
        AboveCurveHatchPolygon *aboveHatch = new AboveCurveHatchPolygon(hx, hy);
        aboveHatch->SetFillColor(rangeCol);
        aboveHatch->SetFillStyle(3004);
        aboveHatch->SetLineColor(rangeCol);
        aboveHatch->SetLineWidth(0);
        aboveHatch->Draw("F same");
        mainCanvas->listOfObjectsDrawnOnScreen.Add(aboveHatch);
    }

    // Draw dashed individual peak component curves (baseline + single peak) for multiplets (N > 1)
    const Color_t fitColor = TColor::GetColor(Design::getFitCurveColor().name().toUtf8().constData());
    if (nPeaks > 1) {
        const int nBkgParams = 2 + static_cast<int>(bkgStepParams.size());
        const std::string compFormula = bkgFormulaStr
            + " + [" + std::to_string(nBkgParams) + "]*exp(-0.5*((x-["
            + std::to_string(nBkgParams + 1) + "])/[" + std::to_string(nBkgParams + 2) + "])^2)";
        for (std::size_t i = 0; i < nPeaks; ++i) {
            const int ampIdx  = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
            const int meanIdx = decoupleWidths ? (3 + 3 * static_cast<int>(i)) : (4 + 2 * static_cast<int>(i));
            const int sigIdx  = decoupleWidths ? (4 + 3 * static_cast<int>(i)) : 2;
            TF1 *compFunc = new TF1(Form("multiPeakComp_%zu", i + 1), compFormula.c_str(), r0, r1 + 1.0);
            compFunc->SetNpx(500);
            compFunc->SetParameter(0, mainCanvas->backgroundA1);
            compFunc->SetParameter(1, mainCanvas->backgroundA0);
            for (std::size_t k = 0; k < bkgStepParams.size(); ++k) {
                compFunc->SetParameter(static_cast<int>(2 + k), bkgStepParams[k]);
            }
            compFunc->SetParameter(nBkgParams,     fullFunction->GetParameter(ampIdx));
            compFunc->SetParameter(nBkgParams + 1, fullFunction->GetParameter(meanIdx));
            compFunc->SetParameter(nBkgParams + 2, std::max(1e-6, std::abs(fullFunction->GetParameter(sigIdx))));
            compFunc->SetLineColor(fitColor);
            compFunc->SetLineStyle(9);
            compFunc->SetLineWidth(2);
            compFunc->Draw("same");
            mainCanvas->listOfObjectsDrawnOnScreen.Add(compFunc);
            mainCanvas->multiPeakComponentFuncs.push_back(compFunc);
        }
    }

    // Draw composite fit curve on top
    fullFunction->Draw("same");
    mainCanvas->listOfObjectsDrawnOnScreen.Add(fullFunction);
    mainCanvas->multiPeakFullFunc = fullFunction;

    // Update mainCanvas->backgroundFunction for ZoomHUD
    if (mainCanvas->backgroundFunction) {
        if (activePad && activePad->GetListOfPrimitives()) {
            activePad->GetListOfPrimitives()->Remove(mainCanvas->backgroundFunction);
        }
        auto &afVec = mainCanvas->autoFitMarkers[selI][selJ];
        if (std::find(afVec.begin(), afVec.end(), mainCanvas->backgroundFunction) == afVec.end()) {
            delete mainCanvas->backgroundFunction;
        }
        mainCanvas->backgroundFunction = nullptr;
    }
    mainCanvas->backgroundFunction = new TF1("backgroundFunction", bkgFormulaStr.c_str(), r0, r1 + 1.0);
    mainCanvas->backgroundFunction->SetNpx(500);
    mainCanvas->backgroundFunction->SetParameter(0, mainCanvas->backgroundA1);
    mainCanvas->backgroundFunction->SetParameter(1, mainCanvas->backgroundA0);
    for (std::size_t k = 0; k < bkgStepParams.size(); ++k) {
        mainCanvas->backgroundFunction->SetParameter(static_cast<int>(2 + k), bkgStepParams[k]);
    }

    // Draw fitted or fixed baseline (stepped TF1 when Compton step is active, straight TLine otherwise)
    const Color_t bkgColor = TColor::GetColor(Design::getBackgroundCurveColor().name().toUtf8().constData());
    if (useStep) {
        mainCanvas->multiPeakBkgFunc = new TF1("multiPeakBkgFunc", bkgFormulaStr.c_str(), r0, r1 + 1.0);
        mainCanvas->multiPeakBkgFunc->SetNpx(500);
        mainCanvas->multiPeakBkgFunc->SetParameter(0, mainCanvas->backgroundA1);
        mainCanvas->multiPeakBkgFunc->SetParameter(1, mainCanvas->backgroundA0);
        for (std::size_t k = 0; k < bkgStepParams.size(); ++k) {
            mainCanvas->multiPeakBkgFunc->SetParameter(static_cast<int>(2 + k), bkgStepParams[k]);
        }
        mainCanvas->multiPeakBkgFunc->SetLineColor(bkgColor);
        mainCanvas->multiPeakBkgFunc->SetLineWidth(2);
        mainCanvas->multiPeakBkgFunc->Draw("same");
        mainCanvas->listOfObjectsDrawnOnScreen.Add(mainCanvas->multiPeakBkgFunc);
    } else {
        const Double_t xStart = r0;
        const Double_t xEnd   = r1 + 1.0;
        const Double_t yStart = mainCanvas->backgroundA1 * xStart + mainCanvas->backgroundA0;
        const Double_t yEnd   = mainCanvas->backgroundA1 * xEnd   + mainCanvas->backgroundA0;
        mainCanvas->multiPeakBkgLine = new TLine(xStart, yStart, xEnd, yEnd);
        mainCanvas->multiPeakBkgLine->SetLineColor(bkgColor);
        mainCanvas->multiPeakBkgLine->SetLineWidth(2);
        mainCanvas->multiPeakBkgLine->Draw("same");
        mainCanvas->listOfObjectsDrawnOnScreen.Add(mainCanvas->multiPeakBkgLine);
    }

    // Calculate fit quality metrics: RMS residual, Mean Relative Residual (%), and Pearson chi2 over [r0, r1]
    Double_t sumSqDiff = 0.0;
    Double_t sumRelDiff = 0.0;
    Double_t pearsonChi2 = 0.0;
    Int_t nBinsFit = 0;
    Int_t nNonZeroBins = 0;
    const Int_t bMin = activeHist->FindBin(r0);
    const Int_t bMax = activeHist->FindBin(r1);
    for (Int_t b = bMin; b <= bMax; ++b) {
        Double_t x = activeHist->GetBinCenter(b);
        Double_t y = activeHist->GetBinContent(b);
        Double_t fy = fullFunction->Eval(x);
        Double_t diff = y - fy;
        Double_t var = std::max(1.0, fy);
        pearsonChi2 += (diff * diff) / var;
        sumSqDiff += diff * diff;
        if (y > 0.0) {
            sumRelDiff += std::abs(diff) / y;
            nNonZeroBins++;
        }
        nBinsFit++;
    }
    Double_t rmsResidual = (nBinsFit > 0) ? std::sqrt(sumSqDiff / nBinsFit) : 0.0;
    Double_t meanRelResidualPct = (nNonZeroBins > 0) ? (sumRelDiff / nNonZeroBins * 100.0) : 0.0;

    // Print table header: if calibrated, show ONLY Energy; if uncalibrated, show ONLY Channels
    const bool showEff = isCalib && efficiencyCorrectionActive();   // DE: extra Area/Eff column
    if (isCalib) {
        std::cout << std::left
                  << std::setw(10) << "Peak#"
                  << std::setw(18) << "Energy"
                  << std::setw(25) << "Area"
                  << std::setw(15) << "Width" << (showEff ? "Area/Eff" : "") << std::endl;

        QString headerRow = QString("%1%2%3%4")
            .arg("Peak#",  -10, QChar(' '))
            .arg("Energy", -18, QChar(' '))
            .arg("Area",   -25, QChar(' '))
            .arg("Width",  -15, QChar(' '));
        if (showEff) headerRow += "Area/Eff";
        CommandPrompt::getInstance()->appendPlainText(headerRow);
    } else {
        std::cout << std::left
                  << std::setw(10) << "Peak#"
                  << std::setw(18) << "Channel"
                  << std::setw(25) << "Area"
                  << std::setw(15) << "Width" << std::endl;

        QString headerRow = QString("%1%2%3%4")
            .arg("Peak#",   -10, QChar(' '))
            .arg("Channel", -18, QChar(' '))
            .arg("Area",    -25, QChar(' '))
            .arg("Width",   -15, QChar(' '));
        CommandPrompt::getInstance()->appendPlainText(headerRow);
    }

    // Prepare HTML report for the unfocused parameters dialog
    Int_t nFreeParams = fullFunction->GetNumberFreeParameters();
    Int_t ndf = std::max(1, nBinsFit - nFreeParams);
    Double_t totalChi2 = pearsonChi2;
    Double_t redChi2 = (ndf > 0) ? (totalChi2 / ndf) : 0.0;

    QString redChi2Str = (redChi2 >= 1e4) ? QString::number(redChi2, 'g', 4) : QString::number(redChi2, 'f', 2);

    Double_t maxPeakAmp = 1.0;
    for (std::size_t i = 0; i < nPeaks; ++i) {
        const int ampIdx = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
        maxPeakAmp = std::max(maxPeakAmp, std::abs(fullFunction->GetParameter(ampIdx)));
    }
    const Double_t rmsPctOfPeak = (rmsResidual / maxPeakAmp) * 100.0;

    const bool isDarkDlg = Design::getDialogBackgroundColor().lightness() < 128;
    const QString textCol = Design::getDialogTextColor().name();
    const QString accentCol = Design::getDialogAccentColor().name();
    const QString rmsCol = (rmsPctOfPeak <= 3.0)
        ? (isDarkDlg ? "#4ade80" : "#15803d")
        : ((rmsPctOfPeak <= 8.0)
            ? (isDarkDlg ? "#fbbf24" : "#b45309")
            : (isDarkDlg ? "#f87171" : "#b91c1c"));

    QString html = QString("<div style='color:%1; font-family: monospace; font-size:11px;'>").arg(textCol);
    html += "<div style='margin-bottom:2px;'>";
    html += QString("<span style='color:%1; font-weight:bold;'>&#9654; Fit Quality</span><br>").arg(accentCol);
    html += QString("&nbsp;&bull; Reduced &chi;&sup2; (&chi;&sup2;/NDF): <b>%1</b><br>").arg(redChi2Str);
    html += QString("&nbsp;&bull; RMS Residual: <b style='color:%1;'>%2% of peak</b> (%3 cts, Mean Rel: %4%)<br>")
                .arg(rmsCol).arg(rmsPctOfPeak, 0, 'f', 1).arg(rmsResidual, 0, 'f', 0).arg(meanRelResidualPct, 0, 'f', 1);
    html += "</div>";
    html += "</div>";

    // Clear previous peak centers for this histogram before recording new fit results
    mainCanvas->gaussCenters[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].clear();
    mainCanvas->gaussCentersHeight[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].clear();

    if (mainCanvas->m_isRefitting && mainCanvas->m_lastMultiPeakCount > 0 &&
        mainCanvas->puncte_calib2p.size() >= mainCanvas->m_lastMultiPeakCount) {
        mainCanvas->puncte_calib2p.erase(
            mainCanvas->puncte_calib2p.end() - mainCanvas->m_lastMultiPeakCount,
            mainCanvas->puncte_calib2p.end());
    }

    std::vector<FittedPeakData> peaks(nPeaks);
    std::vector<double> peakCenters(nPeaks);

    // Calculate individual peak integrals, uncertainties, and print data rows
    for (std::size_t i = 0; i < nPeaks; ++i) {
        const int ampIdx  = decoupleWidths ? (2 + 3 * static_cast<int>(i)) : (3 + 2 * static_cast<int>(i));
        const int meanIdx = decoupleWidths ? (3 + 3 * static_cast<int>(i)) : (4 + 2 * static_cast<int>(i));
        const int sigIdx  = decoupleWidths ? (4 + 3 * static_cast<int>(i)) : 2;

        const Double_t curSigma    = std::abs(fullFunction->GetParameter(sigIdx));
        const Double_t curSigmaErr = fullFunction->GetParError(sigIdx);
        const Double_t curFWHM     = curSigma * 2.35482;
        const Double_t curFwhmErr  = curSigmaErr * 2.35482;

        TF1 tempGaussFunction("tempGaussFunction", "gaus", r0, r1 + 1.0);
        tempGaussFunction.SetParameter(0, fullFunction->GetParameter(ampIdx));
        tempGaussFunction.SetParError(0, fullFunction->GetParError(ampIdx));
        tempGaussFunction.SetParameter(1, fullFunction->GetParameter(meanIdx));
        tempGaussFunction.SetParError(1, fullFunction->GetParError(meanIdx));
        tempGaussFunction.SetParameter(2, curSigma);
        tempGaussFunction.SetParError(2, curSigmaErr);

        Double_t fitIntegralError = 0.0;
        if (fitResult.Get() && fitResult->IsValid()) {
            const TMatrixDSym &cov = fitResult->GetCovarianceMatrix();
            fitIntegralError = analyticGaussianAreaError(
                fullFunction->GetParameter(ampIdx),
                curSigma,
                cov(ampIdx, ampIdx), cov(sigIdx, sigIdx), cov(ampIdx, sigIdx));
        }

        // Combined uncertainty: Gaussian peak integral error + background uncertainty
        const Double_t combinedAreaError = std::sqrt(
            fitIntegralError * fitIntegralError +
            mainCanvas->backgroundIntegralError * mainCanvas->backgroundIntegralError);

        const Double_t peakCenter = fullFunction->GetParameter(meanIdx);
        const Double_t centerErr  = fullFunction->GetParError(meanIdx);
        // Full Gaussian area (Xtrackn standard), not truncated to the R region
        const Double_t peakArea   = std::abs(fullFunction->GetParameter(ampIdx)) * curSigma * std::sqrt(2.0 * M_PI);
        peakCenters[i] = peakCenter;

        Double_t dispEnergy = peakCenter;
        Double_t dispEnergyErr = centerErr;
        Double_t dispFWHM = curFWHM;
        Double_t dispFwhmErr = curFwhmErr;

        if (isCalib) {
            dispEnergy = trackHist->ChannelToEnergy(peakCenter);
            dispEnergyErr = std::abs(trackHist->ChannelToEnergy(peakCenter + centerErr) - dispEnergy);

            // Energy calibrated FWHM matching XTrackN standard:
            // |E(center + FWHM/2) - E(center - FWHM/2)|
            dispFWHM = std::abs(trackHist->ChannelToEnergy(peakCenter + curFWHM * 0.5) -
                                trackHist->ChannelToEnergy(peakCenter - curFWHM * 0.5));
            dispFwhmErr = (curFWHM > 0.0) ? (curFwhmErr * dispFWHM / curFWHM) : 0.0;
        }

        QString numberStr = QString::number(i + 1).leftJustified(10, ' ');

        QString areaStr;
        if (std::isnan(peakArea) || std::isinf(peakArea)) {
            areaStr = "0(0)";
        } else {
            long long roundedErr = (std::isnan(combinedAreaError) || std::isinf(combinedAreaError)) ? 0 : qRound(combinedAreaError);
            areaStr = QString("%1(%2)").arg(peakArea, 0, 'f', 0).arg(roundedErr);
        }

        long long roundedFwhmErr = (std::isnan(dispFwhmErr) || std::isinf(dispFwhmErr)) ? 0 : qCeil(dispFwhmErr * 100);
        QString fwhmStr = QString("%1(%2)").arg(dispFWHM, 0, 'f', 2).arg(roundedFwhmErr);

        Double_t peakHeight = fullFunction->Eval(peakCenter);
        mainCanvas->gaussCenters[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(peakCenter);
        mainCanvas->gaussCentersHeight[mainCanvas->SelectedElement_i][mainCanvas->SelectedElement_j].push_back(peakHeight);
        mainCanvas->puncte_calib2p.push_back(peakCenter);

        if (isCalib) {
            long long roundedEnergyErr = (std::isnan(dispEnergyErr) || std::isinf(dispEnergyErr)) ? 0 : qCeil(dispEnergyErr * 100);
            QString energyStr = QString("%1(%2)").arg(dispEnergy, 0, 'f', 2).arg(roundedEnergyErr);

            const QString effStr = showEff
                ? efficiencyCorrectedAreaText(peakArea, combinedAreaError, dispEnergy) : QString();
            QString dataRow = QString("%1%2%3%4")
                .arg(numberStr)
                .arg(energyStr, -18, QChar(' '))
                .arg(areaStr,   -25, QChar(' '))
                .arg(fwhmStr,   -15, QChar(' '));
            dataRow += effStr;
            CommandPrompt::getInstance()->appendPlainText(dataRow);

            std::cout << std::left
                      << std::setw(10) << (i + 1)
                      << std::setw(18) << energyStr.toStdString()
                      << std::setw(25) << areaStr.toStdString()
                      << std::setw(15) << fwhmStr.toStdString() << effStr.toStdString() << std::endl;

            CommandPrompt::logDebug("MultiFit",
                QString("CV Peak #%1: Energy=%2 keV, Area=%3, FWHM=%4 keV (step=%5)")
                    .arg(i + 1).arg(energyStr, areaStr, fwhmStr)
                    .arg(useStep ? QString::number(mainCanvas->m_bkgStepVal, 'f', 2) : QString("off")));
        } else {
            long long roundedCenterErr = (std::isnan(centerErr) || std::isinf(centerErr)) ? 0 : qCeil(centerErr * 100);
            QString centerWithErrStr = QString("%1(%2)").arg(peakCenter, 0, 'f', 2).arg(roundedCenterErr);

            QString dataRow = QString("%1%2%3%4")
                .arg(numberStr)
                .arg(centerWithErrStr, -18, QChar(' '))
                .arg(areaStr,          -25, QChar(' '))
                .arg(fwhmStr,          -15, QChar(' '));
            CommandPrompt::getInstance()->appendPlainText(dataRow);

            std::cout << std::left
                      << std::setw(10) << (i + 1)
                      << std::setw(18) << centerWithErrStr.toStdString()
                      << std::setw(25) << areaStr.toStdString()
                      << std::setw(15) << fwhmStr.toStdString() << std::endl;

            CommandPrompt::logDebug("MultiFit",
                QString("CV Peak #%1: Channel=%2, Area=%3, FWHM=%4 ch (step=%5)")
                    .arg(i + 1).arg(centerWithErrStr, areaStr, fwhmStr)
                    .arg(useStep ? QString::number(mainCanvas->m_bkgStepVal, 'f', 2) : QString("off")));
        }

        // Record fitted peak data for interactive peak dialog cards
        peaks[i].peakIndex = static_cast<int>(i);
        peaks[i].centroid = dispEnergy;
        peaks[i].centroidErr = dispEnergyErr;
        peaks[i].amplitude = fullFunction->GetParameter(ampIdx);
        peaks[i].amplitudeErr = fullFunction->GetParError(ampIdx);
        peaks[i].width = dispFWHM;
        peaks[i].widthErr = dispFwhmErr;
        peaks[i].netArea = peakArea;
        peaks[i].netAreaErr = combinedAreaError;
        peaks[i].isCalibrated = isCalib;
    }
    mainCanvas->m_lastMultiPeakCount = nPeaks;

    if (mainCanvas->m_isAreaLoggingEnabled && nPeaks > 0) {
        mainCanvas->writeAreaLogHeader(true);

        for (std::size_t i = 0; i < nPeaks; ++i) {
            double bkgForPeak = 0.0;
            if (nPeaks == 1) {
                bkgForPeak = mainCanvas->backgroundIntegral;
            } else {
                double pMin = (i == 0) ? r0 : 0.5 * (peakCenters[i - 1] + peakCenters[i]);
                double pMax = (i + 1 == nPeaks) ? r1 : 0.5 * (peakCenters[i] + peakCenters[i + 1]);
                if (pMax > pMin) {
                    bkgForPeak = bkgTF1.Integral(pMin, pMax);
                }
            }
            double grossArea = peaks[i].netArea + bkgForPeak;
            mainCanvas->writeAreaLogData(peaks[i].centroid, peaks[i].width, grossArea, peaks[i].netArea, bkgForPeak, peaks[i].netAreaErr);
        }
    }

    CommandPrompt::getInstance()->appendPlainText("");
    mainCanvas->renderPeakLabels(mainCanvas->SelectedElement_i, mainCanvas->SelectedElement_j);

    mainCanvas->canvas->getCanvas()->Modified();
    mainCanvas->canvas->getCanvas()->Update();

    // Display unfocused floating dialog with all parameters docked in top right corner
    showFitParametersDialog(mainCanvas, "Multi-Peak Fit Parameters", html, peaks);

}

// Helper to ensure crisp spinbox arrow icons are available on disk
static void ensureSpinArrowIcons(QString &upPath, QString &downPath) {
    QString dir = QDir::tempPath();
    upPath = dir + "/nutrackn_spin_up.png";
    downPath = dir + "/nutrackn_spin_down.png";
    if (!QFile::exists(upPath)) {
        QPixmap upPix(9, 6);
        upPix.fill(Qt::transparent);
        QPainter p(&upPix);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#dcdfe4"));
        QPolygon poly;
        poly << QPoint(4, 0) << QPoint(8, 5) << QPoint(0, 5);
        p.drawPolygon(poly);
        upPix.save(upPath);
    }
    if (!QFile::exists(downPath)) {
        QPixmap downPix(9, 6);
        downPix.fill(Qt::transparent);
        QPainter p(&downPix);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#dcdfe4"));
        QPolygon poly;
        poly << QPoint(0, 0) << QPoint(8, 0) << QPoint(4, 5);
        p.drawPolygon(poly);
        downPix.save(downPath);
    }
}

//==============================================================================
// showFitParametersDialog
//==============================================================================
// Displays an unfocused floating parameters dialog docked in the top-right corner
// of the spectrum canvas, presenting Chi^2, background parameters, centroids,
// amplitudes, areas, and calibrated widths.
//==============================================================================
void showFitParametersDialog(QMainCanvas *mainCanvas, const QString &title, const QString &htmlContent, const std::vector<FittedPeakData> &peaks)
{
    if (!mainCanvas) return;

    auto applyThemeToFitDialog = [](QDialog *dlg) {
        if (!dlg) return;
        dlg->setFont(Design::getDialogFont());
        const QString baseStyle = Design::getDialogStyleSheet();
        const QString promptBg = Design::getPromptBackgroundColor().name();
        const QString textCol = Design::getDialogTextColor().name();
        const QString accentCol = Design::getDialogAccentColor().name();
        dlg->setStyleSheet(
            baseStyle +
            QString(
                "QTextBrowser {"
                "    background-color: %1;"
                "    color: %2;"
                "    border: 1px solid %3;"
                "    border-radius: 4px;"
                "    font-family: 'Consolas', 'DejaVu Sans Mono', 'Monaco', monospace;"
                "    font-size: 11px;"
                "    padding: 6px;"
                "}"
            ).arg(promptBg, textCol, accentCol));
    };

    if (!mainCanvas->fitParamsDialog) {
        mainCanvas->fitParamsDialog = new QDialog(mainCanvas, Qt::Tool | Qt::WindowStaysOnTopHint);
        mainCanvas->fitParamsDialog->setAttribute(Qt::WA_ShowWithoutActivating, true);
        mainCanvas->fitParamsDialog->setFocusPolicy(Qt::NoFocus);
        applyThemeToFitDialog(mainCanvas->fitParamsDialog);

        QVBoxLayout *layout = new QVBoxLayout(mainCanvas->fitParamsDialog);
        layout->setContentsMargins(8, 8, 8, 8);
        layout->setSpacing(6);

        mainCanvas->fitParamsBrowser = new QTextBrowser(mainCanvas->fitParamsDialog);
        mainCanvas->fitParamsBrowser->setFocusPolicy(Qt::NoFocus);
        mainCanvas->fitParamsBrowser->setOpenExternalLinks(false);
        layout->addWidget(mainCanvas->fitParamsBrowser);

        // Background parameter controls group
        QGroupBox *bkgGroup = new QGroupBox("Background Parameters", mainCanvas->fitParamsDialog);
        QVBoxLayout *bkgLayout = new QVBoxLayout(bkgGroup);
        bkgLayout->setContentsMargins(8, 6, 8, 6);
        bkgLayout->setSpacing(5);

        mainCanvas->chkFixBackground = new QCheckBox("Fix background parameters", bkgGroup);
        mainCanvas->chkFixBackground->setFocusPolicy(Qt::NoFocus);
        mainCanvas->chkFixBackground->setToolTip("Lock background slope, intercept, and step during fit");
        bkgLayout->addWidget(mainCanvas->chkFixBackground);

        mainCanvas->chkUseComptonStep = new QCheckBox("Use Compton step (ERFC)", bkgGroup);
        mainCanvas->chkUseComptonStep->setFocusPolicy(Qt::NoFocus);
        mainCanvas->chkUseComptonStep->setToolTip("Enable or disable the ERFC photopeak background step in AutoFit");
        bkgLayout->addWidget(mainCanvas->chkUseComptonStep);

        QHBoxLayout *bkgMethodRow = new QHBoxLayout();
        mainCanvas->lblBkgMethod = new QLabel("Init Method:", bkgGroup);
        mainCanvas->comboBkgMethod = new QComboBox(bkgGroup);
        mainCanvas->comboBkgMethod->setFocusPolicy(Qt::NoFocus);
        mainCanvas->comboBkgMethod->addItem("OLS (Default)", static_cast<int>(BackgroundFitMethod::OLS));
        mainCanvas->comboBkgMethod->addItem("2-Pass IRLS", static_cast<int>(BackgroundFitMethod::ModelWLS));
        mainCanvas->comboBkgMethod->addItem("Poisson WLS (1/y)", static_cast<int>(BackgroundFitMethod::PoissonWLS));
        bkgMethodRow->addWidget(mainCanvas->lblBkgMethod);
        bkgMethodRow->addWidget(mainCanvas->comboBkgMethod, 1);
        bkgLayout->addLayout(bkgMethodRow);

        QGridLayout *grid = new QGridLayout();
        grid->setContentsMargins(0, 2, 0, 0);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(4);

        QLabel *lblSlope = new QLabel("Slope (A1):", bkgGroup);
        mainCanvas->spinBkgSlope = new QDoubleSpinBox(bkgGroup);
        mainCanvas->spinBkgSlope->setRange(-1e9, 1e9);
        mainCanvas->spinBkgSlope->setDecimals(6);
        mainCanvas->spinBkgSlope->setSingleStep(0.001);
        mainCanvas->spinBkgSlope->setEnabled(false);

        QLabel *lblInt = new QLabel("Intercept (A0):", bkgGroup);
        mainCanvas->spinBkgIntercept = new QDoubleSpinBox(bkgGroup);
        mainCanvas->spinBkgIntercept->setRange(-1e9, 1e9);
        mainCanvas->spinBkgIntercept->setDecimals(2);
        mainCanvas->spinBkgIntercept->setSingleStep(1.0);
        mainCanvas->spinBkgIntercept->setEnabled(false);

        mainCanvas->lblBkgStep = new QLabel("Step (S):", bkgGroup);
        mainCanvas->spinBkgStep = new QDoubleSpinBox(bkgGroup);
        mainCanvas->spinBkgStep->setRange(0.0, 1e9);
        mainCanvas->spinBkgStep->setDecimals(2);
        mainCanvas->spinBkgStep->setSingleStep(1.0);
        mainCanvas->spinBkgStep->setEnabled(false);

        grid->addWidget(lblSlope, 0, 0);
        grid->addWidget(mainCanvas->spinBkgSlope, 0, 1);
        grid->addWidget(lblInt, 1, 0);
        grid->addWidget(mainCanvas->spinBkgIntercept, 1, 1);
        grid->addWidget(mainCanvas->lblBkgStep, 2, 0);
        grid->addWidget(mainCanvas->spinBkgStep, 2, 1);
        bkgLayout->addLayout(grid);

        layout->addWidget(bkgGroup);

        // Fitted peaks container directly in dialog layout without scroll bar
        mainCanvas->peaksContainer = new QWidget(mainCanvas->fitParamsDialog);
        mainCanvas->peaksLayout = new QVBoxLayout(mainCanvas->peaksContainer);
        mainCanvas->peaksLayout->setContentsMargins(0, 0, 0, 0);
        mainCanvas->peaksLayout->setSpacing(6);

        layout->addWidget(mainCanvas->peaksContainer);

        // Setup 1-second debounce timer
        mainCanvas->bkgDebounceTimer = new QTimer(mainCanvas);
        mainCanvas->bkgDebounceTimer->setSingleShot(true);
        QObject::connect(mainCanvas->bkgDebounceTimer, &QTimer::timeout, mainCanvas, [mainCanvas]() {
            if (!mainCanvas->fitParamsDialog || !mainCanvas->fitParamsDialog->isVisible()) return;

            bool fixBkg = mainCanvas->chkFixBackground && mainCanvas->chkFixBackground->isChecked();
            mainCanvas->m_bkgFixed = fixBkg;
            if (mainCanvas->spinBkgSlope) {
                mainCanvas->m_bkgSlopeVal = mainCanvas->spinBkgSlope->value();
            }
            if (mainCanvas->spinBkgIntercept) {
                mainCanvas->m_bkgInterceptVal = mainCanvas->spinBkgIntercept->value();
            }
            if (mainCanvas->spinBkgStep) {
                mainCanvas->m_bkgStepVal = mainCanvas->spinBkgStep->value();
            }

            mainCanvas->m_isRefitting = true;
            if (mainCanvas->m_lastFitType == 1) {
                runAutoFit(mainCanvas, mainCanvas->m_lastAutoFitX, mainCanvas->m_lastAutoFitY);
            } else {
                runMultiPeakFit(mainCanvas);
            }
            mainCanvas->m_isRefitting = false;
        });

        // Trigger debounce on background spinbox or checkbox change
        auto restartDebounceTimer = [mainCanvas]() {
            if (mainCanvas->spinBkgSlope) {
                mainCanvas->m_bkgSlopeVal = mainCanvas->spinBkgSlope->value();
            }
            if (mainCanvas->spinBkgIntercept) {
                mainCanvas->m_bkgInterceptVal = mainCanvas->spinBkgIntercept->value();
            }
            if (mainCanvas->spinBkgStep) {
                mainCanvas->m_bkgStepVal = mainCanvas->spinBkgStep->value();
            }
            mainCanvas->bkgDebounceTimer->start(1000);
        };

        QObject::connect(mainCanvas->chkFixBackground, &QCheckBox::toggled, mainCanvas, [mainCanvas, restartDebounceTimer](bool checked) {
            mainCanvas->m_bkgFixed = checked;
            if (mainCanvas->spinBkgSlope) {
                mainCanvas->spinBkgSlope->setEnabled(checked);
            }
            if (mainCanvas->spinBkgIntercept) {
                mainCanvas->spinBkgIntercept->setEnabled(checked);
            }
            if (mainCanvas->spinBkgStep) {
                mainCanvas->spinBkgStep->setEnabled(checked);
            }
            restartDebounceTimer();
        });

        QObject::connect(mainCanvas->chkUseComptonStep, &QCheckBox::toggled, mainCanvas, [mainCanvas, restartDebounceTimer](bool checked) {
            if (mainCanvas->m_lastFitType == 1) {
                mainCanvas->m_autoFitStepOverride = true;
                mainCanvas->m_autoFitUseStep = checked;
            } else {
                mainCanvas->m_multiPeakUseStep = checked;
            }
            restartDebounceTimer();
        });

        QObject::connect(mainCanvas->comboBkgMethod, QOverload<int>::of(&QComboBox::currentIndexChanged), mainCanvas, [mainCanvas, restartDebounceTimer](int idx) {
            if (idx < 0 || !mainCanvas->comboBkgMethod) return;
            mainCanvas->setBackgroundFitMethod(
                static_cast<BackgroundFitMethod>(mainCanvas->comboBkgMethod->itemData(idx).toInt()));
            restartDebounceTimer();
        });

        QObject::connect(mainCanvas->spinBkgSlope, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, restartDebounceTimer](double) {
            if (mainCanvas->m_bkgFixed) {
                restartDebounceTimer();
            }
        });

        QObject::connect(mainCanvas->spinBkgIntercept, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, restartDebounceTimer](double) {
            if (mainCanvas->m_bkgFixed) {
                restartDebounceTimer();
            }
        });

        QObject::connect(mainCanvas->spinBkgStep, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, restartDebounceTimer](double) {
            if (mainCanvas->m_bkgFixed) {
                restartDebounceTimer();
            }
        });

        // Bottom row with uncouple width and close button
        QHBoxLayout *btnLayout = new QHBoxLayout();
        btnLayout->setSpacing(8);

        mainCanvas->chkUncoupleWidths = new QCheckBox("Uncouple width", mainCanvas->fitParamsDialog);
        mainCanvas->chkUncoupleWidths->setFocusPolicy(Qt::NoFocus);
        mainCanvas->chkUncoupleWidths->setToolTip("Uncouple peak widths to fit independent widths per peak");
        mainCanvas->chkUncoupleWidths->setChecked(mainCanvas->m_uncoupleWidths);

        QObject::connect(mainCanvas->chkUncoupleWidths, &QCheckBox::toggled, mainCanvas, [mainCanvas](bool checked) {
            mainCanvas->m_isRefitting = true;
            mainCanvas->m_uncoupleWidths = checked;
            runMultiPeakFit(mainCanvas);
            mainCanvas->m_isRefitting = false;
        });

        btnLayout->addWidget(mainCanvas->chkUncoupleWidths);
        btnLayout->addStretch();
        QPushButton *btnClose = new QPushButton("Close", mainCanvas->fitParamsDialog);
        btnClose->setFocusPolicy(Qt::NoFocus);
        QObject::connect(btnClose, &QPushButton::clicked, mainCanvas->fitParamsDialog, &QDialog::close);
        btnLayout->addWidget(btnClose);
        layout->addLayout(btnLayout);
    }

    const bool isMultiPeak = title.contains("Multi-Peak", Qt::CaseInsensitive);
    if (mainCanvas->chkUncoupleWidths) {
        mainCanvas->chkUncoupleWidths->setVisible(isMultiPeak);
        mainCanvas->chkUncoupleWidths->blockSignals(true);
        mainCanvas->chkUncoupleWidths->setChecked(mainCanvas->m_uncoupleWidths);
        mainCanvas->chkUncoupleWidths->blockSignals(false);
    }

    // Update background controls with 1% step precision of the fitted values
    const double slopeVal = mainCanvas->backgroundA1;
    const double interceptVal = mainCanvas->backgroundA0;

    double slopeStep = std::abs(slopeVal) * 0.01;
    if (slopeStep < 1e-6) slopeStep = 0.001;

    int slopeDecimals = 4;
    if (slopeStep > 0.0) {
        int dec = static_cast<int>(std::ceil(-std::log10(slopeStep))) + 1;
        slopeDecimals = std::max(4, std::min(8, dec));
    }

    double interceptStep = std::abs(interceptVal) * 0.01;
    if (interceptStep < 0.01) interceptStep = 1.0;

    const bool isFixed = mainCanvas->m_bkgFixed;

    if (mainCanvas->spinBkgSlope) {
        mainCanvas->spinBkgSlope->blockSignals(true);
        mainCanvas->spinBkgSlope->setDecimals(slopeDecimals);
        mainCanvas->spinBkgSlope->setSingleStep(slopeStep);
        mainCanvas->spinBkgSlope->setValue(slopeVal);
        mainCanvas->spinBkgSlope->setEnabled(isFixed);
        mainCanvas->spinBkgSlope->setToolTip(QString("Background slope (A1). Step (1%): %1").arg(slopeStep, 0, 'g', 3));
        mainCanvas->spinBkgSlope->blockSignals(false);
    }

    if (mainCanvas->spinBkgIntercept) {
        mainCanvas->spinBkgIntercept->blockSignals(true);
        mainCanvas->spinBkgIntercept->setDecimals(2);
        mainCanvas->spinBkgIntercept->setSingleStep(interceptStep);
        mainCanvas->spinBkgIntercept->setValue(interceptVal);
        mainCanvas->spinBkgIntercept->setEnabled(isFixed);
        mainCanvas->spinBkgIntercept->setToolTip(QString("Background intercept (A0). Step (1%): %1").arg(interceptStep, 0, 'f', 2));
        mainCanvas->spinBkgIntercept->blockSignals(false);
    }

    const bool isAutoFitMode = (mainCanvas->m_lastFitType == 1);
    const bool stepChecked = isAutoFitMode ? mainCanvas->m_autoFitUseStep : mainCanvas->m_multiPeakUseStep;
    if (mainCanvas->lblBkgMethod) mainCanvas->lblBkgMethod->setVisible(!isAutoFitMode);
    if (mainCanvas->comboBkgMethod) {
        mainCanvas->comboBkgMethod->setVisible(!isAutoFitMode);
        mainCanvas->comboBkgMethod->setEnabled(!isFixed && !stepChecked);
    }
    if (mainCanvas->chkUseComptonStep) {
        mainCanvas->chkUseComptonStep->setVisible(true);
        mainCanvas->chkUseComptonStep->blockSignals(true);
        mainCanvas->chkUseComptonStep->setChecked(stepChecked);
        mainCanvas->chkUseComptonStep->setEnabled(!isFixed);
        mainCanvas->chkUseComptonStep->blockSignals(false);
    }
    if (mainCanvas->lblBkgStep) mainCanvas->lblBkgStep->setVisible(true);
    if (mainCanvas->spinBkgStep) {
        mainCanvas->spinBkgStep->setVisible(true);
        mainCanvas->spinBkgStep->blockSignals(true);
        const double stepVal = mainCanvas->m_bkgStepVal;
        const double stepInc = std::max(0.1, std::abs(stepVal) * 0.05);
        mainCanvas->spinBkgStep->setDecimals(2);
        mainCanvas->spinBkgStep->setSingleStep(stepInc);
        mainCanvas->spinBkgStep->setValue(stepVal);
        mainCanvas->spinBkgStep->setEnabled(isFixed);
        mainCanvas->spinBkgStep->setToolTip("ERFC Compton step height (S). Editable when Fix background parameters is checked.");
        mainCanvas->spinBkgStep->blockSignals(false);
    }

    if (mainCanvas->chkFixBackground) {
        mainCanvas->chkFixBackground->blockSignals(true);
        mainCanvas->chkFixBackground->setChecked(isFixed);
        mainCanvas->chkFixBackground->blockSignals(false);
    }

    auto restartDebounceTimer = [mainCanvas]() {
        if (mainCanvas->bkgDebounceTimer) {
            mainCanvas->bkgDebounceTimer->start(1000);
        }
    };

    const std::size_t nPeaks = peaks.size();
    if (mainCanvas->m_peakFixedStates.size() != nPeaks) {
        mainCanvas->m_peakFixedStates.resize(nPeaks);
    }

    // Dynamically expand peak UI control cards as needed
    while (mainCanvas->m_peakUIControls.size() < nPeaks) {
        const int idx = static_cast<int>(mainCanvas->m_peakUIControls.size());
        PeakUIControls ctrl;

        ctrl.groupBox = new QGroupBox(QString("Peak #%1").arg(idx + 1), mainCanvas->peaksContainer);
        QVBoxLayout *grpLayout = new QVBoxLayout(ctrl.groupBox);
        grpLayout->setContentsMargins(8, 6, 8, 6);
        grpLayout->setSpacing(4);

        ctrl.lblNetArea = new QLabel(ctrl.groupBox);
        ctrl.lblNetArea->setStyleSheet("font-size: 11px; font-weight: normal;");
        grpLayout->addWidget(ctrl.lblNetArea);

        QGridLayout *pGrid = new QGridLayout();
        pGrid->setContentsMargins(0, 2, 0, 0);
        pGrid->setHorizontalSpacing(8);
        pGrid->setVerticalSpacing(4);

        // Centroid row
        QLabel *lblCent = new QLabel("Centroid:", ctrl.groupBox);
        ctrl.chkFixCentroid = new QCheckBox("Fix", ctrl.groupBox);
        ctrl.chkFixCentroid->setFocusPolicy(Qt::NoFocus);
        ctrl.chkFixCentroid->setToolTip(QString("Lock peak #%1 centroid during fit").arg(idx + 1));
        ctrl.spinCentroid = new QDoubleSpinBox(ctrl.groupBox);
        ctrl.spinCentroid->setRange(-1e7, 1e7);
        ctrl.spinCentroid->setEnabled(false);

        pGrid->addWidget(lblCent, 0, 0);
        pGrid->addWidget(ctrl.chkFixCentroid, 0, 1);
        pGrid->addWidget(ctrl.spinCentroid, 0, 2);

        // Amplitude row
        QLabel *lblAmp = new QLabel("Amplitude:", ctrl.groupBox);
        ctrl.chkFixAmp = new QCheckBox("Fix", ctrl.groupBox);
        ctrl.chkFixAmp->setFocusPolicy(Qt::NoFocus);
        ctrl.chkFixAmp->setToolTip(QString("Lock peak #%1 amplitude during fit").arg(idx + 1));
        ctrl.spinAmp = new QDoubleSpinBox(ctrl.groupBox);
        ctrl.spinAmp->setRange(0.0, 1e9);
        ctrl.spinAmp->setEnabled(false);

        pGrid->addWidget(lblAmp, 1, 0);
        pGrid->addWidget(ctrl.chkFixAmp, 1, 1);
        pGrid->addWidget(ctrl.spinAmp, 1, 2);

        // Width row
        QLabel *lblW = new QLabel("Width:", ctrl.groupBox);
        ctrl.chkFixWidth = new QCheckBox("Fix", ctrl.groupBox);
        ctrl.chkFixWidth->setFocusPolicy(Qt::NoFocus);
        ctrl.chkFixWidth->setToolTip(QString("Lock peak #%1 width during fit").arg(idx + 1));
        ctrl.spinWidth = new QDoubleSpinBox(ctrl.groupBox);
        ctrl.spinWidth->setRange(0.01, 1e6);
        ctrl.spinWidth->setEnabled(false);

        pGrid->addWidget(lblW, 2, 0);
        pGrid->addWidget(ctrl.chkFixWidth, 2, 1);
        pGrid->addWidget(ctrl.spinWidth, 2, 2);

        pGrid->setColumnStretch(0, 0);
        pGrid->setColumnStretch(1, 0);
        pGrid->setColumnStretch(2, 1);

        grpLayout->addLayout(pGrid);
        mainCanvas->peaksLayout->addWidget(ctrl.groupBox);

        // Connect Centroid
        QObject::connect(ctrl.chkFixCentroid, &QCheckBox::toggled, mainCanvas, [mainCanvas, idx, restartDebounceTimer](bool checked) {
            if (idx < static_cast<int>(mainCanvas->m_peakFixedStates.size())) {
                mainCanvas->m_peakFixedStates[idx].fixCentroid = checked;
                if (idx < static_cast<int>(mainCanvas->m_peakUIControls.size()) && mainCanvas->m_peakUIControls[idx].spinCentroid) {
                    mainCanvas->m_peakFixedStates[idx].centroidVal = mainCanvas->m_peakUIControls[idx].spinCentroid->value();
                    mainCanvas->m_peakUIControls[idx].spinCentroid->setEnabled(checked);
                }
            }
            restartDebounceTimer();
        });

        QObject::connect(ctrl.spinCentroid, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, idx, restartDebounceTimer](double val) {
            if (idx < static_cast<int>(mainCanvas->m_peakFixedStates.size()) && mainCanvas->m_peakFixedStates[idx].fixCentroid) {
                mainCanvas->m_peakFixedStates[idx].centroidVal = val;
                restartDebounceTimer();
            }
        });

        // Connect Amplitude
        QObject::connect(ctrl.chkFixAmp, &QCheckBox::toggled, mainCanvas, [mainCanvas, idx, restartDebounceTimer](bool checked) {
            if (idx < static_cast<int>(mainCanvas->m_peakFixedStates.size())) {
                mainCanvas->m_peakFixedStates[idx].fixAmp = checked;
                if (idx < static_cast<int>(mainCanvas->m_peakUIControls.size()) && mainCanvas->m_peakUIControls[idx].spinAmp) {
                    mainCanvas->m_peakFixedStates[idx].ampVal = mainCanvas->m_peakUIControls[idx].spinAmp->value();
                    mainCanvas->m_peakUIControls[idx].spinAmp->setEnabled(checked);
                }
            }
            restartDebounceTimer();
        });

        QObject::connect(ctrl.spinAmp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, idx, restartDebounceTimer](double val) {
            if (idx < static_cast<int>(mainCanvas->m_peakFixedStates.size()) && mainCanvas->m_peakFixedStates[idx].fixAmp) {
                mainCanvas->m_peakFixedStates[idx].ampVal = val;
                restartDebounceTimer();
            }
        });

        // Connect Width with Coupled vs Uncoupled logic
        QObject::connect(ctrl.chkFixWidth, &QCheckBox::toggled, mainCanvas, [mainCanvas, idx, restartDebounceTimer](bool checked) {
            if (!mainCanvas->m_uncoupleWidths) {
                // Width is COUPLED: changing fixed one changes ALL others
                double curW = 0.0;
                if (idx < static_cast<int>(mainCanvas->m_peakUIControls.size()) && mainCanvas->m_peakUIControls[idx].spinWidth) {
                    curW = mainCanvas->m_peakUIControls[idx].spinWidth->value();
                }
                for (std::size_t k = 0; k < mainCanvas->m_peakFixedStates.size(); ++k) {
                    mainCanvas->m_peakFixedStates[k].fixWidth = checked;
                    mainCanvas->m_peakFixedStates[k].widthVal = curW;
                }
                for (std::size_t k = 0; k < mainCanvas->m_peakUIControls.size(); ++k) {
                    auto &c = mainCanvas->m_peakUIControls[k];
                    if (c.chkFixWidth) {
                        c.chkFixWidth->blockSignals(true);
                        c.chkFixWidth->setChecked(checked);
                        c.chkFixWidth->blockSignals(false);
                    }
                    if (c.spinWidth) {
                        c.spinWidth->setEnabled(checked);
                        c.spinWidth->blockSignals(true);
                        c.spinWidth->setValue(curW);
                        c.spinWidth->blockSignals(false);
                    }
                }
            } else {
                // Width is UNCOUPLED: only changes it for that peak
                if (idx < static_cast<int>(mainCanvas->m_peakFixedStates.size())) {
                    mainCanvas->m_peakFixedStates[idx].fixWidth = checked;
                    if (idx < static_cast<int>(mainCanvas->m_peakUIControls.size()) && mainCanvas->m_peakUIControls[idx].spinWidth) {
                        mainCanvas->m_peakFixedStates[idx].widthVal = mainCanvas->m_peakUIControls[idx].spinWidth->value();
                        mainCanvas->m_peakUIControls[idx].spinWidth->setEnabled(checked);
                    }
                }
            }
            restartDebounceTimer();
        });

        QObject::connect(ctrl.spinWidth, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [mainCanvas, idx, restartDebounceTimer](double val) {
            if (idx >= static_cast<int>(mainCanvas->m_peakFixedStates.size()) || !mainCanvas->m_peakFixedStates[idx].fixWidth) {
                return;
            }
            if (!mainCanvas->m_uncoupleWidths) {
                // Width is COUPLED: changing fixed one changes ALL others
                for (std::size_t k = 0; k < mainCanvas->m_peakFixedStates.size(); ++k) {
                    mainCanvas->m_peakFixedStates[k].widthVal = val;
                }
                for (std::size_t k = 0; k < mainCanvas->m_peakUIControls.size(); ++k) {
                    if (k != static_cast<std::size_t>(idx) && mainCanvas->m_peakUIControls[k].spinWidth) {
                        mainCanvas->m_peakUIControls[k].spinWidth->blockSignals(true);
                        mainCanvas->m_peakUIControls[k].spinWidth->setValue(val);
                        mainCanvas->m_peakUIControls[k].spinWidth->blockSignals(false);
                    }
                }
            } else {
                // Width is UNCOUPLED: only changes it for that peak
                mainCanvas->m_peakFixedStates[idx].widthVal = val;
            }
            restartDebounceTimer();
        });

        mainCanvas->m_peakUIControls.push_back(ctrl);
    }

    // Populate or hide peak controls
    for (std::size_t i = 0; i < mainCanvas->m_peakUIControls.size(); ++i) {
        if (i < nPeaks) {
            mainCanvas->m_peakUIControls[i].groupBox->show();
            const FittedPeakData &pd = peaks[i];
            PeakUIControls &ctrl = mainCanvas->m_peakUIControls[i];

            QString areaStr;
            if (std::isnan(pd.netArea) || std::isinf(pd.netArea)) {
                areaStr = "Net Area: 0 ± 0";
            } else {
                long long roundedErr = (std::isnan(pd.netAreaErr) || std::isinf(pd.netAreaErr)) ? 0 : qRound(pd.netAreaErr);
                areaStr = QString("Net Area: %1 ± %2").arg(pd.netArea, 0, 'f', 0).arg(roundedErr);
            }
            ctrl.lblNetArea->setText(areaStr);

            const QString unitSuffix = pd.isCalibrated ? " keV" : " ch";
            ctrl.spinCentroid->setSuffix(unitSuffix);
            ctrl.spinAmp->setSuffix(" cts");
            ctrl.spinWidth->setSuffix(unitSuffix);

            double centStep = std::max(0.01, std::abs(pd.centroid) * 0.01);
            ctrl.spinCentroid->setDecimals(2);
            ctrl.spinCentroid->setSingleStep(centStep);
            ctrl.spinCentroid->setToolTip(QString("Centroid%1. Step (1%): %2").arg(unitSuffix).arg(centStep, 0, 'g', 3));

            double ampStep = std::max(1.0, std::abs(pd.amplitude) * 0.01);
            ctrl.spinAmp->setDecimals(1);
            ctrl.spinAmp->setSingleStep(ampStep);
            ctrl.spinAmp->setToolTip(QString("Amplitude (cts). Step (1%): %1").arg(ampStep, 0, 'f', 1));

            double widthStep = std::max(0.01, std::abs(pd.width) * 0.01);
            int widthDecimals = (widthStep < 0.1) ? 3 : 2;
            ctrl.spinWidth->setDecimals(widthDecimals);
            ctrl.spinWidth->setSingleStep(widthStep);
            ctrl.spinWidth->setToolTip(QString("Width (FWHM)%1. Step (1%): %2").arg(unitSuffix).arg(widthStep, 0, 'g', 3));

            bool fixCent = (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixCentroid);
            bool fixAmp  = (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixAmp);
            bool fixW    = (i < mainCanvas->m_peakFixedStates.size() && mainCanvas->m_peakFixedStates[i].fixWidth);

            ctrl.chkFixCentroid->blockSignals(true);
            ctrl.chkFixCentroid->setChecked(fixCent);
            ctrl.chkFixCentroid->blockSignals(false);
            ctrl.spinCentroid->setEnabled(fixCent);

            ctrl.chkFixAmp->blockSignals(true);
            ctrl.chkFixAmp->setChecked(fixAmp);
            ctrl.chkFixAmp->blockSignals(false);
            ctrl.spinAmp->setEnabled(fixAmp);

            ctrl.chkFixWidth->blockSignals(true);
            ctrl.chkFixWidth->setChecked(fixW);
            ctrl.chkFixWidth->blockSignals(false);
            ctrl.spinWidth->setEnabled(fixW);

            ctrl.spinCentroid->blockSignals(true);
            ctrl.spinCentroid->setValue(fixCent ? mainCanvas->m_peakFixedStates[i].centroidVal : pd.centroid);
            if (!fixCent && i < mainCanvas->m_peakFixedStates.size()) {
                mainCanvas->m_peakFixedStates[i].centroidVal = pd.centroid;
            }
            ctrl.spinCentroid->blockSignals(false);

            ctrl.spinAmp->blockSignals(true);
            ctrl.spinAmp->setValue(fixAmp ? mainCanvas->m_peakFixedStates[i].ampVal : pd.amplitude);
            if (!fixAmp && i < mainCanvas->m_peakFixedStates.size()) {
                mainCanvas->m_peakFixedStates[i].ampVal = pd.amplitude;
            }
            ctrl.spinAmp->blockSignals(false);

            ctrl.spinWidth->blockSignals(true);
            ctrl.spinWidth->setValue(fixW ? mainCanvas->m_peakFixedStates[i].widthVal : pd.width);
            if (!fixW && i < mainCanvas->m_peakFixedStates.size()) {
                mainCanvas->m_peakFixedStates[i].widthVal = pd.width;
            }
            ctrl.spinWidth->blockSignals(false);
        } else {
            mainCanvas->m_peakUIControls[i].groupBox->hide();
        }
    }

    applyThemeToFitDialog(mainCanvas->fitParamsDialog);
    mainCanvas->fitParamsDialog->setWindowTitle(title);

    if (mainCanvas->comboBkgMethod) {
        mainCanvas->comboBkgMethod->blockSignals(true);
        const int methodIdx = mainCanvas->comboBkgMethod->findData(static_cast<int>(mainCanvas->getBackgroundFitMethod()));
        if (methodIdx >= 0) mainCanvas->comboBkgMethod->setCurrentIndex(methodIdx);
        mainCanvas->comboBkgMethod->blockSignals(false);
    }

    // Auto-resize the dialog to content
    if (mainCanvas->fitParamsBrowser) {
        mainCanvas->fitParamsBrowser->setHtml(htmlContent);

        const int dialogWidth = 380;
        mainCanvas->fitParamsDialog->setFixedWidth(dialogWidth);

        // Compute document height to hug content without extra whitespace
        mainCanvas->fitParamsBrowser->document()->setTextWidth(dialogWidth - 32);
        mainCanvas->fitParamsBrowser->document()->adjustSize();
        int docHeight = std::ceil(mainCanvas->fitParamsBrowser->document()->size().height());
        mainCanvas->fitParamsBrowser->setFixedHeight(docHeight + 10);
        mainCanvas->fitParamsBrowser->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        mainCanvas->fitParamsBrowser->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        // Fit all data without any scroll bar
        mainCanvas->fitParamsDialog->resize(dialogWidth, 0);
        mainCanvas->fitParamsDialog->adjustSize();
    }

    // Always dock in the top-right corner of the canvas
    if (mainCanvas->canvas) {
        QPoint canvasTopRight = mainCanvas->canvas->mapToGlobal(QPoint(mainCanvas->canvas->width(), 0));
        int posX = canvasTopRight.x() - mainCanvas->fitParamsDialog->width() - 15;
        int posY = canvasTopRight.y() + 15;
        mainCanvas->fitParamsDialog->move(posX, posY);
    }

    mainCanvas->fitParamsDialog->show();

    // Ensure keyboard focus stays on the ROOT canvas unless the user is actively typing in a control
    QWidget *focused = QApplication::focusWidget();
    bool userEditing = (focused && mainCanvas->fitParamsDialog &&
                        (focused == mainCanvas->fitParamsDialog || mainCanvas->fitParamsDialog->isAncestorOf(focused)));
    if (!userEditing && mainCanvas->canvas) {
        mainCanvas->canvas->setFocus();
    }
}

//==============================================================================
// findPeaksWithTSpectrum
//==============================================================================
// Runs ROOT's TSpectrum deconvolution-based peak finding on the histogram.
// Operates on the current visible X-axis range, sorts peaks by channel in
// ascending order, and applies energy calibration if available.
//==============================================================================
std::vector<DetectedPeak> findPeaksWithTSpectrum(
    TH1F *hist,
    double sigma,
    double threshold,
    bool useVisibleRange
) {
    std::vector<DetectedPeak> result;
    if (!hist) return result;

    TAxis *xAxis = hist->GetXaxis();
    if (!xAxis) return result;

    const Int_t originalFirst = xAxis->GetFirst();
    const Int_t originalLast = xAxis->GetLast();
    const bool needsRangeReset = (!useVisibleRange && (originalFirst != 1 || originalLast != hist->GetNbinsX()));
    if (needsRangeReset) {
        xAxis->SetRange(1, hist->GetNbinsX());
    }

    // Clamp parameters to reasonable physics defaults
    if (sigma <= 0.0) sigma = 2.5;
    if (sigma < 1.0) sigma = 1.0;   // TSpectrum::Search returns no peaks for sigma < 1
    if (threshold <= 0.0) threshold = 0.05;
    if (threshold >= 1.0) threshold = 0.99;

    TSpectrum spectrum(200);
    // "goff" suppresses default ROOT TPolyMarker drawing
    Int_t nFound = spectrum.Search(hist, sigma, "goff", threshold);

    Double_t *xPeaks = spectrum.GetPositionX();
    Double_t *yPeaks = spectrum.GetPositionY();

    TracknHistogram *trackHist = dynamic_cast<TracknHistogram*>(hist);
    bool isCalib = (trackHist && trackHist->IsCalibrated());

    // Pair positions and heights to sort by ascending channel.
    // Note: TSpectrum::GetPositionY() returns the smoothed/deconvolved height, which can sit
    // well below the raw peak apex on narrow or high-background peaks. Use the true local raw
    // histogram maximum around each detected centroid so tick marks and labels sit on top.
    const Int_t nBins = hist->GetNbinsX();
    std::vector<std::pair<double, double>> peakPairs;
    peakPairs.reserve(nFound);
    for (Int_t i = 0; i < nFound; ++i) {
        double ch = xPeaks[i];
        const Int_t cBin = std::clamp(hist->FindBin(ch), 1, nBins);
        double h = (yPeaks != nullptr) ? yPeaks[i] : 0.0;
        for (Int_t b = std::max(1, cBin - 1); b <= std::min(nBins, cBin + 1); ++b) {
            h = std::max(h, static_cast<double>(hist->GetBinContent(b)));
        }
        peakPairs.emplace_back(ch, h);
    }

    std::sort(peakPairs.begin(), peakPairs.end(),
              [](const std::pair<double, double> &a, const std::pair<double, double> &b) {
                  return a.first < b.first;
              });

    result.reserve(peakPairs.size());
    for (size_t i = 0; i < peakPairs.size(); ++i) {
        DetectedPeak dp;
        dp.index = static_cast<int>(i + 1);
        dp.channel = peakPairs[i].first;
        dp.height = peakPairs[i].second;
        dp.isCalibrated = isCalib;
        if (isCalib) {
            dp.energy = trackHist->ChannelToEnergy(dp.channel);
        } else {
            dp.energy = dp.channel;
        }
        result.push_back(dp);
    }

    if (needsRangeReset) {
        xAxis->SetRange(originalFirst, originalLast);
    }

    return result;
}

//==============================================================================
// showPeakSearchParamsDialog
//==============================================================================
// Displays an unfocused floating peak search dialog docked in the top-right corner.
// Provides interactive controls for sigma and threshold with real-time updates,
// a tabular view of detected peaks, and auto-dismiss on external interaction.
//==============================================================================
void showPeakSearchParamsDialog(
    QMainCanvas *mainCanvas,
    double sigma,
    double threshold,
    const std::vector<DetectedPeak> &peaks,
    double xMin,
    double xMax
) {
    if (!mainCanvas) return;

    auto applyThemeToPeakSearchDialog = [](QDialog *dlg) {
        if (!dlg) return;
        const QFont dlgFont = Design::getDialogFont();
        dlg->setFont(dlgFont);
        const QColor bgCol = Design::getDialogBackgroundColor();
        const QColor txtCol = Design::getDialogTextColor();
        const QColor accentCol = Design::getDialogAccentColor();
        const bool isDark = (bgCol.lightness() < 128);
        const QString borderHex = isDark ? bgCol.lighter(150).name() : bgCol.darker(125).name();
        const QString inputBgHex = isDark ? bgCol.darker(115).name() : "#ffffff";

        QString style = Design::getDialogStyleSheet();
        style += QString(
            "QDialog { border: 1px solid %1; border-radius: 6px; }"
            "QTextBrowser { background-color: %2; color: %3; border: 1px solid %1; border-radius: 4px; "
            "               font-family: 'Consolas', 'DejaVu Sans Mono', 'Monaco', monospace; font-size: 11px; padding: 6px; }"
            "QGroupBox { color: %4; font-weight: bold; }"
        ).arg(borderHex, inputBgHex, txtCol.name(), accentCol.name());
        dlg->setStyleSheet(style);
    };

    if (!mainCanvas->peakSearchParamsDialog) {
        mainCanvas->peakSearchParamsDialog = new QDialog(mainCanvas, Qt::Tool | Qt::WindowStaysOnTopHint);
        mainCanvas->peakSearchParamsDialog->setAttribute(Qt::WA_ShowWithoutActivating, true);
        mainCanvas->peakSearchParamsDialog->setFocusPolicy(Qt::NoFocus);
        applyThemeToPeakSearchDialog(mainCanvas->peakSearchParamsDialog);
        mainCanvas->peakSearchParamsDialog->setWindowTitle("Peak Search");
        mainCanvas->peakSearchParamsDialog->setFixedWidth(380);

        QVBoxLayout *layout = new QVBoxLayout(mainCanvas->peakSearchParamsDialog);
        layout->setContentsMargins(8, 8, 8, 8);
        layout->setSpacing(6);

        // Parameters group box
        QGroupBox *grpParams = new QGroupBox("Search Parameters", mainCanvas->peakSearchParamsDialog);
        QGridLayout *paramGrid = new QGridLayout(grpParams);
        paramGrid->setContentsMargins(8, 10, 8, 8);
        paramGrid->setHorizontalSpacing(10);
        paramGrid->setVerticalSpacing(8);

        QLabel *lblSigma = new QLabel("Sigma (ch):", grpParams);
        lblSigma->setStyleSheet("font-weight: bold;");

        mainCanvas->spinPeakSigma = new QDoubleSpinBox(grpParams);
        mainCanvas->spinPeakSigma->setRange(1.0, 50.0); // ROOT TSpectrum::Search rejects sigma < 1
        mainCanvas->spinPeakSigma->setSingleStep(0.25); // 10% of default 2.50
        mainCanvas->spinPeakSigma->setDecimals(2);
        mainCanvas->spinPeakSigma->setValue(sigma);
        mainCanvas->spinPeakSigma->setFixedHeight(28);
        mainCanvas->spinPeakSigma->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
        mainCanvas->spinPeakSigma->setFocusPolicy(Qt::NoFocus);
        mainCanvas->spinPeakSigma->setToolTip("Expected peak standard deviation in channels (minimum 1.0 ch; 10% step = 0.25 ch)");

        QLabel *lblThresh = new QLabel("Threshold (%):", grpParams);
        lblThresh->setStyleSheet("font-weight: bold;");

        mainCanvas->spinPeakThreshold = new QDoubleSpinBox(grpParams);
        mainCanvas->spinPeakThreshold->setRange(0.1, 99.0);
        mainCanvas->spinPeakThreshold->setSingleStep(0.5);
        mainCanvas->spinPeakThreshold->setDecimals(1);
        mainCanvas->spinPeakThreshold->setSuffix("%");
        mainCanvas->spinPeakThreshold->setValue(threshold * 100.0);
        mainCanvas->spinPeakThreshold->setFixedHeight(28);
        mainCanvas->spinPeakThreshold->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
        mainCanvas->spinPeakThreshold->setFocusPolicy(Qt::NoFocus);
        mainCanvas->spinPeakThreshold->setToolTip("Minimum peak height as a percentage of the tallest peak in the visible window (default: 5.0%)");

        paramGrid->addWidget(lblSigma, 0, 0);
        paramGrid->addWidget(mainCanvas->spinPeakSigma, 0, 1);
        paramGrid->addWidget(lblThresh, 1, 0);
        paramGrid->addWidget(mainCanvas->spinPeakThreshold, 1, 1);
        layout->addWidget(grpParams);

        // Debounce timer for interactive parameter tuning
        mainCanvas->peakSearchDebounceTimer = new QTimer(mainCanvas->peakSearchParamsDialog);
        mainCanvas->peakSearchDebounceTimer->setSingleShot(true);
        QObject::connect(mainCanvas->peakSearchDebounceTimer, &QTimer::timeout, mainCanvas, [mainCanvas]() {
            if (mainCanvas->spinPeakSigma && mainCanvas->spinPeakThreshold) {
                mainCanvas->searchPeaksWithParams(
                    mainCanvas->spinPeakSigma->value(),
                    mainCanvas->spinPeakThreshold->value() / 100.0
                );
            }
        });

        auto triggerSearchDebounce = [mainCanvas]() {
            if (mainCanvas->peakSearchDebounceTimer) {
                mainCanvas->peakSearchDebounceTimer->start(350);
            }
        };

        QObject::connect(mainCanvas->spinPeakSigma, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [triggerSearchDebounce](double) {
            triggerSearchDebounce();
        });
        QObject::connect(mainCanvas->spinPeakThreshold, QOverload<double>::of(&QDoubleSpinBox::valueChanged), mainCanvas, [triggerSearchDebounce](double) {
            triggerSearchDebounce();
        });

        // Results text browser
        mainCanvas->peakSearchBrowser = new QTextBrowser(mainCanvas->peakSearchParamsDialog);
        mainCanvas->peakSearchBrowser->setReadOnly(true);
        mainCanvas->peakSearchBrowser->setFixedHeight(190);
        mainCanvas->peakSearchBrowser->setFocusPolicy(Qt::NoFocus);
        layout->addWidget(mainCanvas->peakSearchBrowser);

        // Action buttons
        QHBoxLayout *btnLayout = new QHBoxLayout();
        btnLayout->setSpacing(6);

        QPushButton *btnLoadFit = new QPushButton("Use for Fit", mainCanvas->peakSearchParamsDialog);
        btnLoadFit->setFocusPolicy(Qt::NoFocus);
        btnLoadFit->setToolTip("Load detected peak centroids into multi-peak Gaussian fit markers");
        QObject::connect(btnLoadFit, &QPushButton::clicked, mainCanvas, &QMainCanvas::transferPeaksToGaussMarkers);

        QPushButton *btnClear = new QPushButton("Clear (Z+P)", mainCanvas->peakSearchParamsDialog);
        btnClear->setFocusPolicy(Qt::NoFocus);
        btnClear->setToolTip("Clear all peak search markers (Shortcut: Z+P)");
        QObject::connect(btnClear, &QPushButton::clicked, mainCanvas, &QMainCanvas::deletePeakMarkers);

        QPushButton *btnClose = new QPushButton("Close", mainCanvas->peakSearchParamsDialog);
        btnClose->setFocusPolicy(Qt::NoFocus);
        QObject::connect(btnClose, &QPushButton::clicked, mainCanvas->peakSearchParamsDialog, &QDialog::close);

        btnLayout->addWidget(btnLoadFit);
        btnLayout->addWidget(btnClear);
        btnLayout->addStretch();
        btnLayout->addWidget(btnClose);
        layout->addLayout(btnLayout);
    }

    applyThemeToPeakSearchDialog(mainCanvas->peakSearchParamsDialog);

    // Update spinboxes without triggering recursive re-search
    if (mainCanvas->spinPeakSigma) {
        mainCanvas->spinPeakSigma->blockSignals(true);
        mainCanvas->spinPeakSigma->setValue(sigma);
        mainCanvas->spinPeakSigma->blockSignals(false);
    }
    if (mainCanvas->spinPeakThreshold) {
        mainCanvas->spinPeakThreshold->blockSignals(true);
        mainCanvas->spinPeakThreshold->setValue(threshold * 100.0);
        mainCanvas->spinPeakThreshold->blockSignals(false);
    }

    // Build rich HTML table of detected peaks using active Appearance theme colors
    if (mainCanvas->peakSearchBrowser) {
        const QColor bgCol = Design::getDialogBackgroundColor();
        const bool isDark = (bgCol.lightness() < 128);
        const QString textHex = Design::getDialogTextColor().name();
        const QString accentHex = Design::getDialogAccentColor().name();
        const QString okHex = isDark ? "#4ade80" : "#15803d";
        const QString mutedHex = isDark ? "#9ca3af" : "#6b7280";
        const QString rowEven = isDark ? bgCol.darker(115).name() : "#ffffff";
        const QString rowOdd  = isDark ? bgCol.lighter(110).name() : bgCol.darker(104).name();
        const QString hdrBg   = isDark ? bgCol.lighter(118).name() : bgCol.darker(108).name();

        QString html;
        html += QString("<div style='color:%1; font-family:monospace; font-size:11px; margin-bottom:6px;'>").arg(textHex);
        html += QString("Range: <b>[%1, %2]</b> | Found: <b style='color:%3;'>%4 peaks</b></div>")
                    .arg(xMin, 0, 'f', 1)
                    .arg(xMax, 0, 'f', 1)
                    .arg(okHex)
                    .arg(peaks.size());

        html += QString("<table width='100%' style='border-collapse:collapse; color:%1; font-family:monospace; font-size:11px;'>").arg(textHex);
        html += QString("<tr style='background-color:%1; color:%2;'>").arg(hdrBg, accentHex);
        html += "<th style='padding:2px 4px;' align='left'>#</th>";
        html += "<th style='padding:2px 4px;' align='right'>Channel</th>";
        html += "<th style='padding:2px 4px;' align='right'>Energy</th>";
        html += "<th style='padding:2px 4px;' align='right'>Counts</th>";
        html += "</tr>";

        for (size_t i = 0; i < peaks.size(); ++i) {
            const auto &p = peaks[i];
            const QString &bg = (i % 2 == 0) ? rowEven : rowOdd;
            html += QString("<tr style='background-color:%1;'>").arg(bg);
            html += QString("<td style='padding:2px 4px;' align='left'>%1</td>").arg(p.index);
            html += QString("<td style='padding:2px 4px;' align='right'>%1</td>").arg(p.channel, 0, 'f', 1);
            if (p.isCalibrated) {
                html += QString("<td style='padding:2px 4px; color:%1; font-weight:bold;' align='right'>%2</td>").arg(accentHex).arg(p.energy, 0, 'f', 1);
            } else {
                html += QString("<td style='padding:2px 4px; color:%1;' align='right'>-</td>").arg(mutedHex);
            }
            html += QString("<td style='padding:2px 4px;' align='right'>%1</td>").arg(static_cast<long long>(p.height));
            html += "</tr>";
        }
        html += "</table>";

        mainCanvas->peakSearchBrowser->setHtml(html);
    }

    // Always dock in top-right corner of canvas
    if (mainCanvas->canvas) {
        QPoint canvasTopRight = mainCanvas->canvas->mapToGlobal(QPoint(mainCanvas->canvas->width(), 0));
        int posX = canvasTopRight.x() - mainCanvas->peakSearchParamsDialog->width() - 25;
        int posY = canvasTopRight.y() + 45;
        mainCanvas->peakSearchParamsDialog->move(posX, posY);
    }

    mainCanvas->peakSearchParamsDialog->show();

    // Keep focus on the ROOT canvas
    QWidget *focused = QApplication::focusWidget();
    bool userEditing = (focused && mainCanvas->peakSearchParamsDialog &&
                        (focused == mainCanvas->peakSearchParamsDialog || mainCanvas->peakSearchParamsDialog->isAncestorOf(focused)));
    if (!userEditing && mainCanvas->canvas) {
        mainCanvas->canvas->setFocus();
    }
}
