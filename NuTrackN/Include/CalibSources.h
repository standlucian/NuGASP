#ifndef CALIBSOURCES_H
#define CALIBSOURCES_H

#include <QString>
#include <vector>

//==============================================================================
// Shared catalog of standard calibration sources
//==============================================================================
// Single source of truth for the reference gamma lines used by Automatic Energy
// Calibration (AK) and AutoTrace / TrackFit (DT).
//
// Energies and uncertainties are from NNDC NuDat 3 (ENSDF), retrieved 2026-12-09.
//  - 226Ra uses the 226Ra line plus its in-equilibrium daughters 214Pb and 214Bi.
//  - 22Na 511 keV is annihilation radiation (electron rest energy), not an ENSDF
//    gamma line.
//  - 133Ba 79.6 keV is omitted: weak (~2.6%) and unresolved from the strong
//    81.0 keV line, so a peak search finds a single 81.0 keV peak that 79.6 keV
//    could otherwise claim.
//
// `primary` marks strong, well-isolated lines. DT enables only primary lines by
// default (the others are listed but unchecked); AK uses every line.
//==============================================================================

struct CalibLine {
    double energy;       // keV
    double uncertainty;  // keV
    bool   primary;      // enabled by default in DT
};

struct CalibSource {
    QString name;        // short isotope name, e.g. "152Eu"
    QString label;       // combo-box label with rounded key energies
    std::vector<CalibLine> lines;  // ascending energy
};

inline const std::vector<CalibSource>& calibSourceCatalog()
{
    static const std::vector<CalibSource> catalog = {
        { "60Co", "60Co  (1173.2, 1332.5 keV)", {
            { 1173.228, 0.003, true },
            { 1332.492, 0.004, true } } },

        { "152Eu", "152Eu (121.8, 244.7, 344.3, 778.9, 964.1, 1112.1, 1408.0 keV)", {
            {  121.7817, 0.0003, true  },
            {  244.6974, 0.0008, true  },
            {  344.2785, 0.0012, true  },
            {  411.1165, 0.0012, false },
            {  443.9606, 0.0016, false },
            {  778.9045, 0.0024, true  },
            {  867.380,  0.003,  false },
            {  964.057,  0.005,  true  },
            { 1085.837,  0.010,  false },
            { 1089.737,  0.005,  false },
            { 1112.076,  0.003,  true  },
            { 1299.142,  0.008,  false },
            { 1408.013,  0.003,  true  } } },

        { "133Ba", "133Ba (53.2, 81.0, 160.6, 223.2, 276.4, 302.9, 356.0, 383.8 keV)", {
            {  53.1622, 0.0006, false },
            {  80.9979, 0.0011, true  },
            { 160.6120, 0.0016, true  },
            { 223.2368, 0.0013, false },
            { 276.3989, 0.0012, true  },
            { 302.8508, 0.0005, true  },
            { 356.0129, 0.0007, true  },
            { 383.8485, 0.0012, true  } } },

        { "88Y", "88Y   (898.0, 1836.1, 2734.0 keV)", {
            {  898.042, 0.003, true  },
            { 1836.063, 0.012, true  },
            { 2734.0,   0.5,   false } } },

        { "22Na", "22Na  (511.0, 1274.5 keV)", {
            {  510.999, 0.001, true },
            { 1274.537, 0.007, true } } },

        { "56Co", "56Co  (846.8, 1238.3, ..., 3548.1 keV)", {
            {  846.770, 0.002, true  },
            {  977.372, 0.005, false },
            { 1037.843, 0.004, true  },
            { 1175.101, 0.004, false },
            { 1238.288, 0.003, true  },
            { 1360.212, 0.004, false },
            { 1771.357, 0.004, true  },
            { 2015.215, 0.005, false },
            { 2034.791, 0.005, true  },
            { 2598.500, 0.004, true  },
            { 3009.645, 0.004, false },
            { 3202.029, 0.008, false },
            { 3253.503, 0.004, true  },
            { 3273.079, 0.004, false },
            { 3451.232, 0.004, false },
            { 3548.05,  0.06,  false } } },

        { "57Co", "57Co  (14.4, 122.1, 136.5 keV)", {
            {  14.4129,  0.0006,  false },
            { 122.06065, 0.00012, true  },
            { 136.47356, 0.00029, true  } } },

        { "134Cs", "134Cs (475.4, 563.2, 569.3, 604.7, 795.9, 802.0, 1038.6, 1168.0, 1365.2 keV)", {
            {  475.365, 0.002, false },
            {  563.246, 0.005, true  },
            {  569.331, 0.003, true  },
            {  604.721, 0.002, true  },
            {  795.864, 0.004, true  },
            {  801.953, 0.004, true  },
            { 1038.610, 0.007, false },
            { 1167.968, 0.005, false },
            { 1365.185, 0.007, true  } } },

        { "137Cs", "137Cs (661.7 keV)", {
            { 661.657, 0.003, true } } },

        { "226Ra", "226Ra (186.2, 242.0, 295.2, 351.9, 609.3, ..., 2447.7 keV)", {
            {  186.211,  0.013,  true  },
            {  241.995,  0.004,  false },
            {  295.224,  0.002,  true  },
            {  351.9320, 0.0021, true  },
            {  609.321,  0.007,  true  },
            {  768.360,  0.007,  false },
            {  934.056,  0.008,  false },
            { 1120.294,  0.006,  true  },
            { 1238.122,  0.010,  false },
            { 1377.669,  0.012,  false },
            { 1509.211,  0.010,  false },
            { 1729.595,  0.015,  false },
            { 1764.491,  0.014,  true  },
            { 1847.433,  0.017,  false },
            { 2118.513,  0.025,  false },
            { 2204.10,   0.04,   false },
            { 2447.69,   0.03,   false } } },

        { "241Am", "241Am (26.3, 59.5 keV)", {
            { 26.3446, 0.0002, true },
            { 59.5409, 0.0001, true } } },
    };
    return catalog;
}

// Returns the catalog index of the source with the given short name, or -1.
inline int findCalibSource(const QString &name)
{
    const auto &cat = calibSourceCatalog();
    for (int i = 0; i < static_cast<int>(cat.size()); ++i) {
        if (cat[i].name == name) return i;
    }
    return -1;
}

//==============================================================================
// Session calibration state shared by AK, DT and AT
//==============================================================================
// Legacy Xtrackn kept one reference-energy list (INPUTRENE) shared by AK, DT and
// AT, and AT reused it without asking. Whichever of AK or DT ran last sets the
// list and its settings here; AT (automatic AK + DT, no dialogs) reads them.
//==============================================================================

struct CalibSessionLine {
    double energy;       // keV
    double uncertainty;  // keV (0 = unknown)
    bool   enabled;      // used by the DT refit (AK matching uses every line)
};

struct CalibSession {
    std::vector<CalibSessionLine> lines;
    QString sourceName;           // catalog short name, empty for a custom list

    // AK pattern-matching settings
    double minSlope{0.20};        // keV/ch
    double maxSlope{2.00};        // keV/ch
    double maxOffset{150.0};      // keV
    double peakSigma{2.5};        // ch
    double peakThreshold{0.05};   // fraction of the highest peak

    // DT refit settings
    int    searchWindow{25};      // +- ch
    double fitWidth{2.5};
    int    polyOrder{2};
    bool   coupledFit{true};

    bool hasLines() const { return lines.size() >= 2; }
};

inline CalibSession& calibSession()
{
    static CalibSession session;
    return session;
}

#endif // CALIBSOURCES_H
