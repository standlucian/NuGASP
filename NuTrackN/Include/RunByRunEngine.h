#ifndef RUNBYRUNENGINE_H
#define RUNBYRUNENGINE_H

#include <QObject>
#include <QString>
#include <vector>
#include <memory>
#include <atomic>
#include "SpectrumImportDialog.h"

// Status for an individual (Detector, Run) calibration
enum class RunCalibStatus {
    Success,
    NoPeakInWindow,
    LowStatistics,
    BadFWHM,
    BadChi2,
    ExcessiveDrift,
    FileError,
    RefAnchorFailed
};


// Configuration for a single anchor line
struct AnchorPeakDef {
    double physicalEnergy{0.0};    // Known physical energy in keV (e.g. 1460.8)
    double energyError{0.0};       // Known energy error in keV
    double initialChannel{0.0};    // Approximate reference channel (0 = auto-find around energy / gain)
    double searchWindowCh{5.0};    // +- delta channel window
    double minCounts{25.0};        // Minimum peak area or amplitude
    double expectedFwhmCh{5.0};    // Expected FWHM in channels
};

// Results of fitting a single anchor line in a given run
struct FittedAnchor {
    double energy{0.0};
    double energyErr{0.0};
    double centroidCh{0.0};
    double centroidErrCh{0.0};
    double fwhmCh{0.0};
    double amplitude{0.0};
    double background{0.0};
    double area{0.0};
    double chi2{0.0};
    double fitWinCh{0.0};          // Actual half-window (in channels) used in the fit
    bool   isValid{false};
};

// Interactive peak refit parameter fixing / locking flags
struct FitFixedParams {
    bool fixCentroid{false};
    double fixedCentroid{0.0};
    bool fixFwhm{false};
    double fixedFwhm{0.0};
    bool fixBaseline{false};
    double fixedBaseline{0.0};
    bool useExactFitWin{false};    // When true, use windowCh directly as the fitting half-window
};

// Result for a specific (Run, Detector)
struct RunCalibResult {
    int runNumber{0};
    QString runFileName;
    QString fullFilePath;
    int detectorId{0};
    RunCalibStatus status{RunCalibStatus::Success};
    QString failureReason;
    bool isFallbackFromPrevious{false};
    int fallbackSourceRun{0};
    double nominalGain{1.0};   // Expected nominal dispersion (keV/ch) for this run

    // Calibration coefficients: E = a0 + a1*ch (+ a2*ch^2)
    int numCoeffs{2};
    double a0{0.0};
    double a1{1.0};
    double a2{0.0};

    // Uncertainty and goodness-of-fit metrics (for .ucal)
    double sigmaA0{0.0};
    double sigmaA1{0.0};
    double sigmaA2{0.0};
    double covA0A1{0.0};
    double sRes{0.0};         // Residual standard error (in keV)
    double chi2NDF{0.0};

    // Raw Pass 1 values (when chunked)
    double rawA0{0.0};
    double rawA1{0.0};
    bool hasRawA1{false};
    int chunkId{-1};
    int chunkStartRun{-1};
    int chunkEndRun{-1};
    bool isChunkBoundary{false};
    bool isJumpBoundary{false};

    std::vector<FittedAnchor> fittedAnchors;
};

// Summary of an entire detector's trajectory through all runs
struct DetectorTrajectory {
    int detectorId{0};
    std::vector<RunCalibResult> runResults;
    std::vector<RunCalibResult> rawRunResults;
    std::vector<double> lastValidCentroids;
    int successCount{0};
    int failureCount{0};
    bool isChunked{false};
    int chunkSize{5};
};

// Configuration passed into the batch engine
struct RunByRunConfig {
    std::vector<QString> runFilePaths; // In sequence order (e.g. Run 1 to Run N)
    int detectorStart{0};              // e.g. 0
    int detectorEnd{24};               // e.g. 24
    int spectrumChannels{65536};       // e.g. 65536 (64k), 4096 (4k), etc.
    SpectrumFormat spectrumFormat{SpectrumFormat::LongInt32};
    std::vector<AnchorPeakDef> anchors;
    bool useQuadratic{false};          // true = quadratic (a0, a1, a2); false = linear (a0, a1)
    double maxAllowedDriftCh{25.0};    // Max allowed drift from last valid centroid before failure
    double maxAllowedChi2NDF{5.0};     // Max allowed reduced Chi2/ndf before flagging/rejection

    // Nominal dispersion (keV/channel) for this run sequence (user-input, e.g. 1.0 or 0.5)
    double nominalDispersion{1.0};
};

/**
 * @brief RunByRunEngine executes detector-by-detector trajectory tracking across all runs.
 */
class RunByRunEngine : public QObject {
    Q_OBJECT

public:
    explicit RunByRunEngine(QObject *parent = nullptr);
    ~RunByRunEngine() override;

    void setConfig(const RunByRunConfig &config);
    const RunByRunConfig& getConfig() const { return m_config; }

    void setChunkedMode(bool enabled, int chunkSize, double jumpCutoff, bool applySmoothing,
                        double chunkMaxChi2NDF = 25.0,
                        const std::vector<DetectorTrajectory> &pass1Traj = {});
    bool isChunkedMode() const { return m_isChunkedRun; }

public slots:
    // Start batch calibration (can be called asynchronously)
    void run();

public:
    // Request non-blocking cancellation
    void requestStop();
    bool isStopRequested() const { return m_stopRequested.load(); }

    // Worker threads of the pass in progress (0 before the first pass starts); safe from any thread
    int activeThreadCount() const { return m_activeThreads.load(); }

    // Retrieve results after completion
    const std::vector<DetectorTrajectory>& getTrajectories() const { return m_trajectories; }
    std::vector<RunCalibResult> getAllFailures() const;

    // Helper to fit a single anchor peak within a window
    static FittedAnchor fitAnchorPeak(const std::vector<double> &spectrum,
                                     double centerCh, double windowCh,
                                     double minCounts, double energy);

    // Helper to fit a single anchor peak with optional fixed/locked parameters
    static FittedAnchor fitAnchorPeakWithFixed(const std::vector<double> &spectrum,
                                               double centerCh, double windowCh,
                                               double minCounts, double energy,
                                               const FitFixedParams &fixed);

    // Extract smooth 1D Compton continuum background using iterative SNIP peak-clipping.
    // If maxUsedChannel >= 0, the continuum is only guaranteed exact for channels [0, maxUsedChannel]
    // (computed over that range plus the SNIP reach); beyond it the returned background equals the
    // spectrum itself (zero net counts). The returned vector always has the spectrum's length.
    static std::vector<double> computeSnipContinuum(const std::vector<double> &spectrum,
                                                    int iterations = 20,
                                                    int maxUsedChannel = -1);

    // Highest channel a batch fit can touch for the given tracked/base centroids (SNIP range limit)
    static int batchChannelLimit(const RunByRunConfig &config,
                                 const std::vector<double> &centroidsA,
                                 const std::vector<double> &centroidsB);

    // Evaluate SNIP continuum at continuous GASP coordinate channelX (where bin k has center k + 0.5)
    static double evalSnipAt(const std::vector<double> &snipBg, double channelX);

    // Whole-spectrum cross-correlation gain/shift pre-alignment (Xtrackn gainfit on continuum-subtracted peaks)
    static bool preAlignGainFit(const std::vector<double> &prevPeakSpectrum,
                                const std::vector<double> &currPeakSpectrum,
                                const std::vector<double> &prevCentroids,
                                double maxAllowedDriftCh,
                                std::vector<double> &outExpectedCentroids);

    // Simultaneous coupled multi-peak spectrum fit (Xtrackn boundfit + CERN ROOT Minimizer)
    static bool fitSpectrumBound(const std::vector<double> &spectrum,
                                 const std::vector<AnchorPeakDef> &anchors,
                                 const std::vector<double> &initialExpectedChannels,
                                 const std::vector<double> &baseCentroids,
                                 bool useQuadratic,
                                 double nominalDispersion,
                                 double maxAllowedDriftCh,
                                 double maxAllowedChi2NDF,
                                 RunCalibResult &outResult,
                                 const std::vector<double> *precomputedSnip = nullptr);

    // Helper to compute polynomial calibration coefficients and uncertainties
    static bool computeCalibration(const std::vector<FittedAnchor> &anchors,
                                   bool useQuadratic,
                                   RunCalibResult &outResult,
                                   double maxAllowedChi2NDF = 5.0,
                                   double nominalDispersion = 1.0);

signals:
    void detectorStarted(int detectorId, int totalDetectors);
    void runProcessed(int detectorId, int runIndex, int totalRuns, const RunCalibResult &result);
    void detectorFinished(int detectorId, int successCount, int failureCount);
    void progressUpdated(int overallPercent, const QString &statusText);
    void batchFinished(bool cancelled, int totalSuccess, int totalFailures);

private:
    // Read-only inputs shared by every detector of one pass
    struct PassContext {
        int nRuns{0};
        int nDets{0};
        int totalSteps{0};
        double dispersion{1.0};
        std::vector<double> baseCentroids;   // Per anchor: initialChannel or physicalEnergy / dispersion
        int snipIters{20};
        int chunkSize{5};                    // Pass 2 only
        double jumpCut{0.00035};             // Pass 2 only
        double chunkChi2Limit{25.0};         // Pass 2 only
    };

    // Batch-wide totals, updated by whichever detector finishes a run
    struct PassCounters {
        std::atomic<int> success{0};
        std::atomic<int> failure{0};
        std::atomic<int> steps{0};
    };

    // Per-stage wall-clock sums (seconds) for the NUTRACKN_RBR_TIMING report
    struct StageTotals {
        double read{0.0}, snip{0.0}, align{0.0}, fit{0.0};
        long nRead{0}, nFit{0};
    };

    void runSingleRunPass();
    void runChunkedPass();
    static void reportTiming(const char *pass, const StageTotals &t, double wallSec, int nThreads);

    // Runs fn for every detector on a pool of worker threads (detectors are independent; the runs of one
    // detector stay sequential inside fn). Fills m_trajectories in detector order with every detector that
    // was started (a cancel skips detectors not yet started). Returns the number of threads used.
    using DetectorFn = DetectorTrajectory (RunByRunEngine::*)(int, const PassContext &, PassCounters &, StageTotals &);
    int runDetectors(DetectorFn fn, const PassContext &ctx, PassCounters &cnt, StageTotals &total);
    int workerCount(int nDets) const;
    PassContext makePassContext() const;
    DetectorTrajectory processDetectorSingle(int detId, const PassContext &ctx,
                                             PassCounters &cnt, StageTotals &tm);
    DetectorTrajectory processDetectorChunked(int detId, const PassContext &ctx,
                                              PassCounters &cnt, StageTotals &tm);

    RunByRunConfig m_config;
    std::atomic<bool> m_stopRequested{false};
    std::vector<DetectorTrajectory> m_trajectories;

    bool m_isChunkedRun{false};
    int m_chunkSize{5};
    double m_jumpCutoff{0.00035};
    bool m_chunkApplySmoothing{true};
    double m_chunkMaxChi2NDF{25.0};
    std::vector<DetectorTrajectory> m_pass1Trajectories;
    bool m_minuit2Available{true};     // Set in run(); TMinuit fallback is not thread-safe
    std::atomic<int> m_activeThreads{0};
};

Q_DECLARE_METATYPE(RunCalibResult)

#endif // RUNBYRUNENGINE_H
