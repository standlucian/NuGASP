# NuTrackN (NuGASP) Official User Manual

**Version 2.1.11** — *Nuclear Gamma-Ray & Particle Spectroscopy Analysis Environment*  
**Architecture**: Modern C++17 / Qt5 Core + CERN ROOT Scientific Graphics Engine  
**Quick Help Shortcut**: Press **`H`** or **`?`** (or **`F1`**) on the spectrum canvas at any time.

---

## Table of Contents
- [1. Introduction, Heritage & Design Philosophy](#1-introduction-heritage--design-philosophy)
    - [1.0 How to Use This Manual & Notation Conventions](#10-how-to-use-this-manual--notation-conventions)
    - [1.1 The Heritage of Xtrackn & GASPware](#11-the-heritage-of-xtrackn--gaspware)
    - [1.2 Historical Attributions & Acknowledgments](#12-historical-attributions--acknowledgments)
    - [1.3 AI Assistance & Development Disclosure](#13-ai-assistance--development-disclosure)
    - [1.4 Development Roadmap & Wishlist](#14-development-roadmap--wishlist)
    - [1.5 The NuGASP Ecosystem Scope](#15-the-nugasp-ecosystem-scope)
    - [1.6 Software Stack, Dependencies & Modernization Roadmap](#16-software-stack-dependencies--modernization-roadmap)
    - [1.7 Software License & Academic Citation](#17-software-license--academic-citation)
- [2. Installation, Deployment & Quick Start](#2-installation-deployment--quick-start)
    - [2.1 Obtaining Pre-Built Packages (GitHub Releases)](#21-obtaining-pre-built-packages-github-releases)
    - [2.2 Linux (1-Click AppImage)](#22-linux-1-click-appimage)
    - [2.3 macOS (Not Currently Supported)](#23-macos-not-currently-supported)
    - [2.4 Building from Source](#24-building-from-source)
    - [2.5 First Spectrum Walkthrough in 60 Seconds](#25-first-spectrum-walkthrough-in-60-seconds)
- [3. Data Input, Output (I/O) & File Management](#3-data-input-output-io--file-management)
    - [3.1 Remote Data Acquisition & SSH Session Manager (`Ctrl+Shift+R`)](#31-remote-data-acquisition--ssh-session-manager-ctrlshiftr)
    - [3.2 Supported Nuclear Spectroscopy Formats & File Types](#32-supported-nuclear-spectroscopy-formats--file-types)
    - [3.3 Modern File Dialog (NuFileDialog) & Live Previews](#33-modern-file-dialog-nufiledialog--live-previews)
    - [3.4 Loading Spectra & Multi-Buffer Overlays (Buffers 1–9)](#34-loading-spectra--multi-buffer-overlays-buffers-19)
    - [3.5 Opening 2D Coincidence Matrices (`.cmat`)](#35-opening-2d-coincidence-matrices-cmat)
    - [3.6 Exporting Processed Spectra (`OS` / `Write` Button)](#36-exporting-processed-spectra-os--write-button)
    - [3.7 Publication Graphics (`O=` / `Print` Button)](#37-publication-graphics-o--print-button)
    - [3.8 Calculation Logfiles (`DF` / `ZF` / `Rec` Button)](#38-calculation-logfiles-df--zf--rec-button)
- [4. Canvas Navigation, Scaling & Real-Time HUD](#4-canvas-navigation-scaling--real-time-hud)
    - [4.1 Display Scales & Vertical Adjustments](#41-display-scales--vertical-adjustments)
    - [4.2 Horizontal Panning & Zooming](#42-horizontal-panning--zooming)
    - [4.3 Mouse Navigation & Top Status Header Bar](#43-mouse-navigation--top-status-header-bar)
    - [4.4 Real-Time HUD Peak Inspector (`Ctrl` Hover)](#44-real-time-hud-peak-inspector-ctrl-hover)
    - [4.5 Multi-Pad Grid Layout & Cross-Pad Synchronization](#45-multi-pad-grid-layout--cross-pad-synchronization)
    - [4.6 Display Parameters Dialog (`DD`) & Scale Preservation (`DN` / `MN` / `ZN`)](#46-display-parameters-dialog-dd--scale-preservation-dn--mn--zn)
    - [4.7 Automated Peak Search & Labeling (`CP`, `MP`, `ZP`)](#47-automated-peak-search--labeling-cp-mp-zp)
- [5. Peak Integration & Region of Interest (ROI) Analysis](#5-peak-integration--region-of-interest-roi-analysis)
    - [5.1 Placing Interactive Analysis Markers (`Spacebar`, `B`, `I`, `R`, `G`, `W`)](#51-placing-interactive-analysis-markers-spacebar-b-i-r-g-w)
    - [5.2 Marker Management & Clearing](#52-marker-management--clearing)
    - [5.3 Interactive Peak Integration Workflows (`AJ`, `CJ`, `CI`, `CB` & `Int` Dialog)](#53-interactive-peak-integration-workflows-aj-cj-ci-cb--int-dialog)
    - [5.4 Mathematical Formulation, Statistical Moments & Error Propagation](#54-mathematical-formulation-statistical-moments--error-propagation)
    - [5.5 Output Report Logging](#55-output-report-logging)
- [6. Advanced Peak Fitting & Multiplet Deconvolution](#6-advanced-peak-fitting--multiplet-deconvolution)
    - [6.1 Quick Auto-Fitting at Cursor (`AG` / `Ctrl+Click`)](#61-quick-auto-fitting-at-cursor-ag--ctrlclick)
    - [6.2 Manual & Multi-Peak Fitting (`R`, `G`, `B` + `CV` / `CG`)](#62-manual--multi-peak-fitting-r-g-b--cv--cg)
    - [6.3 Physical Peak Models (Symmetric Gaussian & Multiplet Superposition)](#63-physical-peak-models-symmetric-gaussian--multiplet-superposition)
    - [6.4 Step Backgrounds: ERFC Compton Plateau & Median Sidebands](#64-step-backgrounds-erfc-compton-plateau--median-sidebands)
    - [6.5 Poisson Maximum Likelihood Estimation vs. Least-Squares](#65-poisson-maximum-likelihood-estimation-vs-least-squares)
    - [6.6 Goodness of Fit & Residuals Inspection](#66-goodness-of-fit--residuals-inspection)
- [7. Energy Calibration & Efficiency Correction](#7-energy-calibration--efficiency-correction)
    - [7.1 Calibration Physics Formulation](#71-calibration-physics-formulation)
    - [7.2 Loading from File & Manual Coefficient Entry (`DK`)](#72-loading-from-file--manual-coefficient-entry-dk)
    - [7.3 Fast 2-Point & Linear Calibration Routines (`K` & `Cal2P`)](#73-fast-2-point--linear-calibration-routines-k--cal2p)
    - [7.4 Full Polynomial Calibration Dialog (`DK`)](#74-full-polynomial-calibration-dialog-dk)
    - [7.5 Automated Standard Radioisotope Calibration (`AK`)](#75-automated-standard-radioisotope-calibration-ak)
    - [7.6 Refining a Calibration with AutoTrace / TrackFit (`DT`)](#76-refining-a-calibration-with-autotrace--trackfit-dt)
    - [7.7 Unattended Recalibration (`AT`) & Batch TrackFit (`CT`)](#77-unattended-recalibration-at--batch-trackfit-ct)
    - [7.8 Efficiency Correction of Peak Areas (`DE`)](#78-efficiency-correction-of-peak-areas-de)
- [8. In-Beam Run-by-Run Drift Alignment](#8-in-beam-run-by-run-drift-alignment)
    - [8.1 Gain Drift in Long Experiments, and What AR Does](#81-gain-drift-in-long-experiments-and-what-ar-does)
    - [8.2 Sequence Preparation & Anchor Peak Configuration](#82-sequence-preparation--anchor-peak-configuration)
    - [8.3 Running the Alignment](#83-running-the-alignment)
    - [8.4 Status Interpretation: OK, INTERVENE, and FAILED](#84-status-interpretation-ok-intervene-and-failed)
    - [8.5 The Interactive Intervention Dialog & Live Floating Canvas HUD](#85-the-interactive-intervention-dialog--live-floating-canvas-hud)
    - [8.6 High-Statistics Chunking & Hardware Jump-Aware Smoothing](#86-high-statistics-chunking--hardware-jump-aware-smoothing)
    - [8.7 Export Formats: Legacy GASP .cal vs. Extended Multi-Order .ucal](#87-export-formats-legacy-gasp-cal-vs-extended-multi-order-ucal)
- [9. 2D Coincidence Matrix Analysis](#9-2d-coincidence-matrix-analysis)
    - [9.1 Foundations of Gamma-Gamma Coincidence Matrices](#91-foundations-of-gamma-gamma-coincidence-matrices)
    - [9.2 Inspecting Matrices (Q & MatrixDialog)](#92-inspecting-matrices-q--matrixdialog)
    - [9.3 Coincidence Gating (CW) & Background Subtraction (DW)](#93-coincidence-gating-cw--background-subtraction-dw)
- [10. Scripting, Macros & Automation](#10-scripting-macros--automation)
    - [10.1 Graphical Interface Focus & Terminal Status Notice](#101-graphical-interface-focus--terminal-status-notice)
    - [10.2 Supported Automation Tokens & Command Strings](#102-supported-automation-tokens--command-strings)
    - [10.3 Numeric Macros (0 through 9) & Repetition Cycles](#103-numeric-macros-0-through-9--repetition-cycles)
    - [10.4 The Macro Manager Dialog (DM)](#104-the-macro-manager-dialog-dm)
    - [10.5 Saving, Loading & Distributing Macro Files (.mac)](#105-saving-loading--distributing-macro-files-mac)
- [11. Aesthetic Customization & Theme Management](#11-aesthetic-customization--theme-management)
    - [11.1 Built-in Themes (Modern Dark, Modern Light, Classic Xtrackn)](#111-built-in-themes)
    - [11.2 Customizing Palette Colors, Gridlines & Typography](#112-customizing-palette-colors-gridlines--typography)
    - [11.3 Theme Import and Export (.nugasp-theme)](#113-theme-import-and-export-nugasp-theme)
- [12. Diagnostic Logging, Output Console & Log Management](#12-diagnostic-logging-output-console--log-management)
    - [12.1 Three-Tier Logging Architecture (Console, Terminal & Disk)](#121-three-tier-logging-architecture-console-terminal--disk)
    - [12.2 Single-Line Console Coalescing (Detector & Run Stepping)](#122-single-line-console-coalescing-detector--run-stepping)
    - [12.3 Per-Session Local Disk Logs & Privacy Policy](#123-per-session-local-disk-logs--privacy-policy)
    - [12.4 The Log Settings & Cleanup Dialog (`LOG` Button)](#124-the-log-settings--cleanup-dialog-log-button)
    - [12.5 Diagnostic Log Format & Troubleshooting Workflow](#125-diagnostic-log-format--troubleshooting-workflow)
- [13. End-to-End Analysis Cookbook Workflows](#13-end-to-end-analysis-cookbook-workflows)
    - [13.1 Deconvoluting an Overlapping Multiplet (`R` → `G` → `CV`)](#131-deconvoluting-an-overlapping-multiplet-r--g--cv)
    - [13.2 Batch Integrating Across Detectors with a Macro (`*1` + `CJ`)](#132-batch-integrating-across-detectors-with-a-macro-1--cj)
    - [13.3 Correcting Gain Drift Across 100+ In-Beam Runs (`AR`)](#133-correcting-gain-drift-across-100-in-beam-runs-ar)
- [14. Troubleshooting & Frequently Asked Questions (FAQ)](#14-troubleshooting--frequently-asked-questions-faq)
    - [14.1 Zoom & Marker Placement Issues (`E`, `CI`, `CJ`)](#141-zoom--marker-placement-issues-e-ci-cj)
    - [14.2 Resolving `INTERVENE` and `FAILED` States in Run-by-Run Alignment](#142-resolving-intervene-and-failed-states-in-run-by-run-alignment)
    - [14.3 Low-Statistics Peak Fitting & Baseline Instabilities](#143-low-statistics-peak-fitting--baseline-instabilities)
- [15. Appendices & Technical Specifications](#15-appendices--technical-specifications)
    - [15.1 Master Keyboard Command & Shortcut Reference](#151-master-keyboard-command--shortcut-reference)
    - [15.2 File Format Specifications](#152-file-format-specifications)
    - [15.3 Coordinate System & Binning Conventions (0-Indexed Channels)](#153-coordinate-system--binning-conventions-0-indexed-channels)
    - [15.4 System Requirements & Supported Platforms](#154-system-requirements--supported-platforms)

---

## 1. Introduction, Heritage & Design Philosophy

**NuTrackN** (the flagship analysis environment of the **NuGASP** suite) is an interactive, high-performance nuclear spectroscopy application designed for experimental nuclear physicists, gamma-ray spectroscopists, and radiation detection laboratories.

### 1.0 How to Use This Manual & Notation Conventions
To read commands, shortcuts, and physics formulas consistently across this manual:

- **Sequential Two-Key Canvas Commands (e.g., `DF`, `OS`, `CG`)**: Commands written as two adjacent letters without `+` are **sequential keystrokes** pressed on the spectrum canvas—press the first key, release it, then press the second key (for example, **`DF`** means press **`D`** then **`F`**).
- **Simultaneous Modifier Shortcuts (e.g., `Ctrl+Shift+R`, `Ctrl+Click`)**: Keys joined with **`+`** are held together at the same time (e.g., hold `Ctrl` while clicking **`Rec`** or **`# +`**).
- **Canvas Hotkeys vs. Toolbar Buttons vs. Macro Tokens**:
    - **Canvas Hotkeys** act directly at the mouse cursor position on the active histogram pad (e.g., `B`, `I`, `G`, `R`, `W` place markers; `N` opens a spectrum).
    - **Toolbar Buttons** (such as **`Read`**, **`Write`**, **`Print`**, **`Rec`**, **`Open CM`**, **`Gate CM`**) trigger dialogs or global actions regardless of cursor coordinates.
    - **Macro Tokens** (e.g., `*1`–`*4`, `CJ`, `DF`) are text commands executed sequentially inside [Chapter 10](#10-scripting-macros--automation).
- **0-Indexed Channel Convention**: NuTrackN adopts the classic GASPware / Xtrackn 0-indexed channel convention (`0` to `N-1`). See [Section 15.3](#153-coordinate-system--binning-conventions-0-indexed-channels) for details on how channels map to CERN ROOT 1-based histogram bins.
- **Callout Boxes**: **`> [!NOTE]`** highlights important operational context or caveats, while **`> [!TIP]`** provides practical workflow shortcuts and best practices.

### 1.1 The Heritage of Xtrackn & GASPware
For decades, the classic Fortran/C software **Xtrackn** and the larger **GASPware suite** (developed across European and international heavy-ion and gamma-ray facilities like GASP, AGATA, and EUROBALL) served as the gold standard for high-throughput gamma-gamma matrix gating and spectrum analysis. Experimentalists developed deep muscle memory for its single-character and two-character command strings.

**NuTrackN preserves the core Xtrackn keyboard command set**, while re-engineering the underlying platform into modern C++17 with:
- **CERN ROOT Graphics Engine**: Fast, responsive rendering of high-statistics histograms and logarithmic axes.
- **Modern Qt5 User Interface**: High-DPI screen support, responsive dialogs, live parameter tables, and curated dark/light themes.
- **2D Matrix Coincidence Viewer**: Fast slicing and projection of large 2D γ-γ coincidence matrices (`.cmat`).
- **Autonomous Standalone Deployment**: 1-click execution without requiring users to configure compiler paths or install CERN ROOT manually.
- **Run-by-Run Drift Alignment**: Automated in-beam gain tracking across hundreds of acquisition runs.

> [!NOTE]
> **Operational Model & Terminal Notice:**  
> NuTrackN keyboard commands are executed directly on the interactive spectrum canvas (hotkeys). Due to the current focus on user-friendly dialog windows, interactive parameter tables, and graphical workflows, **program operation through the terminal (either the system terminal / stdin or the in-built bottom console) is not currently functional for command input.** The in-built bottom console serves exclusively as an output log for calculation reports, marker moment summaries, and fit parameters. Terminal-driven command execution and headless batch processing with no GUI will be the topic of a later upgrade.

### 1.2 Historical Attributions & Acknowledgments
The algorithms, design philosophies, and core workflows of NuTrackN stand upon decades of foundational work by the creators and maintainers of **GASPware** and **Xtrackn**, originally created for the GASP γ-ray spectrometer at the INFN Laboratori Nazionali di Legnaro (LNL) and Padova, Italy.

We gratefully acknowledge and credit:
- **Dino Bazzacco** (*INFN Sezione di Padova*): Main designer and author of the core GASP data analysis programs, including **TRACKN**, **CMAT**, and **GSORT**.
- **Călin A. Ur** (*INFN Padova / IFIN-HH Bucharest*): Co-author and core collaborator on the **GSORT** event-sorting engine.
- **Nicolae Mărginean** (*INFN LNL / IFIN-HH Bucharest*): Longtime maintainer and developer of GASPware, author of individual peak-width fitting routines in XTRACKN, asynchronous tape/data I/O, canvas enhancements, and cross-platform Unix/Linux/macOS ports.

Special thanks are also due to the authors of key open-source utilities and algorithms integrated into the original GASP ecosystem:
- **Fred Hucht** (*Universität Duisburg*): Creator of the **Ygl** library, which provided SGI GL graphics emulation under the X Window System.
- **Takuji Nishimura & Makoto Matsumoto**: Creators of the **Mersenne Twister** pseudorandom number generator used in event simulation and background generation.
- The authors at **M.S.I. Stockholm** and the **Niels Bohr Institute (NBI)** for the **laslib** PostScript plotting packages.

### 1.3 AI Assistance & Development Disclosure
NuTrackN was developed through human-directed, AI-assisted software engineering using modern AI coding agents (including Google's Antigravity platform). AI assistance was utilized for porting legacy Fortran and C routines into modern C++17/Qt5, designing UI dialogs and graphics canvas integrations, structuring automated packaging scripts, and drafting documentation.

All mathematical formulations, nuclear physics algorithms (e.g., SNIP continuum extraction, Poisson maximum likelihood estimation, covariance error propagation), and calibration procedures have been verified, scientifically reviewed, and validated against experimental gamma-ray data.

AI tools accelerated code synthesis and documentation, while full responsibility for correctness, scientific validity, and any errors or oversights rests solely with the human maintainers. Should you encounter unexpected behavior or software bugs, please open an issue on GitHub (attaching a diagnostic session log as described in [Section 12.5](#125-diagnostic-log-format--troubleshooting-workflow)). Our apologies in advance for any rough edges that may crop up!

### 1.4 Development Roadmap & Wishlist
NuTrackN is an actively maintained open-source environment. While the 2.0 release delivers a high-performance modern Qt5/ROOT GUI foundation, historical command compatibility, and automated run-by-run drift alignment, the following capabilities represent key priorities for upcoming development cycles:

#### 1. Rigorous End-to-End Uncertainty Propagation *(Near-Term)*
- **Coincidence Gating & Matrix Slicing**: Full bin-by-bin variance and covariance tracking through 2D background-subtracted gating ($S_{\text{net}} = S_{\text{gate}} - \frac{A_{\text{gate}}}{A_{\text{bg}}} S_{\text{bg}}$), ensuring downstream peak fits on gated projections correctly propagate Poisson counting statistics and background subtraction uncertainties.
- **Peak Fitting & Multiplet Deconvolution**: Extracting and propagating full Minuit parameter covariance matrices ($\text{cov}(A, \mu, \sigma)$) and asymmetric confidence intervals (MINOS) to avoid underestimating peak area errors under heavy baseline coupling.
- **Energy & Efficiency Calibrations**: Seamless propagation of polynomial parameter covariances ($\text{cov}(a_i, a_j)$), literature decay standard uncertainties, and source half-life corrections directly into calibrated energy readouts ($E \pm \sigma_E$) and detector efficiency curves.

#### 2. Nuclear Reaction & Lifetime Analysis Tools *(Long-Term)*
- **Rudimentary DSAM Fitting**: Doppler Shift Attenuation Method line-shape analysis for picosecond nuclear state lifetime determinations.
- **Rudimentary RDDS Fitting**: Recoil Distance Doppler Shift (plunger) lifetime measurements and shifted/unshifted intensity decay curve fitting.
- **Angular Distributions, Correlations & DCO Fitting**: Directional Correlations from Oriented states (DCO) and angular distribution / correlation fitting for multipole mixing ratio and spin/parity assignments.

#### 3. Advanced Calibrations & Peak Response Modeling *(Medium-Term)*
- **Advanced Multi-Source Calibration Creation (Energy, Width & Efficiency)**: Unified multi-source calibration workflow that accepts multiple calibration source spectra simultaneously (e.g., $^{152}\text{Eu}$, $^{60}\text{Co}$, $^{133}\text{Ba}$, $^{56}\text{Co}$, $^{137}\text{Cs}$) and jointly extracts, cross-normalizes, and fits energy, FWHM/width, and relative/absolute efficiency curves in one pass—eliminating the current one-source-at-a-time workflow or external concatenation of peak lists.
- **Multi-Region Calibration Alignment**: Interactive creation, boundary alignment, and production of piecewise multi-region energy calibrations across wide dynamic ranges.
- **Improved Efficiency Calibration Creation**: Flexible empirical efficiency curve modeling, absorption correction handling, and interactive residual inspection.
- **Advanced Non-Gaussian Peak Response Functions**: Expanding the fitting engine beyond symmetric Gaussians to incorporate realistic detector physics (low-energy exponential tailing, high-energy neutron damage tailing, skewed Gaussians, and Voigt profiles).

#### 4. Spectra Manipulation & GASPware Tools Integration *(Near-Term / Medium-Term)*
- **Native SADD Functionality**: Interactive and batch spectrum addition, gain-matched summing across detectors and experimental runs, and exporting combined spectra.
- **Full CMAT Functionality Integration**: Native embedding of legacy CMAT utilities for coincidence matrix creation, projection, 2D inspection, and matrix symmetrization.
- **Open 3D CMAT Matrices**: Direct support for opening, inspecting, slicing, and double-gating 3D $\gamma$-$\gamma$-$\gamma$ coincidence cubes (compressed 3D `.cmat` matrices) natively within NuTrackN.
- **Direct CERN ROOT Format Data Operations**: Reading, manipulating, and exporting native ROOT format data (`TH1`, `TH2`, and `TTree`) directly without intermediate ASCII conversion.
- **Structured Calculation Report Exports (CSV, JSON, ODS)**: Extending `DF` / `Rec` calculation logging beyond classic `.area` plain-text tables to structured machine- and spreadsheet-ready formats (`.csv`, `.json`, `.ods`) with full uncertainty columns (`Centroid Error`, `FWHM Error`, `Net Area Error`) and spectrum/run metadata.

#### 5. Publication-Ready Figure & Spectra Image Generation *(Medium-Term)*
- **Professional Spectra Image Creation for Publications Directly in NuTrackN**: Direct generation and export of publication-grade spectra figures formatted specifically for nuclear physics journals (Physical Review C, Physics Letters B, Nuclear Instruments and Methods in Physics Research, European Physical Journal A). Interactive design of multi-panel layouts, inset zoom cutouts, customized energy and channel dual-axes, customizable vector fonts, isotopic and decay callouts, multiplet fit decomposition curves, and publication-standard vector export (PDF, EPS, SVG) with configurable CMYK/RGB color profiles and high-resolution rasterization presets (up to 1200 DPI).
- **Interactive Level Scheme Builder with Peak Identification**: Comprehensive nuclear decay and level scheme construction workspace embedded directly inside NuTrackN. Enables experimentalists to interactively build, modify, and render level schemes ($J^\pi$, excitation energies, branching ratios, transition multipolarities, half-lives) with automated peak identification and bidirectional cross-referencing against coincidence-gated spectra. Allows generating publication-ready vector figures of complete or partial level schemes featuring transition arrow thicknesses scaled proportionally to measured $\gamma$-ray intensities.

#### 6. Interface Modernization & Batch Automation *(Medium-Term / Long-Term)*
- **Remaking the Main Interface**: Redesigning the main application canvas, controls, and docking system for multi-monitor setups and flexible spectroscopy workflows.
- **Terminal Operation & Headless Batch Processing**: Restoring full command execution via system terminal `stdin` and enabling headless batch processing flags to execute analysis pipelines with no GUI.
- **Python & Scientific Ecosystem Integration**: Lightweight bindings and serialization bridges to manipulate NuTrackN calibration trajectories and spectra within NumPy, SciPy, and Jupyter environments.

#### 7. In-App Auto-Updater *(Long-Term / Future Dream)*
- **Seamless Release Tracking**: Automated, non-intrusive checking against the GitHub Releases API upon application launch to notify researchers of new stable releases and hotfixes.
- **Zero-Friction In-Place Self-Updating**: One-click download, SHA-256 integrity verification, and binary delta replacement directly within the running application (both for Linux AppImages via AppImageUpdate and macOS DMG/bundle mounts), eliminating manual re-downloads and preserving custom configurations.

#### 8. Session Persistence, Comprehensive Logging & In-App Support *(Near-Term)*
- **Full Program Logging & Previous State Resumption**: Comprehensive, structured logging of all user actions, calculations, and system events paired with automatic workspace state snapshots—allowing NuTrackN to restore loaded spectra, matrices, grid layout, zoom regions, calibrations, and active settings upon reopening the program.
- **In-App Feedback & Bug Reporting with Log File Transfers**: Built-in bug report and feature feedback dialog directly inside NuTrackN, with optional one-click attachment and transfer of diagnostic session log files and system/build metadata to aid rapid troubleshooting.

#### Reporting Bugs & Getting Help
We warmly welcome ideas, feedback, and contributions from experimentalists and spectroscopy laboratories worldwide. If you have suggestions, feature requests, bug reports, or would simply like to send coffee our way, please open an issue on [GitHub](https://github.com/standlucian/NuGASP) or reach out directly by email at `lucian.stan@nipne.ro`. When reporting a bug, please attach the relevant per-session diagnostic log file (see [Section 12.5: Diagnostic Log Format & Troubleshooting Workflow](#125-diagnostic-log-format--troubleshooting-workflow)) along with your OS and NuTrackN version.

### 1.5 The NuGASP Ecosystem Scope
The **NuGASP** suite is conceived as the modern C++17 / Qt5 successor to the offline analysis ecosystem of **GASPware**. Its overarching goal is to modernize and consolidate the classic tools developed for the GASP spectrometer—including spectrum visualization (`xtrackn`), 2D matrix projection and slicing (`cmat`), spectrum arithmetic and gain-matched addition (`sadd`), efficiency parameterization (`effi`), initial polynomial calibrations (`precal`), and run-by-run drift minimization (`trackfit`)—into a unified, high-performance computing environment.

The sole deliberate exception to this scope is **`gsort`** (the raw event-sorting and list-mode reconstruction engine). Due to its specialized hardware-level data unpacking, real-time trigger handling, and online acquisition requirements, `gsort` remains an independent standalone program outside NuTrackN.

### 1.6 Software Stack, Dependencies & Modernization Roadmap

NuTrackN is engineered as a high-performance scientific desktop application combining the computational rigor of low-level C++ with modern graphical interfaces and nuclear physics data visualization.

#### 1. Current Dependency Stack

| Component | Technology / Library | Version / Target | Purpose & Scope |
| :--- | :--- | :--- | :--- |
| **Language Standard** | **ISO C++17** | `-std=c++17` | High-performance compiled core, filesystem access (`<filesystem>`), structured bindings, and lambda-based numerical optimization. Compatible with GCC 11–14, Clang 14+, and Apple Clang. |
| **GUI & Application Core** | **Qt5** | `5.15 LTS` | Main window architecture, high-DPI scaling, dialog managers, multi-threading (`QThread`), and cross-platform UI event loops. |
| **Scientific Graphics & Engine** | **CERN ROOT** | `6.24` – `6.32+` | High-throughput 1D histogramming (`TH1F`/`TH1D`), Minuit numerical minimization, peak deconvolution, and PostScript/PDF vector export (`TPostScript`/`TPDF`). *(2D `.cmat` matrices are handled natively via `MatrixReader` / `complib`.)* |
| **Remote Connectivity** | **libssh2** | `1.9+` | Native SSH-2 / SFTP client protocol implementation for remote DAQ browsing, SFTP transfer, and local session caching. |
| **Build Tooling** | **CMake** / **QMake** | `CMake 3.16+` | Dual build support enabling rapid Qt Creator IDE development (`nutrackn.pro`) and automated command-line builds (`CMakeLists.txt`). |

#### 2. Modernization & Version Upgrade Plans

To ensure long-term sustainability across evolving laboratory operating systems and high-performance computing clusters, the NuGASP development roadmap outlines the following upgrade milestones:

##### Migration to Qt 6 (Qt 6.5+ LTS)
- **Wayland & Native Desktop Support**: Transitioning the UI layer to Qt 6 provides seamless native support for modern Linux Wayland compositors (reducing rendering latency and eliminating fractional scaling blur) as well as updated macOS Apple Silicon windowing.
- **Rendering Hardware Interface (RHI)**: Leveraging Qt's modern RHI abstractions (Vulkan, Metal, Direct3D 12, OpenGL) to accelerate custom canvas overlays and interactive multi-detector grid layouts.
- **Legacy API Deprecation**: Completing the transition away from older Qt5 classes, standardizing entirely on `QRegularExpression`, `QStringView`, and type-safe compile-time signal-slot connections.

##### Language Standard Evolution ($\text{C++20} \rightarrow \text{C++23}$)
- **Zero-Copy Views with `std::span` and Ranges**: Replacing pointer-and-size buffer passes with `std::span` and standard range adaptors across spectrum parsing routines and 2D coincidence matrix slicing. This eliminates transient heap allocations during heavy gating operations.
- **Concepts & Type Constraints**: Enhancing template metaprogramming across multi-format spectrum loaders (`LongInt32`, `ShortInt16`, `Float32`, `Double64`) with clear, compiler-enforced C++20 concepts (`std::integral`, `std::floating_point`), delivering cleaner compilation diagnostics.
- **Type-Safe String Formatting (`std::format`)**: Phasing out legacy `printf`-style formatting and complex stream concatenation in favor of `std::format` for calibration reports, log entries, and export headers.

##### CERN ROOT Modernization & Graphics Pipeline
- **Continuous Compatibility with ROOT 6.32+ & ROOT 7**: Ensuring NuTrackN seamlessly compiles against the latest CERN ROOT releases and tracking upcoming ROOT 7 graphics and object management paradigms.
- **Next-Generation Coincidence Rendering**: Evaluating modern hardware-accelerated shaders and WebGUI graphics integration to allow remote researchers to inspect heavy gigabyte-scale coincidence matrices directly through web-native browser canvas views.
- **High-Throughput Batch Processing with `ROOT::RDataFrame`**: Leveraging multi-threaded columnar data processing (`RDataFrame`) for background-subtracted gating and event sorting pipelines.

##### Unified Build System & Automated CI/CD
- **CMake Single Source of Truth**: Consolidating on Modern CMake (3.25+) with `CMakePresets.json` as the single canonical build configuration, phasing out legacy `.pro` files while maintaining 1-click Qt Creator integration.
- **Automated Multi-Platform Packaging**: Expanding automated GitHub Actions workflows to continuously package standalone Linux AppImages, Flatpaks, native Debian/RPM packages, and native Apple Silicon macOS DMG bundles on every tagged release.

### 1.7 Software License & Academic Citation

#### Software License (GNU GPLv3)
NuTrackN is free open-source software licensed under the **GNU General Public License v3.0 (GPLv3)**.

Under this "copyleft" license, you are free to inspect, run, modify, and redistribute the software for academic, research, or commercial purposes. However, to protect the scientific community and ensure that improvements remain permanently open, any distributed software that incorporates or derives from NuTrackN must also be licensed under the GNU GPLv3 with its full source code made publicly available.

#### Academic Citation
If you use NuTrackN for spectral analysis, coincidence matrix slicing, or gain alignment in scientific publications, master's theses, or doctoral dissertations, please cite the software as:

> **Text Citation:**  
> L. Stan, *NuTrackN: Modern Nuclear Gamma-Ray and Particle Spectroscopy Analysis Environment*, Version 2.1.11, Horia Hulubei National Institute for R&D in Physics and Nuclear Engineering (IFIN-HH / NIPNE), GitHub repository: https://github.com/standlucian/NuGASP (2026).

```bibtex
@misc{stan_nutrackn_2026,
  author       = {Stan, Lucian},
  title        = {{NuTrackN: Modern Nuclear Gamma-Ray and Particle Spectroscopy Analysis Environment}},
  year         = {2026},
  version      = {2.1.11},
  institution  = {Horia Hulubei National Institute for R&D in Physics and Nuclear Engineering (IFIN-HH)},
  publisher    = {GitHub},
  howpublished = {\url{https://github.com/standlucian/NuGASP}}
}
```

*(Note: A versioned Zenodo archival DOI for NuGASP releases is planned for upcoming releases.)*

For scientific attribution of the foundational algorithms and original spectrometer architecture, please also cite:
> D. Bazzacco, *The GASP Spectrometer at Legnaro*, International Conference on Nuclear Structure at High Angular Momentum, Ottawa, AECL-10613, pp. 376–387 (1992).

---

## 2. Installation, Deployment & Quick Start

NuTrackN is distributed both as pre-compiled, self-contained standalone binary packages (with all Qt5 and CERN ROOT runtime libraries bundled inside) and as open-source code ready to compile from source.

### 2.1 Obtaining Pre-Built Packages (GitHub Releases)
Official pre-compiled packages for Linux are hosted on the project's GitHub Releases page (there is currently no macOS package; see [Section 2.3](#23-macos-not-currently-supported)):

> 🌐 **Official Release Portal:**  
> **[https://github.com/standlucian/NuGASP/releases](https://github.com/standlucian/NuGASP/releases)**

To download the latest image for your platform:
1. Navigate to the **[Latest Release](https://github.com/standlucian/NuGASP/releases/latest)**.
2. Scroll down to the **Assets** accordion at the bottom of the release notes.
3. Select the package corresponding to your operating system:
   - **Linux (`x86_64` / AMD64 PC Architecture, glibc 2.28+)**: Download **`NuTrackN-x86_64.AppImage`**.

> [!NOTE]
> **Understanding the `x86_64` Asset:**  
> The `NuTrackN-x86_64.AppImage` package is the pre-compiled binary for **Linux** running on standard 64-bit PC and workstation hardware (Intel Core, AMD Ryzen, Xeon, EPYC). It runs on Ubuntu, Debian, Fedora, Arch, CentOS, Rocky Linux, openSUSE, and any distribution providing glibc 2.28 or newer.
> 
> Some older releases also list a `NuTrackN-macOS-arm64.dmg`. That package does not work: do not use it (see [Section 2.3](#23-macos-not-currently-supported)).

> [!TIP]
> **Zero External Dependencies Required!**  
> The Linux AppImage embeds all required CERN ROOT graphics engines, Qt runtime libraries, and mathematical solvers. You do not need to install ROOT, configure environment variables (`$ROOTSYS`), or set library paths on your machine to run the pre-built packages.

#### Development Snapshots (GitHub Actions Artifacts)
In addition to tagged releases, continuous integration snapshots compiled from the latest `main` branch commits can be downloaded directly from GitHub Actions:
1. Visit **[GitHub Actions Workflows](https://github.com/standlucian/NuGASP/actions)**.
2. Select the latest completed run of **Build & Package Linux**.
3. Scroll down to the **Artifacts** section at the bottom of the summary page to download the pre-built bundle (`NuTrackN-Linux-x86_64`).

### 2.2 Linux (1-Click AppImage)
NuTrackN is distributed as a completely self-contained, standalone Linux AppImage bundling all required Qt5 libraries, CERN ROOT engines, and numerical solvers. It requires zero root privileges and supports two flexible operational modes:

#### Operational Mode A: Portable Run Anywhere (Zero Installation)
Because the AppImage incorporates a FUSE-free self-extracting runtime, it can be executed immediately from any flash drive, scratch disk, or unprivileged research cluster directory:

```bash
# 1. Make the AppImage executable
chmod +x NuTrackN-x86_64.AppImage

# 2. Run directly with no installation
./NuTrackN-x86_64.AppImage
```

#### Operational Mode B: Full System & Desktop Integration (`--install`)
To integrate NuTrackN seamlessly into your laboratory workstation environment:

```bash
./NuTrackN-x86_64.AppImage --install
```

##### What `--install` Configures:
1. **Terminal Command in PATH**: Copies the launcher into `~/.local/bin/nutrackn` (and symlinks `~/bin/nutrackn`), configuring your shell profiles (`~/.bashrc`, `~/.zshrc`, `~/.profile`). You can immediately launch NuTrackN from any directory simply by typing:
   ```bash
   nutrackn
   ```
2. **Desktop Launcher & Application Menu**: Generates a native desktop shortcut (`~/Desktop/NuTrackN.desktop`) and an application menu entry under **Science** $\rightarrow$ **NuTrackN** with high-resolution 512×512 icons.
3. **Exclusive `.cmat` Coincidence Matrix File Association**: Registers the MIME type `application/x-cmat` with the system database (`~/.local/share/mime/packages/nutrackn-cmat.xml`). Double-clicking any `.cmat` matrix file in GNOME Files (Nautilus), KDE Dolphin, or Thunar automatically opens it in NuTrackN.

#### Clean Uninstallation (`--uninstall`)
To cleanly revert all system integration without leaving orphan files:
```bash
nutrackn --uninstall
# Or run from the AppImage directly:
./NuTrackN-x86_64.AppImage --uninstall
```
This removes the `nutrackn` binaries from `~/.local/bin`, deletes desktop shortcuts, removes the `.cmat` MIME association, and clears application caches.

> [!IMPORTANT]
> **Do Not Launch NuTrackN Over Remote SSH (`ssh -X` / `ssh -Y`):**  
> Never attempt to run the graphical interface remotely over an SSH connection with X11 forwarding. Forwarding complex Qt5 widgets and OpenGL hardware-rendered canvases across network sockets introduces severe latency, display artifacts, and GLX protocol errors.  
> 
> **Always run NuTrackN locally on your workstation or laptop.** NuTrackN includes a dedicated, high-performance native SSH-2 and SFTP client engine ([Section 3.1](#31-remote-data-acquisition--ssh-session-manager-ctrlshiftr)) designed specifically to connect to remote DAQ machines, browse remote directories, and stream live acquisition runs directly to your local canvas with zero display lag.

---

### 2.3 macOS (Not Currently Supported)
NuTrackN does not currently run on macOS, and no macOS package is offered.

NuTrackN draws spectra by handing its window to CERN ROOT's native graphics engine. On Linux this is the X11 engine; ROOT's macOS (Cocoa) engine cannot draw into a window owned by another toolkit, so the spectrum canvas fails and the program crashes at start-up. Making it work needs a different drawing path for macOS. That is planned but not scheduled.

> [!WARNING]
> Some older releases list a **`NuTrackN-macOS-arm64.dmg`**. It does not work (it is killed by macOS at launch or crashes on start-up). Do not use it.

**Using NuTrackN from a Mac in the meantime:**

- **Remote session (simplest)**: log in to a Linux machine that has NuTrackN, with X forwarding, and run it there. Install [XQuartz](https://www.xquartz.org) on the Mac first, then use `ssh -Y user@linux-host` and start `nutrackn`.
- **Virtual machine**: run a Linux virtual machine (e.g. UTM or Parallels) and use the Linux AppImage inside it ([Section 2.2](#22-linux-1-click-appimage)). The AppImage is built for `x86_64`, so on Apple Silicon Macs the virtual machine must run `x86_64` Linux (UTM emulation) or an ARM Linux with Rosetta for Linux enabled.

### 2.4 Building from Source
If deploying in a custom research laboratory environment, on high-performance computing clusters, or for contributing to development, NuTrackN can be compiled from source using standard C++17 compilers with either CMake or QMake.

#### 1. System Dependencies by Platform

##### Ubuntu / Debian
Install the build toolchain, Qt5 development packages, and `libssh2`:
```bash
sudo apt update
sudo apt install build-essential cmake qtbase5-dev libssh2-1-dev
```

> [!IMPORTANT]
> **CERN ROOT Installation on Ubuntu / Debian:**  
> Standard Ubuntu and Debian official APT repositories do not provide a complete, modern CERN ROOT distribution with all required scientific libraries. **You must install CERN ROOT on your own**, either by:
> 1. Downloading an official pre-compiled binary tarball from the [CERN ROOT Releases page](https://root.cern/install/all_releases/) for your Ubuntu version, unpacking it (e.g. to `/opt/root` or `~/root`), and sourcing its environment:
>    ```bash
>    source /opt/root/bin/thisroot.sh
>    ```
>    *(Add this line to your `~/.bashrc` to make it permanent).*
> 2. Or compiling CERN ROOT from source with C++17 support enabled.

##### Fedora / RHEL / Rocky Linux
Fedora and EPEL repositories provide official packaged CERN ROOT libraries:
```bash
sudo dnf install gcc-c++ cmake qt5-qtbase-devel libssh2-devel \
    root root-core root-hist root-graf root-gui root-mathcore root-spectrum
```

##### macOS (Apple Silicon via Homebrew)
NuTrackN compiles on macOS, but it does not run there yet: the spectrum canvas needs ROOT's X11 graphics engine (see [Section 2.3](#23-macos-not-currently-supported)).
```bash
brew install cmake qt@5 root libssh2
```

---

#### 2. Compilation Workflows

##### Build Method A: Modern CMake (Recommended for CLI & Clusters)
```bash
git clone https://github.com/standlucian/NuGASP.git
cd NuGASP/NuTrackN
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
./nutrackn
```

##### Build Method B: Command-Line QMake
```bash
cd NuGASP/NuTrackN
qmake nutrackn.pro CONFIG+=release
make -j$(nproc)
./nutrackn
```

##### Build Method C: Qt Creator IDE (GUI Development)
1. Open Qt Creator and select **Open File or Project** (`Ctrl+O` / `Cmd+O`).
2. Open `NuTrackN/nutrackn.pro`.
3. Select your Desktop Qt 5 kit.
4. Ensure the `ROOTSYS` environment variable is accessible in the build environment (or that ROOT's `bin` directory is in your `PATH`).
5. Click the green **Run** button (or press `Ctrl+R` / `Cmd+R`) to compile and launch.

---

### 2.5 First Spectrum Walkthrough in 60 Seconds
This 60-second walkthrough introduces the core keyboard workflow and real-time inspector HUD:

1. **Launch NuTrackN**: Run `nutrackn` from your terminal or launch it from your desktop applications menu.
2. **Open Your First Spectrum (`N` / Toolbar Button `Read`)**:
    - Press **`N`** on your keyboard (or click the toolbar button labelled **`Read`**).
    - An integrated file browser opens allowing you to choose your spectrum file.
    - Upon selecting the file, NuTrackN presents a dialog to configure the file specifications alongside an interactive preview of the spectrum shape (the options of this import dialog will be explained in detail in a later chapter).
    - Confirm the dialog, and the spectrum immediately renders on the primary canvas.
3. **Zoom into a Peak Region of Interest (`Spacebar` + `E` or `X`)**:
    - Move your cursor to the baseline left of a photopeak and press **`Spacebar`** (places boundary marker 1).
    - Move your cursor to the baseline right of the photopeak and press **`Spacebar`** (places boundary marker 2).
    - Press **`E`** (Expand) to zoom the canvas view directly between the two markers!
    - *(Quick Zoom Tip: You can also hover your cursor over any peak and press **`X`** to instantly zoom in centered at the cursor position).*
4. **Navigate & Adjust Scale (`<` / `>`, Arrows, `L`, Mouse Wheel)**:
    - **Horizontal Panning & Stepping**:
        - **Fine Panning (Left / Right Arrow keys)**: Press **`Left Arrow`** or **`Right Arrow`** to step smoothly through the spectrum in fine increments (~3% of the window width). (Alternatively, hold **`Shift`** and scroll the mouse wheel).
        - **Large Screen Shift (`<` and `>`)**: Press **`<`** (or `,`) to shift the visible window 75% to the left; press **`>`** (or `.`) to shift 75% to the right.
    - **Linear / Log Scale (`L`)**: Press **`L`** on your keyboard to toggle the vertical axis between linear and logarithmic count scaling.
    - **Vertical Zoom & Auto-Scale (Mouse Wheel or Up/Down Arrows)**:
        - Scroll the mouse wheel up to expand the vertical Y-axis range (zoom out), or down to compress it (zoom in).
        - Press **`Up Arrow`** (or type **`FY`**) to instantly auto-scale the vertical axis to the maximum peak height in the current view.
5. **Inspect Photopeaks with the Live Zoom HUD (`Ctrl`)**:
    - **Hold `Ctrl`** while hovering your mouse cursor over any photopeak.
    - The floating **Zoom HUD Peak Inspector** dynamically appears in the canvas corner (automatically flipping to the opposite corner if your cursor approaches it):
        - Displays a real-time $\pm 25$-channel magnified sub-canvas centered at the cursor with a red target reticle (`[ch]`).
        - Displays the target channel, calibrated energy (when calibrated), and bin counts (`Ch ... | ... cts`).
        - Overlays active Gaussian fit curves and background baselines (with a `Fit: μ=... σ=...` badge) when hovering over a fitted peak.
    - **Instant 1-Click Peak Fit**: While holding **`Ctrl`**, click the **Left Mouse Button** on a peak to instantly fit a Gaussian curve with baseline subtraction.
    - Release **`Ctrl`** to dismiss the HUD.
6. **Calculate Peak Area (`I` + `B` $\rightarrow$ `CJ`, or `I` $\rightarrow$ `CI`)**:
    - **Integral Markers (`I`)**: Position the cursor on the left and right baseline flanking the peak and press **`I`** (places yellow peak integration markers).
    - **Background Markers (`B`)**: Position the cursor on background regions further to the left and right of the peak and press **`B`** (places blue background baseline markers).
    - **Calculate Net Area (`CJ`)**: Press **`CJ`**. NuTrackN fits a linear Compton background across the **`B`** markers, subtracts it from the peak region, and computes the Gross Area, Net Area, centroid, and statistical Poisson uncertainty ($\pm \sigma_{\text{net}}$).
    - *(Tip: To compute a raw gross area without background subtraction, simply place two **`I`** markers and press **`CI`**).*
    - The complete numerical report is immediately printed to the bottom console log panel.
7. **Perform an Instant 2-Point Calibration (`K`)**:
    - Hover near a known low-energy peak and press **`R`**, then hover near a known high-energy peak and press **`R`** again (e.g., the $^{152}\text{Eu}$ lines at $121.78$ and $1408.01$ keV).
    - Press **`K`**. NuTrackN snaps each `R` marker to the true local peak apex within $\pm 15$ channels and prompts you for the two literature energies in keV.
    - The X-axis instantly switches from raw channel numbers to calibrated **Energy (keV)** across all axes, markers, and HUD readouts!
8. **Reset the View (`FF` & `ZA`)**:
    - Press **`FF`** (Full Display) to restore the full unzoomed spectrum across both axes.
    - Press **`ZA`** to clear all active markers from the canvas.

> [!TIP]
> **Built-in Keyboard Cheat-Sheet (`H`, `?`, or `F1`):**  
> Whenever you need an instant reminder of any hotkey, macro token, or command string, press **`H`**, **`?`**, or **`F1`** directly on the spectrum canvas to bring up the comprehensive, searchable in-app keyboard cheat-sheet!

---

## 3. Data Input, Output (I/O) & File Management

### 3.1 Remote Data Acquisition & SSH Session Manager (`Ctrl+Shift+R`)
During in-beam nuclear experiments and accelerator campaigns, raw spectrum files and calibration runs are typically acquired and stored on dedicated Data Acquisition (DAQ) computers or central storage clusters in the experimental hall. 

Traditional nuclear physics analysis software required users to either manually transfer hundreds of spectrum files via external FTP/SCP tools, mount unstable network shares, or run the entire GUI over an SSH X11 forwarding tunnel (`ssh -X`). As highlighted in Chapter 2, X11 tunneling across network boundaries introduces severe rendering latency, dropped keypresses, and canvas desynchronization.

NuTrackN eliminates these friction points by running 100% natively on your local workstation while embedding a high-performance **asynchronous SSH/SFTP client subsystem** directly into the interface:

![NuTrackN Remote SSH / SFTP Session Manager](images/ssh_connection_dialog.png)

#### Step-by-Step Remote Connection Walkthrough:
1. **Open the Remote Connection Manager**:
    - Click the toolbar button labelled **`SSH Connect`** (located on the bottom action button grid of the primary canvas).
    - Alternatively, press **`Ctrl+Shift+R`** from any active canvas.
    - You can also click the **`🌐 Remote Server`** toggle button directly within the spectrum file open dialog (`NuFileDialog`).
2. **Configure a Connection Profile**:
    - **Saved Profiles & Bookmarks**: Click **`+ New`** and enter an identifiable name in **Profile Name** (e.g., `Tandem DAQ Node 1` or `Storage Server Hall A`).
    - **Host / IP Address & Port**: Enter the remote machine's IP address (e.g. `192.168.1.100`) or fully qualified domain name (`daq.physics.lab`), with the target SSH port (default: `22`).
    - **Username**: Enter the remote user account name (e.g. `data`, `expuser`, or `gasp`).
    - **Authentication Mode**:
        - **SSH Private Key (Recommended)**: Select this radio button. NuTrackN automatically displays the **Private Key File** field. Click **`Browse...`** and select your local private key (default: `~/.ssh/id_ed25519` or `~/.ssh/id_rsa`). Both **passphrase-protected private keys** (NuTrackN prompts interactively to unlock the key if encrypted) and **`ssh-agent` identities** (authenticating automatically if your key is already loaded in your local agent) are fully supported.
        - **Password**: Select this option if key-based authentication is disabled on the remote server. NuTrackN dynamically switches the input field to a masked **Password** input.
    - **Remote Working Dir**: Enter the default remote folder housing your experiment's runs and spectra (e.g. `/home/data/runs` or `/data/exp2026/run_calib`). If left empty, it automatically defaults to the remote root directory (`/`).
3. **Verify Connection (`⚡ Test / Verify Connection`)**:
    - Click **`⚡ Test / Verify Connection`**. NuTrackN performs an immediate pre-flight handshake in the background:
        - Tests socket reachability and TCP round-trip latency.
        - Validates host key fingerprint and cryptographic cipher exchange.
        - Authenticates credentials and verifies read/execute permissions on the specified remote directory.
    - If successful, a green verification banner confirms reachability and directory contents.
4. **Establish Connection & Save**:
    - Click **`Save`** to store the profile in your secure local configuration for instant 1-click access during upcoming beam shifts.
    - Click **`Connect`**.
5. **Live Status Badge, Tooltip & Connection Resilience**:
    - Upon successful authentication, the canvas button immediately transforms into a highlighted status indicator: **`SSH: Tandem DAQ Node 1`**.
    - Hovering over the button reveals a rich tooltip displaying the connected user, remote IP, port, active working directory, and connection state.
    - Clicking this button allows instant session inspection, changing remote directories, or disconnecting cleanly.
    - **Automatic Timeout & Reconnection**: Active sessions enforce a fast 5-second non-blocking TCP connection timeout (so offline DAQ hosts fail immediately without freezing the GUI) and transparently auto-reconnect if an idle network link drops between beam shifts.

#### Quick Guide: Generating & Deploying an SSH Key for Remote DAQ Access
Using cryptographic SSH key pairs eliminates repetitive password prompts during shifts, protects laboratory infrastructure from password brute-forcing, and enables seamless automated background file caching in NuTrackN.

An SSH key pair consists of two matched components:
- **Private Key (`id_ed25519`)**: Stored securely on your personal laptop or analysis workstation in `~/.ssh/`. It is never transmitted across the network and must never be shared.
- **Public Key (`id_ed25519.pub`)**: Placed on the remote DAQ machine in `~/.ssh/authorized_keys`. It acts as an open digital padlock that only your private key can open.

##### Step 1: Generate a Modern Ed25519 Key Pair on Your Workstation
Open a terminal on your local computer and run:
```bash
ssh-keygen -t ed25519 -C "daq_access"
```
- Press **Enter** to accept the default file location (`~/.ssh/id_ed25519`).
- Press **Enter** twice if you prefer a passwordless key, or enter a passphrase to encrypt your private key locally.

##### Step 2: Install Your Public Key onto the Remote DAQ Machine
To copy your public key to the remote data acquisition computer in a single command:
```bash
ssh-copy-id user@192.168.1.xxx
```
*(Replace `user` and `192.168.1.xxx` with your remote DAQ account username and IP address. You will be prompted for the remote account password one final time).*

> [!TIP]
> **Manual Key Installation (if `ssh-copy-id` is unavailable):**  
> If the remote server does not provide `ssh-copy-id`, append your public key manually with:
> ```bash
> cat ~/.ssh/id_ed25519.pub | ssh user@192.168.1.xxx "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"
> ```

##### Step 3: Verify Terminal Access & Connect in NuTrackN
Test passwordless terminal login:
```bash
ssh user@192.168.1.xxx
```
Once connected without entering a password, launch NuTrackN, open the **Remote Connection Manager** (`Ctrl+Shift+R`), choose **SSH Private Key (Recommended)** with `~/.ssh/id_ed25519`, and click **`⚡ Test / Verify Connection`**!

#### Transparent Remote Browsing, Bi-Directional Transfer & Smart Local Caching:
Once an SSH session is authenticated, NuTrackN's remote SFTP subsystem is globally integrated across the entire application—not just for reading raw 1D spectra:

- **1D Spectrum Reading (`N` or Toolbar `Read`)**: The spectrum browser automatically defaults to your remote acquisition directory. Remote files are streamed over SFTP and staged in your high-speed local session cache (`~/.cache/nutrackn/remote/...`), allowing subsequent calculations, fits, and display zooms to execute at native NVMe speed.
- **2D Coincidence Matrices (`Open CM` or `DQ`)**: Select and load 2D coincidence matrices (`.cmat`, `.mat`) directly from remote DAQ clusters or central experimental storage.
- **Writing, Exporting & Uploading Spectra / Graphics / Reports**: Saving or exporting processed spectra (`OS` / **`Write`**), publication graphics (`O=` / **`Print`**), calculation logfiles (`DF` / **`Rec`**), or peak fit parameters to a remote directory automatically stages the file locally and uploads it to the remote destination over SFTP.
- **Calibration & Efficiency File Management**: Load and save energy calibration files (`.cal`, `.mcal`, `.ucal`), efficiency spectra, and isotope energy reference libraries directly across the remote filesystem.
- **Run-by-Run Gain Drift Calibration Integration**: The Run-by-Run Calibration Manager downloads batch run sequences and multi-detector spectra asynchronously in background worker threads, featuring live multi-file progress tracking without ever freezing GUI interaction or canvas rendering.

---

### 3.2 Supported Nuclear Spectroscopy Formats & File Types
NuTrackN operates strictly and natively on the fundamental data structures of nuclear spectroscopy without relying on bloated proprietary container formats:

1. **2D Compressed Coincidence Matrices (`.cmat`)**:
    - High-density symmetrized $\gamma$-$\gamma$ coincidence matrices from the GASP / GASPware analysis suite.
    - Handled directly by NuTrackN's integrated C matrix compression library (`complib`).
    - Registered as NuTrackN's official OS desktop file association (`application/x-cmat`). Double-clicking a `.cmat` file in your desktop file manager opens it directly in NuTrackN.
2. **1D Binary Spectra (Raw Streams / Unheadered)**:
    - **32-bit Integer (`LongInt32` / `long`, GASPware `L`)**: Standard 4 bytes per channel, signed (`int32_t`), so background-subtracted spectra keep their negative channels. The native standard for NuTrackN/XTrackN (typically 4096, 8192, 10240, 16384, 32768, or 65536 channels).
    - **16-bit Integer, unsigned (GASPware `U`) or signed (GASPware `I`)**: Compact 2 bytes per channel (`uint16_t` / `int16_t`).
    - **32-bit Float (`Float32` / `float`)**: Single-precision IEEE 754 floating point (4 bytes per channel), common for efficiency-corrected or background-subtracted spectra.
    - **64-bit Float (`Double64` / `double`)**: Double-precision IEEE 754 floating point (8 bytes per channel), used for high-precision analytical calculations.
3. **1D ASCII Spectra (`.txt`, `.dat`, `.asc`, etc.)**:
    - Plain text whitespace-, tab-, or comma-separated numeric counts.
    - Supports both single-column counts ($Y$ only) and two-column channel/counts ($X, Y$).
    - Automatic line skipping for commentary or metadata headers starting with `#`, `!`, `;`, or `$`.
4. **Single vs. Chained (Multi-Spectrum) Files**:
    - Both binary and ASCII files can contain either a **single spectrum** or **multiple chained/concatenated spectra** (e.g. multi-detector arrays where detector spectra 0, 1, 2, ... are sequentially stored in one file).
    - **Automatic Heuristic Detection & User Verification**: Upon selecting a file, NuTrackN inspects the total byte size, printable ASCII ratio, and standard channel multiples (1k, 2k, 4k, 8k, 10k, 16k, 32k, 64k) to make an educated guess of the format, channel length, and number of chained spectra. Because raw stream files lack embedded format headers, **heuristic detection can occasionally guess incorrectly** (e.g. distinguishing 32-bit floats from 32-bit integers, or unusual detector segment counts). Users should **always double-check the suggested settings against the interactive spectrum preview curve** displayed in the import dialog before accepting.
    - **Incomplete spectra**: If a binary file ends partway through the selected spectrum (for example the last run of an interrupted acquisition), NuTrackN reads the channels that are present and sets the rest to 0. It says so in a warning on screen and in the log. Legacy Xtrackn refuses such a spectrum.
    - **Index Stepping & Navigation**: When a chained file is opened, you can select the active spectrum index directly in the import dialog, cycle through detectors using the **`1`** (next detector) and **`2`** (previous detector) numeric macro hotkeys, or use the **`# +`** / **`# -`** toolbar buttons.
    - **Multi-Spectrum Export (`SpectrumExportDialog`)**: When exporting, you can choose to overwrite the file, append a new spectrum to the end of an existing file, or replace a spectrum at a specific target index.

> [!NOTE]
> **Operating System File Association Policy:**  
> NuTrackN registers OS-level desktop file associations **exclusively for `.cmat` coincidence matrices**. It deliberately avoids registering associations for generic `.spe`, `.dat`, or `.bin` files so as not to interfere with other system software. All 1D spectra (binary short/long/float/double and ASCII, single or chained) can be loaded seamlessly at any time from within NuTrackN via the file open dialog (`N` key or toolbar button).

---

### 3.3 Modern File Dialog (NuFileDialog) & Live Previews
NuTrackN incorporates an embedded, high-performance spectroscopy file browser (`NuFileDialog`):

- **Location & Navigation Controls**:
    - **Location Bar**: Quick-toggle buttons between **`💻 Local Filesystem`** and the active remote server (**`🌐 Remote: user@host`**), plus **`SSH Parameters...`** to configure or connect an SSH session.
    - **Navigation Bar**: **`▲ Up`**, **`⌂ Home`**, **`↻ Refresh`**, **`+ Folder`** (create directory), and an editable **Path** bar.
    - **Filter & Search Bar**: File-type filter dropdown and live filename search box.
- **Spectrum Import Dialog (`SpectrumImportDialog`)**:
    - When opening a 1D spectrum, NuTrackN inspects the file and opens the interactive import configuration dialog:
        - **Auto-Detection Banner**: Instantly displays the detected format, channel size, and total chained spectra with a confidence report.
        - **Data Format Selection**: Choose or override format between 32-bit Integer (signed, GASPware `L`), 16-bit Integer (unsigned `U` or signed `I`), ASCII text, 32-bit Float, or 64-bit Double.
        - **Channel Length Selection**: Select standard nuclear spectroscopy presets (`1k`, `2k`, `4k`, `8k`, `10k`, `16k`, `32k`, `64k`) or **`Custom...`** to enter any channel count.
        - **Spectrum Index**: For multi-spectrum files, jump directly to any detector/run index using the **`Spectrum Index`** spinbox selector.
        - **Live Data Preview**: Displays a real-time graphical preview of the parsed spectrum curves before clicking **`Load Spectrum`**.

![NuTrackN Open Spectrum Dialog (SpectrumImportDialog)](images/open_spectra_dialog.png)

> [!TIP]
> **Verify Auto-Detected Parameters:**  
> Because raw binary and ASCII spectrum files do not contain format headers, the **`Auto-Detected`** data format, channel length, and spectrum count are **educated guesses** based on file-size and byte-pattern heuristics. Always double-check these parameters using the **Live Data Preview** and your knowledge of your data before clicking **`Load Spectrum`** (hovering over the **`Auto-Detected`** banner or format/length fields in the dialog shows this reminder as a tooltip).

---

### 3.4 Loading Spectra & Multi-Buffer Overlays (Buffers 1–9)
NuTrackN supports loading individual spectra, stepping sequentially through chained detector or run files, and overlaying multiple spectra on the active pad for visual comparison:

- **Overlay Stack (`HijC`)**: Opening a spectrum with **`N`** / **`Read`** loads a fresh baseline spectrum on the active pad (clearing previous overlays). Stepping **forward** through detectors or runs automatically overlays each newly loaded spectrum on the same pad in a distinct theme palette color (up to 9+ buffered overlays). Stepping **backward** pops the most recent overlay from the stack, and pressing **`=`** clears overlays back to the active spectrum.
- **Detector / Spectrum Stepping in Linked Spectra**:
    - Press **`1`** (executes Macro #1 `*1`) or click toolbar **`# +`**: Advance to the next spectrum/detector in the sequence.
    - Press **`2`** (executes Macro #2 `*2`) or click toolbar **`# -`**: Step backward to the previous spectrum/detector in the sequence.
    - *(Note: Pressing **`N`** on the canvas opens the Spectrum File Open Dialog. Within macro command strings, the tokens `*1` or `N+` advance the spectrum index, and `*2` or `N-` decrement it).*
- **Run Stepping**:
    - Press **`3`** (executes Macro #3 `*3`) or **Right-Click** toolbar **`# +`**: Advance to the next experimental acquisition run file.
    - Press **`4`** (executes Macro #4 `*4`) or **Right-Click** toolbar **`# -`**: Step back to the previous experimental acquisition run file.
- **The Multi-Action `#-` and `#+` Toolbar Buttons**:
    - **`# +` (Next Spectrum / Run)**:
        - **Left-Click**: Next detector spectrum in linked file (`*1`).
        - **Right-Click**: Next run file in active sequence (`*3`).
        - **Ctrl + Left-Click**: Execute Macro #1.
        - **Ctrl + Right-Click**: Execute Macro #3.
    - **`#-` (Previous Spectrum / Run)**:
        - **Left-Click**: Previous detector spectrum in linked file (`*2`).
        - **Right-Click**: Previous run file in active sequence (`*4`).
        - **Ctrl + Left-Click**: Execute Macro #2.
        - **Ctrl + Right-Click**: Execute Macro #4.
    - *(Note: Out of the box, Macros `#1`–`#4` are preset to `*1`–`*4`, so the **`Ctrl + Click`** shortcuts are only useful if you have redefined Macros `#1`–`#4` with custom command strings via **`DM`** or **`D1`**–**`D4`**.)*

---

### 3.5 Opening 2D Coincidence Matrices (`.cmat`)
NuTrackN natively opens GASPware compressed 2D $\gamma$-$\gamma$ coincidence matrices (`.cmat`) from either your local filesystem or a connected remote SSH/SFTP server:

- **How to Open a Matrix**:
    - **Toolbar (`Open CM`) & Shortcut (`DQ`)**: Click **`Open CM`** in the lower-left button grid (or press **`D`** then **`Q`**) to launch `NuFileDialog` filtered for GASPware compressed coincidence matrices (`.cmat`).
    - **Desktop File Association & Command Line**: On Linux (after `--install`), double-clicking any `.cmat` file in your file manager—or passing it as a CLI argument (`nutrackn matrix.cmat`)—launches NuTrackN and opens the matrix directly.
    - **Remote SSH/SFTP Access**: When an SSH session is active, `Open CM` lets you browse remote DAQ directories and caches the selected `.cmat` file locally before opening; the status bar displays `[Remote CM] <filename>`.
- **Inspection & Total Projection (`MatrixDialog` & `Q`)**:
    - Upon opening, NuTrackN parses the compressed matrix header, tile descriptor table, symmetry mode (symmetric vs. asymmetric), axis resolutions, compression ratio, total counts, and 1D projections, then enables **`Gate CM`** and opens **`MatrixDialog`**.
    - Load the **Total Projection** (X or Y axis) onto the active canvas pad directly from **`MatrixDialog`**, or press **`Q`** on the canvas at any time to display the total projection of the active matrix. Any existing energy calibration on the active pad is preserved when inspecting or loading the matrix projection.
- **Coincidence Background Subtraction Options**:
    - Before loading the projection, the **Coincidence Background Subtraction** panel lets you enable or disable subtraction, choose a mode (**Normal / Local**, **Auto / SNIP**, or **Common / Projection**), and adjust the **Correction Factor** (with a live `[Auto BG]` baseline preview in **Auto / SNIP** mode). See [Section 9.3](#93-coincidence-gating-cw--background-subtraction-dw) for details.
- *(Note: Detector stepping (`*1`/`*2`) and run stepping (`*3`/`*4`) are disabled while viewing a 2D matrix. For detailed coincidence gating (`W`, `CW`, `Gate CM`) and background subtraction modes (`DW`), see [Chapter 9: 2D Coincidence Matrix Analysis](#9-2d-coincidence-matrix-analysis).)*

![NuTrackN Open Compressed Matrix Dialog](images/open_matrix_dialog.png)

---

### 3.6 Exporting Processed Spectra (`OS` / `Write` Button)
Press **`OS`** (`O` then `S`) or click the **`Write`** toolbar button to open `SpectrumExportDialog` and export the active spectrum on the selected pad. *(Note: Pressing **`W`** directly on the canvas places a coincidence Gate Marker).*

- **Destination Switching (`Remote` vs. `Local`)**: The top **Destination** bar clearly shows whether you are exporting to **`💻 Local Filesystem`** or **`🌐 Remote: user@host`** and lets you switch modes or open **`SSH Parameters...`** at any time. NuTrackN auto-generates a default filename (`<name>_out`, or `spectrum_out`), and **`Browse...`** opens `NuFileDialog` in the active Local/Remote mode with **`All Files (*.*)`** so you are not restricted to `.spe` or `.dat` extensions.
- **Formats & Channel Length**: Choose between **Long (`32-bit Integer`, GASPware `L`)**, **Float (`32-bit Float`, GASPware `R`)**, **Double (`64-bit Float`, GASPware `D`)**, **ASCII Fortran (`10I9`, GASPware `A`)**, **Short (`16-bit unsigned Integer`, GASPware `U`)** or **Short (`16-bit signed Integer`, GASPware `I`)**, with standard channel presets (`1k`–`64k`) or any custom channel count (`1`–`1,048,576`). A compact status line reports the estimated file size, truncation/zero-padding, negative-count clamping warnings (when exporting negative counts to the unsigned 16-bit format; Long and signed Short keep them, rounded to the nearest count), and binary alignment warnings.
- **Multi-Spectrum Write Modes**:
    - **New / Overwrite File**: Writes a single-spectrum file (prompting for confirmation if the local or remote file already exists).
    - **Append to File as New Spectrum**: Appends the spectrum to the end of an existing chained multi-spectrum binary or ASCII file.
    - **Write at Spectrum Index (`#`)**: Replaces or inserts the spectrum at a specific 0-based detector/run slot (`#0`, `#1`, ...) within a multi-spectrum binary or ASCII (`10I9`) file, automatically zero-padding intermediate slots if needed.
- **Remote SFTP Synchronization**: When exporting to a remote destination in **Append** or **Write at Spectrum Index (`#`)** mode, NuTrackN automatically synchronizes the existing remote multi-spectrum file into the local cache first, modifies the target spectrum slot, and uploads the updated file back to the server.

![NuTrackN Export / Write Spectrum Dialog (SpectrumExportDialog)](images/write_spectra_dialog.png)

---

### 3.7 Publication Graphics (`O=` / `Print` Button)
Press **`O`** then **`=`** or click the **`Print`** toolbar button to export the current canvas view as **PDF (`.pdf`)**, **PostScript (`.ps`)**, or **PNG (`.png`)** locally or to a remote SSH directory:

- **Default Filename & Formats**: NuTrackN pre-populates `<name>_plot.pdf` (or `spectrum_plot.pdf`) in the active directory; switching the format dropdown (`PDF Files (*.pdf)`, `Postscript (*.ps)`, `PNG Image (*.png)`) updates the filename suffix automatically, and if no known extension (`.pdf`, `.ps`, `.eps`, `.png`, `.svg`) is typed, the selected format's extension is appended.
- **Matches Current Window Graphics**: Exported files preserve NuTrackN's currently configured color settings (canvas background, axis/frame contrast, spectrum colors, and fit/marker overlays) along with screen-matched line widths (`0.75 pt` per `1 px`).
- *(Note: Additional publication-formatting controls—such as dedicated light/print figure themes, custom page sizing, and layout options—are planned for future releases; see [Section 1.4, Item 5](#5-publication-ready-figure--spectra-image-generation-medium-term).)*

---

### 3.8 Calculation Logfiles (`DF` / `ZF` / `Rec` Button)
NuTrackN can record peak integration and Gaussian fit outputs directly to a structured calculation report file (distinct from the diagnostic session logs configured via **`LOG`** in [Chapter 12](#12-diagnostic-logging-output-console--log-management)):

- **Start Recording (`DF` / `DL` or Toolbar `Rec`)**:
    - Click **`Rec`** (or press **`DF`** / **`DL`**, also usable in macros) to open `NuFileDialog` and choose a destination file (`.area` or `.txt`, local or remote). NuTrackN pre-populates `<name>_calc.area` (or `calculations.area`) in the active directory and opens in Local or Remote mode to match the active spectrum.
    - While recording is active, the button highlights red as **`● Rec`**.
    - **Ctrl+Click `Rec`**: Switch directly to a new calculation logfile (automatically flushing, closing, and uploading the previous one).
- **Append vs. Overwrite & Remote SFTP Sync**:
    - If the chosen local or remote file already exists, NuTrackN prompts you to **`Append`**, **`Overwrite`**, or **`Cancel`**.
    - When **`Append`** is chosen for an existing remote file, NuTrackN downloads the remote file into the local cache first so new results append cleanly rather than overwriting earlier entries.
- **Table Format & Smart Headers**:
    - Every peak integration (**`CI`**, **`CJ`**, **`AJ`**, **`Int`**) or Gaussian fit (**`CG`**, **`CV`**, **`AG`**) appends a row with six Xtrackn-compatible columns: **`Centroid`**, **`FWHM`**, **`Gross`**, **`Net`**, **`Bkg`**, and **`Error`** (Net Area uncertainty). With an efficiency correction in force (**`DE`**, [Section 7.8](#78-efficiency-correction-of-peak-areas-de)) on a calibrated spectrum, two more columns follow: **`Net/Eff`** and **`Error/Eff`**.
    - Section headers (`Integration Results [<spectrum> | ch/keV]:` or `Gauss Fit Results [<spectrum> | ch/keV]:`) are automatically inserted whenever you switch between integration and fitting, load/step to a different spectrum, or toggle energy calibration.
    - When tweaking markers in `IntegralDialog`, NuTrackN logs the initial calculation and—if you adjust any marker spinboxes—logs the final calculation once when the dialog closes, avoiding intermediate spinbox spam.
- **Stop & Close (`ZF` / `ZL` or Click `● Rec`)**: Click **`● Rec`** (or press **`ZF`** / **`ZL`**) to flush, close, and—when using a remote destination—upload the calculation logfile over SFTP.

---

## 4. Canvas Navigation, Scaling & Real-Time HUD

### 4.1 Display Scales & Vertical Adjustments
- **`L` (or Toolbar `L`)**: Toggle between **Linear** and **Logarithmic** Y-axis display (automatically clamping log minimum to `0.5` counts and computing peak headroom across both the primary histogram and any overlaid spectra).
- **`Mouse Wheel` / `↓` (`Down Arrow`)**: Scroll the mouse wheel up (or press **`↓`**) to expand the vertical Y-axis range; scroll down to compress it. Press **`↑`** (`Up Arrow`, or Toolbar **`FY`**) to autoscale Y to the visible peak maximum (`FY`).
- **`FO`**: Set the vertical axis maximum (Y-Max) directly to the count level under the cursor.
- **`FU`**: Set the vertical axis minimum (Y-Min) directly to the count level under the cursor.
- **`MZ`**: Draw a dashed reference baseline line at zero counts (linear scale only; lowers Y-Min slightly below zero if needed so the baseline is visible).

### 4.2 Horizontal Panning & Zooming
- **`E` (Expand)**: Zooms the horizontal axis using **`Spacebar`** zoom markers:
    - **Single Marker (First Zoom or After `=` / `ZA`)**: If only **one** `Spacebar` marker is in memory, **`E`** zooms between the **left-hand edge of the visible screen** and that marker.
    - **Two or More Markers**: Zooms between the **two most recently placed** `Spacebar` markers. Because `Spacebar` markers remain in memory across sequential zooms until cleared by **`=`** or **`ZA`**, placing a single new `Spacebar` marker after an initial zoom and pressing **`E`** pairs your new marker with the previous one.
- **`X`**: Centers the current horizontal zoom window around the cursor (or zooms to the `Default Zoom Width` configured in **`DD`** when the spectrum is unzoomed).
- **`P`**: Prompts for a target energy (if calibrated) or channel and centers the horizontal zoom window on that location.
- **`←` / `→` (`Left` / `Right Arrow`), `Shift + Mouse Wheel`, & Toolbar `<` / `>`**: Fine-pan the visible spectrum window horizontally by ~3% of its current width without changing the zoom width.
- **`<` / `>` (or `,` / `.`)**: Large horizontal pan—shift the visible spectrum window 75% to the left or right.
- **`FF` (or `FS`, Toolbar `FF`)**: Full display reset (both horizontal and vertical axes auto-scale to full dataset, equivalent to `FX` + `FY`).
- **`FX` / `FY` (or Toolbar `FX` / `FY`)**: Reset only the horizontal (energy/channel) or vertical (counts, with configurable 10% linear / 30% log headroom above the highest visible peak across all overlays) scale.
- **`=` (or Toolbar `=`)**: Clear drawn markers (including `Spacebar` zoom history), fit curves, peak labels, and comparison overlays on the active pad and refresh the display.

### 4.3 Mouse Navigation & Top Status Header Bar
The **Top Status Header Bar** above the canvas is organized into two rows:

- **Row 1 — Clickable Axis Limits (`X Min`, `X Max`, `Y Min`, `Y Max`)**: Displays the active pad's visible horizontal and vertical bounds. **Left-Click** any box to increase that limit by **20%**, **Right-Click** to decrease by **20%**, or hold **`Ctrl`** while clicking for fine **2.5%** steps.
- **Row 2 — Live Cursor Readout (`Channel`, `Energy`, `Counts`, `Y`)**: Displays real-time values for whichever pad the cursor is hovering over:
    - **`Channel`**: 0-indexed histogram channel under the cursor.
    - **`Energy`**: Calibrated energy in keV when an energy calibration is active, or the channel number when uncalibrated.
    - **`Counts`**: Discrete bin content $C(ch)$ of the hovered channel.
    - **`Y`**: Continuous vertical axis count coordinate at the cursor's vertical position (the exact value applied by **`FO`** and **`FU`**).
- **Other Mouse Interactions on the Canvas**:
    - **Mouse Wheel Scaling & Panning**: Scroll vertically to expand or compress the Y-axis count scale; hold **`Shift + Mouse Wheel`** (or scroll horizontally) to fine-pan horizontally (~3%).
    - **Pad Selection (`Left-Click`)**: Click inside any pad to make it the active pad (updating Row 1's axis limits and the azure pad border).
    - **1-Click Peak Fit (`Ctrl + Left-Click`)**: Hold **`Ctrl`** and left-click on a photopeak to run an automated single-peak Gaussian fit at that position.
    - **Context Menu (`Right-Click`)**: Right-click on the canvas to open the **Spectrum Actions** menu (**Add Line**, **Add Column**, **Delete Line**, **Delete Column**, **Refresh Display**).

### 4.4 Real-Time HUD Peak Inspector (`Ctrl` Hover)
Hold **`Ctrl`** while hovering over the spectrum canvas to display the floating **Zoom HUD** (`QZoomHUD`) in the top-right corner (automatically flipping to the top-left corner if your cursor enters the top-right region):

- **Magnified Sub-Canvas**: Renders a live $\pm 25$-channel view around the cursor channel with a vertical dashed target reticle and 0-indexed window bounds.
- **Cursor Readout**: Displays **`Ch <ch> (<energy> keV) | <counts> cts`** (or **`Ch <ch> | <counts> cts`** when uncalibrated).
- **Fit & Baseline Overlay**: When an active Gaussian fit overlaps the window (including **`Ctrl + Left-Click`** 1-click AutoFit or **`CG`/`CV`** fits), overlays the fitted curve and background baseline alongside a **`Fit: μ=... σ=...`** badge.

### 4.5 Multi-Pad Grid Layout & Cross-Pad Synchronization
NuTrackN supports flexible multi-pad canvas grids (up to **`10 × 10`** sub-pads) alongside cross-pad axis synchronization across all visible windows:

#### Multi-Pad Grid Layout:
- **`Ctrl + →`**: Add a new display column to the canvas grid.
- **`Ctrl + ←`**: Remove the currently selected display column (shifting remaining columns left).
- **`Ctrl + ↑`**: Add a new display row.
- **`Ctrl + ↓`**: Remove the currently selected display row (shifting remaining rows up).
- **Mouse-Only Context Menu (`Right-Click`)**: Right-clicking anywhere on the canvas opens the **Spectrum Actions** menu (**Add Line**, **Add Column**, **Delete Line**, **Delete Column**, and **Refresh Display**) for mouse-only grid management.
- **Pad Initialization & State Preservation**: Newly added rows or columns initialize with a clean copy of the active pad's histogram (preserving its energy calibration and theme spectrum color), while all existing pads keep their current X/Y zoom ranges, overlays, fit annotations, and linear/logarithmic scale modes.
- **Pad Selection**: Click inside any sub-window to set it as the active pad (highlighted with an azure accent border). All keyboard hotkeys, marker placements, and zooms apply to the active pad.

#### Cross-Pad & Overlay Synchronization:
- **`SX` (or Toolbar `SX`)**: Propagate the active pad's horizontal display range (channels or calibrated energy) across all visible sub-pads and their overlaid spectra.
- **`SY` (or Toolbar `SY`)**: Propagate the active pad's vertical count scale (maximum, minimum—including negative minima—and linear/logarithmic mode) across all visible sub-pads and their overlaid spectra.

### 4.6 Display Parameters Dialog (`DD`) & Scale Preservation (`DN` / `MN` / `ZN`)
- **Display Parameters Dialog (`DD` — `DisplayParamsDialog`)**: Press **`D`** then **`D`** on the canvas to configure display and grid preferences:
    - **Autoscale Vertical Headroom (`FY` / `↑` / `FF`)**: Adjust the percentage of empty headroom left above the highest visible peak in **Linear** scale (default: `10.0%`) and **Logarithmic** scale (default: `30.0%`).
    - **Canvas Grid & Zoom Navigation**: Toggle **Show X Grid** and **Show Y Grid**, customize **X / Y Grid Size (Divisions)** (`2–100`, default: `10`), **Grid Line Width** (`1–5 px`), and **Grid Style** (**Dashed**, **Dotted**, or **Solid**), and set the **Default Zoom Width** (`10–10240 ch`, default: `200 ch`) used by **`X`** and **`P`** when the spectrum is unzoomed.
    - **Y-Axis Scale Function**: Switch the active pad between **Normal (Linear)** and **Logarithmic** scaling.
    - **Current Visible Axis Limits**: Inspect or type exact numeric overrides for **`X Min`**, **`X Max`**, **`Y Min`**, and **`Y Max`** (`Apply` / `OK`).
- **Scale Behavior When Loading a New Spectrum (`DN` / `MN` / `ZN`)**:
    - **`DN`**: Open a selection prompt to choose between **Auto Scale** and **Preserve Scale** when opening a new spectrum (`N` / **`Read`**).
    - **`MN`**: Set load behavior directly to **Preserve Scale** (retains the active pad's current horizontal and vertical zoom limits when a new spectrum is loaded).
    - **`ZN`**: Set load behavior directly to **Auto Scale** (automatically unzooms and scales to the newly loaded spectrum).

### 4.7 Automated Peak Search & Labeling (`CP`, `MP`, `ZP`)
For rapid visual identification of all prominent photopeaks in the currently visible spectrum window, NuTrackN integrates CERN ROOT's deconvolution-based peak finder (`TSpectrum::Search`):

- **Run Peak Search (`CP`)**: Scans the currently displayed X-axis range using the active **`Sigma`** (expected peak dispersion in channels, default `2.50`, minimum `1.0`—a limit of ROOT's `TSpectrum`) and **`Threshold (%)`** (minimum peak height as a percentage of the tallest peak in the visible window, default `5.0%`) parameters. NuTrackN draws vertical tick marks directly atop each peak's local maximum along with energy (or channel, if uncalibrated) labels, records a summary in the session disk log, and opens the floating **Peak Search** dialog in the top-right corner of the canvas.
- **Live Tuning**: Adjusting **`Sigma (ch)`** or **`Threshold (%)`** inside the floating dialog automatically re-runs the peak search after a short debounce so you can suppress noise peaks or resolve tighter doublets interactively.
- **Redraw / Clear (`MP` / `ZP`)**: Press **`MP`** to redraw stored peak ticks and labels after a screen refresh (`=`), or **`ZP`** (or click **Clear (Z+P)**) to erase all peak search annotations on the active pad.
- **Transfer to Multi-Peak Fitting (`Use for Fit`)**: Clicking **Use for Fit** inside the **Peak Search** dialog copies all detected peak centroids directly into the Gaussian fit seed list (`G` markers), ready for [Section 6.2](#62-manual--multi-peak-fitting-r-g-b--cv--cg).

---

## 5. Peak Integration & Region of Interest (ROI) Analysis

### 5.1 Placing Interactive Analysis Markers (`Spacebar`, `B`, `I`, `R`, `G`, `W`)
All interactive markers are placed at the current mouse cursor channel on the active pad. Marker colors follow the active theme and can be customized via **`MC`** or **`Ctrl+T`**. Completed intervals for **`B`**, **`I`**, **`R`**, and **`W`** use distinct non-masking micro-stipple patterns (`dots`, `\`, `/`, `|`) so overlapping regions (such as background windows inside a fit range) remain simultaneously visible:

- **`Spacebar`**: Place generic **Zoom / Calibration marker**. Used in pairs (or as a single right-hand boundary from the current left screen edge) to zoom with **`E`** ([Section 4.2](#42-horizontal-panning--zooming)), and in pairs for 2-point energy calibration via the **`Cal2P`** toolbar button ([Section 7.3](#73-fast-2-point--linear-calibration-routines-k--cal2p)).
- **`B`**: Place **Background boundary marker**. Placed in consecutive `[left, right]` pairs; each completed pair shades a micro-stippled background estimation window used by **`CB`**, **`CJ`** ([Section 5.3](#53-interactive-peak-integration-workflows-aj-cj-ci-cb--int-dialog)), and multi-peak Gaussian fits with **`CV`** (**`CG`** ignores them; [Chapter 6](#6-advanced-peak-fitting--multiplet-deconvolution)). Cleared with **`ZB`** and redrawn with **`MB`**.
- **`I`**: Place **Integration ROI boundary marker**. Placed in consecutive `[left, right]` pairs (shading the ROI interval) around photopeaks for gross (**`CI`**) and net background-subtracted (**`CJ`**) peak integration ([Section 5.3](#53-interactive-peak-integration-workflows-aj-cj-ci-cb--int-dialog)). Cleared with **`ZI`** and redrawn with **`MI`**.
- **`R`**: Place **Fitting Range boundary marker**. Up to two `R` markers define and shade the active `[left, right]` fitting window for multi-peak Gaussian deconvolution (**`CG` / `CV`** in [Chapter 6](#6-advanced-peak-fitting--multiplet-deconvolution)) or quick 2-peak calibration via the **`K`** shortcut ([Section 7.3](#73-fast-2-point--linear-calibration-routines-k--cal2p)). Cleared with **`ZR`** and redrawn with **`MR`**.
- **`G` (or `+`)** and **`-`**: Place or remove a **Gaussian Peak Centroid marker**. Pressing **`G`** or **`+`** drops an initial peak centroid seed at the cursor for multi-peak Gaussian fitting (**`CG` / `CV`** in [Chapter 6](#6-advanced-peak-fitting--multiplet-deconvolution)); pressing **`-`** deletes the `G` marker closest to the cursor. All `G` markers are cleared with **`ZG`** and redrawn with **`MG`**.
- **`W`**: Place **Coincidence Gate window marker**. Placed in `[left, right]` pairs to shade 1D gate intervals for 2D coincidence matrix slicing ([Section 9.3](#93-coincidence-gating-cw--background-subtraction-dw)). Cleared with **`ZW`** and redrawn with **`MW`**.

### 5.2 Marker Management & Clearing
- **`ZA`**: Clear all stored markers (`Spacebar`, `B`, `I`, `R`, `G`, `W`) from memory.
- **`ZB` / `ZI` / `ZR` / `ZG` / `ZW`**: Clear only background (`B`), integration (`I`), fit range (`R`), Gaussian peak (`G`), or coincidence gate (`W`) markers from memory.
- **`ZJ` / `ZV`**: Clear integration-set (`B` + `I`) or fit-set (`B` + `R` + `G`) markers from memory.
- **`MA`**: Redraw **all** stored markers (`B`, `I`, `R`, `G`, `W`) on the canvas if they were previously erased visually with **`=`**.
- **`MB` / `MI` / `MR` / `MG` / `MW`**: Redraw only background (`B`), integration (`I`), fit range (`R`), Gaussian peak (`G`), or coincidence gate (`W`) markers.
- **`MJ` / `MV`**: Redraw the integration set (`B` + `I`) or Gaussian fit set (`B` + `R` + `G`).
- **`MP` / `ZP`**: Show or clear automated peak-search (`CP`) labels (`ZP` immediately hides peak-search labels and its parameter window).

*(Note: `Z*` marker commands—`ZA`, `ZB`, `ZI`, `ZR`, `ZG`, `ZW`, `ZJ`, and `ZV`—clear the stored marker vectors from memory without erasing the drawn lines or shaded boxes on the canvas; press **`=`** to refresh and clear the screen.)*

### 5.3 Interactive Peak Integration Workflows (`AJ`, `CJ`, `CI`, `CB` & `Int` Dialog)
NuTrackN supports four complementary ROI integration workflows, from single-key automated peak extraction to manual multi-interval integration:

1. **1-Key Auto-Integration at Cursor (`AJ`)**:
    - Hover the mouse cursor anywhere near a photopeak and press **`AJ`**.
    - NuTrackN locates the smoothed local peak apex, walks down both flanks to the valley minima, automatically places left/right **`B`** background sidebands and **`I`** integration boundaries, computes the net area, draws the baseline and `[1]` peak label on the canvas, and opens the live **`Integration Parameters`** dialog.
2. **Manual Net Integration (`CJ` or `Int` Toolbar Button)**:
    - Place one or more **`B`** pairs on flat background regions flanking the peak(s), then place **`I`** pair(s) around the photopeak(s) to integrate.
    - Press **`CJ`** (or click **`Int`** on the toolbar) to fit the linear baseline across all `B` intervals, subtract it bin-by-bin inside each `I` ROI, print the formatted summary table (`Integral#`, `Channel`, `Energy`, `Area`, `Width`) to the output console, and open **`Integration Parameters`**. *(If no `B` markers are set, `CJ` / `Int` gracefully falls back to gross integration with zero background.)*
3. **Gross Integration Without Background (`CI`)**:
    - Place **`I`** boundary pair(s) and press **`CI`** to compute the raw gross counts ($G$) and Poisson error ($\sqrt{G}$) without background subtraction or opening the dialog.
4. **Standalone Background Baseline Preview (`CB`)**:
    - Place **`B`** pair(s) and press **`CB`** to compute and draw the linear baseline (using the unbiased **OLS** default) across the selected background span without running peak integration.
5. **Live Fine-Tuning (`Integration Parameters` Dialog)**:
    - Opened automatically by **`CJ`**, **`AJ`**, and **`Int`**, this non-stealing floating dialog lets you adjust **Background Left**, **Integration Region**, and **Background Right** channel spinboxes (`0`–`100000`), choose the **Background Method** (**OLS (Unbiased Default)**, **2-Pass IRLS (Model WLS)**, or **Poisson WLS (`1/y`)**), and inspect the updated shaded canvas regions, baseline, and **Results** (**Gross Area**, **Background**, **Net Area**, **Centroid**, **FWHM**) in real time.
    - When multiple **`I`** pairs (multi-peak integration) or more than two **`B`** pairs are defined, compact dropdown selectors appear inside **Integration Region** (`Peak #1`, `Peak #2`, ...) and **Background Right** (`Bg #2`, `Bg #3`, ...) so you can switch between and live-edit any region individually.
    - Clicking anywhere outside the dialog (on the canvas) or closing it dismisses it; if you made any adjustments, the final result is printed to the console and logged (including to an active `DF` / `Rec` calculation logfile).

![Net Peak Integration with Background Sidebands and Integration Parameters Dialog](images/CB%20Integral%20and%20Dialog.png)

### 5.4 Mathematical Formulation, Statistical Moments & Error Propagation
Given a photopeak bounded by a pair of integration markers ($ch_{min}$ and $ch_{max}$), let $y_i$ denote the bin content at channel center $x_i$:

1. **Gross Integrated Area ($G$)**:
   Calculated by **`CI`** (and reported alongside net area by **`CJ`** / **`AJ`**) without baseline subtraction:
   $$G = \sum_{i = ch_{min}}^{ch_{max}} y_i$$

2. **Linear Background Estimation (`CB`, `CJ` & `CV` Shared Regression Engine)**:
   Background markers (**`B`**) are placed in consecutive pairs $[b_{1,\text{left}}, b_{1,\text{right}}], [b_{2,\text{left}}, b_{2,\text{right}}], \dots$ defining arbitrary background intervals on either side of the peak(s). Across all $N_{bg}$ channels enclosed by these background marker pairs, **`CB`**, **`CJ` / `AJ`**, and **`CV`** share the exact same linear regression solver $B(x) = m \cdot x + c$, with **OLS** as the default and three selectable weighting schemes in the **`CJ`** and **`CV`** dialogs:

    - **OLS (Unbiased Default, $w_k = 1$)**: Equal weighting across all selected background channels—free of Neyman's low-count downward bias:
      $$m = \frac{\sum_{k=1}^{N_{bg}} (x_k - \bar{x})(y_k - \bar{y})}{\sum_{k=1}^{N_{bg}} (x_k - \bar{x})^2}, \quad c = \bar{y} - m \cdot \bar{x}$$
    - **2-Pass IRLS (Model WLS, $w_k = 1 / \max(m_0 x_k + c_0, 1)$)**: Pass 1 computes an initial OLS baseline $(m_0, c_0)$; Pass 2 applies inverse-variance weights using the **smooth fitted line** rather than noisy raw bin counts, preserving optimal weighting on steep Compton backgrounds without low-count downward bias.
    - **Poisson WLS ($w_k = 1 / \max(y_k, 1)$)**: Classical inverse-variance weighting using raw bin counts $y_k$. *(Note: at very low counts, downward fluctuations receive higher weight, which can bias the baseline slightly low by $\sim 1$ count/bin.)*

3. **Net Peak Area ($N$) & Statistical Moments ($M_0, M_1, M_2$, $D_0, D_1, D_2, D_4$)**:
   Subtracting the interpolated baseline $b_i = m \cdot x_i + c$ bin-by-bin across each **`I`** interval yields $y_{\text{net}, i} = y_i - b_i$. Relative to the interval midpoint $x_{\text{mid}} = \frac{1}{2}(ch_{min} + ch_{max})$ with centered offset $w_i = x_i - x_{\text{mid}}$ and per-bin net variance $v_i = \max(y_i, 1) + \max(b_i, 0)$, NuTrackN evaluates the authentic Xtrackn / GASPware moments:
   $$M_k = \sum_{i = ch_{min}}^{ch_{max}} y_{\text{net}, i} \, w_i^k \quad (k = 0, 1, 2), \qquad D_n = \sum_{i = ch_{min}}^{ch_{max}} v_i \, w_i^n \quad (n = 0, 1, 2, 4)$$

4. **Net Area & Uncertainty ($N = M_0$, $\sigma_N$)**:
   $$N = \sum_{i = ch_{min}}^{ch_{max}} (y_i - b_i), \qquad \sigma_N = \sqrt{D_0} = \sqrt{\sum_{i = ch_{min}}^{ch_{max}} \left(\max(y_i, 1) + \max(b_i, 0)\right)}$$

5. **First-Moment Centroid ($Ch_0$) & Uncertainty ($\sigma_{Ch_0}$)**:
   With $\delta x = M_1 / M_0$, the background-subtracted centroid and its propagated variance are:
   $$Ch_0 = x_{\text{mid}} + \delta x, \qquad \sigma^2(Ch_0) = \frac{D_2 - 2\,\delta x\,D_1 + (\delta x)^2 D_0}{M_0^2}$$

6. **Second-Moment Peak Width (FWHM) & 4th-Moment Error Propagation**:
   From the central variance $s^2 = (M_2 / M_0) - (\delta x)^2$, the statistical FWHM and its uncertainty are evaluated as:
   $$\text{FWHM} = 2\sqrt{2\ln 2}\, s \approx 2.354820 \, \sqrt{s^2}$$
   $$\sigma(\text{FWHM}) = \frac{\text{FWHM}}{2 s^2} \sqrt{4(\delta x)^2 \sigma^2(Ch_0) + \frac{D_4}{M_0^2} - \frac{2 M_2 D_2}{M_0^3} + \frac{M_2^2 D_0}{M_0^4}}$$

7. **Spectroscopic Bracketed Uncertainty Formatting**:
   Results printed to the output console and terminal log use standard nuclear spectroscopy parenthetical notation for the least significant digits—for example, an energy of `1332.49(5)` keV denotes $1332.49 \pm 0.05\text{ keV}$, and an area of `14520(135)` denotes $14520 \pm 135\text{ counts}$. All displayed uncertainties (both in the console table and in the `Integration Parameters` dialog) are **conservatively rounded up** to the last displayed digit (so a small non-zero error such as $0.0001\text{ ch}$ displays as `0.01 ch` / `(1)` rather than `0.00`).

> [!NOTE]
> **Legacy Xtrackn Error-Propagation Approximations**: To preserve exact numerical compatibility with classic Xtrackn / GASPware, two standard approximations apply in the ROI moment formulas above:  
> **(1)** The per-bin background variance term $\sigma^2(b_i) = \max(b_i, 0)$ treats the subtracted background across the ROI as having variance $\sum b_i$ (equivalent to $N_{\text{bg}} \approx N_{\text{ROI}}$—slightly conservative when $N_{\text{bg}} > N_{\text{ROI}}$ and slightly optimistic if the `B` windows are narrower than the `I` window).  
> **(2)** The $\sigma(\text{FWHM})$ expression omits the off-center covariance cross-term between $M_2/M_0$ and $\delta x = M_1/M_0$ (which vanishes when the peak is centered in the ROI, $\delta x = 0$).  
> For publication-grade uncertainties on asymmetric or overlapping peaks, use the full maximum-likelihood Gaussian fit (**`CG` / `CV`** in [Chapter 6](#6-advanced-peak-fitting--multiplet-deconvolution)).

### 5.5 Output Report Logging
Use **`DF`** (or alias **`DL`**, or the checkable **`Rec`** toolbar button) to open a destination calculation logfile (prompting **Append / Overwrite / Cancel** if the target file already exists). Every subsequent integration (**`CI`**, **`CJ`**, **`AJ`**) or peak fit (**`CG`**, **`CV`**, **`AG`**) automatically appends a formatted tabular row (`Centroid`, `FWHM`, `Gross`, `Net`, `Bkg`, `Error`) under a section header naming the spectrum and unit (`ch` / `keV`). Use **`ZF`** (or **`ZL`**, or click **`● Rec`** again) to close the file. For full file format and workflow details, see [Section 3.8: Calculation Logfiles](#38-calculation-logfiles-df--zf--rec-button).

*(Note: `DF`/`ZF` writes tabular physics calculation results to a user-specified report file. Application status messages, SSH/SFTP diagnostics, and per-session disk logs are managed separately via the **`LOG`** button; see [Chapter 12](#12-diagnostic-logging-output-console--log-management).)*

---

## 6. Advanced Peak Fitting & Multiplet Deconvolution

### 6.1 Quick Auto-Fitting at Cursor (`AG` / `Ctrl+Click`)
For fast, single-step Gaussian fitting of an isolated photopeak without manually placing markers, hover over the peak and press **`AG`**, or hold **`Ctrl` and Left-Click** directly on the peak (which also updates the live **`AutoFit Target`** HUD preview). NuTrackN executes a six-stage automated fitting pipeline:

1. **Apex Refinement & Valley Walk (3-Point Triangular Probe)**:
    - To locate the peak boundaries without being fooled by single-channel Poisson noise, NuTrackN evaluates a temporary 3-point triangular smoothing probe (the underlying histogram data is never modified):
      $$S(b) = \frac{y_{b-1} + 2 y_b + y_{b+1}}{4}$$
    - Starting from the clicked bin, it snaps to the local smoothed maximum $b_{\text{apex}}$ within $\pm 8$ bins, then walks outward left and right (up to $\pm 50$ bins) until $S(b)$ rises for two consecutive bins, identifying the left and right valley minima.
    - It adds 3 channels of background padding beyond each valley (enforcing a minimum window of 10 bins) to establish the initial fit window $[x_{\min}, x_{\max}]$.

2. **Robust Median Sidebands & Automatic Compton Step Selection**:
    - Using the initial width estimate $\sigma_0 = \max\!\left(0.4,\; \frac{x_{\max} - x_{\min}}{6}\right)$ and an amplitude-dependent peak-exclusion half-width $n_\sigma = \operatorname{clamp}\!\left(\sqrt{2 \ln \max(10, A_0)},\; 2.0,\; 3.5\right)$, NuTrackN locates the local background valleys outside the peak core and computes 3-bin median levels $B_L$ (left) and $B_R$ (right).
    - It estimates a physically capped Compton step height:
      $$S_0 = \min\!\left(\max(0,\; B_L - B_R),\; 0.05\,A_0\right)$$
    - **Collinearity-Free Model Selection**: If $S_0 \ge 1.5$ counts and $A_0 \ge 25$ counts (and the background is not user-fixed), NuTrackN enables the **ERFC Compton step** while fixing the linear slope to $m = 0$ (preventing slope–step collinearity). Otherwise, it fixes $S = 0$ and fits a **linear background** $m x + c$.

3. **Composite Fit Model & Poisson Maximum Likelihood Optimization**:
    - NuTrackN fits the raw bin counts over $[x_{\min}, x_{\max}]$ with the 6-parameter Gaussian + Linear + ERFC Compton Step model:
      $$f(x) = A \exp\!\left(-\frac{(x - \mu)^2}{2\sigma^2}\right) + \underbrace{m x + c + \frac{S}{2}\,\operatorname{erfc}\!\left(\frac{x - \mu}{\sqrt{2}\,\sigma}\right)}_{B(x)}$$
    - Optimization uses CERN ROOT's **Poisson Maximum Likelihood with bin integration** (`"Q R S I L N"`), automatically falling back to Minuit-improved least squares (`"Q M R S N"`) if likelihood convergence fails.

4. **Adaptive Window Expansion**:
    - If the fitted peak turns out broader than the initial valley window ($2.5 \cdot \text{FWHM} > x_{\max} - x_{\min}$), NuTrackN automatically widens the fit range to $[\mu - 3\,\text{FWHM},\; \mu + 3\,\text{FWHM}]$ and re-runs the fit so the peak tails and baseline are cleanly anchored.

5. **Net Peak Area & Exact Analytic Uncertainty Propagation**:
    - From the converged parameters and Minuit covariance matrix, NuTrackN computes $\text{FWHM} = 2.35482\,\sigma$, the net area $N = \int_{x_{\min}}^{x_{\max}} [f(x) - B(x)]\,dx$, and the exact closed-form Gaussian area uncertainty:
      $$\sigma_N = \sqrt{2\pi\left[\sigma^2\,\operatorname{Var}(A) + A^2\,\operatorname{Var}(\sigma) + 2 A \sigma\,\operatorname{Cov}(A, \sigma)\right]}$$

6. **Visual Overlay, Logging & Live Refinement (`AutoFit Parameters` Dialog)**:
    - NuTrackN draws the smooth 500-point fit curve, background curve, and centroid label on the canvas, prints the summary table to the console/terminal/disk log, and writes a row to any active **`DF` / `Rec`** calculation logfile.
    - A floating, theme-matched **AutoFit Parameters** window opens in the top-right corner of the canvas showing reduced $\chi^2/\text{NDF}$, peak-normalized RMS residual, mean relative residual, and interactive controls to toggle **Use Compton step (ERFC)** or lock/edit background (`A1`, `A0`, `Step (S)`) and peak (`Centroid`, `Amplitude`, `Width`) parameters—any change automatically triggers a live refit after a 1-second debounce.

![AutoFit Parameters Dialog](images/Autofit%20Parameters.png)

### 6.2 Manual & Multi-Peak Fitting (`R`, `G`, `B` + `CV` / `CG`)
When fitting overlapping multiplets, wide peaks, or regions requiring explicit control over the fit window and background sidebands:

1. **Mark the Fit Range (`R`)**: Place two **`R`** markers enclosing the entire peak or multiplet cluster (`ZR` clears `R` markers; `MR` redraws them).
2. **Place Peak Centroid Seeds (`G` / `+` and `-`)**: Hover over each visible peak apex inside the `R` window and press **`G`** (or **`+`**) to drop a Gaussian seed marker at the exact sub-channel cursor position (supporting fractional positions for tight doublets, while `R` and `B` snap to integer bin boundaries). Press **`-`** to delete the nearest `G` marker to the cursor (`ZG` clears all `G` markers). *(Any `G` marker outside the `[R_min, R_max]` range is automatically discarded before fitting.)*
3. **Mark Background Sidebands (`B`, Optional)**: Place one or more **`B`** pairs on flat background regions flanking the fit window (`ZB` clears `B` markers). **`CV`** fits a straight line to the `B` regions and holds it fixed under the peaks. If no **`B`** markers are placed, NuTrackN follows Xtrackn: the background is held on the straight line through the counts of the first and last channel of the `R` region.
4. **Run the Fit (`CV`, `CG`, or `Fit` Toolbar Button)**: Press **`CV`** (or click **`Fit`** on the toolbar) to fit with the `B` background, or **`CG`** to ignore any `B` markers and use the `R` end-channel line, as Xtrackn's `CG` does. All seeded peaks are fitted simultaneously, and the fit uses the whole `R` region whatever part of it is currently zoomed in. Each peak's area is the full Gaussian area $\sqrt{2\pi}\,A\,\sigma$, not only the part inside the `R` region. NuTrackN draws the composite fit curve, long-dashed individual peak components (for multiplets), baseline, and peak labels—while clearing the `R` hatching underneath the fit curve so the spectrum and components remain unobstructed—prints the results table to the console/terminal/disk log, and opens the floating **Multi-Peak Fit Parameters** dialog.
5. **Interactive Constraints, Compton Step & Background Method**: Inside **Multi-Peak Fit Parameters**, you can:
    - Select the **Init Method** for explicit `B` sidebands (**OLS (Default)**, **2-Pass IRLS**, or **Poisson WLS (`1/y`)**).
    - Toggle **Use Compton step (ERFC)** (unchecked by default) to switch from a linear baseline to a flat baseline plus an amplitude-weighted ERFC Compton step $B_{\text{step}}(x) = \frac{S}{2}\sum_{i=1}^{N}\frac{A_i}{\sum_j A_j}\operatorname{erfc}\!\left(\frac{x - \mu_i}{\sqrt{2}\sigma_i}\right)$. When two-sided `B` markers are placed, the baseline and step height are anchored directly to the left and right `B` sideband medians.
    - Check **Fix background parameters** to lock or manually edit the slope (`A1`), intercept (`A0`), and step height (`Step (S)`).
    - Toggle **Uncouple width** (or press **`DG`** beforehand) to allow each peak in a multiplet to have an independent width ($\sigma_k$) instead of sharing a common $\sigma$.
    - Lock individual peak **Centroid**, **Amplitude**, or **Width** values and let the remaining parameters refit automatically.
6. **Clean Up Markers**: Press **`ZV`** to clear `B`, `R`, and `G` markers from memory (and **`=`** to clear the visual overlays), or press **`MV`** to redraw `B` + `R` + `G` if they were erased visually with **`=`**.

> [!TIP]
> **Auto-Seeding `G` Markers with `CP`:**  
> Instead of dropping `G` markers by hand, you can run **`CP`** ([Section 4.7](#47-automated-peak-search--labeling-cp-mp-zp)) and click **Use for Fit** to auto-populate all detected peaks as `G` markers—when you press **`CV`**, NuTrackN automatically fits only the seeds that fall inside your **`R`** range.

![Multi-Peak Fit with Compton Step and Parameters Dialog](images/Multi-peak%20fit.png)

### 6.3 Physical Peak Models (Symmetric Gaussian & Multiplet Superposition)
NuTrackN models gamma-ray photopeaks using symmetric Gaussian response functions combined with either a linear or ERFC Compton step background $B(x)$ (detailed in [Section 6.4](#64-step-backgrounds-erfc-compton-plateau--median-sidebands)):

1. **Single Symmetric Gaussian Model (`AG` / `Ctrl+Click` and 1-Peak `CV` / `CG`)**:
   $$f(x) = A \cdot \exp\!\left( -\frac{(x - x_0)^2}{2\sigma^2} \right) + B(x)$$
   where $A$ is peak amplitude, $x_0$ is the centroid channel, $\sigma$ is the Gaussian dispersion ($\text{FWHM} = 2.35482 \cdot \sigma$), and $B(x)$ is the local background continuum. The analytic net peak area is $N = \sqrt{2\pi}\,A\,\sigma$.

2. **Multi-Peak Gaussian Superposition (`CV` / `CG`)**:
   $$F(x) = \sum_{i=1}^{N} A_i \cdot \exp\!\left( -\frac{(x - x_{0,i})^2}{2\sigma_i^2} \right) + B(x)$$
   - **Coupled Width Mode (Default, GASPware `GFFUN` Standard)**: Enforces a single shared dispersion $\sigma_1 = \sigma_2 = \dots = \sigma_N = \sigma$ across all peaks in the multiplet, stabilizing deconvolution of closely spaced overlapping peaks whose detector resolution is locally constant.
   - **Uncoupled Width Mode**: Allows each peak in the fit window to optimize its own independent width $\sigma_i$ (toggled via **`DG`** or the **Uncouple width** checkbox in **Multi-Peak Fit Parameters**).

### 6.4 Step Backgrounds: ERFC Compton Plateau & Median Sidebands
Beneath every gamma photopeak lies a background shelf on the **low-energy (left) side** caused by small-angle / multiple-Compton escape and incomplete charge collection (distinct from the single-scatter Compton edge much lower in energy). Because such events can deposit any energy up to the full-energy cutoff $E_\gamma$—forming a sharp Heaviside step $S \cdot \Theta(x_0 - x)$—convolving that step with the detector's Gaussian resolution ($\sigma$) produces an analytic complementary error function ($\operatorname{erfc}$) whose 50% transition lies **directly beneath the peak centroid $x_0$**:

$$B(x) = m \cdot x + c + S \cdot \frac{1}{2} \operatorname{erfc}\!\left( \frac{x - x_0}{\sqrt{2}\sigma} \right)$$

where:

- $m$: Background slope across the ROI (fixed to $0$ whenever the ERFC step is active in either AutoFit `AG` or Multi-Peak Fit `CV`/`CG`).
- $c$: Baseline offset on the high-energy (right) side of the peak.
- $S$: Photopeak step amplitude (elevating the left-hand shelf to $c + S$).

For multi-peak deconvolution (`CV` / `CG` with **Use Compton step (ERFC)** enabled), a single total step parameter $S$ is distributed across all $N$ peaks weighted by their individual amplitudes $A_i$:
$$B_{\text{multi}}(x) = c + \frac{S}{2} \sum_{i=1}^{N} \frac{A_i}{\sum_{j=1}^{N} A_j}\,\operatorname{erfc}\!\left( \frac{x - x_{0,i}}{\sqrt{2}\sigma_i} \right)$$
When explicit `B` sidebands flank both sides of the fit range, $c$ and $S$ are anchored directly to the right and left `B` sideband medians ($c = B_R$, $S = \max(0, B_L - B_R)$).

```
Counts
  ^                    Photopeak Apex (x0)
  │                            /\
  │                           /  \
  │                          /    \
  │                         /      \
  │  Left Shelf (c + S)    /   S    \
  │  ─────────────────────/───╮       \
  │                      /    │ (erfc) \
  │                     /     ╰────────\────────── Right Baseline (c)
  └──────────────────────────┴─────────────────────────> Channel (x)
                             x0
```

> [!NOTE]
> To eliminate mathematical collinearity between the linear slope ($m$) and step amplitude ($S$) that can produce unphysical "sawtooth" baseline artifacts, AutoFit (`AG` / `Ctrl+Click`) estimates sidebands via 3-bin medians, caps the initial step to $S_0 \le 0.05 \cdot A_0$, and fixes $m = 0$ whenever the ERFC step is active.

### 6.5 Poisson Maximum Likelihood Estimation vs. Least-Squares
Standard $\chi^2$ minimizations assume Gaussian-distributed count errors ($\sigma_i = \sqrt{C_i}$). For low-statistics peaks ($C_i < 20$ counts/bin), this approximation fails and produces a systematic negative bias in peak area.

NuTrackN implements **Poisson Maximum Likelihood Estimation** (ROOT option `"L"` with `"I"` bin integration). Given measured bin counts $y_i$ and model expectation $\mu_i(p)$:
$$\ln L(p) = \sum_{i=1}^M \left[ y_i \ln \mu_i(p) - \mu_i(p) - \ln(y_i!) \right]$$

> [!NOTE]
> **Why Bin Integration (`"I"`) Matters:**  
> Rather than evaluating $f(x; p)$ at a single point in the middle of each channel, ROOT's `"I"` option integrates the model across each bin width $[x_i^{\text{low}}, x_i^{\text{up}}]$ to compute $\mu_i(p)$. This eliminates discretization bias on narrow photopeaks ($\text{FWHM} \lesssim 3\text{–}4$ channels).

Minimizing the objective function $-2 \ln L$ guarantees unbiased centroid and area convergence even on weak peaks with zero-count bins. If likelihood optimization fails due to extreme background conditions, the engine automatically falls back to Minuit-improved least-squares (`"Q M R S N"`).

> [!TIP]
> **Adaptive Convergence Retry in Multi-Peak Fits (`CV` / `CG`):**  
> For congested multiplets where Minuit initially returns non-convergence (status `4`), `runMultiPeakFit` automatically escalates to Minuit Strategy `2` (higher-accuracy Hessian) and steps through a three-stage tolerance ladder (`0.1 → 1.0 → 10.0`) before restoring default minimizer settings.

### 6.6 Goodness of Fit & Residuals Inspection
Upon convergence, NuTrackN computes three diagnostic metrics over the $M$ fitted channels ($K$ free parameters, $\text{NDF} = \max(1, M - K)$):

- **Reduced Pearson $\chi^2$**:
  $$\chi^2 / \text{NDF} = \frac{1}{\text{NDF}} \sum_{i=1}^M \frac{(y_i - \mu_i)^2}{\max(1, \mu_i)}$$
- **RMS Residual & Peak-Normalized RMS (%)**: $\text{RMS} = \sqrt{\frac{1}{M} \sum_{i=1}^M (y_i - \mu_i)^2}$, reported both in counts and as $\text{RMS} / A_{\max}$ (% of the tallest fitted peak amplitude).
- **Mean Relative Residual (%)**: $\frac{100}{M_{y>0}} \sum_{y_i > 0} \frac{|y_i - \mu_i|}{y_i}$ across all non-zero bins in the fit window.

In both **AutoFit Parameters** and **Multi-Peak Fit Parameters**, **$\text{RMS} / A_{\max}$** is color-coded for quick visual triage: **green** for $\le 3\%$ (tight shape agreement), **amber** for $3\%\text{–}8\%$ (moderate mismatch or subtle tailing), and **red** for $> 8\%$ (unresolved multiplet, poor baseline, or mis-seeded centroid).

> [!NOTE]
> **High-Statistics Spectra & Large $\chi^2/\text{NDF}$:**  
> On very high-statistics HPGe peaks ($10^5\text{–}10^7$ counts/channel), pure Poisson uncertainty $\sqrt{y}$ is $\lesssim 0.1\%$, so even a small 1–3% physical detector non-Gaussianity naturally yields $\chi^2/\text{NDF} \gg 10$. For this reason, $\chi^2/\text{NDF}$ is displayed in neutral text while **$\text{RMS} / A_{\max}$ (%)** provides the scale-independent visual quality indicator.

---

## 7. Energy Calibration & Efficiency Correction

**Which tool to use:**

| Situation | Tool |
|---|---|
| Uncalibrated spectrum of a multi-line source ($^{152}$Eu, $^{133}$Ba, $^{56}$Co, …) | **`AK`**, then **`Refine in DT...`** ([7.5](#75-automated-standard-radioisotope-calibration-ak), [7.6](#76-refining-a-calibration-with-autotrace--trackfit-dt)) |
| Two peaks of known energy | **`K`** on two `R` markers, or **`Cal2P`** on fitted peaks ([7.3](#73-fast-2-point--linear-calibration-routines-k--cal2p)) |
| Several fitted peaks of known energy, higher-order polynomial | **`DK`**, `Reference Fit` tab ([7.4](#74-full-polynomial-calibration-dialog-dk)) |
| Coefficients already known, or a `.cal` / `.mcal` file | **`DK`**, `File Calibration` or `Manual Polynomial` tab ([7.2](#72-loading-from-file--manual-coefficient-entry-dk)) |
| An approximate calibration to make precise | **`DT`** ([7.6](#76-refining-a-calibration-with-autotrace--trackfit-dt)) |
| The same source on many spectra or detectors | **`AT`**, e.g. the macro `AT; *1` run as a cycle ([7.7](#77-unattended-recalibration-at--batch-trackfit-ct)) |
| In-beam runs whose gain drifts from run to run | **`AR`** ([Section 8](#8-in-beam-run-by-run-drift-alignment)) |
| Peak areas corrected for detector efficiency | **`DE`** ([7.8](#78-efficiency-correction-of-peak-areas-de)) |

> [!NOTE]
> **How long a calibration lasts:** a calibration belongs to the spectrum shown in its pad. It is kept when you step to the next or previous run (`*1` / `*2`) and when you load a matrix projection into the pad. It is **cleared when you open a new spectrum file**, and **nothing is kept after NuTrackN closes**. To reuse a calibration, save it to a `.cal` or `.mcal` file (**`Save...`** in **`DK`** or **`DT`**) and load it again with **`DK`**.

### 7.1 Calibration Physics Formulation
Spectroscopy channel numbers ($ch$) are mapped to physical gamma-ray energies ($E$, in keV) using a polynomial calibration model (up to cubic in **`DK`**, or arbitrary order and piecewise multi-segment definitions in `.mcal` files evaluated via Horner's method):
$$E(ch) = a_0 + a_1 \cdot ch + a_2 \cdot ch^2 + a_3 \cdot ch^3 + \dots$$

where:

- $a_0$: Electronic zero offset / ADC intercept (in keV).
- $a_1$: Primary gain / dispersion slope (in keV/channel).
- $a_2, a_3, \dots$: Higher-order non-linearity corrections (typically $|a_2| < 10^{-6}\text{ keV/ch}^2$).

Inverse lookup ($E \to ch$, used for **`P`**, locked centroids, and coincidence gates) uses the numerically stable Citardauq quadratic formula for single-segment quadratics and Newton–Raphson iteration for piecewise / higher-order `.mcal` segments.

Calibrated peak widths (Full Width at Half Maximum in keV) are converted directly from channel dispersion at each peak centroid $x_0$ following the XTrackN convention:
$$\text{FWHM}_E = \left|E\!\left(x_0 + \frac{\text{FWHM}_{ch}}{2}\right) - E\!\left(x_0 - \frac{\text{FWHM}_{ch}}{2}\right)\right|$$

### 7.2 Loading from File & Manual Coefficient Entry (`DK`)
If you already have calibration parameters from an earlier experiment or external analysis, press **`DK`** (or click **`EnCal`** on the toolbar) to open the **Energy Calibration Manager** and apply them directly without re-fitting peaks:

- **Status and `Disable Calibration`**: The top of the dialog shows whether the active spectrum is calibrated (single polynomial, or the number of piecewise segments). **`Disable Calibration`** removes the active spectrum's calibration at once: the axis, peak labels and readouts return to channels, and the console logs `Disabled energy calibration on pad (i, j)`. Save the calibration first if you want it back later.

- **Load from File (`File Calibration (.mcal / .cal)` Tab)**:
    - Click **`Browse...`** to load a calibration file. Two formats are read, recognised from the file's content (not its extension); both are described in [Section 15.2](#152-file-format-specifications):
        - **`.cal`, Xtrackn / gsort records**: one line per detector and run, `run det ncoef A0 A1 [A2 A3]`.
        - **`.mcal`, GASPware multi-detector**: one line per detector, with optional piecewise segments.
        - Any other file is refused with `Unrecognized calibration file format`.
    - The detector list shows one entry per record, e.g. `Run 12, Detector 5 (Group 1, 1 segs)` (the run appears only for `.cal` records with a run number above `0`). A gsort file with many runs therefore lists every run of every detector. When the file is loaded, the entry for the active spectrum is selected: its detector (the spectrum number in a multi-spectrum file, e.g. `G0.0123#5` is detector 5) and its run (the file name's extension, `0123` is run 123). If the file has no entry for that run, the detector's run-`0` entry is selected, else its first entry, so check the selection before applying.
    - If the same detector and run appear more than once (e.g. after an **`Append`** save), only the last entry is kept, and the status line says how many earlier entries were dropped.
    - Inspect the parsed detector list and per-segment polynomial coefficients (`Segment`, `Channel Limit`, `Order`, `A0`–`A3`), then **`Apply to Active Spectrum`** applies the selected entry to the active pad.
    - **`Apply to All Open Spectra`** gives every pad the entry of **its own** spectrum, matched the same way: detector = spectrum number in its multi-spectrum file, run = its file name's extension. An entry with run `0` applies to every run of that detector.
        - Pads that cannot be matched are left unchanged and listed in the console: spectra not from a multi-spectrum file (2D-matrix projections, single-spectrum files) and detectors or runs the file has no entry for. Use **`Apply to Active Spectrum`** for those.
        - If no pad can be matched, nothing is applied and a message explains why.
    - Use **`Save...`** at any time to export the current calibration back to `.mcal` or `.cal`.
    - **Saving into an existing file** (here, in **`DT`**, and wherever else **`Save...`** writes a calibration file) asks what to do. The same choices apply to remote files over SSH (NuTrackN downloads the file first and uploads the result):
        - **`Overwrite`**: replace the whole file with the calibration being saved.
        - **`Merge`** (default): replace only the entries of the detector(s) being saved, matched by detector ID (the spectrum index) and run number, keep every other entry, and add the saved ones if missing. A `.mcal` file stays `.mcal` and a `.cal` file stays Xtrackn records (comment lines in the file are not kept).
        - **`Append`**: add the new records at the end and leave the existing ones untouched. When a detector is listed more than once for the same run, NuTrackN uses its **last** entry (as gsort does with `NORUN`), and the loader reports how many earlier entries were superseded.
        - **`Cancel`**: write nothing.
    - **Merge** and **Append** refuse a file NuTrackN cannot read as a calibration file; choose **`Overwrite`** or another file name. The result is logged in the console, e.g. `Calibration file …: merged detector 5 (1 replaced, 0 added); the file now holds 24 entries.`
    - **`.cal` files are always legacy Xtrackn / gsort records** — one `run det ncoef A0 A1 [A2 A3]` line per detector, for one detector or a hundred, with no comment lines (gsort's `RECAL` stops reading at the first line it cannot parse). **`DT`** and **`DK`** write the spectrum's run number, taken from its file name (`G0.0123` → run `123`), or `0` when the file name has no numeric extension. Piecewise (multi-segment) calibrations cannot be written as `.cal`; save them as `.mcal`. See [Section 15.2](#152-file-format-specifications).
- **Manual Entry (`Manual Polynomial` Tab)**:
    - Type polynomial coefficients **`A(0)`** (Offset, keV), **`A(1)`** (Slope, keV/ch), **`A(2)`** (Quadratic, keV/ch²), and **`A(3)`** (Cubic, keV/ch³) directly by hand.
    - Verify your values before applying using the built-in **Interactive Calibration Tester** (`Test Channel` → live `Calculated Energy` readout in keV).

![Energy Calibration Manager (EnCal)](images/Energy%20Calibration%20Manager.png)

### 7.3 Fast 2-Point & Linear Calibration Routines (`K` & `Cal2P`)
NuTrackN provides two quick first-order ($E(ch) = a_0 + a_1 \cdot ch$) calibration shortcuts during setup:

- **Keyboard Shortcut (`K`) — Instant 2-Peak Snap**:
    1. Drop two **`R`** markers near two known photopeaks (e.g., $^{60}\text{Co}$ `1173.228 keV` and `1332.492 keV`, or $^{22}\text{Na}$ `511.0 keV` and `1274.5 keV`).
    2. Press **`K`**. NuTrackN automatically snaps each marker to the true local peak apex within $\pm 15$ channels and prompts for the two literature energies.
    3. $a_0$ and $a_1$ are computed and applied immediately, refreshing peak labels and the top status bar to keV.
- **Toolbar Button (`Cal2P`) — $N$-Point Linear Regression**:
    1. Fit two or more peaks with **`AG`** / **`Ctrl+Click`** or **`CV`**. *(`Spacebar` markers placed on peak apexes are offered only when fewer than two peaks have been fitted, so zoom markers never mix into a fitted-peak calibration.)*
    2. Click **`Cal2P`** on the toolbar to open the **Energy Calibration (1st Order)** dialog. Choose how many of the most recent peaks $N \ge 2$ to include; the points are listed in ascending channel order, each tagged `fit` or `marker`.
        - **Editing & removing points**: Channels can be corrected by hand, and the **`✕`** button drops a point (reducing $N$ by one). An energy typed into a row stays attached to that point when $N$ changes or the rows re-sort.
        - **Remembered energies**: Energies from previous **`Cal2P`** / **`DK`** calibrations are pre-filled only for points lying at (nearly) the same channel as before (within $\max(3\text{ ch},\ 0.5\%)$), and are shown at full precision (e.g. `1173.228`).
    3. Click **`OK`** to perform an ordinary least-squares linear fit across all $N$ points and apply it to the active spectrum.
- **Keeping the result**: **`K`** and **`Cal2P`** have no save button. To write the calibration to a file, open **`DK`**: its **`Manual Polynomial`** tab is pre-filled with the active spectrum's calibration, and **`Save...`** writes it, asking what to do if the file exists ([Section 7.2](#72-loading-from-file--manual-coefficient-entry-dk)).

### 7.4 Full Polynomial Calibration Dialog (`DK`)
Press **`DK`** (or click **`EnCal`** on the toolbar) and select the **`Reference Fit (2P / N-Points)`** tab to fit a multi-point polynomial energy calibration:

1. Choose the **Number of Reference Points** ($N \ge 2$) and enter the corresponding literature energies $E_{\text{lit}, i}$. Channels are pre-populated from the most recent fitted peaks (falling back to `Spacebar` markers, then `G` markers, when fewer than two peaks have been fitted); rows beyond the available points are left blank for manual entry. Each row is tagged `fit`, `marker`, `G mark`, or `manual`, rows are listed in ascending channel order, channels can be edited, and **`✕`** removes a point. As in **`Cal2P`**, typed energies stay attached to their point when rows re-sort, and remembered energies are pre-filled only for points at (nearly) the same channel.
2. Select the **Polynomial Order**: **Linear (1st)** ($N \ge 2$), **Quadratic (2nd)** ($N \ge 3$), or **Cubic (3rd)** ($N \ge 4$).
3. Click **`Calculate Polynomial Fit`** to solve the least-squares polynomial regression (using centered/scaled coordinates for numerical stability):

    $$S = \sum_{i=1}^N \left( E_{\text{lit}, i} - \sum_{k=0}^{d} a_k ch_i^k \right)^2$$

4. Inspect the fitted coefficients ($A(0) \dots A(d)$), per-point residuals $\Delta E_i = E_{\text{lit}, i} - E_{\text{calc}, i}$ displayed beside each row, and overall RMS residual (in keV).
5. Click **`✓ Apply to Active Spectrum`** (or **`Apply to All Open Spectra`**) to activate the calibration, and **`Save...`** to export to `.mcal` or `.cal` (for an existing file you choose **`Overwrite`**, **`Merge`** or **`Append`**; see [Section 7.2](#72-loading-from-file--manual-coefficient-entry-dk)).

### 7.5 Automated Standard Radioisotope Calibration (`AK`)
Press **`AK`** to open the **Automatic Energy Calibration (`AK`)** dialog:

1. Choose your reference energies from:
    - **Standard Source Catalog**: Built-in multi-line reference tables for **$^{60}\text{Co}$** (`1173.228, 1332.492 keV`), **$^{152}\text{Eu}$** (`121.8–1408.0 keV`), **$^{133}\text{Ba}$** (`53.2–383.9 keV`; the weak 79.6 keV line is omitted because it is unresolved from 81.0 keV), **$^{88}\text{Y}$**, **$^{22}\text{Na}$**, **$^{56}\text{Co}$** (`846.8–3548.1 keV`), **$^{57}\text{Co}$**, **$^{134}\text{Cs}$**, **$^{226}\text{Ra}$**, and **$^{241}\text{Am}$**.
    - **Manual Energies**: Enter any comma- or space-separated list of $\ge 2$ literature energies in keV.
    - **From File**: Load a plain-text energy list (`.txt`, `.dat`, `.ener`; one energy per line—only the first number on each line is read, so extra columns such as uncertainties or intensities are ignored; lines starting with `#` or `!` are comments).
    - **Remembered choices**: The selected source, the manual energy list, the file path, and which of the three options is chosen are saved each time you click **`Search & Match Peaks`**. The dialog reopens with them, including after a restart.
2. Configure the **Calibration Gain Window & Search Limits**: **`Min/Max Slope (keV/ch)`**, **`Max |Offset| (keV)`**, **`Peak Sigma (ch)`** (minimum `1.0`), and **`Peak Threshold (%)`** (default `5.0%`).
3. Click **`Search & Match Peaks`**: NuTrackN runs `TSpectrum` peak detection over the full spectrum, performs 1-to-1 combinatorial pattern matching (each trial calibration assigns reference lines to peaks closest-pair-first within $\max(3, 2\sigma)$ channels; the trial matching the most lines wins, with ties broken by RMS channel residual or, for two-line matches, by peak intensity), fits the linear calibration over all matched lines, and previews every matched peak and energy residual in the table. The status line gives the result, the number of lines matched out of those that fall inside the spectrum, the RMS scatter of the matched peaks about the line (in channels), and a verdict:
    - **Unambiguous**: at least 3 lines matched, at least 2 more than any *different* calibration (one sharing at most one peak–line pair with the result), and an RMS within $0.2\times$ the matching tolerance. Tested against every catalog source on 152Eu, 133Ba, 60Co and 137Cs spectra, correct sources always passed and wrong sources never did.
    - **Ambiguous** (highlighted): another calibration, shown, matches almost as many lines. This is typical when the wrong source is selected, or when the lines are only faint background (for example radon daughters). Check the source and the slope / offset limits.
    - **Only 2 lines matched** (highlighted): any two peaks fit a straight line, so the result cannot be cross-checked. This is always the case for two-line sources such as $^{60}\text{Co}$, $^{22}\text{Na}$ and $^{241}\text{Am}$.
    - **Stale results**: Changing any input after a search disables **`Apply`** and **`Refine in DT...`** until you search again.
4. Click **`Apply Calibration`** to bind the linear calibration to the active spectrum and log the result—or click **`Refine in DT...`** to hand it to AutoTrace / TrackFit ([Section 7.6](#76-refining-a-calibration-with-autotrace--trackfit-dt)), which fits every peak with a Gaussian and can apply a higher-order polynomial.

> [!TIP]
> **`AK` finds, `DT` refines:** `AK` needs no starting calibration but takes peak positions directly from the `TSpectrum` search and fits only a straight line. For the most accurate calibration, use **`Refine in DT...`**: DT opens with AK's gain, offset and source already set, and runs Auto-Trace immediately. Once AK or DT has been set up, **`AT`** repeats both steps on any spectrum without dialogs ([Section 7.7](#77-unattended-recalibration-at--batch-trackfit-ct)).

### 7.6 Refining a Calibration with AutoTrace / TrackFit (`DT`)
Press **`DT`** (or click the **`DT`** toolbar button) to open the **AutoTrace / TrackFit Calibration Manager**, or arrive here from **`AK`** via **`Refine in DT...`**. DT does **not** find a calibration from scratch: it refines one. It needs an approximate calibration that already puts every reference line within the search window of its true channel, and that calibration must be built first with another function: **`AK`** ([Section 7.5](#75-automated-standard-radioisotope-calibration-ak)), **`K`** or **`Cal2P`** ([Section 7.3](#73-fast-2-point--linear-calibration-routines-k--cal2p)), **`DK`** ([Section 7.4](#74-full-polynomial-calibration-dialog-dk)), or a loaded calibration file. The **`Seed from AK`** button (step 2) runs AK from inside the dialog. From that starting point DT predicts where each reference line should appear, locates and fits every peak it finds, refits them together in one coupled fit (as legacy Xtrackn `DT` did), and solves a polynomial calibration over the fitted centroids.

> [!NOTE]
> Unlike **`AK`**, DT does not search the whole spectrum: each peak must lie within the **`Window (±ch)`** of its predicted channel. On an uncalibrated spectrum DT falls back to `0.5 keV/ch` and `0 keV`, which is almost never close enough: the trace then matches nothing or, worse, the wrong peaks. Calibrate approximately first (**`Seed from AK`**, **`AK`**, **`Cal2P`**, **`DK`** or **`K`**), then refine with DT.

1. **Choose the reference lines (`Source`)**: Select a source from the same NNDC catalog used by **`AK`** ([Section 7.5](#75-automated-standard-radioisotope-calibration-ak)), plus single-line $^{137}\text{Cs}$ (`661.657 keV`). Strong, well-isolated lines are checked in the **`Use`** column by default; weaker or blended lines are listed unchecked so you can opt in. **`+ Add Line...`** adds any energy and **`- Remove Selected`** deletes a row (both switch the source to **`Custom / User-Defined...`**).
2. **Set the starting point**:
    - **`Initial Gain`** (keV/ch) and **`Offset`** (keV) are pre-filled from the active spectrum's calibration ($A_1$, $A_0$), or `0.5 keV/ch` and `0` when uncalibrated (or AK's result when coming from **`AK`**). While you leave them untouched on a calibrated spectrum, channels are predicted by inverting the spectrum's **full** calibration, so quadratic terms are honoured; editing either value switches to the straight line $ch = (E - \text{Offset}) / \text{Gain}$.
    - **`Seed from AK`**: finds the gain and offset by **`AK`** pattern matching ([Section 7.5](#75-automated-standard-radioisotope-calibration-ak)), so DT works on an uncalibrated spectrum without leaving the dialog. It matches **every** line in the list, checked or not (more lines make the pattern more distinctive), using the peak-search and slope settings last used in AK (defaults if AK has not been run). An unambiguous match is used at once; an ambiguous or 2-line match is shown with the reason and used only if you confirm. The seed is then set, logged in the console (`[DT] Seeded from AK ...`), and **Auto-Trace** runs. If AK finds no match, the seed is left unchanged: open **`AK`** to tune its search.
    - **`Window (±ch)`** (`5`–`200`, default `25`): how far from the predicted channel each peak is searched for.
    - **`Fit Width`** (`1.2`–`6.0`, default `2.5`): scales the Gaussian fit window around each peak: half-width $\max(6,\ 1.5 \times \text{Fit Width} \times \sigma)$ channels, with $\sigma$ estimated from the peak's measured half-maximum width (about $\max(6,\ 3.75 \times \text{Fit Width})$ for a typical 6 ch FWHM). The window therefore follows the peak width on finely or coarsely binned spectra.
    - **`Fit Engine`**: **`Coupled (Xtrackn boundfit)`** (default) or **`Independent peaks`** — see step 3.
3. **Click `▶ Auto-Trace & Fit`**:
    - **Pass 1**: For each checked line, NuTrackN predicts its channel (step 2), takes the highest bin within the window, requires it to stand at least 5 counts above the lower of the two window-edge bins, and fits a Gaussian plus linear background (falling back to a pure Gaussian if that fit fails). A fit is accepted when its centroid stays inside the fit window and its FWHM lies between `0.8` and `50` channels.
    - **Shared peaks**: If two lines end up fitted to the same peak (centroids closer than half a FWHM — typically a weak line next to a strong one within the window), only the line predicted closer to it keeps the fit; the other is marked `Shared peak` and left to Pass 2.
    - **Pass 2**: If at least two peaks matched, every line is re-predicted from them (quadratic from 4 matched peaks, linear otherwise) and searched again in a narrow window of $\pm\max(3,\ 0.75\,\text{FWHM})$ channels (never wider than `Window`). This recovers missed lines and resolves close pairs such as 152Eu 1085.8 / 1089.7 keV; the shared-peak check is applied again afterwards.
    - **Coupled refit** (`Coupled` engine): all matched peaks are refitted at once with the same engine AR uses ([Section 8](#8-in-beam-run-by-run-drift-alignment)), a port of legacy Xtrackn `boundfit`. Peak positions are not free: they follow one shared calibration polynomial (quadratic when the requested order is ≥ 2 and at least 4 peaks matched — 3 with **`Allow exact fit`** — otherwise linear), and every peak width follows one shared $\sigma^2(E) = w_0 + w_1 E$. Each peak keeps only its own amplitude, and each fit region its own background: its level is kept near the average of the region's edge channels (within a few standard deviations of their counting noise), its slope comes from a SNIP continuum estimate; overlapping regions are merged. The fit maximises a Poisson likelihood in two passes — widths frozen, then released — so strong peaks steady the positions of weak ones. The reported centroid is the coupled position itself, as in Xtrackn `boundfit`; the calibration is fitted to these positions. Because they follow the shared polynomial, each line's **`Recal`**, **`ΔE`** and the RMS residual are taken from the line's own single-peak fit instead, so a wrongly assigned peak still shows up as a large residual. If the coupled fit fails (it handles at most 32 peaks), DT keeps the independent fits, says so next to the RMS residual, and logs the reason in the console.
    - The **Status** column reports `✓ Matched`, `Low Counts` (no acceptable peak), `Out of Range` (predicted outside the spectrum), `Shared peak` (lost a peak to a closer line), or `Excluded`. Every trace starts from scratch: lines excluded at trace time carry no old fit results.
4. **Inspect the fits**: The **All Fits** window opens automatically, showing every peak's spectrum slice with its fitted Gaussian and baseline. Click any tile to exclude or include that peak, change the **Polynomial Order**, and click **`✓ Accept Calibration`** to apply the result to the active spectrum (or **`Close / Return`** to keep editing). The same views are available in the main dialog:
    - **`📋 Table & Live Inspector`**: Per-line table (`Use`, `Ref (keV)`, `Pred. Ch`, `Centroid (ch)`, `Err`, `FWHM (keV)`, `Area`, `Recal (keV)`, `ΔE (keV)`, `Status`; residuals above `1 keV` are highlighted) plus a zoomed fit inspector for the selected line with an **Exclude / Include** toggle. The toggle (like the `Use` checkbox and the **Polynomial Order** selector) refits at once: with the `Coupled` engine the coupled fit is redone over the lines now included, seeded by their current centroids, so an excluded line no longer pulls on the shared position and width model; then the polynomial is refitted. Toggles made in the **View All Fits** grid are applied the same way when it closes. A line excluded *before* the trace has no fit to re-include: run **Auto-Trace** again.
    - **`👁 Multi-Peak Fit Grid (Xtrackn View)`**: All fits as clickable tiles; **`🔍 All Fits...`** reopens the dedicated window.
5. **Review the calibration**: Select **Polynomial Order** 1–3 (default quadratic). With too few matched peaks the order is lowered to $N-2$, so one point stays spare and the RMS residual still checks the calibration (linear is the floor; with 2 peaks it is an exact line). A note under the equation says when this happened. Tick **`Allow exact fit`** to lower only to $N-1$ instead, e.g. a quadratic through 3 points: the curve then passes through every point, the RMS is `0` and checks nothing, and the note says so. AT always uses the $N-2$ rule. The weighted least-squares polynomial $E(ch) = \sum_k A_k\,ch^k$ over the checked, matched centroids is shown with its RMS residual and the engine used. Each point is weighted by $1/(\sigma_{ch}^2 (dE/dch)^2 + \sigma_E^2)$, with the centroid error $\sigma_{ch}$ floored at `0.02` ch and $\sigma_E$ the catalog energy uncertainty (`0` for custom lines).
6. **Apply or save**: **`✓ Apply to Active Spectrum`**, **`Apply to All Open Spectra`** (every pad in the grid), or **`Save...`** to a `.cal` / `.mcal` file (local or remote). The file holds the active spectrum's index as its detector ID; for an existing file you choose **`Overwrite`**, **`Merge`** or **`Append`** ([Section 7.2](#72-loading-from-file--manual-coefficient-entry-dk)).

### 7.7 Unattended Recalibration (`AT`) & Batch TrackFit (`CT`)

**`AT` — AK + DT with no dialogs once a source is set.** Press **`AT`** (or **Ctrl + Click** the **`DT`** toolbar button) to recalibrate the active spectrum in one step, as legacy Xtrackn `AT` did:

1. **Source**: `AT` uses the calibration source set beforehand in this session with **`AK`** (clicking **`Search & Match Peaks`**) or **`DT`** (running **`▶ Auto-Trace & Fit`**, directly or through **`Seed from AK`**; later **`Use`** toggles and **Polynomial Order** changes are picked up too). If no source has been set that way, `AT` asks for one:
    - The box pre-selects the source `AT` used last time and lists the lines the DT step will fit.
    - **`Use and Run AT`** takes that catalog source with its strong lines checked and the default AK / DT settings, and continues.
    - **`Set Up in AK...`** / **`Set Up in DT...`** open those dialogs instead (for manual energies, an energy file or tuned settings); press `AT` again afterwards. **`Cancel`** stops.
    - Single-line sources cannot be chosen.
    - The source is kept until you set another one, but never across restarts: each new session asks again (only the pre-selection is remembered). In a macro or cycle `AT` never asks: without a source it stops and says so in the console.
2. **AK step**: peak search and pattern matching ([Section 7.5](#75-automated-standard-radioisotope-calibration-ak)) with every line of the current reference list.
    - With **3 or more lines**, the match must be **unambiguous**; otherwise `AT` stops. This works on an uncalibrated spectrum.
    - With **2 lines** (e.g. $^{60}\text{Co}$), any two peaks fit a straight line, so the match proves nothing by itself. `AT` then works only as **drift tracking**: the spectrum must already be calibrated, and AK must place both lines within the DT **`Window (±ch)`** of where the current calibration puts them. Otherwise `AT` stops. When accepted, the console line carries a note saying the result was checked only against the previous calibration.
    - A **single line** (e.g. $^{137}\text{Cs}$) is refused.
3. **DT step**: Auto-Trace, coupled refit and polynomial fit ([Section 7.6](#76-refining-a-calibration-with-autotrace--trackfit-dt)) seeded with the AK result, using the checked lines. The polynomial order follows the $N-2$ rule (one spare point), never **`Allow exact fit`**.
4. **Quality check**: the result is applied only if
    - at least 3 lines were fitted whenever 3 or more were checked, and
    - every fitted line lies within **half its FWHM** of its reference energy (a larger residual means a wrong peak was taken). Correct calibrations sit far inside this limit: about 0.02 FWHM on the test spectra.
5. The calibration is applied to the active spectrum and summarised on one console line: spectrum index, lines used / requested, polynomial order, RMS residual, engine, and coefficients.

The settings `AT` reuses come from whichever of `AK` or `DT` set the source last: source and checked lines, AK's slope/offset limits and peak sigma/threshold (as last used in AK, or the defaults), and DT's window, fit width, polynomial order and fit engine. If any step or check fails, `AT` prints why and **leaves the calibration unchanged**.

Once a source is set, `AT` needs no input, so it also works as a macro token ([Section 10.2](#102-supported-automation-tokens--command-strings)). For example, a macro `AT; *1` run as a cycle recalibrates one detector after another.

**`CT` — legacy batch TrackFit, replaced by `AR`.** `CT` is a legacy Xtrackn command: it ran the DT fit over a list of spectra, pre-aligning each to the previous one with a whole-spectrum gain fit, pausing on large gain jumps, and writing one calibration record per run (`CALnnn.DAT`). NuTrackN has no separate `CT` implementation: the **Run-by-Run Calibration Manager (`AR`)** ([Section 8](#8-in-beam-run-by-run-drift-alignment)) **completely replaces it**, covering the same pipeline with coupled fits, drift diagnostics and Xtrackn-compatible `.cal` export. **`CT`** is kept only as a shortcut for users used to Xtrackn: pressing it opens AR.

### 7.8 Efficiency Correction of Peak Areas (`DE`)

**`DE`** defines a full-energy-peak efficiency $\epsilon(E)$ by which reported peak areas are corrected, as legacy Xtrackn `DE` did. It does **not** fit an efficiency curve: the curve (or efficiency spectrum) comes from your own efficiency calibration. Once set, every peak area is also reported divided by the efficiency at the peak's energy:
$$A_{\text{corr}} = \frac{A}{\epsilon(E)}, \qquad \sigma_{A,\text{corr}} = \frac{\sigma_A}{\epsilon(E)}$$
The error carries only the area's statistical error; the efficiency's own uncertainty is not included.

Press **`DE`** to open the **Detector Efficiency Correction** dialog and choose the **Efficiency Correction Mode**:

- **`None (No Correction)`**: areas are reported as measured (default).
- **`Polynomial: ln(Eff) = f(ln E)`**:
    - $\ln \epsilon = \sum_{i=0}^{5} A_i\,(\ln E)^i$, with $E$ in keV. Enter $A_0$–$A_5$ at full precision (scientific notation such as `-1.2345e-05` is accepted); unused high orders stay `0`.
    - **`Load from .eff...`** reads coefficients from a text file: numbers separated by spaces, commas or new lines, $A_0$ first, lines starting with `#` or `!` ignored. Missing high-order terms are set to `0`; a file with no numbers, or more than six, is refused and the current coefficients are kept. **`Save to .eff...`** writes one coefficient per line.
- **`Efficiency Spectrum File`**:
    - A spectrum holding the efficiency for each keV (1 keV/ch: channel $k$ holds $\epsilon$ at $k$ keV), in any format NuTrackN reads. The peak energy is rounded to the nearest keV.
    - The file is loaded and checked when you browse to it or finish typing its path; the status line shows how many channels were read. Negative values, or a file with no positive value, are refused. Channels holding `0` mean "no efficiency at that energy".
- **`Efficiency Scaling Factor`** multiplies the efficiency (e.g. to turn a relative efficiency curve into an absolute one).
- **`Test Energy (keV)`** shows the efficiency at any energy, in both modes.
- **`Apply`** / **`OK`** put the correction in force (and log it in the console); **`Cancel`** keeps the previous one. The correction stays in force for the whole session, for every spectrum, until changed. It is **not kept after NuTrackN closes**: save the polynomial with **`Save to .eff...`** and reload it next time with **`Load from .eff...`** (in Spectrum mode, browse to the same efficiency file again).

Where the corrected areas appear (calibrated spectra only, since the efficiency is evaluated at the peak **energy**; on an uncalibrated spectrum the correction is skipped):

- **Integration** (`CI`, `CJ`, `AJ`) and **Gaussian fit** (`CG`, `CV`, `AG`) console tables gain an **`Area/Eff`** column next to the raw `Area`.
- The **Integral** dialog shows a **`Net Area / Eff`** row, with the efficiency and energy used.
- **Calculation logfiles** ([Section 3.8](#38-calculation-logfiles-df--zf--rec-button)) gain **`Net/Eff`** and **`Error/Eff`** columns; the section header is marked `Eff-corrected`.
- Where no efficiency is available at a peak's energy (outside the efficiency spectrum, or a `0` channel), the corrected column shows `-`.

Raw areas are always reported unchanged, so turning `DE` on never hides measured counts.

---

## 8. In-Beam Run-by-Run Drift Alignment

### 8.1 Gain Drift in Long Experiments, and What AR Does
An in-beam experiment collects data for days or weeks, split into dozens or hundreds of runs. Over that time the gain and offset of each detector's signal chain drift: preamplifier and amplifier gains and ADC offsets change with temperature, and high or changing count rates shift the baseline. A peak therefore sits at slightly different channels from run to run. If the runs are summed without correcting this, every peak in the sum is the overlay of shifted copies: it broadens, shifts, or splits in two.

> [!IMPORTANT]
> **Calibrate first, then align.** AR does **not** calibrate: it only **aligns** runs that are already calibrated. Before using AR, calibrate every detector, preferably from **separate calibration-source runs** (e.g. $^{152}$Eu measured before and after the experiment) with **`AK`**, **`DT`** or **`AT`** ([Chapter 7](#7-energy-calibration--efficiency-correction)), and sort the in-beam runs with that calibration, so that every detector's spectra share the same dispersion (e.g. `0.5 keV/ch`). AR then corrects only the small drift that remains from run to run.

**What AR does:** the **Run-by-Run Calibration Manager (`AR`)** puts every detector of every run on one common channel scale. You give it the common **Nominal Dispersion** $D$ (keV/ch) and a few **anchor lines** of known energy. In each run and detector, AR fits the anchors and finds the linear (or quadratic) correction that moves each anchor of energy $E$ to channel $E/D$. The correction coefficients are relative: the gain term is close to `1`. After gsort applies them run by run, all runs and detectors can be summed without broadening. AR does not model drift over time: each run gets its own correction, from its own data.

For example, with $D = 0.5$ keV/ch the 511 keV annihilation line belongs at channel `1022.0`:

```
  Run 001: 511 keV at ch 1022.0  ->  gain correction 1.00000
  Run 045: 511 keV at ch 1023.6  ->  gain correction 0.99844
  Run 120: 511 keV at ch 1020.4  ->  gain correction 1.00157
```

A spread of 3.2 channels is 1.6 keV, comparable to the FWHM of an HPGe detector at 511 keV. Summed without correction, these runs would give a visibly broadened 511 keV peak.

**When to use AR instead of `AT` / `DT`:**

- **`AT` / `DT`** ([Section 7.6](#76-refining-a-calibration-with-autotrace--trackfit-dt), [Section 7.7](#77-unattended-recalibration-at--batch-trackfit-ct)): **calibrate** a spectrum, usually from a calibration source with many lines. Use them on the source runs.
- **`AR`**: **align** many runs × many detectors of **in-beam data**, where no calibration source is present. The anchors are lines in the data themselves: the 511 keV annihilation line, background lines such as $^{40}$K (1460.8 keV) or $^{208}$Tl (2614.5 keV), or strong, well-known transitions of the reaction. The defaults are 238.97, 511.00 and 1055.00 keV; set your own for each experiment.

**Input and output:**

- **Input**: the calibrated in-beam run files (e.g. `G0.0001`, `G0.0002`, …; the run number is the file name's extension), each holding one spectrum per detector.
- **Output**: one correction per detector and run, exported as legacy `.cal` records (`run det ncoef A0 A1 …`) that gsort's `RECAL` applies run by run before the runs are summed ([Section 8.7](#87-export-formats-legacy-gasp-cal-vs-extended-multi-order-ucal)). AR replaces legacy Xtrackn `CT` ([Section 7.7](#77-unattended-recalibration-at--batch-trackfit-ct)).

**The workflow:**

1. Choose the run files, the nominal dispersion and the anchor lines ([Section 8.2](#82-sequence-preparation--anchor-peak-configuration)).
2. AR tracks the anchors through all runs and detectors automatically ([Section 8.3](#83-running-the-alignment)).
3. Each detector and run is marked `OK`, `INTERVENE` or `FAILED` ([Section 8.4](#84-status-interpretation-ok-intervene-and-failed)).
4. Fix the flagged ones in the intervention dialog ([Section 8.5](#85-the-interactive-intervention-dialog--live-floating-canvas-hud)). Runs with too few counts can be refined by summing neighbouring runs in chunks and smoothing, without crossing gain jumps ([Section 8.6](#86-high-statistics-chunking--hardware-jump-aware-smoothing)).
5. Export the corrections ([Section 8.7](#87-export-formats-legacy-gasp-cal-vs-extended-multi-order-ucal)).

### 8.2 Sequence Preparation & Anchor Peak Configuration
Before you start, the in-beam runs must already be sorted with a calibration from source runs, so that all detectors share one dispersion ([Section 8.1](#81-gain-drift-in-long-experiments-and-what-ar-does)). AR only aligns them.

1. **Open AR**: press **`AR`** or click the **`Run-by-Run`** toolbar button. The legacy command **`CT`** opens the same dialog ([Section 7.7](#77-unattended-recalibration-at--batch-trackfit-ct)).
2. **Run files** (panel **1. Run Sequence & Detector Configuration**):
    - When AR opens, it looks for runs next to the spectrum on the canvas: every file in that folder with the same prefix and a numeric extension (`G0.0001`, `G0.0002`, …), sorted by run number. The top line shows how many runs were found and the first and last file.
    - **`Browse Runs...`**: select one file and AR finds its whole series in that folder, locally or on a remote host over SSH (remote runs are downloaded in the background). You can also select several files by hand.
    - Only names of the form `PREFIX.NNNN` form a series; files such as `run0001.spe` are not grouped.
    - Each run file holds one spectrum per detector, with 32-bit integer channels.
3. **`Spectrum Channels`** (`65536` default, `16384`, `8192`, `4096`, `2048`) and **`Detector Range`** (`From` / `To`, `0`–`255`):
    - The number of detectors follows from the size of the first run file divided by (channels × 4 bytes), and the line under the settings shows the result, e.g. `524288 bytes = 16 detectors × 8192 channels`. The size alone cannot tell 16 × 8192 channels from 2 × 65536, so **check this line** and set **`Spectrum Channels`** to the real length. When the canvas spectrum belongs to the same run series, its channel length is selected automatically.
    - Narrow **`From`** / **`To`** to process only some detectors.
4. **`Nominal Dispersion`** $D$ (keV/ch, default `1.0`; quick buttons `1.0 keV/ch` and `0.5 keV/ch`): the dispersion the runs were sorted with. An anchor of energy $E$ is searched for near channel $E/D$, and AR aligns every run so that it lands at $E/D$. Changing $D$ rescales the anchors' channels, FWHM and search windows; it never changes the canvas spectrum's calibration.
5. **Calibration model**: **`Quadratic (a0 + a1*ch + a2*ch^2)`** (off by default: linear). A run needs at least 2 fitted anchors per detector for a linear correction, and 3 for a quadratic one.
6. **Acceptance limits** (results outside them are flagged; see [Section 8.4](#84-status-interpretation-ok-intervene-and-failed)):
    - **`Max Drift`** (default `20 ch`, range `2`–`100`): the largest allowed shift of an anchor from its expected channel.
    - **`Max χ²/ndf`** (default `5.0`): the largest allowed reduced $\chi^2$ of the fit. **Set it for the statistics of your experiment.** AR fits each anchor with a pure Gaussian on a straight-line background, while real HPGe peaks have low-energy tails and a background step. The more counts a peak has, the more clearly the data show these differences, so, counterintuitively, runs with **better** statistics give **larger** $\chi^2/\text{ndf}$. With a fixed limit, high-statistics runs may be flagged although their centroids are excellent. Look at the $\chi^2/\text{ndf}$ of a few good runs first, and set the limit above them.
7. **Anchor lines** (panel **2. In-Beam Anchor Lines**):
    - Choose lines present in **every** run and detector, strong and well isolated ([Section 8.1](#81-gain-drift-in-long-experiments-and-what-ar-does)). The defaults are 238.97, 511.00 and 1055.00 keV; replace them with lines of your experiment.
    - Table columns: **`Physical Energy (keV)`**, **`Energy Error (keV)`** and **`Search Window (± ch)`** are edited directly; **`Initial Channel (ch)`**, **`Min Peak Counts`** and **`Expected FWHM (ch)`** are set by **`Grab Parameters`** (below), or start from defaults.
    - **`Add Line`** adds a row to edit, **`Remove Selected`** and **`Clear All`** delete rows.
    - **`Read from File...`**: one anchor per line, `energy [error]` in keV (error `0.05` keV when omitted); lines starting with `#`, `//`, `!`, `;` or `%` are comments.
    - Selecting a row shows that anchor's region of the canvas spectrum in the zoom view.
8. **`Grab Parameters from Reference Run / Detector...`** (recommended): choose a run with good statistics (or the canvas spectrum) and a typical detector. For each anchor, AR fits the peak near its current **`Initial Channel`** and fills in:
    - **`Initial Channel`**: the fitted centroid;
    - **`Expected FWHM`**: the fitted width;
    - **`Search Window`**: `2.5` × FWHM by default (adjustable `1`–`10` ×, at least `5` ch);
    - **`Min Peak Counts`**: `5 %` of the fitted peak area by default (adjustable `0.5`–`100 %`, at least `5`).
    - Anchors that cannot be fitted keep their values; a message says how many were updated.
9. Click **`▶ Start Run-by-Run Calibration`** ([Section 8.3](#83-running-the-alignment)).

### 8.3 Running the Alignment
Click **`▶ Start Run-by-Run Calibration`**. AR checks that runs were found, that there are at least 2 anchors and that `From` ≤ `To`. If remote runs are still downloading, the start is queued and begins when they are all in.

The grid (rows: runs, columns: detectors) fills as results arrive: every cell starts as `Pending` and becomes `GOOD`, `INTERVENE` or `FAIL` ([Section 8.4](#84-status-interpretation-ok-intervene-and-failed)). Detectors are processed in parallel, one per processor thread; each detector goes through its runs in order. The results do not depend on the number of threads.

For each run of a detector, AR:

1. reads the detector's spectrum (unreadable: `FAIL`);
2. removes the smooth continuum (SNIP), leaving the peaks;
3. predicts the anchor channels by matching these peaks to those of the last run that succeeded for this detector (shift and gain change, like Xtrackn CT's gain pre-fit). The first run starts from the table's `Initial Channel`;
4. looks for each anchor within its `Search Window` of the prediction; if it is not there, near its previous channel, near $E/D$, and finally within `Max Drift`;
5. fits all anchors together, as Xtrackn `boundfit` does: their positions lie on one calibration line (or parabola), their widths follow $\sigma^2 = w_0 + w_1 E$, and each fit region has its own background (level near its edge channels, slope from the SNIP continuum). The fit maximises a Poisson likelihood;
6. accepts the run if at least 2 anchors (3 for quadratic) reach their `Min Peak Counts`, no anchor is more than `Max Drift` from both its predicted and its initial channel, every FWHM lies between 0.4 ch and 2.5 × `Expected FWHM`, and the anchors' average $\chi^2/\text{ndf}$ is at most `Max χ²/ndf`. The run's correction $E/D = a_0 + a_1\,ch\;(+\,a_2\,ch^2)$ then maps the fitted positions onto the anchor energies.

A run that succeeds becomes the reference for the next one. A failed run is skipped: the next run is compared with the last successful one.

**A failed run gets no calibration.** It is left out of the exported `.cal` file, and gsort then drops that detector in that run ([Section 8.7](#87-export-formats-legacy-gasp-cal-vs-extended-multi-order-ucal)). Review `FAIL` and `INTERVENE` cells before exporting ([Sections 8.4](#84-status-interpretation-ok-intervene-and-failed)–[8.5](#85-the-interactive-intervention-dialog--live-floating-canvas-hud)).

**`⬛ Cancel`** stops after the spectra being fitted. Detectors already started keep their finished runs; the others stay `Pending`. During a remote download, Cancel stops the download.

When the batch ends, the status line gives the counts of good, intervene and failed cells. If any need attention, a report window lists them. **`⚡ Re-Calibrate with Chunks`** (Pass 2, [Section 8.6](#86-high-statistics-chunking--hardware-jump-aware-smoothing)) and the export buttons become available.

### 8.4 Status Interpretation: OK, INTERVENE, and FAILED
Each `(Run, Detector)` cell in the sequence matrix is classified into one of three operational states, backed by specific diagnostic status codes (`RunCalibStatus`):

| Status Badge | Meaning | Diagnostic Reasons (`RunCalibStatus`) & Action Required |
| :--- | :--- | :--- |
| 🟢 **OK** | **Clean Convergence** | `Success`: Peak was found within the search window; fit converged within `maxAllowedChi2NDF` and expected physical FWHM. No manual action needed. |
| 🟠 **INTERVENE** | **Manual Review Advised** | `ExcessiveDrift`, `BadChi2`, `BadFWHM`, or `LowStatistics`: Peak converged, but exhibited drift approaching `maxAllowedDriftCh`, elevated $\chi^2/\text{NDF}$, broadened/narrowed width, or weak statistics. Click **Intervene** to inspect and approve. |
| 🔴 **FAILED** | **Convergence Failure** | `NoPeakInWindow`, `RefAnchorFailed`, or `FileError`: Anchor peak missing, reference anchor failed, or spectrum file unreadable. Requires manual intervention or fallback to previous run. |

### 8.5 The Interactive Intervention Dialog & Live Floating Canvas HUD
Clicking **Intervene** (or double-clicking a cell in the run-by-run matrix) minimizes the bulky manager window, loads the target spectrum onto the main canvas zoomed directly to the anchor region, and opens the high-resolution diagnostic dialog:

```
┌────────────────────────────────────────────────────────────────────────────────────────────────────────┐
│                        Inspect & Tune Fit — Run: run0042.spe, Detector #01 (0.50 keV/ch)               │
├────────────────────────────────────────────────────────────────────────────────────────────────────────┤
│ Current Status: INTERVENE (High χ²)  |  Nominal: 0.50 keV/ch  |  Gain: 0.499820  |  Cutoff: ≤ 5.0      │
├────────────────────────────────────────────────────────────────────────────────────────────────────────┤
│ Peak Anchors, Flat Background Baseline & Parameter Locks                                               │
│ ┌───────────────┬─────┬──────────────┬──────────────────┬───────────┬──────────────┬──────────┬──────┐ │
│ │ Action        │ Use │ Energy (keV) │ Centroid (ch) 🔒 │ Shift (Δ) │ Window (±ch) │ FWHM (ch)│ Base │ │
│ ├───────────────┼─────┼──────────────┼──────────────────┼───────────┼──────────────┼──────────┼──────┤ │
│ │ 🔄 Refit Peak │ [✓] │ 1173.24±0.05 │ [ 2346.12 ] [🔓] │ +0.42 ch  │ [  12.0  ]   │ [ 4.20 ] │ [45] │ │
│ │ 🔄 Refit Peak │ [✓] │ 1332.49±0.05 │ [ 2664.88 ] [🔒] │ -0.12 ch  │ [  14.0  ]   │ [ 4.50 ] │ [38] │ │
│ └───────────────┴─────┴──────────────┴──────────────────┴───────────┴──────────────┴──────────┴──────┘ │
├────────────────────────────────────────────────────────────────────────────────────────────────────────┤
│ Live Recalibration Preview: Gain (a1) = 0.499981 | Offset (a0) = -0.04 ch | χ²/ndf = 1.18 (GOOD)       │
├────────────────────────────────────────────────────────────────────────────────────────────────────────┤
│ [🔄 Redraw Canvas]  [👁️ Minimize to View Canvas]   [✅ Apply Adjusted Fit]  [⚠️ Force Accept]  [Done]   │
└────────────────────────────────────────────────────────────────────────────────────────────────────────┘
```

#### The Live Floating Canvas HUD Inspector (`QZoomHUD`)
During intervention, NuTrackN automatically activates the **Floating Canvas HUD Inspector** (`QZoomHUD`), projecting a real-time, high-magnification peak fit window ($360 \times 230\text{ px}$) directly over the workspace:

- **Instant Parameter Feedback**: Changing any parameter (Centroid, FWHM, Window $\pm\text{ch}$, Baseline) or clicking **🔄 Refit Peak** instantly re-samples and updates the HUD's zoomed spectrum histogram, Gaussian fit curve (orange), chord-SNIP background baseline (dashed line), and centroid reticle marker.
- **Dedicated Anchor Identity & Fit Badge**: The top bar provides a collision-proof dual-zone header displaying the anchor identity (`🔍 Anchor Peak #5 (1054.3 keV)`) on the left and a compact goodness-of-fit badge (`FWHM 4.6 ch • χ² 1.12`) on the right. A subheader readout provides real-time channel coordinate, calibrated energy, and peak counts (`Ch 2107 (1054.13 keV) | 54 cts`).
- **Row & Main-Window Selection**: Clicking any row or cell in the intervention table immediately switches the HUD focus to that peak. Selecting anchor lines in the main Run-by-Run Manager's anchor table also previews the peak on the HUD when a spectrum is active on the ROOT canvas.
- **Non-Intrusive Smart Positioning**: The HUD utilizes `Qt::ToolTip | Qt::FramelessWindowHint` with `Qt::WA_ShowWithoutActivating` so it never steals keyboard focus while you type values into spinboxes. It automatically positions itself adjacent to the intervention dialog (flipping left if near screen borders) and tracks along when the dialog is moved or resized.
- **Peek Mode & Automatic Cleanup**: Clicking **👁️ Minimize to View Canvas** hides the HUD temporarily so you can view the entire ROOT canvas unobstructed; restoring the dialog re-displays the HUD. Upon accepting or canceling intervention, the HUD cleanly hides and restores its default AutoFit Target mode.

#### Table Controls & Calibration Actions
- **Shift Indicator Badge ($\Delta\text{ch}$)**: Shows the real-time difference between the current centroid and nominal position ($c - c_0$). Color-coded green ($< 2$ ch), orange ($2 - 5$ ch), and red ($> 5$ ch).
- **Search & Fit Window ($\pm\Delta\text{ch}$)**: Sets the exact half-window around the centroid used for baseline sampling and Gaussian fitting.
- **Parameter Locking (`FitFixedParams`)**: Click **[🔓 / 🔒]** next to Centroid, FWHM, or Baseline to lock that parameter during refitting while allowing other free parameters to adjust.
- **Live Recalibration Preview**: Instantly recalculates the energy calibration polynomial, residual deviation $s_{\text{res}}$, and calibration line $\chi^2/\text{ndf}$ across all checked anchor lines.
- **Action Buttons**:
  - **✅ Apply Adjusted Fit (Mark GOOD)**: Saves the tuned parameters and recomputed calibration into the detector trajectory and updates the matrix cell to green.
  - **⚠️ Force Accept As-Is**: Overrides strict $\chi^2$ cutoff thresholds, adopting the current parameters and marking the run as good.
  - **❌ Reject (Make it FAIL)**: Discards the run as an unrecoverable failure and sets matrix status to red.

### 8.6 High-Statistics Chunking & Hardware Jump-Aware Smoothing
When analyzing low-cross-section transitions or short beam runs, individual run spectra may lack sufficient counting statistics for stable peak fitting. NuTrackN provides a two-stage Pass 2 refinement system:

#### 1. Hardware Jump Boundary Detection
Hardware gain jumps (e.g., preamplifier resetting, high-voltage adjustments, or NIM crate thermal steps) produce abrupt gain discontinuities. NuTrackN automatically identifies these steps:
- **Cut (`%`)**: Configurable threshold (default `0.035 %`, corresponding to $|\Delta a_1| / a_1 \ge 0.00035$ or $\sim 1.4$ channels at channel 4000).
- Runs separated by jumps greater than this cut are partitioned into distinct, isolated segments. Neither chunking nor smoothing is permitted to cross jump boundaries, preserving true physical gain shifts.

#### 2. Pass 2 Raw Spectrum Chunking
Clicking **⚡ Re-Calibrate with Chunks** groups consecutive runs within each jump-bounded segment into chunks of size $K$ (configured via **Chunk: [ K ] runs**):
- **Raw Histogram Summing**: The engine accumulates raw spectra channel-by-channel across the chunk runs, multiplying peak statistics by $K$ and reducing statistical centroid variance by $\sqrt{K}$.
- **Chunk Max $\chi^2$ Cutoff**: Because Poisson uncertainty $\sigma = \sqrt{N}$ increases the reduced $\chi^2/\text{ndf}$ for high-count composites (e.g. from $\sim 2$ up to $\sim 15 - 30$ despite sub-channel centroid accuracy), a dedicated **Chunk Max $\chi^2$** spinbox (default `25.0`) prevents false rejections of high-statistics chunk fits.
- **Linear Center-Interpolation**: Fitted calibration parameters from chunk centers are smoothly interpolated across the constituent runs, eliminating non-physical staircase steps.
- **Chunk Intervention**: If a chunk composite fit fails or exceeds the cutoff, its runs are flagged as `INTERVENE` (orange). Double-clicking any constituent run opens the intervention dialog directly on the composite chunk spectrum, and applying or force-accepting the fit synchronously calibrates all runs in that chunk.

#### 3. Moving Window Smoothing (`Smooth a1:`)
To eliminate residual statistical jitter while preserving the underlying continuous gain drift:
- Check **Smooth a1:** in the inspector bar and select the moving average **Window** (e.g., 3 to 31 runs, odd).
- With **Preserve Jumps** enabled, smoothing applies a Gaussian-weighted moving filter strictly within continuous hardware segments, stopping dead at jump boundaries.
- The drift inspection canvas live-renders both the raw Pass 1 gain points (faint green) and the finalized/smoothed chunk trajectory (solid gold curve). Both `.cal` and `.ucal` exports automatically incorporate the smoothed parameters when this option is checked.

### 8.7 Export Formats: Legacy GASP .cal vs. Extended Multi-Order .ucal
Once all runs are validated, export calibrations locally or directly to a remote SSH directory:
1. **Legacy GASP Format (`.cal`)**:
   Standard GASPware / Xtrackn / GSORT format (can be exported as a combined file or per-run `.cal` files):
   ```text
   ! GASP Format Calibration File
   ! Run    Det    a0 (keV)       a1 (keV/ch)
   1        1      -0.512400      0.499821
   2        1      -0.511850      0.499834
   ```
2. **Extended Multi-Order Uncertainty Format (`.ucal`)**:
   Fixed-column tabular ASCII record containing the polynomial order (`NCoeff`), coefficients ($a_0, a_1, a_2$), parameter uncertainties ($\sigma_{a_0}, \sigma_{a_1}, \sigma_{a_2}$), intercept-slope covariance $\text{cov}(a_0, a_1)$, residual standard error $s_{\text{res}}$ (in keV), reduced $\chi^2/\text{NDF}$, and convergence status string (see [Section 15.2](#152-file-format-specifications) for the exact column schema).

---

## 9. 2D Coincidence Matrix Analysis

### 9.1 Foundations of Gamma-Gamma Coincidence Matrices
In experimental nuclear decay and heavy-ion reaction studies, detector arrays record pairs of gamma rays detected in prompt coincidence ($\Delta t < 20\text{ ns}$). These events form a 2D matrix $M(E_1, E_2)$ where each cell $(i, j)$ represents the number of coincidence events between channel $i$ and channel $j$.

NuTrackN reads both raw and symmetrized compressed coincidence matrices (`.cmat` and `.mat` formats).

### 9.2 Inspecting Matrices (`Q` & `MatrixDialog`)
- **`Q`**: Displays the **Total Projection** of the active compressed matrix onto the 1D canvas:
  $$P_{total}(E_2) = \sum_{E_1} M(E_1, E_2)$$
- Click the **`CM`** button or press **`DQ`** to open the 2D Matrix Inspector.

### 9.3 Coincidence Gating (`CW`) & Background Subtraction (`DW`)
To isolate gamma cascades feeding or depopulating a specific nuclear level:
1. Place coincidence **Gate Markers** (**`W`**) defining the energy window $[E_{gate\_min}, E_{gate\_max}]$ across the gating photopeak.
2. Press **`CW`** (Coincidence Window cut): NuTrackN slices through the 2D matrix:
   $$S_{gate}(E_2) = \sum_{E_1 = E_{gate\_min}}^{E_{gate\_max}} M(E_1, E_2)$$
3. **Background-Subtracted Gated Spectra (`DW`)**:
   Place background slices on both sides of the gating peak. NuTrackN computes the net coincidence spectrum:
   $$S_{net}(E_2) = S_{gate}(E_2) - \frac{A_{gate}}{A_{bg}} \cdot S_{bg}(E_2)$$
   completely eliminating random Compton coincidences and cleanly revealing the true coincident cascade.

*(TODO — Chapter 9: Document the three coincidence background subtraction modes (**Normal**, **Auto**, and **Common / Projection**), the **Correction Factor** (Common) and the Auto settings in detail when revising Chapter 9.)*

> [!WARNING]
> **Auto background: needs to be checked and improved.** The **Auto** mode is a faithful port of legacy Xtrackn's automatic background: the cut's own continuum (Xtrackn's `autobgmin` filter, with its smoothing window, slope and iterations, defaults 2 / 0.1 / 2), plus the coincidences of the background under the gates estimated from the projections, plus Xtrackn's repair of significantly negative channels. It reproduces Xtrackn exactly, including its single-precision arithmetic. The method itself has not been validated: its statistical weights use undocumented constants, the under-gate correction assumes the background's coincidence spectrum looks like the total projection, and the negative-channel repair alters the data rather than estimating background (it can raise small peak areas slightly). Check Auto results against **Normal** background gates before relying on them. A validation on real matrices (known coincident and non-coincident lines) and a better method are planned.

---

## 10. Scripting, Macros & Automation

### 10.1 Graphical Interface Focus & Terminal Status Notice

> [!IMPORTANT]
> **Terminal & Batch Operation Notice:**  
> NuTrackN's development currently focuses on intuitive, user-friendly graphical dialog windows, interactive canvas controls, and real-time visual feedback. Consequently, **program operation through the terminal (either the system terminal / stdin or typing into the in-built bottom console) is not currently functional for command input.**
> 
> The in-built console at the bottom of the canvas operates exclusively as a **read-only output logger**, streaming calculation reports, marker moment tables, fit parameters, and command lists.
> 
> Full program operation through the terminal and headless batch execution (processing spectra and calibration pipelines with no GUI) will be the topic of a subsequent upgrade.

In the current release, automation and command sequencing are performed either via:
1. **Interactive Spectrum Canvas Hotkeys**: Executing single- and two-character command tokens directly on the active canvas (e.g., `L`, `CI`, `CJ`, `AG`, `E`, `FX`, `K`, `AK`, `AR`).
2. **The Macro Manager Dialog (`DM`)**: Storing, configuring, cycling, and executing multi-token automation sequences across slots `0` through `9`.

### 10.2 Supported Automation Tokens & Command Strings
Command strings configured in the **Macro Manager (`DM`)** accept authentic Xtrackn tokens separated by spaces, commas, or semicolons (e.g., `*1; FF; CP; CJ` or `FX; FY; L; =`):
- **Batch Stepping & Spectrum Navigation Tokens**:
    - **`*1` / `N+`**: Step to the next detector / spectrum index in a linked/chained file (preset to Macro key **`1`**).
    - **`*2` / `N-`**: Step to the previous detector / spectrum index in a linked/chained file (preset to Macro key **`2`**).
    - **`*3` / `R+` / `NR`**: Step to the next experimental run (preset to Macro key **`3`**).
    - **`*4` / `R-` / `PR`**: Step to the previous experimental run (preset to Macro key **`4`**).
- **Fitting & Analysis Tokens**:
    - **`CB`**: Fit linear background across active `B` markers.
    - **`CI` / `CJ`**: Integrate spectrum region (CI without background, CJ with linear background subtraction).
    - **`AG` / `AJ`**: Execute automatic Gaussian peak fit or automatic ROI integration at the cursor.
    - **`CP` / `MP` / `ZP`**: Execute automated peak search (`CP`), show peak labels (`MP`), or clear peak markers (`ZP`).
    - **`AT`**: Recalibrate the active spectrum with AK + DT, no dialogs ([Section 7.7](#77-unattended-recalibration-at--batch-trackfit-ct)).
    - **`OR` / `DR` / `SSH`**: Open the Remote Data / SSH Session Manager.
- **Nested Macro Calls**: Including a digit `0`–`9` inside a command string invokes that sub-macro (up to a recursion depth of 10).

### 10.3 Numeric Macros (0 through 9) & Repetition Cycles
Assign frequently repeated command sequences to slots `0` through `9`:
- **`0..9`**: Execute stored macro `n` **once** (`1x`).
- **`D` + `0..9`**: Define a macro sequence interactively (e.g., `D1` followed by `*1; FF; CP; CJ`).
- **`C` + `0..9`**: Cycle stored macro `n` in a loop for `#Cicli` iterations (prompts for cycle count if not preset).
- **`M` + `0..9`**: Print the stored macro string and default cycle count in the output console.
- **`Z` + `0..9`**: Clear macro `n`.

### 10.4 The Macro Manager Dialog (`DM`)
Press **`DM`** (or click the **Macros** button) to open the graphical Macro Manager (`Automatic Command Strings & Macros (Block 4)`):

```
┌──────────────────────────────────────────────────────────────────────────────────────┐
│                 Automatic Command Strings & Macros (Block 4)                         │
├──────┬────────────────────┬────────┬──────────────────────┬──────────────────────────┤
│ Slot │ Command String     │ Cycles │ Description / Note   │ Actions                  │
├──────┼────────────────────┼────────┼──────────────────────┼──────────────────────────┤
│  #0  │ CP; CG;            │   1    │ Auto-find & fit peak │ [Run (1x)] [Cycle] [Clear]│
│  #1  │ *1; CI; DF;        │  24    │ Integrate all dets   │ [Run (1x)] [Cycle] [Clear]│
│  #2  │ FX; FY; =;         │   1    │ Reset full display   │ [Run (1x)] [Cycle] [Clear]│
│ ...  │ ...                │  ...   │ ...                  │ [Run (1x)] [Cycle] [Clear]│
├──────┴────────────────────┴────────┴──────────────────────┴──────────────────────────┤
│ [ Load from File... ] [ Save to File... ]                 [ Apply ]  [ OK ]  [ Close ]│
└──────────────────────────────────────────────────────────────────────────────────────┘
```

- Configure sequence strings, repetition loop counts (`1`–`10000`), and laboratory notes for all 10 slots (`#0`–`#9`), with an embedded **Command Syntax & Tokens Reference** cheat sheet at the bottom of the dialog.
- Click **[Run (1x)]** to execute a slot once, **[Cycle]** to run it for the configured number of cycles, or **[Clear]** to erase the slot.

### 10.5 Saving, Loading & Distributing Macro Files (`.mac`)
Click **Save to File...** or **Load from File...** (supporting both local disk and remote SSH directories via `NuFileDialog`) to export or import all macro definitions as a pipe-delimited `.mac` file (`ID|COMMAND_STRING|CYCLES|DESCRIPTION`; see [Section 15.2](#152-file-format-specifications)). Share standardized analysis scripts across research groups to ensure reproducible data reductions.

---

## 11. Aesthetic Customization & Theme Management

### 11.1 Built-in Themes
Click the **Design** button in the lower toolbar to open the Appearance Manager:
1. **Modern Dark (Deep Space Cyan)**: Sleek Obsidian/Navy dark mode (`#0f172a`), DejaVu Sans typography, neon cyan accents, and high-visibility pastel spectrum curves. Optimized for dark experimental control rooms.
2. **Modern Light (Crisp Clean)**: Pristine slate-light surface (`#f1f5f9`), white canvas background, and publication-ready dark curves.
3. **Classic (Legacy Xtrackn)**: Authentic slate-gray UI (`#708090`), Times New Roman typography, high-contrast cyan output console, and classic primary spectrum colors.

### 11.2 Customizing Palette Colors, Gridlines & Typography
- **Spectrum Curves**: Customize individual foreground colors and line thicknesses for Buffers 1 through 9.
- **Marker Colors**: Independently configure colors for Background (`B`), Integral (`I`), Range (`R`), Gauss (`G`), and Gate (`W`) markers.
- **Typography**: Select system fonts and point sizes for canvas readouts, status bars, and dialogs.

### 11.3 Theme Import and Export (`.nugasp-theme`)
- **Export Theme**: Click **`Export Theme...`** to save your customized color palette, fonts, and UI tokens into a portable `.nugasp-theme` JSON file.
- **Import Theme**: Click **`Import Theme...`** to load a colleague's custom theme file.

---

## 12. Diagnostic Logging, Output Console & Log Management

NuTrackN maintains two complementary forms of logging with distinct purposes:
- **Physics Calculation Report Logging (`DF` / `ZF`)**: Appends formatted tabular results (timestamps, centroids, FWHM values, gross/net peak areas, and statistical uncertainties) for integrations and fits to a user-selected analysis file (see [Section 5.5](#55-output-report-logging)).
- **Diagnostic & Session Logging (This Chapter)**: Records application lifecycle events, spectrum and matrix loading, detector/run stepping, SSH/SFTP network activity, macro execution traces, warnings, and errors across the in-built console, system terminal, and per-session disk log files.

### 12.1 Three-Tier Logging Architecture (Console, Terminal & Disk)
Diagnostic messages are dispatched through a centralized, mutex-synchronized logging engine (`CommandPrompt`) to three output sinks simultaneously, balancing an uncluttered workspace against complete post-mortem traceability:

1. **In-Built Output Console**: The scrollable, read-only panel (`max 10,000 lines`) located directly beneath the bottom toolbar. Its typography and colors automatically follow your active theme (Chapter 11). As noted in [Section 10.1](#101-graphical-interface-focus--terminal-status-notice), this panel does not accept typed command input.
2. **System Terminal (`stdout` / `stderr`)**: Active whenever NuTrackN is launched from a terminal emulator. `Info` events print to `stdout`, while `Warning` and `Error` messages print to `stderr`.
3. **Per-Session Local Disk Log File**: Enabled by default. Every log entry across **all four severity levels** is written immediately in UTF-8 with millisecond precision and flushed on every line for crash resilience.

To keep the interactive workspace clean while still capturing deep diagnostics when needed, each severity level routes differently across the three sinks:

| Severity Level | In-Built Console | System Terminal | Local Disk Log (`Tag`) | Typical Events Recorded |
| :--- | :--- | :--- | :--- | :--- |
| **`Debug`** | No | No | Yes (`[DEBUG]`) | SSH connection steps & key-probe traces, `ssh-agent` fallback, passphrase retry details, SFTP cache hits, background batch run downloads, `NuFileDialog` directory switches & selected paths, `SpectrumImportDialog` auto-detection details, cancelled open/import dialogs, and `"Executing Macro #N"` dispatch notices |
| **`Info`** | Yes | `stdout` | Yes (`[INFO ]`) | Minimal high-signal operational milestones: SSH `Connected` / `Disconnected` / `[SSH Test] Verified`, saved or deleted SSH profiles, actual SFTP file downloads/uploads and remote directory creation, `[Spectrum] Loaded ...` summaries, detector (`*1`/`*2`) & run (`*3`/`*4`) stepping updates, and manual log cleanup summaries |
| **`Warning`** | Yes | `stderr` | Yes (`[WARN ]`) | Non-fatal conditions: missing SSH host or username fields, cancelled key-passphrase prompts or SFTP downloads, remote tab selection while offline, or stepping when no spectrum is loaded |
| **`Error`** | Yes | `stderr` | Yes (`[ERROR]`) | Actionable failures: SSH/SFTP authentication, directory, or transfer errors; unreadable spectrum or matrix files; and failed local directory creation |

#### Message Formatting & Thread Safety
- **In-Built Console & System Terminal**: Uses compact, plain-ASCII tags without timestamps so calculation results and live readouts stay easy to scan:
  - `Info`: `[Source] <message>`
  - `Warning`: `[Source] WARNING: <message>`
  - `Error`: `[Source] ERROR: <message>`
- **Local Disk Log**: Prepends a millisecond timestamp and fixed-width severity column:
  `[YYYY-MM-DD HH:MM:SS.mmm] [LEVEL] [Source] <message>`
- **Common Source Tags**: `[SSH]`, `[SSH Test]`, `[SFTP]`, `[Spectrum]`, `[OpenSpectrum]`, `[Export]`, `[Matrix]`, `[OpenMatrix]`, `[FileDialog]`, `[Macro]`, and `[Log]`.
- **Thread-Safe Dispatch**: Background worker threads (such as multi-run batch SFTP downloads) write safely under an internal I/O mutex (`s_logIOMutex`) and marshal in-built console updates onto the main GUI thread via queued Qt events (`Qt::QueuedConnection`).

---

### 12.2 Single-Line Console Coalescing (Detector & Run Stepping)
When stepping rapidly through multi-detector arrays (`1` / `2`, `*1` / `*2`) or long in-beam run sequences (`3` / `4`, `*3` / `*4`), appending a separate line per keypress would quickly bury prior integration areas, fit centroids, and calibration outputs.

To keep the workspace scannable, NuTrackN enables **single-line in-place coalescing** exclusively inside the **in-built output console**:
- **Detector Stepping Group (`step_spectrum`)**: Consecutive `*1`/`*2` actions replace the last line of the in-built console in place (for example, updating `[Spectrum] Loaded run042.spe#5 (6/64, 4096 ch)` directly to `#6`, `#7`, etc., or boundary notices such as `Already at first spectrum (1/64).`).
- **Run Stepping Group (`step_run`)**: Consecutive `*3`/`*4` actions update their single status line in place (for example, `[Spectrum] Loaded run run043.spe#5 (run 43/120, 4096 ch, remote)` or matrix run switches). Routine per-run SFTP downloads during `*3`/`*4` stepping log at `Debug` level (`quietSuccess`), and `"Executing Macro #N"` notices also route to `Debug`, ensuring an unbroken single-line readout when pressing `1`–`4`.
- **Full Terminal & Disk Preservation**: Coalescing applies **only** to the visual in-built console widget. Both the **system terminal** and the **local disk log** always retain every line chronologically and never overwrite previous entries.
- **Automatic Streak Reset**: Switching between detector stepping and run stepping, triggering any warning or error, or running another command (`CI`, `CJ`, `CG`, `AK`, etc.) automatically closes the coalesce streak so subsequent messages appear on a fresh line.

---

### 12.3 Per-Session Local Disk Logs & Privacy Policy
NuTrackN automatically opens a fresh session log at application launch and seals it upon exit:
- **Session Lifecycle & Crash Safety**: Startup writes a header banner (`=== NuTrackN session started (YYYY-MM-DD HH:MM:SS, PID <pid>) ===`), every line is immediately flushed to disk (`flush()`), and clean exit writes `=== NuTrackN session ended (YYYY-MM-DD HH:MM:SS) ===`. Even if an unexpected crash occurs, all log entries emitted up to that moment are preserved on disk.
- **Per-Session Filename Convention**:
  `nutrackn_YYYYMMDD_HHMMSS_<pid>.log` (appending `_2`, `_3`, ... only if a name collision occurs within the same second). Including the OS process ID (`PID`) allows multiple NuTrackN instances to run concurrently without file contention.
- **Default Log Directories**:
  - **Linux**: `~/.local/share/NuGASP/NuTrackN/logs/`
  - **macOS**: `~/Library/Application Support/NuGASP/NuTrackN/logs/`

> [!IMPORTANT]
> **Local-Only Storage & Credential Privacy:**
> - **Always Stored Locally (Never Over SSH)**: Even when analyzing spectra directly from a remote acquisition workstation via SSH/SFTP, diagnostic logs are written strictly to the **local computer**. Keeping logs local guarantees that SSH connection or network failures are still captured, eliminates per-line SFTP latency, and avoids cluttering shared DAQ servers.
> - **No Secrets Logged**: SSH account passwords and private-key passphrases are **never** written to the terminal, in-built console, or disk log. When probing an encrypted SSH private key prior to showing the passphrase dialog, initial probe attempts are logged silently at `Debug` level and only surface as `Warning`/`Error` if you cancel the prompt or authentication fails.

---

### 12.4 The Log Settings & Cleanup Dialog (`LOG` Button)
Click the **`LOG`** button in the bottom-right utility bar—located directly between **`MAC`** and **`?`** above the output console—to open **Diagnostic Log Settings & Cleanup**:

```text
┌──────────────────────────────────────────────────────────────────────┐
│                 Diagnostic Log Settings & Cleanup                    │
├──────────────────────────────────────────────────────────────────────┤
│ Session Log Status                                                   │
│   Active Session Log: nutrackn_20261120_101500_48210.log   [Open Folder]
│   Folder Usage: 12 log file(s) (11 archived), 184.6 KB total         │
├──────────────────────────────────────────────────────────────────────┤
│ Local Disk Logging                                                   │
│   [x] Write full timestamped diagnostic logs to local disk           │
│   Log Folder: [ ~/.local/share/NuGASP/NuTrackN/logs ] [Browse...] [Default]
├──────────────────────────────────────────────────────────────────────┤
│ Retention & Pruning                                                  │
│   [ ] Automatically prune old logs on startup                        │
│   [x] Keep at most:          [  20 files ]                           │
│   [ ] Delete logs older than: [  30 days  ]                           │
│   [ Prune by Rules Now ]   [ Clear All Old Logs ]                    │
│   Note: Only NuTrackN session files (nutrackn_*.log) are managed;    │
│   the active session log is always preserved.                        │
├──────────────────────────────────────────────────────────────────────┤
│                                         [ Cancel ]  [ Save & Close ] │
└──────────────────────────────────────────────────────────────────────┘
```

- **Session Log Status**: Displays the active session filename (or `Disabled (disk logging off)`), total and archived session log counts, combined disk usage, and **`Open Folder`** to launch your system file manager directly inside the configured directory.
- **Local Disk Logging**: Toggle disk logging on or off, choose any custom local folder via **`Browse...`**, or restore the platform default with **`Default`**. When you click **`Save & Close`**, any folder or enablement change takes effect immediately—cleanly closing the previous log file and opening a new session file in the updated directory—and persists across restarts in NuTrackN's `Logging` preferences (`QSettings("NuGASP", "NuTrackN")`).
- **Retention & Auto-Pruning**:
  - **`Automatically prune old logs on startup`** is **Off by default**: session logs are retained indefinitely unless you opt in to automatic cleanup or prune manually.
  - Configure **`Keep at most`** (`1`–`1000` files, default `20`, active session log included in the cap) and/or **`Delete logs older than`** (`1`–`3650` days, default `30`). When both rules are checked, any archived log exceeding either limit is eligible for deletion.
- **Manual Cleanup Controls**:
  - **`Prune by Rules Now`**: Applies whichever count/age rules are currently checked immediately—even when startup auto-pruning is disabled—showing the exact number of matching archived files and bytes to be freed for confirmation before deletion.
  - **`Clear All Old Logs`**: Deletes every archived session log in the selected folder after a confirmation prompt.
- **Strict Cleanup Safety Guard**: Both automated and manual pruning operate exclusively on files matching the exact NuTrackN session filename pattern (`^nutrackn_\d{8}_\d{6}(_\d+)*\.log$`) and **always preserve the currently active session log**. Other files stored in the same directory are never modified or deleted.

---

### 12.5 Diagnostic Log Format & Troubleshooting Workflow
Below is an excerpt from a typical session log recorded while connecting to a remote DAQ host, stepping across detector spectra, running a macro, and disconnecting:

```text
=== NuTrackN session started (2026-11-20 10:15:02, PID 48210) ===
[2026-11-20 10:15:08.114] [DEBUG] [SSH] Connecting to daq@192.168.10.42:22 (Key)...
[2026-11-20 10:15:08.392] [DEBUG] [SSH] Key file '/home/user/.ssh/id_ed25519' declined; authenticated via ssh-agent.
[2026-11-20 10:15:08.455] [INFO ] [SSH] Connected to daq@192.168.10.42:22 (Key) in 341 ms.
[2026-11-20 10:15:11.004] [DEBUG] [OpenSpectrum] Switched to Remote: daq@192.168.10.42 (/data/exp2026).
[2026-11-20 10:15:14.220] [INFO ] [SFTP] Downloaded '/data/exp2026/run042.spe' (1.00 MB in 84 ms).
[2026-11-20 10:15:14.241] [INFO ] [Spectrum] Loaded run042.spe#0 (1 of 64, 4096 ch, GASP .spe (4B int)) (remote: /data/exp2026/run042.spe)
[2026-11-20 10:15:16.105] [DEBUG] [Macro] Executing Macro #1: "*1"
[2026-11-20 10:15:16.108] [INFO ] [Spectrum] Loaded run042.spe#1 (2/64, 4096 ch)
[2026-11-20 10:15:16.412] [DEBUG] [Macro] Executing Macro #1: "*1"
[2026-11-20 10:15:16.415] [INFO ] [Spectrum] Loaded run042.spe#2 (3/64, 4096 ch)
[2026-11-20 10:18:40.719] [WARN ] [SFTP] Download cancelled for '/data/exp2026/run099.spe'.
[2026-11-20 10:22:03.901] [INFO ] [SSH] Disconnected from daq@192.168.10.42:22.
=== NuTrackN session ended (2026-11-20 10:22:04) ===
```

> [!TIP]
> **Reporting SSH, Import, or Analysis Issues:**  
> If you encounter an unexpected file-format failure or SSH authentication error during an experiment, click **`LOG`** → **`Open Folder`** and attach the matching `nutrackn_*.log` session file to your bug report. The `[DEBUG]` entries provide exact timestamps, file paths, and handshake steps without exposing any passwords or key passphrases.

---

## 13. End-to-End Analysis Cookbook Workflows

### 13.1 Deconvoluting an Overlapping Multiplet (`R` → `G` → `CV`)
Please write me

### 13.2 Batch Integrating Across Detectors with a Macro (`*1` + `CJ`)
Please write me

### 13.3 Correcting Gain Drift Across 100+ In-Beam Runs (`AR`)
Please write me

---

## 14. Troubleshooting & Frequently Asked Questions (FAQ)

### 14.1 Zoom & Marker Placement Issues (`E`, `CI`, `CJ`)
Please write me

### 14.2 Resolving `INTERVENE` and `FAILED` States in Run-by-Run Alignment
Please write me

### 14.3 Low-Statistics Peak Fitting & Baseline Instabilities
Please write me

---

## 15. Appendices & Technical Specifications

### 15.1 Master Keyboard Command & Shortcut Reference

#### 📂 File, Buffer & Run/Detector Stepping Operations
| Key / Command | Action | Description |
| :--- | :--- | :--- |
| **`N`** | **Open Spectrum Dialog** | Open the spectrum file dialog (`NuFileDialog`) |
| **`1` (Macro 1 / `*1`)** | **Next Spectrum / Det** | Advance to next spectrum / detector index in linked/chained file |
| **`2` (Macro 2 / `*2`)** | **Prev Spectrum / Det** | Step to previous spectrum / detector index in linked/chained file |
| **`3` (Macro 3 / `*3`)** | **Next Run** | Increment to next experimental acquisition run file |
| **`4` (Macro 4 / `*4`)** | **Previous Run** | Decrement to previous experimental acquisition run file |
| **`# +` (Toolbar)** | **Next Spectrum / Run** | Left-click: next detector (`*1`); Right-click: next run (`*3`); Ctrl: Macro 1 / 3 |
| **`#-` (Toolbar)** | **Prev Spectrum / Run** | Left-click: prev detector (`*2`); Right-click: prev run (`*4`); Ctrl: Macro 2 / 4 |
| **`OR` / `DR` / `SSH`** | **Remote Data (SSH)** | Open Remote Data Acquisition & SSH Session Manager |
| **`OS`** | **Output Spectrum** | Open Export Spectrum dialog (`Write` button; binary or ASCII `10I9`) |
| **`O=`** | **Output Plot** | Generate vector PostScript / PDF of current view |
| **`Ctrl + →`** | **Add Column** | Add an additional spectrum display column to canvas |
| **`Ctrl + ←`** | **Delete Column** | Remove last spectrum display column from canvas |
| **`Ctrl + ↑`** | **Add Row** | Add an additional spectrum display row |
| **`Ctrl + ↓`** | **Delete Row** | Remove last spectrum display row |

#### 🔍 Canvas Navigation & Scaling
| Key / Command | Action | Description |
| :--- | :--- | :--- |
| **`L`** | **Lin / Log Scale** | Toggle vertical axis between Linear and Logarithmic |
| **`E`** | **Expand / Zoom** | Zoom view to region between the last two `Spacebar` markers |
| **`X`** | **Expand at Cursor** | Zoom in centered at current mouse cursor position |
| **`P`** | **Go To Energy / Ch** | Prompt for an energy (or channel) and center the horizontal zoom window there |
| **`FF` / `FS`** | **Full Display** | Reset view to full spectrum range (`FX` + `FY`) |
| **`FX`** | **Full X Range** | Reset horizontal axis to full energy/channel range |
| **`FY`** | **Full Y Range** | Reset vertical axis to visible maximum with headroom |
| **`<` / `>`** | **Pan Left / Right** | Shift visible spectrum window 75% to left or right |
| **`=`** | **Redraw / Refresh** | Refresh canvas display and clear temporary lines |
| **`FO` / `FU`** | **Set Y-Max / Y-Min** | Set vertical maximum or minimum to cursor count level |
| **`SX` / `SY`** | **Same X / Y Scale** | Synchronize X or Y axis range across all sub-windows |
| **`MZ`** | **Mark Zero** | Draw visual reference line at zero counts |

#### 📍 Markers & ROI Analysis
| Key / Command | Action | Description |
| :--- | :--- | :--- |
| **`Spacebar`** | **Set Marker** | Place generic analysis/zoom marker at mouse pointer |
| **`B`** | **Background Marker** | Place background boundary marker (`Blue`, in pairs) |
| **`I`** | **Integral Marker** | Place peak integration boundary marker (`Yellow`, in pairs) |
| **`R`** | **Fit Range Marker** | Place Gaussian fitting range boundary marker (`Orange`) |
| **`G`** | **Gauss Marker** | Place Gaussian peak centroid marker (`Pink`) |
| **`W`** | **Gate Marker** | Place coincidence energy gate marker (`Purple`) |
| **`[` / `]`** | **Left / Right ROI** | Convenient left and right boundary placement |
| **`ZA`** | **Clear All Markers** | Delete all active markers across the canvas |
| **`ZB` / `ZI`** | **Clear Bg / Int** | Delete only background (`B`) or integral (`I`) markers |
| **`ZR` / `ZG` / `ZW`** | **Clear Fit / Gate** | Delete only range (`R`), Gaussian (`G`), or gate (`W`) markers |
| **`ZJ` / `ZV`** | **Clear Auto / Multi** | Delete auto-integration (`AJ`) or multi-fit (`CV`) markers |
| **`CB`** | **Fit Background** | Fit least-squares linear background across `B` marker pairs |
| **`CI`** | **Integrate (No Bg)** | Calculate gross area between `I` marker pairs (raw sum) |
| **`CJ`** | **Integrate (With Bg)** | Calculate net peak area, centroid & FWHM with linear bg subtraction |
| **`AJ`** | **Auto Integrate** | Automatically integrate peak under cursor with local background |
| **`DF` / `ZF`** | **Open / Close Log** | Designate or close output report logfile |

#### ⚡ Calibration & Peak Fitting
| Key / Command | Action | Description |
| :--- | :--- | :--- |
| **`K`** | **2-Point Calibrate** | Fast 2-point calibration using last two markers |
| **`DK`** | **Define Calibration** | Open full polynomial energy calibration dialog |
| **`AK`** | **Auto Calibration** | Pattern-matching linear calibration from a standard source or energy list |
| **`DT`** | **AutoTrace / TrackFit** | Refine a calibration with fitted (coupled) peak centroids and a polynomial |
| **`AT`** | **Auto Recalibrate** | AK + DT on the active spectrum with no dialogs (macro-capable) |
| **`CT`** | **Batch TrackFit (legacy)** | Legacy Xtrackn command, replaced by `AR`: opens the Run-by-Run manager ([Section 8.2](#82-sequence-preparation--anchor-peak-configuration)) |
| **`AR`** | **Run-by-Run Calib** | Automated in-beam drift alignment manager |
| **`DE`** | **Define Efficiency** | Set the efficiency correction of reported peak areas (polynomial or efficiency spectrum) |
| **`CP`** | **Calculate Peaks** | Automated peak search across visible spectrum range |
| **`MP` / `ZP`** | **Show / Clear Peaks** | Display or clear automated peak search (`CP`) annotations |
| **`CG`** | **Gaussian Fit** | Fit symmetric Gaussian peak(s) within range markers |
| **`CV`** | **Gauss + Bg/Step Fit** | Fit single or multi-peak Gaussian + linear or ERFC Compton step background |
| **`AG`** | **Auto Gauss Fit** | Automatically fit Gaussian peak under current cursor position |
| **`DG`** | **Define Peak Width Mode** | Toggle coupled (common $\sigma$) vs. uncoupled (individual $\sigma_i$) peak widths |
| **`+` / `-`** | **Add / Remove Peak** | Add or remove peak centroid from fitting group |

#### 🔲 2D Matrices & Macros
| Key / Command | Action | Description |
| :--- | :--- | :--- |
| **`Q`** | **Matrix Projection** | Display total projection of loaded matrix (`.cmat`) |
| **`CW`** | **Coincidence Cut** | Extract 1D coincidence slice within gate markers `W` |
| **`DW`** | **Define Cut Window** | Set coincidence gate boundaries and background slices |
| **`DQ` / `CM`** | **Matrix Dialog** | Select matrix file and background subtraction scheme |
| **`DM`** | **Macro Manager** | Open Macro & Command String Manager Dialog |
| **`0..9`** | **Run Macro (1x)** | Execute stored command sequence `0..9` once |
| **`D` + `0..9`** | **Define Macro** | Assign command sequence to numeric slot `0..9` |
| **`C` + `0..9`** | **Cycle Macro** | Loop stored command sequence `0..9` for $N$ cycles |
| **`M` + `0..9`** | **Show Macro** | Display stored command sequence in output console |
| **`Z` + `0..9`** | **Clear Macro** | Erase stored macro definition |
| **`LOG` (Toolbar)** | **Log Settings** | Open Diagnostic Log Settings, folder stats, retention rules & cleanup |
| **`H` / `?` / `F1`** | **Help Dialog** | Open in-app Help and Heritage documentation |

---

### 15.2 File Format Specifications

#### Energy Calibration File (`.mcal`, GASPware multi-detector)
One line per detector: group, detector ID, number of segments, then for each segment the number of coefficients, the coefficients $A_0, A_1, \ldots$ and the segment's upper channel limit. Lines starting with `!`, `#` or `//` are comments.
```text
! GASPware Multi-detector Calibration File
! Format: group detId numSegments [order a0 a1 a2 a3 chMax]...
1 0 1 3 -4.521090e-01 4.998120e-01 1.042100e-07 1000000000
1 1 1 3 -3.870000e-01 5.001310e-01 9.870000e-08 1000000000
```

#### Energy Calibration File (`.cal`, legacy Xtrackn / gsort records)
The same format whether it holds one detector or many, as written by legacy Xtrackn `CT` (`CALnnn.DAT`) and read by gsort `RECAL`: one record per detector (and run), `run det ncoef A0 A1 [A2 A3]`, read list-directed. There are no comment lines: gsort stops reading at the first line it cannot parse. **`DT`** and **`DK`** write the run number from the spectrum's file name (`0` if it has none); the run-by-run export of **`AR`** ([Section 8](#8-in-beam-run-by-run-drift-alignment)) writes the run number of each record, in the legacy fixed columns `(I5,I5,I3,F10.3,F10.6,ES14.6)`.
```text
    0    0  3 -4.52109000e-01  4.99812000e-01  1.04210000e-07
    0    5  3 -3.87000000e-01  5.00131000e-01  9.87000000e-08
```
```text
    1    1  2    -0.512  0.499821
    2    1  2    -0.512  0.499834
```
If a detector appears more than once for the same run (e.g. after an **Append** save), its last entry is used. These two formats are the only calibration files NuTrackN reads.

#### Run-by-Run Extended Uncertainty Calibration File (`.ucal`)
```text
# NuTrackN Extended Uncertainty Calibration File (.ucal)
# Format: Run Det NCoeff a0 a1 a2 sigma_a0 sigma_a1 sigma_a2 cov_a0_a1 s_res(keV) chi2/ndf Status
    1    1  2     -0.5124     0.499821   0.000000e+00     0.01420    0.0000112   0.000000e+00  -1.41200e-07     0.0312     1.142  OK
    2    1  2     -0.5119     0.499834   0.000000e+00     0.01510    0.0000118   0.000000e+00  -1.52300e-07     0.0345     1.205  OK
```

#### Macro File (`.mac`)
```text
# NuTrackN Macro Definitions (Block 4)
# Format: ID|COMMAND_STRING|CYCLES|DESCRIPTION
0|CP; CG|1|Auto-find and fit peak
1|*1; CI; DF|24|Batch integrate across 24 detectors
2|FX; FY; =|1|Reset full display
```

---

### 15.3 Coordinate System & Binning Conventions (0-Indexed Channels)
NuTrackN strictly enforces **0-indexed channel numbering** across all data structures, canvas cursors, HUD inspector readouts, and export routines:
- Channel 0 corresponds to the interval $[-0.5, +0.5)$ in continuous coordinate space.
- A 4096-channel spectrum spans channels $0$ through $4095$ (inclusive).
- When converting channels to energy:
  $$E(ch) = a_0 + a_1 \cdot ch + a_2 \cdot ch^2$$
  the channel value $ch$ evaluated is identical to the discrete MCA bin index.

---

### 15.4 System Requirements & Supported Platforms
- **Linux**: Ubuntu 20.04+, Debian 11+, Fedora 36+, Arch Linux, CentOS/RHEL 8+ (AppImage or Native CMake build).
- **macOS**: not currently supported (see [Section 2.3](#23-macos-not-currently-supported)).
- **Hardware**:
  - Minimum: 2 GB RAM, 1 GHz Dual-Core CPU, $1280 \times 800$ display.
  - Recommended: 8 GB RAM, Quad-Core CPU, OpenGL 3.3+ acceleration, 4K High-DPI display.
