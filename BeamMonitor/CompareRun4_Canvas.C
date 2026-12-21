
// Run4 beam-monitor comparison with CANVASES: LG, Target and TMM, X and Y.
//
// Second version of CompareRun4.C (that file is left untouched). Same input
// graphs, same time-bin matching, same arithmetic-mean normalization and the
// same zero-charge protection, but:
//   - the Y measurements get the same treatment as X (charges and ratios);
//   - X/Y ratios inside the same detector (Target X/Y, TMM X/Y) are added;
//   - Target-TMM differences are made for positions, Target/TMM ratios for sigmas;
//   - everything is DRAWN on TCanvas: 9 runs per canvas (3x3 pads), one
//     multi-page PDF per category + all canvases saved in a ROOT file;
//   - run-level summary canvases (RunID on X) show the run-to-run trends.
//
// // Categories (one PDF each, same run -> pad layout in every PDF so pages can
// // be compared side by side):
// //   ChargeX     normalized LG, Target X, TMM X charge
// //   ChargeY     normalized LG, Target Y, TMM Y charge
// //   RatioX      normalized TMMX/LG, TargetX/LG, TargetX/TMMX
// //   RatioY      normalized TMMY/LG, TargetY/LG, TargetY/TMMY
// //   RatioXY     normalized TargetX/TargetY, TMMX/TMMY (X-Y consistency)
// //   PositionX/Y raw Target and TMM positions
// //   PositionDiff  Target-TMM for X and Y [mm]
// //   SigmaX/Y    raw Target and TMM sigmas
// //   SigmaRatio  raw Target/TMM sigma ratio for X and Y
// //   Summary     per-run means vs RunID (ratios divided by their Run4 median)
// [CHANGE] Each run cell is now split like a "data + pull" plot: TOP panel with
// the detectors overlaid, BOTTOM panel with their comparison, same time axis.
// Categories (one PDF each; only runs with data in that category are drawn):
//   ChargeX     top: normalized LG, Target X, TMM X
//               bottom: normalized TMMX/LG, TargetX/LG, TargetX/TMMX
//   ChargeY     top: normalized LG, Target Y, TMM Y
//               bottom: normalized TMMY/LG, TargetY/LG, TargetY/TMMY
//   ChargeXY    top: normalized Target X/Y, TMM X/Y charges
//               bottom: normalized TargetX/TargetY, TMMX/TMMY (X-Y consistency)
//   PositionX/Y top: raw Target and TMM positions; bottom: Target-TMM [mm]
//   SigmaX/Y    top: raw Target and TMM sigmas;    bottom: raw Target/TMM
//   Summary     per-run means vs RunID (ratios divided by their Run4 median)
// [CHANGE] RunLevel  TMM WHOLE-RUN values (AnalysisTMM_v1 RunLevel/ TParameters)
//               vs the per-run average over time bins; Target/LG always bin averages
//
// Zero-charge rule (as in CompareRun4.C): when one of the two detectors of a
// ratio reads 0 in a matched time bin, the bin is kept as a placeholder at the
// run mean (normalized ratio = 1) with a large error and it is EXCLUDED from
// the mean. Placeholders are drawn with OPEN markers so they are visible.
//
// Output:
//   Comparison_v0_canvases.root           (directories per category)
//   CanvasRun4_v0/Comparison_<Category>.pdf
//
// Execute: root -l -b -q 'CompareRun4_Canvas.C'
// [CHANGE] TMM mode/method are now arguments and the outputs are tagged:
//   Comparison_v0_canvases_<mode>_<method>.root
//   CanvasRun4_v0/<mode>_<method>/Comparison_<Category>.pdf
// Execute: root -l -b -q 'CompareRun4_Canvas.C("Raw","Voigt")'
// All 8 combinations (Raw/Calib_external x 4 methods): ./RunCompareRun4_Canvas.sh
//
// [CHANGE] MICROMEGAS (MM) added (AnalysisMM output, same layout as AnalysisTMM,
// mode Raw only). All positions are in the PADME reference frame, so the
// position differences measure the relative misalignment of the detectors.
//   Front planes L3 (X) and L0 (Y): method MM_FRONT_METHOD (FitSlicesY_GaussianPol0)
//       -> charge (g_ModelChargePerEvent), position (g_Position), sigma (g_Sigma;
//          for GaussianPol0 Sigma == SigmaCore = Gaussian width)
//   Back planes L7 (X) and L4 (Y): POSITION ONLY, from the Projection-X (Direct)
//       procedures, never from the FitSlices/profile fits (not reliable on the
//       back panel): strip-based mean (g_PositionMean, key suffix "b") and
//       charge-weighted mean (g_ChargeWeightedPosition, key suffix "bq").
//       [CHANGE] the background-subtracted *BkgSub versions are used (AnalysisMM),
//       window seeded by the front plane (L7 <- L3, L4 <- L0) and re-centred.
//   TMM width used against the MM: SigmaCore for CORE_SIGMA_METHODS, else Sigma.
// Keys: MMX/MMY = front planes, MMXb/MMYb and MMXbq/MMYbq = back planes.
//   Q_MM<c>, P_MM<c>, P_MM<c>b, P_MM<c>bq, S_MM<c>, R_<num>_<den> (MM pairs added)
//   DM_<a>_<b>  = position a - b [mm]     SRM_<a>_<b> = sigma a / b (raw)
// New PDFs: MM_ChargeX/Y/XY, MM_PositionX/Y, MM_SigmaX/Y (only runs with MM data),
//           Comparison_MM_Summary.pdf, Comparison_MM_RunLevel.pdf.
// [CHANGE] Comparison_RunLevel.pdf: WHOLE-RUN values ONLY (bin averages commented
// out there, they stay in Comparison_Summary.pdf). Pages: PositionX/Y, SigmaX/Y,
// SigmaCoreX/Y, ChargeX/Y (charges + charge ratios), ChargeXY (X/Y ratios).
// [CHANGE] No separate MM PDFs any more: the MM curves are drawn TOGETHER with
// LG, Target and TMM in every PDF (ChargeX/Y/XY, PositionX/Y, SigmaX/Y,
// SigmaCoreX/Y, Summary, RunLevel). MM/TMM sigma ratio: on the SigmaCore pages
// for CORE_SIGMA_METHODS (it uses the TMM core width), on the Sigma pages otherwise.
// Missing MM file or a broken MM analysis (few time bins, invalid whole-run fit)
// is FLAGGED in the log ("FLAG MM") and the run continues with what is there.
// Default configuration is now Calib_external / DoubleGaussian (coherent with MM).
//
// [CHANGE] CONFIGURATION FILE + all MM methods. Every MM front method of
// AnalysisMM can be used (Direct, {Mean,FitSlicesY,SatGaus}_{SingleGaussian,
// GaussianPol0,DoubleGaussian}), like the 4 TMM methods. Macro arguments:
//   CompareRun4_Canvas(tmmMode, tmmMethod, mmMethod, mmBack, configFile)
// mmBack = BkgSub (default) or Plain. configFile (config.txt) overrides any
// USER CONFIGURATION setting (inputs, run selection, outputs, DRAW sections,
// matching/zero-charge thresholds, layout). All combinations, in parallel:
//   ./RunCompareRun4_Canvas.sh [config.txt] [KEY=VALUE ...]
// Outputs: <OUTPUT_ROOT_DIR>/Comparison_v0_canvases_<tag>.root, <PDF_DIR>/<tag>/*.pdf
//   tag = <tmmMode>_<tmmMethod>__MM_<mmMethod>[_Plain][_SigmaCore][_<OUTPUT_TAG>]

#include <TFile.h>
#include <TDirectory.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TGraphAsymmErrors.h>
#include <TMultiGraph.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h> 
#include <TH1D.h> 
#include <TLegend.h>
#include <TLatex.h>
#include <TLine.h>
#include <TAxis.h>
#include <TString.h>
#include <TColor.h>
#include <TStyle.h>
#include <TROOT.h>
#include <TSystem.h>
#include <TParameter.h> // [CHANGE] whole-run TMM values (RunLevel/)

#include <algorithm>
#include <cmath>
#include <cstring> 
#include <ctime>
#include <deque> // [CHANGE] config strings
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// Switch for the TH1 distribution analysis (Dist* PDFs and canvases):
// 0 = all TH1 code commented out, 1 = restore it.
#define DO_TH1_DIST 0

namespace {

// ========================== USER CONFIGURATION ============================
const char* RUN_LIST = "/home/mancinima/BeamMonitorRun4/padme-fw/UserAnalysis/config/run_level_offline_db_2025_full_withTMM.txt";
const char* TARGET_LG_PATTERN = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTargetLG_1tree/AnalysisTarget_v0_run%07d.root";
// const char* TARGET_LG_PATTERN = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTargetLG_Parallel/AnalysisTarget_v0_run%07d.root";
// const char* TMM_PATTERN       = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTMM/AnalysisTMM_v0_%07d.root";
// AnalysisTMM_v1: same content as before + whole-run TParameters in RunLevel/
const char* TMM_PATTERN       = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTMM_v1/AnalysisTMM_v0_%07d.root";
// [CHANGE] MM analysis output (AnalysisMM.C), one file per run.
const char* MM_PATTERN        = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisMM/AnalysisMM_v0_%07d.root";
const char* OUTPUT_FILE       = "Comparison_v0_canvases.root";
// const char* OUTPUT_FILE       = "Comparison_Parallel_v0_canvases.root";
const char* PDF_DIR           = "CanvasRun4_v0";

const char* LG_CHARGE_PATH   = "trends_time/gQLG_time";
const char* TARGET_X_CHARGE  = "trends_time/gQXTot_target_cal_time";
const char* TARGET_Y_CHARGE  = "trends_time/gQYTot_target_raw_time";
// const char* TMM_X_CHARGE     = "TimeTrends/Calib_external/Direct/X/g_ChargePerEvent";
// const char* TMM_Y_CHARGE     = "TimeTrends/Calib_external/Direct/Y/g_ChargePerEvent";
// [CHANGE] The TMM input is no longer hardcoded to Calib_external/Direct: the
// calibration mode and the analysis method are macro arguments, e.g.
//   root -l -b -q 'CompareRun4_Canvas.C("Raw","Voigt")'
// Modes  : Raw, Calib_external (Calib_run also exists in the files).
// Methods: Direct, SingleGaussian, DoubleGaussian, Voigt.
// Graph names (AnalysisTMM.C TrendMeasurement):
//   Direct -> g_ChargePerEvent, g_PositionMean, g_SigmaRMS
//   fits   -> g_ModelChargePerEvent, g_Position, g_Sigma (effective width;
//             for Voigt = truncated RMS). Failed fits have no point in the bin.
// Target and LG inputs are unchanged. Outputs get a "_<mode>_<method>" tag.
// [CHANGE] Target/LG WHOLE-RUN values: ChannelChi2.cpp already writes them as
// one-point TGraphErrors in summary/ (same estimators as the per-bin trends used
// above: LG charge, Target X calibrated / Y raw charge and weighted mean, fitted
// sigma X calibrated / Y raw). Charges are per event [pC], like the trends.
const char* TARGET_WR_Q_LG = "summary/gQLGTot";
const char* TARGET_WR_Q_X  = "summary/gQXTot_cal";
const char* TARGET_WR_Q_Y  = "summary/gQYTot_raw";
const char* TARGET_WR_P_X  = "summary/gmeanXTot_cal";
const char* TARGET_WR_P_Y  = "summary/gmeanYTot_raw";
const char* TARGET_WR_S_X  = "summary/gsigmaXTot_fitted_cal";
const char* TARGET_WR_S_Y  = "summary/gsigmaYTot_fitted_raw";

// [CHANGE] Methods whose TMM sigma plots are DUPLICATED with the core width
// (g_SigmaCore / RunLevel SigmaCore) next to the default weighted width
// (g_Sigma / RunLevel Sigma). DoubleGaussian: Sigma = amplitude-weighted
// mixture width (inflated by the tail), SigmaCore = narrow Gaussian.
// Add "Voigt" here to get the same for the Voigt Gaussian component.
// const set<string> CORE_SIGMA_METHODS = {"DoubleGaussian"};
set<string> CORE_SIGMA_METHODS = {"DoubleGaussian"}; // [CHANGE] config key TMM_CORE_SIGMA_METHODS

// [CHANGE] MM configuration. Methods are AnalysisMM names (<estimator>_<model>
// or Direct). Layers follow AnalysisMM: L3 front X, L0 front Y, L7 back X, L4
// back Y (X = L3, L7; Y = L0, L4, confirmed). MM_BACK_METHOD must stay a
// Projection-X (Direct) method: the back panel gives no fit-based result.
const char* MM_MODE         = "Raw";
// const char* MM_FRONT_METHOD = "FitSlicesY_GaussianPol0";
const char* MM_FRONT_METHOD = "SatGaus_GaussianPol0"; // [CHANGE] 2026-12-18: new AnalysisMM SatGaus estimator
const char* MM_BACK_METHOD  = "Direct";
// [CHANGE] back-plane positions = AnalysisMM background-subtracted, windowed
// Projection-X estimators (window seeded by the front plane: L7 <- L3, L4 <- L0,
// then re-centred on the back plane). Strip-based mean -> key "b",
// charge-weighted mean -> key "bq". Whole-run validity flag = BkgSubValid.
// const char* MM_BACK_POS_GRAPH  = "g_PositionMeanBkgSub";
// const char* MM_BACK_QPOS_GRAPH = "g_ChargeWeightedPositionBkgSub";
// const char* MM_BACK_POS_PAR    = "PositionBkgSub";
// const char* MM_BACK_QPOS_PAR   = "ChargeWeightedPositionBkgSub";
// const char* MM_BACK_VALID_PAR  = "BkgSubValid";
// [CHANGE] 2026-12-18: back planes = AnalysisMM occupancy peak (strip hits only, window
// opened by the most occupied region of the front plane). One position per back plane
// (key "b"); no charge-weighted one (empty name -> "bq" not read).
const char* MM_BACK_POS_GRAPH  = "g_PositionOccupancy";
const char* MM_BACK_QPOS_GRAPH = "";
const char* MM_BACK_POS_PAR    = "PositionOccupancy";
const char* MM_BACK_QPOS_PAR   = "";
const char* MM_BACK_VALID_PAR  = "OccupancyValid";
const char* MM_FRONT_X = "L3";
const char* MM_FRONT_Y = "L0";
const char* MM_BACK_X  = "L7";
const char* MM_BACK_Y  = "L4";
// A MM trend with fewer than this fraction of the LG time bins is flagged as broken.
// constexpr double MM_MIN_BIN_FRACTION = 0.5;
double MM_MIN_BIN_FRACTION = 0.5; // [CHANGE] settable from the config file
// [CHANGE] MM front-plane width: "Sigma" (fit width; GaussianPol0: Gaussian width,
// DoubleGaussian: amplitude-weighted mixture) or "SigmaCore" (core Gaussian).
// Direct always uses g_SigmaRMS / Sigma.
const char* MM_SIGMA = "Sigma";
// [CHANGE] MM back-plane positions: "BkgSub" (seeded, background-subtracted
// Projection-X, default) or "Plain" (plain Projection-X means, background biased).
// const char* MM_BACK_MODE = "BkgSub";
const char* MM_BACK_MODE = "Occupancy"; // [CHANGE] 2026-12-18
// [CHANGE] all MM front methods available in AnalysisMM (TimeTrends/Raw/).
// [CHANGE] 2026-12-18: AnalysisMM now has Mean, FitSlicesY, SatGaus (full charge range) x 3 models
// const vector<string> MM_METHODS_ALL = {"Direct",
//   "Mean_SingleGaussian", "Mean_GaussianPol0", "Mean_DoubleGaussian",
//   "FitSlicesY_SingleGaussian", "FitSlicesY_GaussianPol0", "FitSlicesY_DoubleGaussian",
//   "SatGaus_SingleGaussian", "SatGaus_GaussianPol0", "SatGaus_DoubleGaussian"};
// [CHANGE] 2026-12-21: + PeakGaus estimator and its NoSat models
const vector<string> MM_METHODS_ALL = {"Direct",
  "Mean_SingleGaussian", "Mean_GaussianPol0", "Mean_DoubleGaussian",
  "FitSlicesY_SingleGaussian", "FitSlicesY_GaussianPol0", "FitSlicesY_DoubleGaussian",
  "SatGaus_SingleGaussian", "SatGaus_GaussianPol0", "SatGaus_DoubleGaussian",
  "PeakGaus_SingleGaussian", "PeakGaus_GaussianPol0", "PeakGaus_DoubleGaussian",
  "PeakGaus_NoSatGaussian", "PeakGaus_NoSatGaussianPol0"};

// [CHANGE] run selection and outputs, settable from the config file.
const char* RUNS = "";            // explicit run list (overrides RUN_LIST), e.g. "80415 80436"
int RUN_MIN = 0;                  // 0 = no cut
int RUN_MAX = 0;                  // 0 = no cut
const char* OUTPUT_ROOT_DIR = "."; // directory of the output ROOT file
const char* OUTPUT_TAG = "";      // extra suffix appended to the configuration tag
// What to draw: "all" or a list of Pages, MM_Pages, Summary, RunLevel, MM_Summary, MM_RunLevel, Graphs.
// [CHANGE] MM_Pages, MM_Summary, MM_RunLevel no longer exist (MM is in every page): Pages, Summary, RunLevel, Graphs.
const char* DRAW = "all";

// [CHANGE] MM graph path: TimeTrends/Raw/<method>/<layer>/<graph>.
TString mmPath(const char* method, const char* layer, const char* graph){
  return Form("TimeTrends/%s/%s/%s/%s", MM_MODE, method, layer, graph);
}

// [CHANGE] MM front-plane graph for one observable ("Charge", "Position", "Sigma"),
// Direct and fit methods have different graph names (as for the TMM).
TString mmFrontPath(const char* layer, const char* observable){
  const bool direct = !strcmp(MM_FRONT_METHOD, "Direct");
  TString graph;
  if (!strcmp(observable, "Charge")) graph = direct ? "g_ChargePerEvent" : "g_ModelChargePerEvent";
  if (!strcmp(observable, "Position")) graph = direct ? "g_PositionMean" : "g_Position";
  if (!strcmp(observable, "Sigma")) graph = direct ? TString("g_SigmaRMS") : TString("g_") + MM_SIGMA;
  if (graph.IsNull()) throw runtime_error(string("Unknown MM observable: ") + observable);
  return mmPath(MM_FRONT_METHOD, layer, graph.Data());
}

// [CHANGE] MM front-plane whole-run TParameter name of the width (Direct: Sigma).
const char* mmFrontSigmaPar(){
  return !strcmp(MM_FRONT_METHOD, "Direct") ? "Sigma" : MM_SIGMA;
}

// [CHANGE] back-plane graph / TParameter names for the selected MM_BACK_MODE.
void setMMBackMode(const string& mode){
  // [CHANGE] 2026-12-18: only "Occupancy" exists in the current AnalysisMM output
  if (mode == "Occupancy") {
    MM_BACK_POS_GRAPH = "g_PositionOccupancy";
    MM_BACK_QPOS_GRAPH = "";
    MM_BACK_POS_PAR = "PositionOccupancy";
    MM_BACK_QPOS_PAR = "";
    MM_BACK_VALID_PAR = "OccupancyValid";
    MM_BACK_MODE = "Occupancy";
    return;
  }
  throw runtime_error("Unknown MM back mode: " + mode + " (Occupancy)");
  if (mode == "BkgSub") {
    MM_BACK_POS_GRAPH = "g_PositionMeanBkgSub";
    MM_BACK_QPOS_GRAPH = "g_ChargeWeightedPositionBkgSub";
    MM_BACK_POS_PAR = "PositionBkgSub";
    MM_BACK_QPOS_PAR = "ChargeWeightedPositionBkgSub";
    MM_BACK_VALID_PAR = "BkgSubValid";
    MM_BACK_MODE = "BkgSub";
  } else if (mode == "Plain") {
    MM_BACK_POS_GRAPH = "g_PositionMean";
    MM_BACK_QPOS_GRAPH = "g_ChargeWeightedPosition";
    MM_BACK_POS_PAR = "Position";
    MM_BACK_QPOS_PAR = "ChargeWeightedPosition";
    MM_BACK_VALID_PAR = "Valid";
    MM_BACK_MODE = "Plain";
  } else {
    throw runtime_error("Unknown MM back mode: " + mode + " (BkgSub or Plain)");
  }
}

TString gTmmMode   = "Calib_external";
TString gTmmMethod = "Direct";
TString gOutputFile = OUTPUT_FILE; // set in CompareRun4_Canvas()
TString gPdfDir     = PDF_DIR;     // set in CompareRun4_Canvas()

// [CHANGE] TMM graph path for one observable ("Charge", "Position", "Sigma").
TString tmmPath(const char* view, const char* observable) {
    const bool direct = gTmmMethod == "Direct";
    const char* graph = nullptr;
    if (!strcmp(observable, "Charge"))   graph = direct ? "g_ChargePerEvent" : "g_ModelChargePerEvent";
    if (!strcmp(observable, "Position")) graph = direct ? "g_PositionMean"   : "g_Position";
    if (!strcmp(observable, "Sigma"))    graph = direct ? "g_SigmaRMS"       : "g_Sigma";
    if (!strcmp(observable, "SigmaCore") && !direct) graph = "g_SigmaCore"; // [CHANGE] fits only
    if (!graph) throw runtime_error(string("Unknown TMM observable: ") + observable);
    return Form("TimeTrends/%s/%s/%s/%s", gTmmMode.Data(), gTmmMethod.Data(), view, graph);
}

// Time-bin matching (identical to CompareRun4.C): overlap of [x-ex, x+ex].
// constexpr double MIN_OVERLAP_FRACTION = 0.70;
// constexpr double CENTER_TOL_SECONDS   = 1.0; // used only when ex is missing
// [CHANGE] settable from the config file
double MIN_OVERLAP_FRACTION = 0.70;
double CENTER_TOL_SECONDS = 1.0; // used only when ex is missing

// Zero-charge placeholders: normalized ratio = 1 with this (relative) error.
// constexpr double ZERO_RATIO_ERROR = 1.0;
double ZERO_RATIO_ERROR = 1.0; // [CHANGE] config file
// "Zero" also covers near-zero readings (beam off, detector dropout):
// a bin is treated as zero when |charge| <= ZERO_CHARGE_FRACTION x |run mean
// of that detector|. Without it, one bin with LG ~ 0 gives a huge ratio that
// dominates the run mean and flattens the whole normalized ratio to ~0.
// Set to 0. to go back to the exact-zero check only.
// constexpr double ZERO_CHARGE_FRACTION = 0.05;
double ZERO_CHARGE_FRACTION = 0.05; // [CHANGE] config file

// Canvas layout: RUNS_PER_CANVAS = PAD_COLS x PAD_ROWS runs per page.
// constexpr int PAD_COLS = 3;
// constexpr int PAD_ROWS = 3;
// constexpr int RUNS_PER_CANVAS = PAD_COLS * PAD_ROWS;
// constexpr int CANVAS_W = 1800;
// constexpr int CANVAS_H = 1350;
// [CHANGE] settable from the config file (RUNS_PER_CANVAS recomputed in loadConfig)
int PAD_COLS = 3;
int PAD_ROWS = 3;
int RUNS_PER_CANVAS = PAD_COLS * PAD_ROWS;
int CANVAS_W = 1800;
int CANVAS_H = 1350;

// Human-readable time axis in the pads ("HH:MM" over "dd/mm").
const char* TIME_FORMAT = "#splitline{%H:%M}{%d/%m}";
const char* TIME_OFFSET = "gmt"; // "gmt" -> UTC, "local" -> machine time zone
// ==========================================================================

// [CHANGE] CONFIG FILE (config.txt). Lines "KEY = value", '#' starts a comment.
// Every setting above can be overridden there (same name). Keys used only by
// RunCompareRun4_Canvas.sh (lists of configurations, jobs, logs) are skipped
// here; an unknown key is reported and ignored.
deque<string> gConfigStrings; // storage of the strings read from the config file

string trimString(const string& s){
  const size_t a = s.find_first_not_of(" \t\r\n");
  if (a == string::npos) return "";
  const size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

vector<string> splitList(const string& s){
  vector<string> out;
  string t = s;
  replace(t.begin(), t.end(), ',', ' ');
  istringstream iss(t);
  string w;
  while (iss >> w) out.push_back(w);
  return out;
}

bool hasDraw(const char* section){
  const vector<string> list = splitList(DRAW);
  return find(list.begin(), list.end(), "all") != list.end() || find(list.begin(), list.end(), section) != list.end();
}

void loadConfig(const char* fileName){
  if (!fileName || !*fileName) return;
  ifstream in(fileName);
  if (!in) throw runtime_error(string("Cannot open config file: ") + fileName);
  const map<string, const char**> strKeys = {
    {"RUN_LIST", &RUN_LIST}, {"RUNS", &RUNS}, {"TARGET_LG_PATTERN", &TARGET_LG_PATTERN}, {"TMM_PATTERN", &TMM_PATTERN}, {"MM_PATTERN", &MM_PATTERN},
    {"OUTPUT_FILE", &OUTPUT_FILE}, {"OUTPUT_ROOT_DIR", &OUTPUT_ROOT_DIR}, {"PDF_DIR", &PDF_DIR}, {"OUTPUT_TAG", &OUTPUT_TAG}, {"DRAW", &DRAW},
    {"LG_CHARGE_PATH", &LG_CHARGE_PATH}, {"TARGET_X_CHARGE", &TARGET_X_CHARGE}, {"TARGET_Y_CHARGE", &TARGET_Y_CHARGE},
    {"TARGET_WR_Q_LG", &TARGET_WR_Q_LG}, {"TARGET_WR_Q_X", &TARGET_WR_Q_X}, {"TARGET_WR_Q_Y", &TARGET_WR_Q_Y}, {"TARGET_WR_P_X", &TARGET_WR_P_X},
    {"TARGET_WR_P_Y", &TARGET_WR_P_Y}, {"TARGET_WR_S_X", &TARGET_WR_S_X}, {"TARGET_WR_S_Y", &TARGET_WR_S_Y},
    {"MM_SIGMA", &MM_SIGMA}, {"MM_FRONT_X", &MM_FRONT_X}, {"MM_FRONT_Y", &MM_FRONT_Y}, {"MM_BACK_X", &MM_BACK_X}, {"MM_BACK_Y", &MM_BACK_Y},
    {"TIME_FORMAT", &TIME_FORMAT}, {"TIME_OFFSET", &TIME_OFFSET}};
  const map<string, double*> dblKeys = {
    {"MIN_OVERLAP_FRACTION", &MIN_OVERLAP_FRACTION}, {"CENTER_TOL_SECONDS", &CENTER_TOL_SECONDS}, {"ZERO_RATIO_ERROR", &ZERO_RATIO_ERROR},
    {"ZERO_CHARGE_FRACTION", &ZERO_CHARGE_FRACTION}, {"MM_MIN_BIN_FRACTION", &MM_MIN_BIN_FRACTION}};
  const map<string, int*> intKeys = {
    {"RUN_MIN", &RUN_MIN}, {"RUN_MAX", &RUN_MAX}, {"PAD_COLS", &PAD_COLS}, {"PAD_ROWS", &PAD_ROWS}, {"CANVAS_W", &CANVAS_W}, {"CANVAS_H", &CANVAS_H}};
  // used by RunCompareRun4_Canvas.sh only (or by the macro arguments)
  const set<string> runnerKeys = {"TMM_MODES", "TMM_METHODS", "MM_METHODS", "MM_BACKS", "NJOBS", "NICE", "LOG_DIR", "SKIP_EXISTING", "DRY_RUN", "ROOT_SETUP", "MACRO"};
  string line;
  int nLine = 0;
  while (getline(in, line)) {
    ++nLine;
    const size_t hash = line.find('#');
    if (hash != string::npos) line = line.substr(0, hash);
    line = trimString(line);
    if (line.empty()) continue;
    const size_t eq = line.find('=');
    if (eq == string::npos) {
      cout << "CONFIG WARNING: line " << nLine << " has no '=': " << line << '\n';
      continue;
    }
    const string key = trimString(line.substr(0, eq));
    const string value = trimString(line.substr(eq + 1));
    try {
      if (strKeys.count(key)) {
        gConfigStrings.push_back(value);
        *strKeys.at(key) = gConfigStrings.back().c_str();
      } else if (dblKeys.count(key)) {
        *dblKeys.at(key) = stod(value);
      } else if (intKeys.count(key)) {
        *intKeys.at(key) = stoi(value);
      } else if (key == "TMM_CORE_SIGMA_METHODS") {
        const vector<string> list = splitList(value);
        CORE_SIGMA_METHODS = set<string>(list.begin(), list.end());
        CORE_SIGMA_METHODS.erase("none");
      } else if (!runnerKeys.count(key)) {
        cout << "CONFIG WARNING: unknown key " << key << " (ignored)\n";
      }
    } catch (const exception&) {
      throw runtime_error("Config file " + string(fileName) + ", line " + to_string(nLine) + ": bad value for " + key + ": " + value);
    }
  }
  if (PAD_COLS < 1 || PAD_ROWS < 1) throw runtime_error("PAD_COLS and PAD_ROWS must be >= 1");
  RUNS_PER_CANVAS = PAD_COLS * PAD_ROWS;
  // [CHANGE] DRAW sections check (the MM_* ones were merged into the others)
  const set<string> drawKnown = {"all", "Pages", "Summary", "RunLevel", "Graphs"};
  for (const string& w : splitList(DRAW)) if (!drawKnown.count(w)) cout << "CONFIG WARNING: DRAW section " << w << " does not exist (Pages Summary RunLevel Graphs; MM is now in every page)\n";
  if (strcmp(MM_SIGMA, "Sigma") && strcmp(MM_SIGMA, "SigmaCore")) throw runtime_error(string("MM_SIGMA must be Sigma or SigmaCore, not ") + MM_SIGMA);
  cout << "Config file: " << fileName << '\n';
}

struct Point { double x, y, ex, ey; };
using Points = map<double, Point>;

struct MeanResult { double value = 0., sem = 0.; size_t n = 0; };

// One drawn quantity inside a category: key in RunData, legend label, color.
struct Curve { string key, label; int color; };

// A category describes a TOP panel (detectors overlaid) and a BOTTOM panel (their ratios/differences) drawn on the same time axis,
struct Category {
    string name;           // directory / PDF name
    string yTitle;         // top panel
    vector<Curve> curves;  // top panel
    bool unitLine;         // top panel: dashed line at y=1 (normalized quantities)
    string bottomTitle;    // bottom panel
    vector<Curve> bottom;  // bottom panel
    double bottomRef;      // bottom panel reference line (NaN = none)
    // [CHANGE] if not empty, a run is drawn only when a curve whose key contains
    // this text has data (MM pages: only runs with MM data, not every Target run).
    string needs = "";
};

// Everything kept in memory for a run: the points to draw for every key and for ratios, the zero-charge placeholders drawn with open markers.
struct RunData {
    int run = 0;
    map<string, Points> pts;
    map<string, Points> zeros;
};

// Per-run mean of a quantity, for the RunID summary canvases.
struct RunAverage { int run; double mean, sem; };
using RunSummary = map<string, vector<RunAverage>>;

// ------------------------------ input helpers -----------------------------
vector<int> readRunIDs(const char* filename) {
    ifstream in(filename);
    if (!in) throw runtime_error(string("Cannot open run list: ") + filename);
    vector<int> runs;
    set<int> seen;
    string line;
    while (getline(in, line)) {
        istringstream iss(line);
        string first;
        if (!(iss >> first)) continue;
        try {
            size_t used = 0;
            int run = stoi(first, &used);
            if (used == first.size() && run > 0 && seen.insert(run).second)
                runs.push_back(run);
        } catch (const exception&) {
            // Header, comments, non-numeric first field.
        }
    }
    if (runs.empty()) throw runtime_error("No RunIDs found in run list");
    return runs;
}

unique_ptr<TFile> openIfPresent(const TString& filename, const char* label) {
    if (gSystem->AccessPathName(filename.Data())) {
        cout << "  MISSING " << label << " file: " << filename << '\n';
        return nullptr;
    }
    unique_ptr<TFile> f(TFile::Open(filename.Data(), "READ"));
    if (!f || f->IsZombie()) {
        cerr << "  WARNING: cannot open " << label << " file: " << filename << '\n';
        return nullptr;
    }
    return f;
}

TGraph* findGraph(TFile* file, initializer_list<const char*> paths, const char* label) {
    if (!file) return nullptr;
    for (const char* path : paths) {
        TGraph* graph = dynamic_cast<TGraph*>(file->Get(path));
        if (graph) return graph;
    }
    cerr << "  WARNING: missing " << label << " in " << file->GetName() << '\n';
    return nullptr;
}

Points readPoints(const TGraph* graph) {
    Points pts;
    if (!graph) return pts;
    const auto* ga = dynamic_cast<const TGraphAsymmErrors*>(graph);
    const auto* ge = dynamic_cast<const TGraphErrors*>(graph);
    for (int i = 0; i < graph->GetN(); ++i) {
        Point p{graph->GetPointX(i), graph->GetPointY(i), 0., 0.};
        if (ga) {
            p.ex = 0.5 * (ga->GetErrorXlow(i) + ga->GetErrorXhigh(i));
            p.ey = 0.5 * (ga->GetErrorYlow(i) + ga->GetErrorYhigh(i));
        } else if (ge) {
            p.ex = ge->GetErrorX(i);
            p.ey = ge->GetErrorY(i);
        }
        if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.ex) || !isfinite(p.ey) || p.ex < 0. || p.ey < 0.) continue;
        pts.emplace(p.x, p); // repeated time: keep first, as in CompareRun4.C
    }
    return pts;
}

// ------------------------------ arithmetic --------------------------------
// Unweighted arithmetic mean; error = SEM from the bin-to-bin spread.
MeanResult arithmeticMean(const Points& pts) {
    MeanResult out;
    out.n = pts.size();
    if (out.n == 0) return out;
    double sum = 0.;
    for (const auto& kv : pts) sum += kv.second.y;
    out.value = sum / static_cast<double>(out.n);
    if (out.n == 1) {
        out.sem = pts.begin()->second.ey;
    } else {
        double sq = 0.;
        for (const auto& kv : pts) {
            const double d = kv.second.y - out.value;
            sq += d * d;
        }
        const double n = static_cast<double>(out.n);
        out.sem = sqrt(max(0., sq / (n * (n - 1.))));
    }
    return out;
}

Points scaleY(const Points& pts, double factor) {
    Points out;
    for (const auto& kv : pts) {
        Point p = kv.second;
        p.y *= factor;
        p.ey *= fabs(factor);
        out.emplace(p.x, p);
    }
    return out;
}

// Match the best common time bin
const Point* findTimeBin(const Points& other, const Point& a) {
    const Point* best = nullptr;
    double bestOverlap = 0.;
    double bestDt = numeric_limits<double>::infinity();
    for (const auto& kv : other) {
        const Point& b = kv.second;
        const double dt = fabs(a.x - b.x);
        double frac = 0.;
        if (a.ex > 0. && b.ex > 0.) {
            const double overlap = max(0., min(a.x + a.ex, b.x + b.ex) - max(a.x - a.ex, b.x - b.ex));
            frac = overlap / max(2. * a.ex, 2. * b.ex);
            if (frac < MIN_OVERLAP_FRACTION) continue;
        } else {
            if (dt > CENTER_TOL_SECONDS) continue;
            frac = 1.;
        }
        if (!best || frac > bestOverlap || (frac == bestOverlap && dt < bestDt)) {
            best = &b;
            bestOverlap = frac;
            bestDt = dt;
        }
    }
    return best;
}

// Raw (not normalized) ratio num/den on matched time bins.
// valid: bins with both detectors != 0; their mean is the run mean.
// "reads 0" = |value| <= ZERO_CHARGE_FRACTION x |run mean| of that detector (exact 0 included); same rule for sigmas (failed fits).
// zero : bins where one detector reads 0, placed AT the run mean with error
//        ZERO_RATIO_ERROR*mean, i.e. normalized ratio = 1 +/- ZERO_RATIO_ERROR.
struct RatioResult {
    Points valid;
    Points zero; 
    MeanResult mean; 
    bool ok = false; 
};

RatioResult makeRatio(const char* name, const Points& num, const Points& den) {
    RatioResult rr;
    if (num.empty() || den.empty()) return rr;
    vector<Point> zeroBins;
    int unmatched = 0;
    // Per-detector thresholds from the run means of num and den.
    const double thrNum = ZERO_CHARGE_FRACTION * fabs(arithmeticMean(num).value);
    const double thrDen = ZERO_CHARGE_FRACTION * fabs(arithmeticMean(den).value);
    for (const auto& kv : num) {
        const Point& a = kv.second;
        const Point* b = findTimeBin(den, a);
        if (!b) { ++unmatched; continue; }
        // near-zero readings are placeholders too (see ZERO_CHARGE_FRACTION).
        if (a.y == 0. || b->y == 0. || fabs(a.y) <= thrNum || fabs(b->y) <= thrDen) {
            zeroBins.push_back(a);
            continue;
        }
        const double r = a.y / b->y;
        const double ey = hypot(a.ey / b->y, a.y * b->ey / (b->y * b->y));
        if (!isfinite(r) || !isfinite(ey)) continue;
        rr.valid.emplace(a.x, Point{a.x, r, a.ex, ey});
    }
    rr.mean = arithmeticMean(rr.valid);
    rr.ok = rr.mean.n > 0 && isfinite(rr.mean.value) && rr.mean.value != 0.;
    if (rr.ok){
        for (const Point& a : zeroBins){
            rr.zero.emplace(a.x, Point{a.x, rr.mean.value, a.ex, ZERO_RATIO_ERROR * fabs(rr.mean.value)});
            }
    }

    cout << "    " << name << ": valid=" << rr.valid.size() << ", zero charge (set to 1)=" << zeroBins.size() << ", unmatched=" << unmatched;
    if (rr.ok) cout << ", run mean=" << rr.mean.value << " +/- " << rr.mean.sem;
    cout << '\n';
    return rr;
}

// Difference a-b on matched time bins (positions: Target - TMM).
Points makeDifference(const Points& a, const Points& b) {
    Points out;
    for (const auto& kv : a) {
        const Point& pa = kv.second;
        const Point* pb = findTimeBin(b, pa);
        if (!pb) continue;
        out.emplace(pa.x, Point{pa.x, pa.y - pb->y, pa.ex, hypot(pa.ey, pb->ey)});
    }
    return out;
}

void addSummary(RunSummary& summary, const string& key, int run, const MeanResult& m) {
    if (!m.n || !isfinite(m.value) || !isfinite(m.sem)) return;
    summary[key].push_back({run, m.value, m.sem});
}

// ------------------------------ per-run data ------------------------------
// [CHANGE] Whole-run TMM value written by AnalysisTMM (v1) as TParameter<double>:
// RunLevel/<mode>/<method>/<view>/<name> and <name>Err. Returns false (n = 0)
// when the file/parameter is missing, the value is not finite or Valid = 0
// (rejected whole-run fit). Same names for all methods: Position, Sigma,
// ChargePerEvent; SigmaCore exists for the fits only (absent for Direct).
bool readRunLevel(TFile* file, const char* view, const char* name, MeanResult& out) {
    out = MeanResult{};
    if (!file) return false;
    const TString base = Form("RunLevel/%s/%s/%s/", gTmmMode.Data(), gTmmMethod.Data(), view);
    auto* valid = dynamic_cast<TParameter<double>*>(file->Get(base + "Valid"));
    auto* val   = dynamic_cast<TParameter<double>*>(file->Get(base + name));
    auto* err   = dynamic_cast<TParameter<double>*>(file->Get(base + name + "Err"));
    if (!valid || !val || valid->GetVal() != 1.) return false;
    out.value = val->GetVal();
    out.sem   = err ? err->GetVal() : 0.;
    if (!isfinite(out.value) || !isfinite(out.sem)) { out = MeanResult{}; return false; }
    out.n = 1;
    return true;
}

// [CHANGE] Target/LG whole-run value from a one-point summary/ TGraphErrors.
// ChannelChi2 writes 0 +/- 0 for an unusable whole-run fit: treated as missing.
bool readSummaryPoint(TFile* file, const char* path, MeanResult& out) {
    out = MeanResult{};
    if (!file) return false;
    auto* g = dynamic_cast<TGraphErrors*>(file->Get(path));
    if (!g || g->GetN() < 1) return false;
    const double v = g->GetPointY(0), e = g->GetErrorY(0);
    if (!isfinite(v) || !isfinite(e) || (v == 0. && e == 0.)) return false;
    out.value = v;
    out.sem = e;
    out.n = 1;
    return true;
}

// [CHANGE] Whole-run MM value: RunLevel/Raw/<method>/<layer>/<name> (+Err), same
// rules as readRunLevel (Valid must be 1, finite values). Invalid fits are flagged.
// bool readMMRunLevel(TFile* file, const char* method, const char* layer, const char* name, MeanResult& out){
// [CHANGE] validity flag name is an argument (BkgSub results use BkgSubValid)
bool readMMRunLevel(TFile* file, const char* method, const char* layer, const char* name, MeanResult& out, const char* validName = "Valid"){
  out = MeanResult{};
  if (!file) return false;
  const TString base = Form("RunLevel/%s/%s/%s/", MM_MODE, method, layer);
  // auto* valid = dynamic_cast<TParameter<double>*>(file->Get(base + "Valid"));
  auto* valid = dynamic_cast<TParameter<double>*>(file->Get(base + validName)); // [CHANGE]
  auto* val = dynamic_cast<TParameter<double>*>(file->Get(base + name));
  auto* err = dynamic_cast<TParameter<double>*>(file->Get(base + name + "Err"));
  if (!valid || !val || valid->GetVal() != 1.) {
    cout << "  FLAG MM: whole-run " << method << "/" << layer << "/" << name << " missing or not valid\n";
    return false;
  }
  out.value = val->GetVal();
  out.sem = err ? err->GetVal() : 0.;
  if (!isfinite(out.value) || !isfinite(out.sem)) {
    cout << "  FLAG MM: whole-run " << method << "/" << layer << "/" << name << " not finite\n";
    out = MeanResult{};
    return false;
  }
  out.n = 1;
  return true;
}

MeanResult rmsOf(const Points& pts, double minAbsY);

// Reads all inputs of one run and fills every key used by the categories.
// Returns false when neither file exists (the run then gets no pad).
bool processRun(int run, RunData& rd, RunSummary& summary) {
    rd.run = run;
    auto fTarget = openIfPresent(Form(TARGET_LG_PATTERN, run), "Target/LG");
    auto fTMM = openIfPresent(Form(TMM_PATTERN, run), "TMM");
    // if (!fTarget && !fTMM) return false;
    // [CHANGE] MM file too; a missing MM file is flagged (openIfPresent prints
    // MISSING) and the run goes on with Target/LG/TMM only.
    auto fMM = openIfPresent(Form(MM_PATTERN, run), "MM");
    if (!fMM) cout << "  FLAG MM: no MM analysis for run " << run << ", MM plots skipped for this run\n";
    if (!fTarget && !fTMM && !fMM) return false;
    TFile* ft = fTarget.get();
    TFile* fm = fTMM.get();
    TFile* fmm = fMM.get(); // [CHANGE] MM file (nullptr if missing)

    // Raw charges.
    map<string, Points> q;
    q["LG"]      = readPoints(findGraph(ft, {LG_CHARGE_PATH}, "LG charge"));
    q["TargetX"] = readPoints(findGraph(ft, {TARGET_X_CHARGE}, "Target X charge"));
    q["TargetY"] = readPoints(findGraph(ft, {TARGET_Y_CHARGE}, "Target Y charge"));
    // q["TMMX"]    = readPoints(findGraph(fm, {TMM_X_CHARGE}, "TMM X charge"));
    // q["TMMY"]    = readPoints(findGraph(fm, {TMM_Y_CHARGE}, "TMM Y charge"));
    // [CHANGE] TMM paths built from the selected mode/method (see tmmPath).
    q["TMMX"]    = readPoints(findGraph(fm, {tmmPath("X", "Charge").Data()}, "TMM X charge"));
    q["TMMY"]    = readPoints(findGraph(fm, {tmmPath("Y", "Charge").Data()}, "TMM Y charge"));
    // [CHANGE] MM front-plane charges (fit method); back planes have no charge.
    if (fmm) {
      // q["MMX"] = readPoints(findGraph(fmm, {mmPath(MM_FRONT_METHOD, MM_FRONT_X, "g_ModelChargePerEvent").Data()}, "MM X charge"));
      // q["MMY"] = readPoints(findGraph(fmm, {mmPath(MM_FRONT_METHOD, MM_FRONT_Y, "g_ModelChargePerEvent").Data()}, "MM Y charge"));
      // [CHANGE] any front method (Direct included): graph name from mmFrontPath
      q["MMX"] = readPoints(findGraph(fmm, {mmFrontPath(MM_FRONT_X, "Charge").Data()}, "MM X charge"));
      q["MMY"] = readPoints(findGraph(fmm, {mmFrontPath(MM_FRONT_Y, "Charge").Data()}, "MM Y charge"));
      // Broken MM analysis: far fewer time bins than LG -> flag, keep what is there.
      const size_t nRef = q["LG"].size();
      for (const char* k : {"MMX", "MMY"}) {
        if (nRef > 0 && q[k].size() < MM_MIN_BIN_FRACTION * nRef) cout << "  FLAG MM: " << k << " charge has " << q[k].size() << " time bins vs " << nRef << " LG bins (broken MM analysis?)\n";
      }
    }

    // Charges, each normalized by its own arithmetic mean -> "Q_<det>".
    for (const auto& kv : q) {
        if (kv.second.empty()) continue;
        const MeanResult m = arithmeticMean(kv.second);
        
        if (!isfinite(m.value) || m.value <= 0.) {
            cerr << "    WARNING: Q_" << kv.first << ": non-positive mean; skipped\n";
            continue;
        }
        rd.pts["Q_" + kv.first] = scaleY(kv.second, 1. / m.value);
        // Extended summary: raw run-mean charge (QM_) and RMS of the normalized charge (QRMS_, beam-off bins below ZERO_CHARGE_FRACTION skipped).
        addSummary(summary, "QM_" + kv.first, run, m);
        addSummary(summary, "QRMS_" + kv.first, run, rmsOf(rd.pts["Q_" + kv.first], ZERO_CHARGE_FRACTION));
    }

    // Charge ratios, X and Y with the same logic, plus X/Y inside a detector.
    // Each is normalized by its own run mean (valid bins only) -> "R_<num>_<den>";
    // the run mean itself goes to the summary.
    // const vector<pair<string, string>> ratios = {
    //     {"TMMX", "LG"}, {"TargetX", "LG"}, {"TargetX", "TMMX"},
    //     {"TMMY", "LG"}, {"TargetY", "LG"}, {"TargetY", "TMMY"},
    //     {"TargetX", "TargetY"}, {"TMMX", "TMMY"}};
    // [CHANGE] MM pairs appended (MM/LG, MM/TMM, Target/MM, MM X/Y); same logic.
    const vector<pair<string, string>> ratios = {
        {"TMMX", "LG"}, {"TargetX", "LG"}, {"TargetX", "TMMX"},
        {"TMMY", "LG"}, {"TargetY", "LG"}, {"TargetY", "TMMY"},
        {"TargetX", "TargetY"}, {"TMMX", "TMMY"},
        {"MMX", "LG"}, {"MMX", "TMMX"}, {"TargetX", "MMX"},
        {"MMY", "LG"}, {"MMY", "TMMY"}, {"TargetY", "MMY"},
        {"MMX", "MMY"}};
    for (const auto& r : ratios) {
        const string key = "R_" + r.first + "_" + r.second;
        const RatioResult rr = makeRatio(key.c_str(), q[r.first], q[r.second]);
        if (!rr.ok) continue;
        rd.pts[key] = scaleY(rr.valid, 1. / rr.mean.value);
        rd.zeros[key] = scaleY(rr.zero, 1. / rr.mean.value); // -> y = 1
        addSummary(summary, key, run, rr.mean);
        // zero-rule placeholders excluded for the RMS summary -> relative stability of the pair.
        addSummary(summary, "RMS_" + key, run, rmsOf(rd.pts[key], -1.));
    }

    // Positions and sigmas: raw values, no normalization.
    rd.pts["P_TargetX"] = readPoints(findGraph(ft, {"trends_period/gXTar_wmean_time", "trends_time/gXTar_wmean_time"}, "Target X position"));
    rd.pts["P_TargetY"] = readPoints(findGraph(ft, {"trends_period/gYTar_wmean_raw_time", "trends_time/gYTar_wmean_raw_time"}, "Target Y position"));
    // rd.pts["P_TMMX"]    = readPoints(findGraph(fm, {"TimeTrends/Calib_external/Direct/X/g_PositionMean"}, "TMM X position"));
    // rd.pts["P_TMMY"]    = readPoints(findGraph(fm, {"TimeTrends/Calib_external/Direct/Y/g_PositionMean"}, "TMM Y position"));
    // [CHANGE] TMM paths built from the selected mode/method (see tmmPath).
    rd.pts["P_TMMX"]    = readPoints(findGraph(fm, {tmmPath("X", "Position").Data()}, "TMM X position"));
    rd.pts["P_TMMY"]    = readPoints(findGraph(fm, {tmmPath("Y", "Position").Data()}, "TMM Y position"));
    rd.pts["S_TargetX"] = readPoints(findGraph(ft, {"trends_period/gsigmaXtar_time", "trends_time/gsigmaXtar_time"}, "Target X sigma"));
    rd.pts["S_TargetY"] = readPoints(findGraph(ft, {"trends_period/gsigmaYtar_raw_time", "trends_time/gsigmaYtar_raw_time"}, "Target Y sigma"));
    // rd.pts["S_TMMX"]    = readPoints(findGraph(fm, {"TimeTrends/Calib_external/Direct/X/g_SigmaRMS"}, "TMM X sigma"));
    // rd.pts["S_TMMY"]    = readPoints(findGraph(fm, {"TimeTrends/Calib_external/Direct/Y/g_SigmaRMS"}, "TMM Y sigma"));
    // [CHANGE] TMM paths built from the selected mode/method (see tmmPath).
    rd.pts["S_TMMX"]    = readPoints(findGraph(fm, {tmmPath("X", "Sigma").Data()}, "TMM X sigma"));
    rd.pts["S_TMMY"]    = readPoints(findGraph(fm, {tmmPath("Y", "Sigma").Data()}, "TMM Y sigma"));

    for (const char* key : {"P_TargetX", "P_TargetY", "P_TMMX", "P_TMMY", "S_TargetX", "S_TargetY", "S_TMMX", "S_TMMY"}){
        addSummary(summary, key, run, arithmeticMean(rd.pts[key]));
    }

    // Position difference Target - TMM
    for (const char* c : {"X", "Y"}) {
        const string key = string("D_") + c;
        rd.pts[key] = makeDifference(rd.pts[string("P_Target") + c], rd.pts[string("P_TMM") + c]);
        addSummary(summary, key, run, arithmeticMean(rd.pts[key]));
    }

    // Sigma ratio Target/TMM kept RAW (the absolute width ratio is physical);
    for (const char* c : {"X", "Y"}) {
        const string key = string("SR_") + c;
        const RatioResult rr = makeRatio(key.c_str(), rd.pts[string("S_Target") + c], rd.pts[string("S_TMM") + c]);
        if (!rr.ok) continue;
        rd.pts[key] = rr.valid;
        rd.zeros[key] = rr.zero;
        addSummary(summary, key, run, rr.mean);
    }

    // [CHANGE] Core-width duplicate of the TMM sigma (CORE_SIGMA_METHODS only):
    //   SC_TMM<c>  = TMM g_SigmaCore time trend (raw, like S_TMM<c>)
    //   SRC_<c>    = Target sigma / TMM core sigma on matched bins (raw)
    if (CORE_SIGMA_METHODS.count(gTmmMethod.Data())) {
        for (const char* c : {"X", "Y"}) {
            const string C = c;
            rd.pts["SC_TMM" + C] = readPoints(findGraph(fm, {tmmPath(c, "SigmaCore").Data()}, "TMM core sigma"));
            addSummary(summary, "SC_TMM" + C, run, arithmeticMean(rd.pts["SC_TMM" + C]));
            const string key = "SRC_" + C;
            const RatioResult rr = makeRatio(key.c_str(), rd.pts["S_Target" + C], rd.pts["SC_TMM" + C]);
            if (!rr.ok) continue;
            rd.pts[key] = rr.valid;
            rd.zeros[key] = rr.zero;
            addSummary(summary, key, run, rr.mean);
        }
    }

    // [CHANGE] MM positions and sigmas (raw), PADME frame:
    //   P_MM<c>  front plane, fit method    P_MM<c>b back plane, Direct g_PositionMean
    //   S_MM<c>  front plane, fit sigma (GaussianPol0: Gaussian width)
    // Differences DM_<a>_<b> = a - b [mm] (misalignment) and raw sigma ratios
    // SRM_<a>_<b> on matched time bins. TMM width: core for CORE_SIGMA_METHODS.
    const bool tmmCore = CORE_SIGMA_METHODS.count(gTmmMethod.Data()) > 0;
    if (fmm) {
      for (const char* c : {"X", "Y"}) {
        const string C = c;
        const bool isX = C == "X";
        // rd.pts["P_MM" + C] = readPoints(findGraph(fmm, {mmPath(MM_FRONT_METHOD, isX ? MM_FRONT_X : MM_FRONT_Y, "g_Position").Data()}, "MM front position"));
        rd.pts["P_MM" + C] = readPoints(findGraph(fmm, {mmFrontPath(isX ? MM_FRONT_X : MM_FRONT_Y, "Position").Data()}, "MM front position")); // [CHANGE] any front method
        // rd.pts["P_MM" + C + "b"] = readPoints(findGraph(fmm, {mmPath(MM_BACK_METHOD, isX ? MM_BACK_X : MM_BACK_Y, "g_PositionMean").Data()}, "MM back position"));
        // [CHANGE] background-subtracted, seeded strip-based mean (plain mean pulled by the background)
        rd.pts["P_MM" + C + "b"] = readPoints(findGraph(fmm, {mmPath(MM_BACK_METHOD, isX ? MM_BACK_X : MM_BACK_Y, MM_BACK_POS_GRAPH).Data()}, "MM back position"));
        // [CHANGE] back plane, second Projection-X estimator: charge-weighted mean.
        // rd.pts["P_MM" + C + "bq"] = readPoints(findGraph(fmm, {mmPath(MM_BACK_METHOD, isX ? MM_BACK_X : MM_BACK_Y, "g_ChargeWeightedPosition").Data()}, "MM back charge-weighted position"));
        // [CHANGE] background-subtracted, seeded charge-weighted mean
        // rd.pts["P_MM" + C + "bq"] = readPoints(findGraph(fmm, {mmPath(MM_BACK_METHOD, isX ? MM_BACK_X : MM_BACK_Y, MM_BACK_QPOS_GRAPH).Data()}, "MM back charge-weighted position"));
        if (*MM_BACK_QPOS_GRAPH) rd.pts["P_MM" + C + "bq"] = readPoints(findGraph(fmm, {mmPath(MM_BACK_METHOD, isX ? MM_BACK_X : MM_BACK_Y, MM_BACK_QPOS_GRAPH).Data()}, "MM back charge-weighted position")); // [CHANGE] 2026-12-18: none for Occupancy
        // rd.pts["S_MM" + C] = readPoints(findGraph(fmm, {mmPath(MM_FRONT_METHOD, isX ? MM_FRONT_X : MM_FRONT_Y, "g_Sigma").Data()}, "MM front sigma"));
        rd.pts["S_MM" + C] = readPoints(findGraph(fmm, {mmFrontPath(isX ? MM_FRONT_X : MM_FRONT_Y, "Sigma").Data()}, "MM front sigma")); // [CHANGE] any front method, MM_SIGMA
        // for (const string& k : {"P_MM" + C, "P_MM" + C + "b", "S_MM" + C}) {
        // [CHANGE] charge-weighted back position (bq) added
        for (const string& k : {"P_MM" + C, "P_MM" + C + "b", "P_MM" + C + "bq", "S_MM" + C}) {
          addSummary(summary, k, run, arithmeticMean(rd.pts[k]));
          // if (rd.pts[k].empty()) cout << "  FLAG MM: " << k << " has no time bin\n";
          if (rd.pts[k].empty() && (*MM_BACK_QPOS_GRAPH || k != "P_MM" + C + "bq")) cout << "  FLAG MM: " << k << " has no time bin\n"; // [CHANGE] 2026-12-18: no bq for Occupancy
        }
        // const vector<pair<string, string>> diffs = {{"MM" + C, "TMM" + C}, {"MM" + C + "b", "TMM" + C}, {"Target" + C, "MM" + C}, {"MM" + C, "MM" + C + "b"}};
        // [CHANGE] charge-weighted back position (bq): bq - TMM and front - bq added
        const vector<pair<string, string>> diffs = {{"MM" + C, "TMM" + C}, {"MM" + C + "b", "TMM" + C}, {"MM" + C + "bq", "TMM" + C}, {"Target" + C, "MM" + C}, {"MM" + C, "MM" + C + "b"}, {"MM" + C, "MM" + C + "bq"}};
        for (const auto& d : diffs) {
          const string key = "DM_" + d.first + "_" + d.second;
          rd.pts[key] = makeDifference(rd.pts["P_" + d.first], rd.pts["P_" + d.second]);
          addSummary(summary, key, run, arithmeticMean(rd.pts[key]));
        }
        const string tmmS = (tmmCore ? "SC_TMM" : "S_TMM") + C;
        const vector<pair<string, string>> sr = {{"S_MM" + C, tmmS}, {"S_Target" + C, "S_MM" + C}};
        const vector<string> srKeys = {"SRM_MM" + C + "_TMM" + C, "SRM_Target" + C + "_MM" + C};
        for (size_t i = 0; i < sr.size(); ++i) {
          const RatioResult rr = makeRatio(srKeys[i].c_str(), rd.pts[sr[i].first], rd.pts[sr[i].second]);
          if (!rr.ok) continue;
          rd.pts[srKeys[i]] = rr.valid;
          rd.zeros[srKeys[i]] = rr.zero;
          addSummary(summary, srKeys[i], run, rr.mean);
        }
      }
    }

    // [CHANGE] Whole-run TMM values (RunLevel/ TParameters of AnalysisTMM_v1),
    // used only in the run-level plots (Comparison_RunLevel.pdf). Target/LG keep
    // their per-run mean over the time bins. Summary keys:
    //   WR_P_TMM<c>, WR_S_TMM<c>, WR_SC_TMM<c> (fits only), WR_Q_TMM<c>  whole-run values
    //   WR_D_<c>   = <Target position>_bins - TMM whole-run position      [mm]
    //   WR_SR_<c>  = <Target sigma>_bins / TMM whole-run Sigma
    //   WR_SRC_<c> = <Target sigma>_bins / TMM whole-run SigmaCore (fits only)
    //   WRB_P_TMM<c> = TMM whole-run - <TMM>_bins position  [mm]  (method consistency)
    //   WRB_S_TMM<c> = TMM whole-run / <TMM>_bins sigma
    //   WRB_Q_TMM<c> = TMM whole-run / <TMM>_bins charge per event
    // Errors: simple propagation of the two (independent) errors.
    // [CHANGE] Target/LG now also enter with their WHOLE-RUN values (ChannelChi2
    // summary/ graphs), so WR_D_, WR_SR_, WR_SRC_ are whole-run vs whole-run:
    //   WR_D_<c>   = Target whole-run position - TMM whole-run position    [mm]
    //   WR_SR_<c>  = Target whole-run sigma / TMM whole-run Sigma
    //   WR_SRC_<c> = Target whole-run sigma / TMM whole-run SigmaCore (fits only)
    // New keys:
    //   WR_Q_LG, WR_Q_Target<c>, WR_P_Target<c>, WR_S_Target<c>   whole-run values
    //   WR_R_<num>_<den> = whole-run charge ratios (same pairs as R_<num>_<den>)
    //   WRB_Q_LG, WRB_Q/P/S_Target<c>, WRB_SC_TMM<c>, WRB_R_<num>_<den>: run vs bins
    //   (P: difference [mm]; Q, S, R: ratio)
    auto diff = [](const MeanResult& a, const MeanResult& b) {
        MeanResult r;
        if (!a.n || !b.n) return r;
        r.value = a.value - b.value; r.sem = hypot(a.sem, b.sem); r.n = 1;
        return r;
    };
    auto ratio = [](const MeanResult& a, const MeanResult& b) {
        MeanResult r;
        if (!a.n || !b.n || b.value == 0.) return r;
        r.value = a.value / b.value;
        r.sem = fabs(r.value) * hypot(a.value != 0. ? a.sem / a.value : 0., b.sem / b.value);
        r.n = 1;
        return r;
    };
    // This run's entry of a summary key (n = 0 if absent).
    auto thisRun = [&summary, run](const string& key) {
        MeanResult r;
        auto it = summary.find(key);
        if (it != summary.end() && !it->second.empty() && it->second.back().run == run) {
            r.value = it->second.back().mean; r.sem = it->second.back().sem; r.n = 1;
        }
        return r;
    };
    map<string, MeanResult> wrQ; // whole-run charge per detector (LG, TargetX/Y, TMMX/Y)
    readSummaryPoint(ft, TARGET_WR_Q_LG, wrQ["LG"]);
    addSummary(summary, "WR_Q_LG", run, wrQ["LG"]);
    addSummary(summary, "WRB_Q_LG", run, ratio(wrQ["LG"], arithmeticMean(q["LG"])));
    for (const char* c : {"X", "Y"}) {
        const string C = c;
        const bool isX = C == "X";
        MeanResult twp, tws;
        readSummaryPoint(ft, isX ? TARGET_WR_Q_X : TARGET_WR_Q_Y, wrQ["Target" + C]);
        readSummaryPoint(ft, isX ? TARGET_WR_P_X : TARGET_WR_P_Y, twp);
        readSummaryPoint(ft, isX ? TARGET_WR_S_X : TARGET_WR_S_Y, tws);
        addSummary(summary, "WR_Q_Target" + C, run, wrQ["Target" + C]);
        addSummary(summary, "WR_P_Target" + C, run, twp);
        addSummary(summary, "WR_S_Target" + C, run, tws);
        addSummary(summary, "WRB_Q_Target" + C, run, ratio(wrQ["Target" + C], arithmeticMean(q["Target" + C])));
        addSummary(summary, "WRB_P_Target" + C, run, diff(twp, arithmeticMean(rd.pts["P_Target" + C])));
        addSummary(summary, "WRB_S_Target" + C, run, ratio(tws, arithmeticMean(rd.pts["S_Target" + C])));

        MeanResult wp, ws, wsc, wq;
        readRunLevel(fm, c, "Position", wp);
        readRunLevel(fm, c, "Sigma", ws);
        readRunLevel(fm, c, "SigmaCore", wsc);
        readRunLevel(fm, c, "ChargePerEvent", wq);
        addSummary(summary, "WR_P_TMM" + C, run, wp);
        addSummary(summary, "WR_S_TMM" + C, run, ws);
        addSummary(summary, "WR_SC_TMM" + C, run, wsc);
        addSummary(summary, "WR_Q_TMM" + C, run, wq);

        // const MeanResult tarP = arithmeticMean(rd.pts["P_Target" + C]);
        // const MeanResult tarS = arithmeticMean(rd.pts["S_Target" + C]);
        const MeanResult binP = arithmeticMean(rd.pts["P_TMM" + C]);
        const MeanResult binS = arithmeticMean(rd.pts["S_TMM" + C]);
        const MeanResult binQ = arithmeticMean(q["TMM" + C]);
        // [CHANGE] diff/ratio lambdas moved above the loop (shared with Target/LG).
        // addSummary(summary, "WR_D_" + C, run, diff(tarP, wp));
        // addSummary(summary, "WR_SR_" + C, run, ratio(tarS, ws));
        // addSummary(summary, "WR_SRC_" + C, run, ratio(tarS, wsc));
        // [CHANGE] Target whole-run (twp, tws) instead of its bin average.
        addSummary(summary, "WR_D_" + C, run, diff(twp, wp));
        addSummary(summary, "WR_SR_" + C, run, ratio(tws, ws));
        addSummary(summary, "WR_SRC_" + C, run, ratio(tws, wsc));
        addSummary(summary, "WRB_P_TMM" + C, run, diff(wp, binP));
        addSummary(summary, "WRB_S_TMM" + C, run, ratio(ws, binS));
        addSummary(summary, "WRB_Q_TMM" + C, run, ratio(wq, binQ));
        // [CHANGE] core sigma: whole run vs its bin average (CORE_SIGMA_METHODS)
        addSummary(summary, "WRB_SC_TMM" + C, run, ratio(wsc, thisRun("SC_TMM" + C)));
        wrQ["TMM" + C] = wq;
    }
    // [CHANGE] Whole-run MM values (RunLevel/Raw/<method>/<layer>/ TParameters):
    //   WR_Q_MM<c>, WR_P_MM<c>, WR_S_MM<c> (front, fit), WR_P_MM<c>b (back, Direct)
    //   WRB_* = whole run vs bin average (P: difference, Q/S: ratio)
    //   WR_DM_<a>_<b> = whole-run position differences, WR_SRM_<a>_<b> = sigma ratios
    if (fmm) {
      for (const char* c : {"X", "Y"}) {
        const string C = c;
        const bool isX = C == "X";
        const char* front = isX ? MM_FRONT_X : MM_FRONT_Y;
        const char* back = isX ? MM_BACK_X : MM_BACK_Y;
        MeanResult mq, mp, mpb, ms;
        readMMRunLevel(fmm, MM_FRONT_METHOD, front, "ChargePerEvent", mq);
        readMMRunLevel(fmm, MM_FRONT_METHOD, front, "Position", mp);
        // readMMRunLevel(fmm, MM_BACK_METHOD, back, "Position", mpb);
        readMMRunLevel(fmm, MM_BACK_METHOD, back, MM_BACK_POS_PAR, mpb, MM_BACK_VALID_PAR); // [CHANGE] BkgSub
        // readMMRunLevel(fmm, MM_FRONT_METHOD, front, "Sigma", ms);
        readMMRunLevel(fmm, MM_FRONT_METHOD, front, mmFrontSigmaPar(), ms); // [CHANGE] MM_SIGMA
        wrQ["MM" + C] = mq;
        addSummary(summary, "WR_Q_MM" + C, run, mq);
        addSummary(summary, "WR_P_MM" + C, run, mp);
        addSummary(summary, "WR_P_MM" + C + "b", run, mpb);
        addSummary(summary, "WR_S_MM" + C, run, ms);
        addSummary(summary, "WRB_Q_MM" + C, run, ratio(mq, arithmeticMean(q["MM" + C])));
        addSummary(summary, "WRB_P_MM" + C, run, diff(mp, arithmeticMean(rd.pts["P_MM" + C])));
        addSummary(summary, "WRB_P_MM" + C + "b", run, diff(mpb, arithmeticMean(rd.pts["P_MM" + C + "b"])));
        // [CHANGE] back plane, charge-weighted Projection-X position (bq)
        MeanResult mpbq;
        // readMMRunLevel(fmm, MM_BACK_METHOD, back, "ChargeWeightedPosition", mpbq);
        // readMMRunLevel(fmm, MM_BACK_METHOD, back, MM_BACK_QPOS_PAR, mpbq, MM_BACK_VALID_PAR); // [CHANGE] BkgSub
        if (*MM_BACK_QPOS_PAR) readMMRunLevel(fmm, MM_BACK_METHOD, back, MM_BACK_QPOS_PAR, mpbq, MM_BACK_VALID_PAR); // [CHANGE] 2026-12-18: none for Occupancy
        addSummary(summary, "WR_P_MM" + C + "bq", run, mpbq);
        addSummary(summary, "WRB_P_MM" + C + "bq", run, diff(mpbq, arithmeticMean(rd.pts["P_MM" + C + "bq"])));
        addSummary(summary, "WR_DM_MM" + C + "bq_TMM" + C, run, diff(mpbq, thisRun("WR_P_TMM" + C)));
        addSummary(summary, "WR_DM_MM" + C + "_MM" + C + "bq", run, diff(mp, mpbq));
        addSummary(summary, "WRB_S_MM" + C, run, ratio(ms, arithmeticMean(rd.pts["S_MM" + C])));
        const MeanResult tp = thisRun("WR_P_TMM" + C);
        const MeanResult gp = thisRun("WR_P_Target" + C);
        const MeanResult ts = thisRun((tmmCore ? "WR_SC_TMM" : "WR_S_TMM") + C);
        const MeanResult gs = thisRun("WR_S_Target" + C);
        addSummary(summary, "WR_DM_MM" + C + "_TMM" + C, run, diff(mp, tp));
        addSummary(summary, "WR_DM_MM" + C + "b_TMM" + C, run, diff(mpb, tp));
        addSummary(summary, "WR_DM_Target" + C + "_MM" + C, run, diff(gp, mp));
        addSummary(summary, "WR_DM_MM" + C + "_MM" + C + "b", run, diff(mp, mpb));
        addSummary(summary, "WR_SRM_MM" + C + "_TMM" + C, run, ratio(ms, ts));
        addSummary(summary, "WR_SRM_Target" + C + "_MM" + C, run, ratio(gs, ms));
      }
    }
    // [CHANGE] Whole-run charge ratios, same pairs as the per-bin R_ ratios,
    // and their comparison with the per-run mean of the per-bin ratios.
    // const vector<pair<string, string>> wrRatios = {
    //     {"TMMX", "LG"}, {"TargetX", "LG"}, {"TargetX", "TMMX"},
    //     {"TMMY", "LG"}, {"TargetY", "LG"}, {"TargetY", "TMMY"},
    //     {"TargetX", "TargetY"}, {"TMMX", "TMMY"}};
    // [CHANGE] MM pairs appended (wrQ["MM<c>"] filled in the MM block above).
    const vector<pair<string, string>> wrRatios = {
        {"TMMX", "LG"}, {"TargetX", "LG"}, {"TargetX", "TMMX"},
        {"TMMY", "LG"}, {"TargetY", "LG"}, {"TargetY", "TMMY"},
        {"TargetX", "TargetY"}, {"TMMX", "TMMY"},
        {"MMX", "LG"}, {"MMX", "TMMX"}, {"TargetX", "MMX"},
        {"MMY", "LG"}, {"MMY", "TMMY"}, {"TargetY", "MMY"},
        {"MMX", "MMY"}};
    for (const auto& r : wrRatios) {
        const string tail = r.first + "_" + r.second;
        const MeanResult wr = ratio(wrQ[r.first], wrQ[r.second]);
        addSummary(summary, "WR_R_" + tail, run, wr);
        addSummary(summary, "WRB_R_" + tail, run, ratio(wr, thisRun("R_" + tail)));
    }
    return true;
}

// ------------------------------ drawing -----------------------------------
unique_ptr<TGraphErrors> makeGraph(const Points& pts, int color, int marker) {
    auto g = make_unique<TGraphErrors>();
    for (const auto& kv : pts) {
        const Point& p = kv.second;
        const int i = g->GetN();
        g->SetPoint(i, p.x, p.y);
        g->SetPointError(i, p.ex, p.ey);
    }
    g->SetMarkerStyle(marker);
    g->SetMarkerSize(0.6);
    g->SetMarkerColor(color);
    g->SetLineColor(color);
    return g;
}

string runDate(const RunData& rd) {
    for (const auto& kv : rd.pts) {
        if (kv.second.empty()) continue;
        const time_t t = static_cast<time_t>(kv.second.begin()->first);
        char buf[32];
        strftime(buf, sizeof(buf), "%d/%m/%Y", gmtime(&t));
        return buf;
    }
    return "";
}

// drawing of one run cell
//   +--------------------------------------+
//   | TOP: detectors overlaid (70%)        |  no X labels
//   +--------------------------------------+
//   | BOTTOM: ratio / difference (30%)     |  time axis labels
//   +--------------------------------------+
// Both panels share the same time range so points line up vertically.
// Objects are created with kCanDelete so the canvas owns and frees them.
constexpr double BOTTOM_FRAC = 0.32; // fraction of the cell height for the bottom panel
constexpr double BASE_TEXT   = 0.030; // text size relative to the whole cell height
// [CHANGE] Axis labels/titles were too small to read (BASE_TEXT = 0.030 of a
// 450 px cell ~ 13 px). Axes now use AXIS_TEXT (~50% larger); legends and
// "no data" texts keep BASE_TEXT. Axis titles were shortened accordingly.
constexpr double AXIS_TEXT   = 0.045;
// All Run4 RunIDs are 80xxx: summary plots show run = RunID - 80000 (last 3 digits) on the X axis
constexpr int    RUN_OFFSET  = 80000;
// [CHANGE] TLegend::SetMargin = fraction of each legend column kept for the
// marker. With 3-4 columns spread over the pad the default 0.25 left a large
// gap between the dot and its text; 0.10 keeps them close.
constexpr double LEGEND_MARGIN = 0.10;     // summary canvases (wide legend columns)
constexpr double LEGEND_MARGIN_PAD = 0.18; // per-run cells: columns ~4x narrower, 0.10 made the dot touch the text
// [CHANGE] offset of the "HH:MM/dd/mm" time labels below the X axis (x panel scale);
// the old 0.01 x scale made the two-line labels touch the axis.
constexpr double TIME_LABEL_OFFSET = 0.032;

// Time range covering every point (and its bin width) of both panels.
void timeRange(const RunData& rd, const Category& cat, double& xmin, double& xmax) {
    xmin = numeric_limits<double>::infinity();
    xmax = -xmin;
    for (const auto* list : {&cat.curves, &cat.bottom}){
        for (const Curve& c : *list){
            for (const auto* m : {&rd.pts, &rd.zeros}) {
                auto it = m->find(c.key);
                if (it == m->end()) continue;
                for (const auto& kv : it->second) {
                    xmin = min(xmin, kv.second.x - kv.second.ex);
                    xmax = max(xmax, kv.second.x + kv.second.ex);
                }
            }
        }
    }
    const double pad = 0.02 * max(xmax - xmin, 60.);
    xmin -= pad;
    xmax += pad;
}

// quantile() is defined further down, near drawSummary.
double quantile(vector<double> v, double q);

// Draw one list of curves in the current (sub-)pad. scale converts the cell text size to this panel (ROOT sizes are relative to the pad height).
// Returns false when none of the curves has points.
bool drawPanel(const RunData& rd, const vector<Curve>& curves, const string& yTitle, double ref, double xmin, double xmax, double scale, bool isTop, const TString& title) {
    auto* mg = new TMultiGraph();
    mg->SetBit(kCanDelete);
    auto* leg = new TLegend(0.15, isTop ? 0.78 : 0.80, 0.97, isTop ? 0.88 : 0.96);
    leg->SetBit(kCanDelete);
    leg->SetNColumns(static_cast<int>(curves.size()) + 1);
    leg->SetMargin(LEGEND_MARGIN_PAD); // [CHANGE] text closer to the marker (default 0.25 of the column width)
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(BASE_TEXT * scale);

    // Y range from the valid points only: placeholders (+/- ZERO_RATIO_ERROR)
    // must not squeeze the interesting part of the plot.
    double lo = numeric_limits<double>::infinity(), hi = -lo;
    TGraph* zeroEntry = nullptr; // first placeholder graph, used for the legend
    vector<double> yvals;        // [CHANGE] valid Y values, for the robust bottom range
    for (const Curve& c : curves) {
        auto it = rd.pts.find(c.key);
        if (it == rd.pts.end() || it->second.empty()) continue;
        for (const auto& kv : it->second) {
            lo = min(lo, kv.second.y - kv.second.ey);
            hi = max(hi, kv.second.y + kv.second.ey);
            yvals.push_back(kv.second.y); // [CHANGE] for the robust bottom range
        }
        TGraphErrors* g = makeGraph(it->second, c.color, 20).release();
        mg->Add(g, "P");
        leg->AddEntry(g, c.label.c_str(), "p");
        auto iz = rd.zeros.find(c.key);
        if (iz != rd.zeros.end() && !iz->second.empty()) {
            // TGraphErrors* gz = makeGraph(iz->second, c.color, 24).release();
            // [CHANGE] placeholders drawn as OPEN dots only: the vertical error
            // (ZERO_RATIO_ERROR x mean, i.e. +/-100%) cluttered the ratio panels.
            // The error is still stored in rd.zeros / Graphs/run_*/g*_zero.
            Points zeroNoErr = iz->second;
            for (auto& z : zeroNoErr) z.second.ey = 0.;
            TGraphErrors* gz = makeGraph(zeroNoErr, c.color, 24).release();
            mg->Add(gz, "P");
            if (!zeroEntry) zeroEntry = gz;
        }
    }
    if (!mg->GetListOfGraphs() || mg->GetListOfGraphs()->IsEmpty()) {
        delete mg;
        delete leg;
        // Empty bottom panel: still draw an empty frame with the time
        // axis, otherwise the cell (top has no X labels) would have no time at all.
        if (!isTop && xmin < xmax) {
            TH1F* frame = gPad->DrawFrame(xmin, 0., xmax, 1.); // owned by the pad
            // frame->SetTitle(Form(";Time (%s);%s", TIME_OFFSET, yTitle.c_str()));
            // frame->SetTitle(Form(";Time;%s", yTitle.c_str()));
            frame->SetTitle(Form(";;%s", yTitle.c_str())); // no X title (see drawPanel below)
            TAxis* fx = frame->GetXaxis();
            fx->SetTimeDisplay(1);
            fx->SetTimeFormat(TIME_FORMAT);
            fx->SetTimeOffset(0, TIME_OFFSET);
            fx->SetNdivisions(505);
            // fx->SetLabelSize(BASE_TEXT * scale);
            // fx->SetTitleSize(BASE_TEXT * scale);
            // fx->SetLabelOffset(0.02 * scale / 2.);
            // fx->SetTitleOffset(2.1);
            fx->SetLabelSize(AXIS_TEXT * scale);
            fx->SetTitleSize(AXIS_TEXT * scale);
            // fx->SetLabelOffset(0.02 * scale / 2.);
            fx->SetLabelOffset(TIME_LABEL_OFFSET * scale); // [CHANGE] time labels pushed down
            fx->SetTitleOffset(1.0);
            frame->GetYaxis()->SetLabelSize(0.);
            frame->GetYaxis()->SetNdivisions(0); // no Y ticks on the empty frame
            // frame->GetYaxis()->SetTitleSize(BASE_TEXT * scale);
            // frame->GetYaxis()->SetTitleOffset(1.4);
            frame->GetYaxis()->SetTitleSize(AXIS_TEXT * scale); 
            frame->GetYaxis()->SetTitleOffset(1.0);
        }
        auto* t = new TLatex(0.5, isTop ? 0.5 : 0.7, isTop ? Form("%s: no data", title.Data()) : "no comparison available");
        t->SetBit(kCanDelete);
        t->SetNDC();
        t->SetTextAlign(22);
        t->SetTextSize(BASE_TEXT * scale);
        t->Draw();
        return false;
    }
    if (zeroEntry) leg->AddEntry(zeroEntry, "zero (=1)", "p");

    // mg->SetTitle(Form("%s;%s;%s", isTop ? title.Data() : "", isTop ? "" : Form("Time (%s)", TIME_OFFSET), yTitle.c_str()));
    // shorter X title "Time" (larger axis text needs short titles).
    // mg->SetTitle(Form("%s;%s;%s", isTop ? title.Data() : "", isTop ? "" : "Time", yTitle.c_str()));
    // no X title at all: with the larger labels "Time" overlapped the last
    // "HH:MM/dd/mm" label, which is self-explanatory anyway.
    mg->SetTitle(Form("%s;;%s", isTop ? title.Data() : "", yTitle.c_str()));
    mg->Draw("AP");
    mg->GetXaxis()->SetLimits(xmin, xmax); // same time range in both panels
    // Bottom panel: robust Y range from the 2%-98% quantiles of the
    // valid points, so a few extreme bins do not flatten the comparison
    // (those bins are simply outside the panel). Top panel: full min/max.
    if (!isTop && !yvals.empty()) {
        const double q1 = quantile(yvals, 0.02), q2 = quantile(yvals, 0.98);
        if (isfinite(q1) && isfinite(q2)) {
            lo = max(lo, q1 - 0.5 * (q2 - q1));
            hi = min(hi, q2 + 0.5 * (q2 - q1));
        }
    }
    if (isfinite(lo) && isfinite(hi)) {
        const double margin = max(0.1 * (hi - lo), 1e-3 * max(fabs(hi), 1.));
        mg->SetMinimum(lo - margin);
        mg->SetMaximum(hi + (isTop ? 3. : 4.) * margin); // room for the legend
    }
    TAxis* ax = mg->GetXaxis();
    TAxis* ay = mg->GetYaxis();
    ax->SetTimeDisplay(1);
    ax->SetTimeFormat(TIME_FORMAT);
    ax->SetTimeOffset(0, TIME_OFFSET);
    ax->SetNdivisions(505);
    ax->SetTickLength(0.03 * scale);
    // optimized divisions -> round tick labels in the bottom panel too.
    ay->SetNdivisions(isTop ? 505 : 504, kTRUE);
    // ay->SetLabelSize(BASE_TEXT * scale);
    // ay->SetTitleSize(BASE_TEXT * scale);
    // ay->SetTitleOffset(1.4); // sizes are scaled, so the same offset fits both panels
    // larger axis text (AXIS_TEXT); title offset reduced since the
    // offset is proportional to the (now bigger) title size.
    ay->SetLabelSize(AXIS_TEXT * scale);
    ay->SetTitleSize(AXIS_TEXT * scale);
    ay->SetTitleOffset(1.0);
    if (isTop) {
        ax->SetLabelSize(0.); // the time labels live on the bottom panel only
        ax->SetTitleSize(0.);
    } else {
        // ax->SetLabelSize(BASE_TEXT * scale);
        // ax->SetTitleSize(BASE_TEXT * scale);
        // ax->SetLabelOffset(0.02 * scale / 2.);
        // ax->SetTitleOffset(2.1);
        ax->SetLabelSize(AXIS_TEXT * scale);
        ax->SetTitleSize(AXIS_TEXT * scale);
        // ax->SetLabelOffset(0.02 * scale / 2.);
        ax->SetLabelOffset(TIME_LABEL_OFFSET * scale); // [CHANGE] time labels pushed down (they touched the axis)
        ax->SetTitleOffset(1.0);
    }
    if (isfinite(ref)) {
        auto* line = new TLine(xmin, ref, xmax, ref);
        line->SetBit(kCanDelete);
        line->SetLineStyle(2);
        line->SetLineColor(kGray + 2);
        line->Draw();
    }
    leg->Draw();
    gPad->SetGrid();
    return true;
}

// [CHANGE] Small "TMM: <mode> / <method>" label in the top-right corner of a
// canvas, so every PDF page says which TMM analysis it comes from.
void stampConfig(TCanvas* c) {
    c->cd();
    // auto* t = new TLatex(0.995, 0.997, Form("TMM: %s / %s", gTmmMode.Data(), gTmmMethod.Data()));
    // [CHANGE] MM methods added to the page stamp
    // auto* t = new TLatex(0.995, 0.997, Form("TMM: %s / %s   MM: front %s, back %s (pos. only)", gTmmMode.Data(), gTmmMethod.Data(), MM_FRONT_METHOD, MM_BACK_METHOD));
    // [CHANGE] back planes: seeded background-subtracted Projection-X positions
    // auto* t = new TLatex(0.995, 0.997, Form("TMM: %s / %s   MM: front %s, back %s BkgSub (pos. only, seeded by front)", gTmmMode.Data(), gTmmMethod.Data(), MM_FRONT_METHOD, MM_BACK_METHOD));
    // [CHANGE] MM front width and back mode from the configuration
    auto* t = new TLatex(0.995, 0.997, Form("TMM: %s / %s   MM: front %s (%s), back %s %s (pos. only)", gTmmMode.Data(), gTmmMethod.Data(), MM_FRONT_METHOD, mmFrontSigmaPar(), MM_BACK_METHOD, MM_BACK_MODE));
    t->SetBit(kCanDelete);
    t->SetNDC();
    t->SetTextAlign(33);
    t->SetTextFont(62);
    t->SetTextSize(0.014);
    t->SetTextColor(kGray + 2);
    t->Draw();
}

void drawPad(const RunData& rd, const Category& cat) {
    TVirtualPad* cell = gPad;
    const TString base = cell->GetName();
    const TString title = Form("Run %07d  %s", rd.run, runDate(rd).c_str());
    double xmin, xmax;
    timeRange(rd, cat, xmin, xmax);

    auto* top = new TPad(base + "_top", "", 0., BOTTOM_FRAC, 1., 1.);
    top->SetBit(kCanDelete);
    top->SetTopMargin(0.11);
    top->SetBottomMargin(0.015);
    top->SetLeftMargin(0.14);
    top->SetRightMargin(0.03);
    top->Draw();
    auto* bot = new TPad(base + "_bot", "", 0., 0., 1., BOTTOM_FRAC);
    bot->SetBit(kCanDelete);
    bot->SetTopMargin(0.03);
    bot->SetBottomMargin(0.42);
    bot->SetLeftMargin(0.14);
    bot->SetRightMargin(0.03);
    bot->Draw();

    top->cd();
    // Top panel: the dashed line at 1 only for normalized quantities.
    drawPanel(rd, cat.curves, cat.yTitle, cat.unitLine ? 1. : numeric_limits<double>::quiet_NaN(), xmin, xmax, 1. / (1. - BOTTOM_FRAC), true, title);
    bot->cd();
    drawPanel(rd, cat.bottom, cat.bottomTitle, cat.bottomRef, xmin, xmax, 1. / BOTTOM_FRAC, false, title);
    cell->cd();
}

//  A run is drawn if it has data in the top OR in the bottom panel.
bool hasData(const RunData& rd, const Category& cat) {
    for (const auto* list : {&cat.curves, &cat.bottom})
        for (const Curve& c : *list) {
            // [CHANGE] skip curves not matching cat.needs (see Category::needs)
            if (!cat.needs.empty() && c.key.find(cat.needs) == string::npos) continue;
            auto it = rd.pts.find(c.key);
            if (it != rd.pts.end() && !it->second.empty()) return true;
        }
    return false;
}

// One category: only the runs with at least one curve of that category are
// drawn, 9 per canvas; canvases saved in the ROOT file and in one multi-page PDF.
void drawCategory(const vector<RunData>& allRuns, const Category& cat, TFile* out) {
    vector<const RunData*> runs;
    for (const RunData& rd : allRuns)
        if (hasData(rd, cat)) runs.push_back(&rd);
    if (runs.empty()) {
        cout << "  " << cat.name << ": no data in any run, skipped\n";
        return;
    }
    TDirectory* dir = out->mkdir(cat.name.c_str());
    // const TString pdf = Form("%s/Comparison_%s.pdf", PDF_DIR, cat.name.c_str());
    const TString pdf = Form("%s/Comparison_%s.pdf", gPdfDir.Data(), cat.name.c_str()); // [CHANGE] per-configuration PDF dir
    const int nPages = (static_cast<int>(runs.size()) + RUNS_PER_CANVAS - 1) / RUNS_PER_CANVAS;
    for (int page = 0; page < nPages; ++page) {
        const int first = page * RUNS_PER_CANVAS;
        const int last = min<int>(first + RUNS_PER_CANVAS, runs.size()) - 1;
        const TString name = Form("c_%s_%02d", cat.name.c_str(), page + 1);
        auto c = make_unique<TCanvas>(name, Form("%s: runs %d-%d", cat.name.c_str(), runs[first]->run, runs[last]->run), CANVAS_W, CANVAS_H);
        c->Divide(PAD_COLS, PAD_ROWS);
        for (int i = first; i <= last; ++i) {
            c->cd(i - first + 1);
            drawPad(*runs[i], cat);
        }
        stampConfig(c.get()); // [CHANGE] TMM mode/method label on the page
        dir->cd();
        c->Write();
        // Multi-page PDF: "(" opens, ")" closes; a single page needs neither.
        const char* opt = nPages == 1 ? "" : page == 0 ? "(" : page == nPages - 1 ? ")" : "";
        c->Print(pdf + opt, Form("Title:%s", name.Data()));
    }
    cout << "  " << cat.name << ": " << runs.size() << " runs, " << nPages << " canvases -> " << pdf << '\n';
}

double quantile(vector<double> v, double q) {
    if (v.empty()) return numeric_limits<double>::quiet_NaN();
    sort(v.begin(), v.end());
    const double pos = q * (v.size() - 1);
    const size_t i = static_cast<size_t>(pos);
    if (i + 1 >= v.size()) return v.back();
    return v[i] + (pos - i) * (v[i + 1] - v[i]);
}

// Run-level summary: per-run means vs RunID, one canvas per group.
// relative=true divides every run mean by the Run4 MEDIAN of that quantity
// (the median, not the mean, so a few pathological runs do not move the reference), and detectors in different units share the same axis.
// The Y range is robust (5%-95% quantiles, widened): runs falling outside
// are listed in the log as outliers instead of squeezing the plot.
void drawSummary(const RunSummary& summary, const char* name, const char* yTitle, const vector<Curve>& curves, bool relative,  TDirectory* dir, const TString& pdf, const char* pdfOpt) {
    auto c = make_unique<TCanvas>(name, name, CANVAS_W, CANVAS_H / 2);
    // explicit margins: the global gStyle bottom margin (0.02) cut the
    // RunID labels; room is now left for the larger X/Y labels and titles.
    c->SetBottomMargin(0.17);
    c->SetLeftMargin(0.08);
    c->SetRightMargin(0.02);
    auto* mg = new TMultiGraph();
    mg->SetBit(kCanDelete);
    auto* leg = new TLegend(0.10, 0.82, 0.95, 0.92);
    leg->SetBit(kCanDelete);
    leg->SetNColumns(static_cast<int>(curves.size()));
    leg->SetMargin(LEGEND_MARGIN); // [CHANGE] text closer to the marker (default 0.25 of the column width)
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(0.045);
    double xmin = numeric_limits<double>::infinity(), xmax = -xmin;
    vector<double> allY;
    vector<pair<string, RunAverage>> drawn; // for the outlier report
    for (const Curve& cv : curves) {
        auto it = summary.find(cv.key);
        if (it == summary.end() || it->second.empty()) continue;
        vector<RunAverage> rows = it->second;
        sort(rows.begin(), rows.end(),
             [](const RunAverage& a, const RunAverage& b) { return a.run < b.run; });
        double scale = 1.;
        if (relative) {
            vector<double> v;
            for (const auto& r : rows) v.push_back(r.mean);
            const double med = quantile(v, 0.5);
            if (!isfinite(med) || med == 0.) continue;
            scale = 1. / med;
        }
        auto* g = new TGraphErrors();
        for (const auto& r : rows) {
            const int i = g->GetN();
            // g->SetPoint(i, r.run, r.mean * scale);
            g->SetPoint(i, r.run - RUN_OFFSET, r.mean * scale);
            g->SetPointError(i, 0., r.sem * fabs(scale));
            // xmin = min(xmin, double(r.run));
            // xmax = max(xmax, double(r.run));
            xmin = min(xmin, double(r.run - RUN_OFFSET)); 
            xmax = max(xmax, double(r.run - RUN_OFFSET));
            allY.push_back(r.mean * scale);
            drawn.push_back({cv.label, {r.run, r.mean * scale, r.sem * fabs(scale)}});
        }
        g->SetMarkerStyle(20);
        g->SetMarkerSize(1.1);
        g->SetMarkerColor(cv.color);
        g->SetLineColor(cv.color);
        mg->Add(g, "P");
        leg->AddEntry(g, cv.label.c_str(), "p");
    }
    if (mg->GetListOfGraphs() && !mg->GetListOfGraphs()->IsEmpty()) {
        // mg->SetTitle(Form("%s;Run ID;%s", name, yTitle));
        // mg->SetTitle(Form("%s;Run - %d;%s", name, RUN_OFFSET, yTitle));
        mg->SetTitle(Form("%s;Run;%s", name, yTitle)); // [CHANGE] title "Run" only (values are still RunID - 80000)
        mg->Draw("AP");
        // mg->GetYaxis()->SetTitleOffset(0.8); 
        // [CHANGE] larger axis text (canvas is half height: AXIS_TEXT x 1.5).
        for (TAxis* a : {mg->GetXaxis(), mg->GetYaxis()}) {
            a->SetLabelSize(1.5 * AXIS_TEXT);
            a->SetTitleSize(1.5 * AXIS_TEXT);
        }
        mg->GetYaxis()->SetTitleOffset(0.55);
        mg->GetXaxis()->SetTitleOffset(0.9);
        const double q05 = quantile(allY, 0.05), q95 = quantile(allY, 0.95);
        const double w = max(q95 - q05, 1e-3 * max(fabs(q95), 1.));
        const double ylo = q05 - 0.5 * w, yhi = q95 + 1.0 * w; // top: legend
        mg->SetMinimum(ylo);
        mg->SetMaximum(yhi);
        for (const auto& d : drawn){
            if (d.second.mean < ylo || d.second.mean > yhi) cout << "    " << name << " OUTLIER (outside plot): run " << d.second.run << " " << d.first << " = " << d.second.mean << " +/- " << d.second.sem << '\n';
        }
        if (relative) {
            auto* line = new TLine(xmin, 1., xmax, 1.);
            line->SetBit(kCanDelete);
            line->SetLineStyle(2);
            line->SetLineColor(kGray + 2);
            line->Draw();
        }
        leg->Draw();
        c->SetGrid();
    } else {
        delete mg;
        delete leg;
    }
    stampConfig(c.get()); // [CHANGE] TMM mode/method label on the page
    dir->cd();
    c->Write();
    c->Print(pdf + pdfOpt, Form("Title:%s", name));
}

// ======================= EXTENDED ANALYSIS ========================
// Everything below is ADDED on top of the plots above, which are unchanged.
//
// (a) Distribution double plots per run (same layout as the reference plot):
//     TOP   : distribution of the normalized charge Q/<Q> of EACH detector in
//             the run, one histogram per detector, normalized to unit area
//             (shape only); legend with unbinned mean and RMS;
//     BOTTOM: bin-by-bin ratio of those distributions (e.g. TMM X / LG).
//             ~1 everywhere = the two detectors fluctuate in the same way;
//             structure = one detector has tails/drop-outs the other misses.
// (b) Single plots per run where a double plot has no meaning: distribution
//     of the normalized time-bin ratios. Its RMS is the relative stability of
//     the detector pair (placeholders of the zero rule are NOT included).
// (c) Summary: double plots (top: detectors, bottom: their comparison) for
//     run means and run RMS, plus single TGraphs of every run-level quantity
//     (like RunSummary in CompareRun4.C) and per-run single TGraphs.
// [CHANGE] TH1 distribution analysis: disabled (see DO_TH1_DIST at the top).
#if DO_TH1_DIST
// ~100 time bins per run: 25 bins keep enough entries per bin for the ratio.
// Bins outside the range (beam off ~0, spikes) are reported as "out" in the legend.
constexpr int    DIST_NBINS = 25;
constexpr double DIST_MIN   = 0.5, DIST_MAX  = 1.5; // normalized charge range
constexpr double RDIST_MIN  = 0.8, RDIST_MAX = 1.2; // normalized ratio range (RMS ~0.5-5%)

struct HistRatio { string num, den, label; int color; };
struct HistCategory {
    string name, xTitle;
    double xmin, xmax;
    vector<Curve> curves;      // top panel (or the only panel)
    vector<HistRatio> ratios;  // bottom panel; empty -> single panel
};
#endif // end of disabled TH1 block (rmsOf below is still used)

// RMS of the values with |y| > minAbsY (to skip beam-off bins), SEM-like
// error RMS/sqrt(2(n-1)). Stored in a MeanResult so it fits addSummary.
MeanResult rmsOf(const Points& pts, double minAbsY) {
    MeanResult out;
    vector<double> v;
    for (const auto& kv : pts)
        if (fabs(kv.second.y) > minAbsY) v.push_back(kv.second.y);
    if (v.size() < 2) return out;
    double sum = 0.;
    for (double y : v) sum += y;
    const double mean = sum / v.size();
    double sq = 0.;
    for (double y : v) sq += (y - mean) * (y - mean);
    out.n = v.size();
    out.value = sqrt(sq / (v.size() - 1.));
    out.sem = out.value / sqrt(2. * (v.size() - 1.));
    return out;
}

// TH1 distribution analysis: disabled (see DO_TH1_DIST at the top).
#if DO_TH1_DIST
TString uniqueName(const char* base) {
    static int counter = 0;
    return Form("%s_%d", base, counter++);
}

// Unit-area histogram of the point values; owned by the pad (kCanDelete).
TH1D* makeDist(const Points& pts, const HistCategory& cat, int color) {
    auto* h = new TH1D(uniqueName("hDist"), "", DIST_NBINS, cat.xmin, cat.xmax);
    h->SetDirectory(nullptr);
    h->Sumw2();
    for (const auto& kv : pts) h->Fill(kv.second.y);
    if (h->Integral() > 0.) h->Scale(1. / h->Integral());
    h->SetLineColor(color);
    h->SetLineWidth(2);
    h->SetMarkerColor(color);
    h->SetBit(kCanDelete);
    return h;
}

void styleAxes(TAxis* ax, TAxis* ay, double scale, bool showX) {
    ay->SetLabelSize(BASE_TEXT * scale);
    ay->SetTitleSize(BASE_TEXT * scale);
    ay->SetTitleOffset(1.4);
    ax->SetTickLength(0.03 * scale);
    ax->SetLabelSize(showX ? BASE_TEXT * scale : 0.);
    ax->SetTitleSize(showX ? BASE_TEXT * scale : 0.);
    ax->SetLabelOffset(0.01 * scale / 2.);
    ax->SetTitleOffset(scale > 1.5 ? 0.85 : 1.2); // bottom sub-panel vs single panel
}

#endif // drawNoData stays active: it is used by the summary panels

void drawNoData(const char* text, double scale) {
    auto* t = new TLatex(0.5, 0.5, text);
    t->SetBit(kCanDelete);
    t->SetNDC();
    t->SetTextAlign(22);
    t->SetTextSize(BASE_TEXT * scale);
    t->Draw();
}

// TH1 distribution analysis: disabled (see DO_TH1_DIST at the top).
#if DO_TH1_DIST
// Top (or single) panel: one distribution per detector. Returns the drawn
// histograms by key, used to build the bottom-panel ratios.
map<string, TH1D*> drawDistPanel(const RunData& rd, const HistCategory& cat, double scale, bool showX, const TString& title) {
    map<string, TH1D*> hists;
    auto* leg = new TLegend(0.50, 0.58, 0.97, 0.88);
    leg->SetBit(kCanDelete);
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(0.85 * BASE_TEXT * scale);
    double ymax = 0.;
    for (const Curve& c : cat.curves) {
        auto it = rd.pts.find(c.key);
        if (it == rd.pts.end() || it->second.empty()) continue;
        TH1D* h = makeDist(it->second, cat, c.color);
        hists[c.key] = h;
        ymax = max(ymax, h->GetMaximum());
        const MeanResult m = arithmeticMean(it->second);
        const MeanResult r = rmsOf(it->second, -1.);
        size_t out = 0;
        for (const auto& kv : it->second)
            if (kv.second.y < cat.xmin || kv.second.y >= cat.xmax) ++out;
        leg->AddEntry(h, Form("%s  #mu=%.3f  RMS=%.3f  out=%.0f%%", c.label.c_str(), m.value,
                              r.value, 100. * out / it->second.size()), "l");
    }
    if (hists.empty()) {
        delete leg;
        drawNoData(Form("%s: no data", title.Data()), scale);
        return hists;
    }
    bool first = true;
    for (const Curve& c : cat.curves) {
        auto it = hists.find(c.key);
        if (it == hists.end()) continue;
        TH1D* h = it->second;
        if (first) {
            h->SetTitle(Form("%s;%s;Fraction of time bins", title.Data(), cat.xTitle.c_str()));
            h->SetMaximum(1.6 * ymax); // room for the legend
            h->SetMinimum(0.);
            h->Draw("HIST");
            styleAxes(h->GetXaxis(), h->GetYaxis(), scale, showX);
            first = false;
        } else {
            h->Draw("HIST SAME");
        }
    }
    leg->Draw();
    gPad->SetGrid();
    return hists;
}

// Bottom panel: bin-by-bin ratios of the top distributions.
void drawDistRatioPanel(const map<string, TH1D*>& hists, const HistCategory& cat, double scale) {
    auto* leg = new TLegend(0.15, 0.80, 0.97, 0.96);
    leg->SetBit(kCanDelete);
    leg->SetNColumns(static_cast<int>(cat.ratios.size()));
    leg->SetMargin(LEGEND_MARGIN); // [CHANGE] text closer to the marker (default 0.25 of the column width)
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(BASE_TEXT * scale);
    vector<TH1D*> drawn;
    vector<double> vals;
    for (const HistRatio& r : cat.ratios) {
        auto in = hists.find(r.num), id = hists.find(r.den);
        if (in == hists.end() || id == hists.end()) continue;
        auto* h = static_cast<TH1D*>(in->second->Clone(uniqueName("hDistRatio")));
        h->SetDirectory(nullptr);
        h->Divide(id->second); // empty denominator bin -> 0 content, not drawn
        for (int b = 1; b <= h->GetNbinsX(); ++b)
            if (in->second->GetBinContent(b) <= 0. || id->second->GetBinContent(b) <= 0.) {
                h->SetBinContent(b, 0.);
                h->SetBinError(b, 0.);
            } else {
                vals.push_back(h->GetBinContent(b));
            }
        h->SetBit(kCanDelete);
        h->SetMarkerStyle(20);
        h->SetMarkerSize(0.6);
        h->SetMarkerColor(r.color);
        h->SetLineColor(r.color);
        h->SetLineWidth(1);
        leg->AddEntry(h, r.label.c_str(), "p");
        drawn.push_back(h);
    }
    if (drawn.empty()) {
        delete leg;
        drawNoData("no comparison available", scale);
        return;
    }
    double lo = 0., hi = 2.;
    if (!vals.empty()) {
        const double q1 = quantile(vals, 0.05), q2 = quantile(vals, 0.95);
        const double w = max(q2 - q1, 0.1);
        lo = max(0., q1 - 0.5 * w);
        hi = q2 + 1.2 * w;
    }
    for (size_t i = 0; i < drawn.size(); ++i) {
        TH1D* h = drawn[i];
        if (i == 0) {
            h->SetTitle(Form(";%s;Ratio", cat.xTitle.c_str()));
            h->SetMinimum(lo);
            h->SetMaximum(hi);
            h->Draw("P E1");
            h->GetYaxis()->SetNdivisions(504, kTRUE);
            styleAxes(h->GetXaxis(), h->GetYaxis(), scale, true);
        } else {
            h->Draw("P E1 SAME");
        }
    }
    auto* line = new TLine(cat.xmin, 1., cat.xmax, 1.);
    line->SetBit(kCanDelete);
    line->SetLineStyle(2);
    line->SetLineColor(kGray + 2);
    line->Draw();
    leg->Draw();
    gPad->SetGrid();
}

void drawHistPad(const RunData& rd, const HistCategory& cat) {
    TVirtualPad* cell = gPad;
    const TString title = Form("Run %07d  %s", rd.run, runDate(rd).c_str());
    if (cat.ratios.empty()) { // single panel
        cell->SetBottomMargin(0.15);
        cell->SetTopMargin(0.11);
        cell->SetLeftMargin(0.14);
        cell->SetRightMargin(0.03);
        drawDistPanel(rd, cat, 1., true, title);
        return;
    }
    const TString base = cell->GetName();
    auto* top = new TPad(base + "_htop", "", 0., BOTTOM_FRAC, 1., 1.);
    top->SetBit(kCanDelete);
    top->SetTopMargin(0.11);
    top->SetBottomMargin(0.015);
    top->SetLeftMargin(0.14);
    top->SetRightMargin(0.03);
    top->Draw();
    auto* bot = new TPad(base + "_hbot", "", 0., 0., 1., BOTTOM_FRAC);
    bot->SetBit(kCanDelete);
    bot->SetTopMargin(0.03);
    bot->SetBottomMargin(0.42);
    bot->SetLeftMargin(0.14);
    bot->SetRightMargin(0.03);
    bot->Draw();
    top->cd();
    const map<string, TH1D*> hists = drawDistPanel(rd, cat, 1. / (1. - BOTTOM_FRAC), false, title);
    bot->cd();
    drawDistRatioPanel(hists, cat, 1. / BOTTOM_FRAC);
    cell->cd();
}

// Same paging as drawCategory: 9 runs per canvas, only runs with data.
void drawHistCategory(const vector<RunData>& allRuns, const HistCategory& cat, TFile* out) {
    vector<const RunData*> runs;
    for (const RunData& rd : allRuns)
        for (const Curve& c : cat.curves) {
            auto it = rd.pts.find(c.key);
            if (it != rd.pts.end() && !it->second.empty()) { runs.push_back(&rd); break; }
        }
    if (runs.empty()) {
        cout << "  " << cat.name << ": no data in any run, skipped\n";
        return;
    }
    TDirectory* dir = out->mkdir(cat.name.c_str());
    // const TString pdf = Form("%s/Comparison_%s.pdf", PDF_DIR, cat.name.c_str());
    const TString pdf = Form("%s/Comparison_%s.pdf", gPdfDir.Data(), cat.name.c_str()); // [CHANGE] per-configuration PDF dir
    const int nPages = (static_cast<int>(runs.size()) + RUNS_PER_CANVAS - 1) / RUNS_PER_CANVAS;
    for (int page = 0; page < nPages; ++page) {
        const int first = page * RUNS_PER_CANVAS;
        const int last = min<int>(first + RUNS_PER_CANVAS, runs.size()) - 1;
        const TString name = Form("c_%s_%02d", cat.name.c_str(), page + 1);
        auto c = make_unique<TCanvas>(name, Form("%s: runs %d-%d", cat.name.c_str(), runs[first]->run, runs[last]->run), CANVAS_W, CANVAS_H);
        c->Divide(PAD_COLS, PAD_ROWS);
        for (int i = first; i <= last; ++i) {
            c->cd(i - first + 1);
            drawHistPad(*runs[i], cat);
        }
        dir->cd();
        c->Write();
        const char* opt = nPages == 1 ? "" : page == 0 ? "(" : page == nPages - 1 ? ")" : "";
        c->Print(pdf + opt, Form("Title:%s", name.Data()));
    }
    cout << "  " << cat.name << ": " << runs.size() << " runs, " << nPages << " canvases -> " << pdf << '\n';
}
#endif // end of disabled TH1 block

// ----------------------------- summary extras -----------------------------
// Run-level graph of one summary key; relative -> divided by the Run4 median.
TGraphErrors* makeSummaryGraph(const RunSummary& summary, const string& key, bool relative, int color) {
    auto it = summary.find(key);
    if (it == summary.end() || it->second.empty()) return nullptr;
    vector<RunAverage> rows = it->second;
    sort(rows.begin(), rows.end(),
         [](const RunAverage& a, const RunAverage& b) { return a.run < b.run; });
    double scale = 1.;
    if (relative) {
        vector<double> v;
        for (const auto& r : rows) v.push_back(r.mean);
        const double med = quantile(v, 0.5);
        if (!isfinite(med) || med == 0.) return nullptr;
        scale = 1. / med;
    }
    auto* g = new TGraphErrors();
    for (const auto& r : rows) {
        const int i = g->GetN();
        // g->SetPoint(i, r.run, r.mean * scale);
        g->SetPoint(i, r.run - RUN_OFFSET, r.mean * scale);
        g->SetPointError(i, 0., r.sem * fabs(scale));
    }
    g->SetMarkerStyle(20);
    g->SetMarkerSize(1.1);
    g->SetMarkerColor(color);
    g->SetLineColor(color);
    return g;
}

// One panel of a summary double plot, RunID on X (robust Y range, outliers logged).
void drawSummaryPanel(const RunSummary& summary, const vector<Curve>& curves, bool relative, const char* yTitle, double scale, bool isTop, double xmin, double xmax, const char* name) {
    auto* mg = new TMultiGraph();
    mg->SetBit(kCanDelete);
    auto* leg = new TLegend(0.10, isTop ? 0.80 : 0.82, 0.97, isTop ? 0.90 : 0.96);
    leg->SetBit(kCanDelete);
    leg->SetNColumns(static_cast<int>(curves.size()));
    leg->SetMargin(LEGEND_MARGIN); // [CHANGE] text closer to the marker (default 0.25 of the column width)
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(BASE_TEXT * scale);
    vector<double> ys;
    map<string, vector<double>> curveYs; // [CHANGE] per-curve values for the Y range
    vector<pair<string, pair<int, double>>> drawn;
    for (const Curve& cv : curves) {
        TGraphErrors* g = makeSummaryGraph(summary, cv.key, relative, cv.color);
        if (!g) continue;
        // [CHANGE] whole-run values (WR_ keys) drawn with OPEN markers, the
        // per-run averages over time bins with full markers, same color.
        // if (cv.key.compare(0, 3, "WR_") == 0) g->SetMarkerStyle(24);
        // [CHANGE] RunLevel shows whole-run values only: nothing to tell apart, full markers
        mg->Add(g, "P");
        leg->AddEntry(g, cv.label.c_str(), "p");
        for (int i = 0; i < g->GetN(); ++i) {
            ys.push_back(g->GetPointY(i));
            curveYs[cv.key].push_back(g->GetPointY(i)); // [CHANGE] per-curve values for the Y range
            // drawn.push_back({cv.label, {static_cast<int>(g->GetPointX(i)), g->GetPointY(i)}});
            drawn.push_back({cv.label, {static_cast<int>(g->GetPointX(i)) + RUN_OFFSET, g->GetPointY(i)}});
        }
    }
    if (ys.empty()) {
        delete mg;
        delete leg;
        drawNoData("no data", scale);
        return;
    }
    // mg->SetTitle(Form("%s;%s;%s", isTop ? name : "", isTop ? "" : "Run ID", yTitle));
    // mg->SetTitle(Form("%s;%s;%s", isTop ? name : "", isTop ? "" : Form("Run - %d", RUN_OFFSET), yTitle));
    mg->SetTitle(Form("%s;%s;%s", isTop ? name : "", isTop ? "" : "Run", yTitle)); // [CHANGE] title "Run" only
    mg->Draw("AP");
    mg->GetXaxis()->SetLimits(xmin, xmax);
    // const double q05 = quantile(ys, 0.05), q95 = quantile(ys, 0.95);
    // [CHANGE] range = union of the per-curve 5-95% quantiles: a curve with few
    // runs (MM: 6 of ~170) is no longer treated as an outlier of the others.
    double q05 = quantile(ys, 0.05), q95 = quantile(ys, 0.95);
    for (const auto& kv : curveYs) {
      q05 = min(q05, quantile(kv.second, 0.05));
      q95 = max(q95, quantile(kv.second, 0.95));
    }
    const double w = max(q95 - q05, 1e-3 * max(fabs(q95), 1.));
    const double ylo = q05 - 0.5 * w, yhi = q95 + (isTop ? 1.0 : 1.3) * w;
    mg->SetMinimum(ylo);
    mg->SetMaximum(yhi);
    for (const auto& d : drawn){
        if (d.second.second < ylo || d.second.second > yhi){
            cout << "    " << name << " OUTLIER (outside plot): run " << d.second.first << " " << d.first << " = " << d.second.second << '\n';
        }
    }
        
    mg->GetYaxis()->SetNdivisions(isTop ? 505 : 504, kTRUE);
    TAxis* ax = mg->GetXaxis();
    TAxis* ay = mg->GetYaxis();
    // ay->SetLabelSize(BASE_TEXT * scale);
    // ay->SetTitleSize(BASE_TEXT * scale);
    // ay->SetTitleOffset(0.8);
    ax->SetTickLength(0.03 * scale);
    // ax->SetLabelSize(isTop ? 0. : BASE_TEXT * scale);
    // ax->SetTitleSize(isTop ? 0. : BASE_TEXT * scale);
    // ax->SetTitleOffset(1.0);
    ay->SetLabelSize(AXIS_TEXT * scale);
    ay->SetTitleSize(AXIS_TEXT * scale);
    ay->SetTitleOffset(0.55);
    ax->SetLabelSize(isTop ? 0. : AXIS_TEXT * scale);
    ax->SetTitleSize(isTop ? 0. : AXIS_TEXT * scale);
    ax->SetTitleOffset(0.9);
    if (relative) {
        auto* line = new TLine(xmin, 1., xmax, 1.);
        line->SetBit(kCanDelete);
        line->SetLineStyle(2);
        line->SetLineColor(kGray + 2);
        line->Draw();
    }
    leg->Draw();
    gPad->SetGrid();
}

// Summary double plot: TOP detectors, BOTTOM their comparison, same RunID axis.
void drawSummaryDouble(const RunSummary& summary, const char* name,
                       const char* topTitle, const vector<Curve>& top, bool topRelative,
                       const char* botTitle, const vector<Curve>& bottom, bool botRelative,
                       TDirectory* dir, const TString& pdf, const char* pdfOpt) {
    double xmin = numeric_limits<double>::infinity(), xmax = -xmin;
    for (const auto* list : {&top, &bottom})
        for (const Curve& cv : *list) {
            auto it = summary.find(cv.key);
            if (it == summary.end()) continue;
            for (const auto& r : it->second) {
                // xmin = min(xmin, double(r.run));
                // xmax = max(xmax, double(r.run));
                xmin = min(xmin, double(r.run - RUN_OFFSET)); //    
                xmax = max(xmax, double(r.run - RUN_OFFSET));
            }
        }
    auto c = make_unique<TCanvas>(name, name, CANVAS_W, CANVAS_H * 3 / 4);
    if (xmin <= xmax) {
        xmin -= 3.;
        xmax += 3.;
        auto* pt = new TPad(Form("%s_top", name), "", 0., BOTTOM_FRAC, 1., 1.);
        pt->SetBit(kCanDelete);
        pt->SetTopMargin(0.10);
        pt->SetBottomMargin(0.015);
        pt->SetLeftMargin(0.08);
        pt->SetRightMargin(0.02);
        pt->Draw();
        auto* pb = new TPad(Form("%s_bot", name), "", 0., 0., 1., BOTTOM_FRAC);
        pb->SetBit(kCanDelete);
        pb->SetTopMargin(0.03);
        pb->SetBottomMargin(0.30);
        pb->SetLeftMargin(0.08);
        pb->SetRightMargin(0.02);
        pb->Draw();
        pt->cd();
        drawSummaryPanel(summary, top, topRelative, topTitle, 1. / (1. - BOTTOM_FRAC), true, xmin, xmax, name);
        pb->cd();
        drawSummaryPanel(summary, bottom, botRelative, botTitle, 1. / BOTTOM_FRAC, false, xmin, xmax, name);
        c->cd();
    }
    stampConfig(c.get()); // [CHANGE] TMM mode/method label on the page
    dir->cd();
    c->Write();
    c->Print(pdf + pdfOpt, Form("Title:%s", name));
}

// Y title and sub-directory of a quantity, from its key prefix.
pair<string, string> keyInfo(const string& key) {
    static const vector<pair<string, pair<string, string>>> table = {
        // [CHANGE] whole-run TMM keys (must precede the shorter prefixes below)
        {"WRB_",  {"WholeRunVsBins", "TMM whole-run vs bin average"}},
        {"WR_",   {"WholeRun",       "TMM whole-run value / comparison"}},
        // [CHANGE] core-width keys (CORE_SIGMA_METHODS)
        {"SRC_",  {"SigmaCoreRatio", "Target / TMM core sigma"}},
        {"SC_",   {"SigmaCore",      "TMM core sigma [mm]"}},
        // [CHANGE] MM comparison keys
        {"SRM_",  {"SigmaRatioMM",   "Sigma ratio (MM pairs)"}},
        {"DM_",   {"PositionDiffMM", "Position difference (MM pairs) [mm]"}},
        {"QRMS_", {"ChargeRMS",    "RMS of normalized charge"}},
        {"QM_",   {"Charge",       "Run mean charge [input units]"}},
        {"RMS_",  {"RatioRMS",     "RMS of normalized charge ratio"}},
        {"SR_",   {"SigmaRatio",   "Target / TMM sigma"}},
        {"Q_",    {"Charge",       "Normalized charge"}},
        {"R_",    {"Ratio",        "Charge ratio"}},
        {"P_",    {"Position",     "Position [mm]"}},
        {"S_",    {"Sigma",        "Sigma [mm]"}},
        {"D_",    {"PositionDiff", "Target - TMM position [mm]"}},
    };
    for (const auto& t : table)
        if (key.compare(0, t.first.size(), t.first) == 0) return t.second;
    return {"Other", key};
}

// [CHANGE] Axis style of the SAVED single TGraphs (Summary/Graphs and Graphs/run_*),
// stored with the graph so it is kept when opened from a TBrowser:
// titles size 0.06 and offset 0.8; on time axes the two-line "HH:MM/dd/mm"
// labels are pushed down (they overlapped the axis) and the X title follows them.
constexpr double SAVED_TITLE_SIZE   = 0.06;
constexpr double SAVED_TITLE_OFFSET = 0.8;
void styleSavedGraph(TGraph* g, bool timeAxis) {
    for (TAxis* a : {g->GetXaxis(), g->GetYaxis()}) {
        a->SetTitleSize(SAVED_TITLE_SIZE);
        a->SetTitleOffset(SAVED_TITLE_OFFSET);
        a->SetTitleFont(62);
    }
    // max 3 digits on Y -> "4.6 x10^{-3}" instead of "0.0046": shorter labels,
    // so the Y title at offset 0.8 does not run into them.
    g->GetYaxis()->SetMaxDigits(3);
    if (timeAxis) {
        g->GetXaxis()->SetLabelOffset(0.025);
        // the X title must sit below the 2-line "HH:MM/dd/mm" labels: 0.8 would overlap the dates.
        g->GetXaxis()->SetTitleOffset(1.3);
        // per-run Y labels are 4 characters ("0.98", "-5.5"): at 0.8 the title
        // overlapped them; the summary graphs (3-char labels) keep 0.8.
        g->GetYaxis()->SetTitleOffset(0.85);
    }
}

// Single TGraphs of every run-level quantity, RAW values (no median scaling),
// RunID on X: Summary/Graphs/<group>/g<key>_mean, like RunSummary in CompareRun4.C.
void writeSummaryGraphs(const RunSummary& summary, TDirectory* sdir) {
    TDirectory* gdir = sdir->mkdir("Graphs");
    map<string, TDirectory*> sub;
    int n = 0;
    for (const auto& kv : summary) {
        const auto info = keyInfo(kv.first);
        if (!sub.count(info.first)) sub[info.first] = gdir->mkdir(info.first.c_str());
        unique_ptr<TGraphErrors> g(makeSummaryGraph(summary, kv.first, false, kBlack));
        if (!g) continue;
        const TString gname = Form("g%s_mean", kv.first.c_str());
        g->SetName(gname);
        // g->SetTitle(Form("%s;Run ID;%s", gname.Data(), info.second.c_str()));
        // g->SetTitle(Form("%s;Run - %d;%s", gname.Data(), RUN_OFFSET, info.second.c_str()));
        g->SetTitle(Form("%s;Run;%s", gname.Data(), info.second.c_str())); // [CHANGE] title "Run" only
        styleSavedGraph(g.get(), false); // [CHANGE] title size/offset
        sub[info.first]->cd();
        g->Write();
        ++n;
        // [CHANGE] log the number of runs (points) of each graph: n counts the
        // QUANTITIES (one TGraph per quantity, one point per run), not the runs.
        cout << "    " << gname << ": " << g->GetN() << " runs\n";
    }
    // cout << "  Summary/Graphs: " << n << " single run-level TGraphs\n";
    cout << "  Summary/Graphs: " << n << " quantities, one TGraph each (1 point per run)\n"; // [CHANGE] clearer message
}

void writeRunGraphs(const vector<RunData>& runs, TFile* out) {
    TDirectory* gdir = out->mkdir("Graphs");
    int n = 0;
    for (const RunData& rd : runs) {
        TDirectory* rdir = gdir->mkdir(Form("run_%07d", rd.run));
        for (const auto* m : {&rd.pts, &rd.zeros})
            for (const auto& kv : *m) {
                if (kv.second.empty()) continue;
                const bool zero = (m == &rd.zeros);
                auto g = makeGraph(kv.second, kBlack, zero ? 24 : 20);
                const TString gname = Form("g%s%s", kv.first.c_str(), zero ? "_zero" : "");
                g->SetName(gname);
                g->SetTitle(Form("%s run %d;Time (%s);%s", gname.Data(), rd.run, TIME_OFFSET, keyInfo(kv.first).second.c_str()));
                TAxis* ax = g->GetXaxis();
                ax->SetTimeDisplay(1);
                ax->SetTimeFormat(TIME_FORMAT);
                ax->SetTimeOffset(0, TIME_OFFSET);
                styleSavedGraph(g.get(), true); // [CHANGE] title size/offset, time labels pushed down
                rdir->cd();
                g->Write();
                ++n;
            }
    }
    cout << "  Graphs: " << n << " per-run single TGraphs\n";
}
// ===================== END EXTENDED ANALYSIS ======================

} // namespace

// void CompareRun4_Canvas() {
// [CHANGE] TMM calibration mode and analysis method are arguments; the defaults
// reproduce the previous hardcoded choice (Calib_external / Direct).
// Outputs: Comparison_v0_canvases_<mode>_<method>.root, CanvasRun4_v0/<mode>_<method>/*.pdf
// void CompareRun4_Canvas(const char* tmmMode = "Calib_external", const char* tmmMethod = "Direct") {
// [CHANGE] default TMM method DoubleGaussian (core sigma), coherent with the MM front-plane fits.
// void CompareRun4_Canvas(const char* tmmMode = "Calib_external", const char* tmmMethod = "DoubleGaussian") {
// [CHANGE] MM front method and back-plane mode are arguments too, and every other
// setting can come from a config file (see loadConfig and config.txt):
//   root -l -b -q 'CompareRun4_Canvas.C+("Calib_external","DoubleGaussian","Mean_Voigt","BkgSub","config.txt")'
// Outputs: <OUTPUT_ROOT_DIR>/<OUTPUT_FILE stem>_<tag>.root and <PDF_DIR>/<tag>/*.pdf,
//   tag = <tmmMode>_<tmmMethod>__MM_<mmMethod>[_Plain][_SigmaCore][_<OUTPUT_TAG>]
// void CompareRun4_Canvas(const char* tmmMode = "Calib_external", const char* tmmMethod = "DoubleGaussian", const char* mmMethod = "FitSlicesY_GaussianPol0", const char* mmBack = "BkgSub", const char* configFile = "") {
void CompareRun4_Canvas(const char* tmmMode = "Calib_external", const char* tmmMethod = "DoubleGaussian", const char* mmMethod = "SatGaus_GaussianPol0", const char* mmBack = "Occupancy", const char* configFile = "") { // [CHANGE] 2026-12-18
    try {
        loadConfig(configFile); // [CHANGE] the arguments below win over the config file
        const set<string> modes   = {"Raw", "Calib_external", "Calib_run"};
        const set<string> methods = {"Direct", "SingleGaussian", "DoubleGaussian", "Voigt"};
        if (!modes.count(tmmMode))     throw runtime_error(string("Unknown TMM mode: ") + tmmMode);
        if (!methods.count(tmmMethod)) throw runtime_error(string("Unknown TMM method: ") + tmmMethod);
        // [CHANGE] MM front method and back mode
        if (find(MM_METHODS_ALL.begin(), MM_METHODS_ALL.end(), mmMethod) == MM_METHODS_ALL.end()) throw runtime_error(string("Unknown MM method: ") + mmMethod);
        gConfigStrings.push_back(mmMethod);
        MM_FRONT_METHOD = gConfigStrings.back().c_str();
        setMMBackMode(mmBack);
        gTmmMode    = tmmMode;
        gTmmMethod  = tmmMethod;
        // const TString tag = Form("%s_%s", tmmMode, tmmMethod);
        // gOutputFile = TString(OUTPUT_FILE).ReplaceAll(".root", "_" + tag + ".root");
        // [CHANGE] tag with the MM choice; ROOT file in OUTPUT_ROOT_DIR
        TString tag = Form("%s_%s__MM_%s", tmmMode, tmmMethod, mmMethod);
        if (!strcmp(MM_BACK_MODE, "Plain")) tag += "_Plain";
        if (!strcmp(MM_SIGMA, "SigmaCore") && strcmp(mmMethod, "Direct")) tag += "_SigmaCore";
        if (*OUTPUT_TAG) tag += TString("_") + OUTPUT_TAG;
        gSystem->mkdir(OUTPUT_ROOT_DIR, kTRUE);
        gOutputFile = Form("%s/%s", OUTPUT_ROOT_DIR, TString(OUTPUT_FILE).ReplaceAll(".root", "_" + tag + ".root").Data());
        gPdfDir     = Form("%s/%s", PDF_DIR, tag.Data());
        cout << "TMM input: TimeTrends/" << gTmmMode << "/" << gTmmMethod << "/{X,Y}\n";
        cout << "MM input : front " << MM_FRONT_METHOD << " (" << MM_FRONT_X << "," << MM_FRONT_Y << ", width " << mmFrontSigmaPar() << "), back " << MM_BACK_METHOD << " " << MM_BACK_MODE << " (" << MM_BACK_X << "," << MM_BACK_Y << ")\n";
        cout << "Draw     : " << DRAW << "\nOutput   : " << gOutputFile << " , " << gPdfDir << "/\n";

        gROOT->SetBatch(kTRUE); // no windows: canvases go to PDF/ROOT only
        gStyle->SetOptStat(0);
        gStyle->SetTitleFontSize(0.06);
        gStyle->SetPadLeftMargin(0.14);
        gStyle->SetPadRightMargin(0.04);
        // Margins are now set per sub-panel in drawPad (top/bottom).
        gStyle->SetPadBottomMargin(0.02);
        gStyle->SetLabelSize(0.045, "XY");
        gStyle->SetTitleSize(0.06, "XY");
        // [CHANGE] Helvetica Bold (font 62) for axis titles and legend text;
        // set in gStyle BEFORE any canvas/legend is created so every pad,
        // TMultiGraph axis and TLegend picks it up. Tick labels stay font 42.
        gStyle->SetTitleFont(62, "XY");
        gStyle->SetLegendFont(62);
        // [CHANGE] ticks on all four sides of every pad (top and right too).
        gStyle->SetPadTickX(1);
        gStyle->SetPadTickY(1);
        // gSystem->mkdir(PDF_DIR, kTRUE);
        gSystem->mkdir(gPdfDir, kTRUE); // [CHANGE] per-configuration PDF dir

        // 1) Read every run once and keep the points in memory.
        // const vector<int> runIDs = readRunIDs(RUN_LIST);
        // [CHANGE] explicit RUNS list (config) overrides RUN_LIST; RUN_MIN/RUN_MAX cuts
        vector<int> runIDs;
        if (*RUNS) {
          for (const string& w : splitList(RUNS)) runIDs.push_back(stoi(w));
        } else {
          runIDs = readRunIDs(RUN_LIST);
        }
        runIDs.erase(remove_if(runIDs.begin(), runIDs.end(), [](int r){ return (RUN_MIN > 0 && r < RUN_MIN) || (RUN_MAX > 0 && r > RUN_MAX); }), runIDs.end());
        cout << "RunIDs in database: " << runIDs.size() << '\n';
        vector<RunData> runs;
        RunSummary summary;
        for (int run : runIDs) {
            cout << "\n======== Run " << run << " ========\n";
            try {
                RunData rd;
                if (processRun(run, rd, summary)) runs.push_back(std::move(rd));
            } catch (const exception& e) {
                cerr << "  ERROR run " << run << ": " << e.what() << " (continuing)\n";
            }
        }
        if (runs.empty()) throw runtime_error("No run with input files");

        // unique_ptr<TFile> output(TFile::Open(OUTPUT_FILE, "RECREATE"));
        // if (!output || output->IsZombie())
        //     throw runtime_error(string("Cannot create output ROOT file: ") + OUTPUT_FILE);
        // [CHANGE] per-configuration output file
        unique_ptr<TFile> output(TFile::Open(gOutputFile, "RECREATE"));
        if (!output || output->IsZombie())
            throw runtime_error(string("Cannot create output ROOT file: ") + gOutputFile.Data());

        // every run cell is split in a TOP panel with the detectors overlaid
        // and a BOTTOM panel, on the same time axis, with their comparison
        // (charge ratios, Target-TMM position difference, Target/TMM sigma).
        // The separate Ratio*/PositionDiff/SigmaRatio PDFs are thus merged
        // into the bottom panels of ChargeX/Y/XY, PositionX/Y and SigmaX/Y.
        // Bottom reference line: 1 for normalized ratios, none (NaN) for raw.
        // OLD color/label block kept below (commented); new block follows.
        // NEW colors, coherent in every per-run and summary plot:
        //   detectors : LG kViolet, TarX kBlue, TarY kCyan, TMMX kGreen , TMMY kSpring +4
        //   ratios    : TMM/LG kRed, Tar/LG kBlue, Tar/TMM kGreen (+2 for X, -2 for Y)
        //   X/Y       : TarX/TarY kMagenta (old TMM color), TMMX/TMMY kTeal+4
        //   Target-TMM position difference and sigma ratio use the Tar/TMM color.
        // Labels shortened (Tar, TMM, Norm., pos.) so that the larger axis
        // text (AXIS_TEXT) and the legends fit in the pads.
        const int cLG = kViolet;
        const int cTarX = kBlue, cTarY = kCyan;
        const int cTMMX = kGreen, cTMMY = kSpring +4;
        const int cTmmLgX = kRed + 2,   cTmmLgY = kRed - 2;
        const int cTarLgX = kBlue + 2,  cTarLgY = kBlue - 2;
        const int cTarTmmX = kGreen + 2, cTarTmmY = kGreen - 2;
        const int cTarXY = kMagenta, cTmmXY = kTeal + 4;
        const double noRef = numeric_limits<double>::quiet_NaN();

        // Curve lists shared by per-run canvases and summaries (one definition -> same colors everywhere).
        const vector<Curve> qX  = {{"Q_LG", "LG", cLG}, {"Q_TargetX", "TarX", cTarX}, {"Q_TMMX", "TMMX", cTMMX}};
        const vector<Curve> qY  = {{"Q_LG", "LG", cLG}, {"Q_TargetY", "TarY", cTarY}, {"Q_TMMY", "TMMY", cTMMY}};
        const vector<Curve> qXY = {{"Q_TargetX", "TarX", cTarX}, {"Q_TargetY", "TarY", cTarY},
                                   {"Q_TMMX", "TMMX", cTMMX}, {"Q_TMMY", "TMMY", cTMMY}};
        const vector<Curve> rX  = {{"R_TMMX_LG", "TMMX/LG", cTmmLgX}, {"R_TargetX_LG", "TarX/LG", cTarLgX},
                                   {"R_TargetX_TMMX", "TarX/TMMX", cTarTmmX}};
        const vector<Curve> rY  = {{"R_TMMY_LG", "TMMY/LG", cTmmLgY}, {"R_TargetY_LG", "TarY/LG", cTarLgY},
                                   {"R_TargetY_TMMY", "TarY/TMMY", cTarTmmY}};
        const vector<Curve> rXY = {{"R_TargetX_TargetY", "TarX/TarY", cTarXY}, {"R_TMMX_TMMY", "TMMX/TMMY", cTmmXY}};
        const vector<Curve> pX  = {{"P_TargetX", "TarX", cTarX}, {"P_TMMX", "TMMX", cTMMX}};
        const vector<Curve> pY  = {{"P_TargetY", "TarY", cTarY}, {"P_TMMY", "TMMY", cTMMY}};
        const vector<Curve> sX  = {{"S_TargetX", "TarX", cTarX}, {"S_TMMX", "TMMX", cTMMX}};
        const vector<Curve> sY  = {{"S_TargetY", "TarY", cTarY}, {"S_TMMY", "TMMY", cTMMY}};
        const Curve dX  = {"D_X", "#DeltaX Tar-TMM", cTarTmmX}, dY  = {"D_Y", "#DeltaY Tar-TMM", cTarTmmY};
        const Curve srX = {"SR_X", "#sigma_{X} Tar/TMM", cTarTmmX}, srY = {"SR_Y", "#sigma_{Y} Tar/TMM", cTarTmmY};

        const vector<Category> categories = {
            {"ChargeX",   "Q/<Q>", qX,  true,  "Ratio",        rX,    1.},
            {"ChargeY",   "Q/<Q>", qY,  true,  "Ratio",        rY,    1.},
            {"ChargeXY",  "Q/<Q>", qXY, true,  "X/Y",          rXY,   1.},
            {"PositionX", "X [mm]",  pX,  false, "Tar-TMM [mm]", {dX},  noRef},
            {"PositionY", "Y [mm]",  pY,  false, "Tar-TMM [mm]", {dY},  noRef},
            {"SigmaX",    "#sigma_{X} [mm]", sX, false, "Tar/TMM", {srX}, noRef},
            {"SigmaY",    "#sigma_{Y} [mm]", sY, false, "Tar/TMM", {srY}, noRef},
        };
        cout << "\nDrawing " << runs.size() << " runs, " << RUNS_PER_CANVAS << " per canvas...\n";
        // for (const Category& cat : categories) drawCategory(runs, cat, output.get());
        // if (hasDraw("Pages")) for (const Category& cat : categories) drawCategory(runs, cat, output.get()); // [CHANGE] DRAW selection
        // [CHANGE] drawn below, together with the MM curves (allCategories)
        // [CHANGE] Duplicate of SigmaX/Y with the TMM CORE width (CORE_SIGMA_METHODS):
        // Comparison_SigmaCoreX/Y.pdf. SigmaX/Y above keep the weighted width (g_Sigma).
        const bool coreSigma = CORE_SIGMA_METHODS.count(gTmmMethod.Data()) > 0;
        const vector<Curve> scX = {{"S_TargetX", "TarX", cTarX}, {"SC_TMMX", "TMMX core", cTMMX}};
        const vector<Curve> scY = {{"S_TargetY", "TarY", cTarY}, {"SC_TMMY", "TMMY core", cTMMY}};
        const Curve srcX = {"SRC_X", "#sigma_{X} Tar/TMM core", cTarTmmX}, srcY = {"SRC_Y", "#sigma_{Y} Tar/TMM core", cTarTmmY};
        if (coreSigma) {
            const vector<Category> coreCategories = {
                {"SigmaCoreX", "#sigma_{X} [mm]", scX, false, "Tar/TMM", {srcX}, noRef},
                {"SigmaCoreY", "#sigma_{Y} [mm]", scY, false, "Tar/TMM", {srcY}, noRef},
            };
            // for (const Category& cat : coreCategories) drawCategory(runs, cat, output.get());
            // if (hasDraw("Pages")) for (const Category& cat : coreCategories) drawCategory(runs, cat, output.get()); // [CHANGE] DRAW selection
            // [CHANGE] drawn below, together with the MM curves (allCategories)
        }

        // [CHANGE] MM per-run pages (only runs with MM data, Category::needs = "_MM": "MM" would also match the TMM keys).
        // Colors: MM X front kOrange+7 / back kOrange-3, MM Y front kPink+7 / back kPink+1;
        // MM/LG kOrange+3 (X) kPink+3 (Y); MM/TMM kAzure+7 / kAzure+1; MM back-TMM kAzure-4 / kAzure+6;
        // Tar/MM kYellow+3 / kYellow+2; MM front-back kBlack / kGray+2; MMX/MMY kOrange-7.
        const int cMMX = kOrange + 7, cMMY = kPink + 7;
        const int cMMXb = kOrange - 3, cMMYb = kPink + 1;
        const int cMmLgX = kOrange + 3, cMmLgY = kPink + 3;
        const int cMmTmmX = kAzure + 7, cMmTmmY = kAzure + 1;
        const int cMmbTmmX = kAzure - 4, cMmbTmmY = kAzure + 6;
        const int cTarMmX = kYellow + 3, cTarMmY = kYellow + 2;
        const int cMmFbX = kBlack, cMmFbY = kGray + 2;
        const int cMmXY = kOrange - 7;
        // [CHANGE] back plane charge-weighted position (bq) and its differences
        const int cMMXbq = kOrange - 6, cMMYbq = kPink - 6;
        const int cMmbqTmmX = kCyan + 3, cMmbqTmmY = kCyan - 6;
        const int cMmFbqX = kViolet + 1, cMmFbqY = kViolet - 5;
        const string tmmSPre = coreSigma ? "SC_TMM" : "S_TMM";
        const string tmmSLab = coreSigma ? " core" : "";
        // Curve lists per view, reused by per-run pages, Summary and RunLevel.
        map<string, vector<Curve>> mmQ, mmR, mmP, mmD, mmS, mmSR;
        for (const char* c : {"X", "Y"}) {
          const string C = c;
          const bool isX = C == "X";
          const int cTar = isX ? cTarX : cTarY;
          const int cTmm = isX ? cTMMX : cTMMY;
          const int cMm = isX ? cMMX : cMMY;
          const int cMmb = isX ? cMMXb : cMMYb;
          mmQ[C] = {{"Q_LG", "LG", cLG}, {"Q_Target" + C, "Tar" + C, cTar}, {"Q_TMM" + C, "TMM" + C, cTmm}, {"Q_MM" + C, "MM" + C, cMm}};
          mmR[C] = {{"R_MM" + C + "_LG", "MM" + C + "/LG", isX ? cMmLgX : cMmLgY}, {"R_MM" + C + "_TMM" + C, "MM" + C + "/TMM" + C, isX ? cMmTmmX : cMmTmmY}, {"R_Target" + C + "_MM" + C, "Tar" + C + "/MM" + C, isX ? cTarMmX : cTarMmY}};
          // mmP[C] = {{"P_Target" + C, "Tar" + C, cTar}, {"P_TMM" + C, "TMM" + C, cTmm}, {"P_MM" + C, "MM" + C + " front", cMm}, {"P_MM" + C + "b", "MM" + C + " back", cMmb}};
          // mmD[C] = {{"DM_MM" + C + "_TMM" + C, "MMf-TMM", isX ? cMmTmmX : cMmTmmY}, {"DM_MM" + C + "b_TMM" + C, "MMb-TMM", isX ? cMmbTmmX : cMmbTmmY}, {"DM_Target" + C + "_MM" + C, "Tar-MMf", isX ? cTarMmX : cTarMmY}, {"DM_MM" + C + "_MM" + C + "b", "MMf-MMb", isX ? cMmFbX : cMmFbY}};
          // [CHANGE] back plane with both Projection-X positions: strip mean (b) and charge-weighted (bQ)
          mmP[C] = {{"P_Target" + C, "Tar" + C, cTar}, {"P_TMM" + C, "TMM" + C, cTmm}, {"P_MM" + C, "MM" + C + "f", cMm}, {"P_MM" + C + "b", "MM" + C + "b", cMmb}, {"P_MM" + C + "bq", "MM" + C + "bQ", isX ? cMMXbq : cMMYbq}};
          mmD[C] = {{"DM_MM" + C + "_TMM" + C, "MMf-TMM", isX ? cMmTmmX : cMmTmmY}, {"DM_MM" + C + "b_TMM" + C, "MMb-TMM", isX ? cMmbTmmX : cMmbTmmY}, {"DM_MM" + C + "bq_TMM" + C, "MMbQ-TMM", isX ? cMmbqTmmX : cMmbqTmmY}, {"DM_Target" + C + "_MM" + C, "Tar-MMf", isX ? cTarMmX : cTarMmY}, {"DM_MM" + C + "_MM" + C + "b", "MMf-MMb", isX ? cMmFbX : cMmFbY}, {"DM_MM" + C + "_MM" + C + "bq", "MMf-MMbQ", isX ? cMmFbqX : cMmFbqY}};
          mmS[C] = {{"S_Target" + C, "Tar" + C, cTar}, {tmmSPre + C, "TMM" + C + tmmSLab, cTmm}, {"S_MM" + C, "MM" + C, cMm}};
          mmSR[C] = {{"SRM_MM" + C + "_TMM" + C, "MM/TMM" + tmmSLab, isX ? cMmTmmX : cMmTmmY}, {"SRM_Target" + C + "_MM" + C, "Tar/MM", isX ? cTarMmX : cTarMmY}};
        }
        const vector<Curve> mmQXY = {{"Q_MMX", "MMX", cMMX}, {"Q_MMY", "MMY", cMMY}};
        const vector<Curve> mmRXY = {{"R_MMX_MMY", "MMX/MMY", cMmXY}};
        const vector<Category> mmCategories = {
            {"MM_ChargeX",   "Q/<Q>", mmQ["X"], true, "Ratio", mmR["X"], 1., "_MM"},
            {"MM_ChargeY",   "Q/<Q>", mmQ["Y"], true, "Ratio", mmR["Y"], 1., "_MM"},
            {"MM_ChargeXY",  "Q/<Q>", mmQXY, true, "X/Y", mmRXY, 1., "_MM"},
            {"MM_PositionX", "X [mm]", mmP["X"], false, "#DeltaX [mm]", mmD["X"], 0., "_MM"},
            {"MM_PositionY", "Y [mm]", mmP["Y"], false, "#DeltaY [mm]", mmD["Y"], 0., "_MM"},
            {"MM_SigmaX",    "#sigma_{X} [mm]", mmS["X"], false, "#sigma ratio", mmSR["X"], 1., "_MM"},
            {"MM_SigmaY",    "#sigma_{Y} [mm]", mmS["Y"], false, "#sigma ratio", mmSR["Y"], 1., "_MM"},
        };
        // for (const Category& cat : mmCategories) drawCategory(runs, cat, output.get());
        // if (hasDraw("MM_Pages")) for (const Category& cat : mmCategories) drawCategory(runs, cat, output.get()); // [CHANGE] DRAW selection
        // [CHANGE] ALL DETECTORS TOGETHER: the MM is no longer on separate pages/PDFs.
        // The MM curves are appended to the Target/LG/TMM lists, so every page
        // (per-run, Summary, RunLevel) compares LG, Target, TMM and MM at once.
        //   charge : + MM front charge, ratios + MM/LG, MM/TMM, Tar/MM, MMX/MMY
        //   position: + MM front (f), back strip mean (b), back charge-weighted (bQ);
        //             differences + MMf-TMM, MMb-TMM, MMbQ-TMM, Tar-MMf, MMf-MMb, MMf-MMbQ
        //   sigma  : + MM front width; ratios + Tar/MM always, MM/TMM on the page whose
        //            TMM width is the one compared with the MM (SigmaCore page for
        //            CORE_SIGMA_METHODS, Sigma page otherwise)
        // Runs without MM data simply have no MM curve.
        auto join = [](vector<Curve> a, const vector<Curve>& b){
          a.insert(a.end(), b.begin(), b.end());
          return a;
        };
        auto lastN = [](const vector<Curve>& v, size_t n){
          return vector<Curve>(v.end() - min(n, v.size()), v.end());
        };
        map<string, vector<Curve>> aQ, aR, aP, aD, aS, aSR, aSC, aSRC;
        for (const char* c : {"X", "Y"}) {
          const string C = c;
          const bool isX = C == "X";
          aQ[C] = join(isX ? qX : qY, lastN(mmQ[C], 1));
          aR[C] = join(isX ? rX : rY, mmR[C]);
          aP[C] = join(isX ? pX : pY, lastN(mmP[C], 3));
          aD[C] = join({isX ? dX : dY}, mmD[C]);
          aS[C] = join(isX ? sX : sY, lastN(mmS[C], 1));
          // mmSR[C] = {MM/TMM, Tar/MM}: MM/TMM goes with the TMM width it was computed with
          aSR[C] = join({isX ? srX : srY}, coreSigma ? lastN(mmSR[C], 1) : mmSR[C]);
          if (coreSigma) {
            aSC[C] = join(isX ? scX : scY, lastN(mmS[C], 1));
            aSRC[C] = join({isX ? srcX : srcY}, mmSR[C]);
          }
        }
        const vector<Curve> aQXY = join(qXY, mmQXY);
        const vector<Curve> aRXY = join(rXY, mmRXY);
        vector<Category> allCategories = {
          {"ChargeX", "Q/<Q>", aQ["X"], true, "Ratio", aR["X"], 1.},
          {"ChargeY", "Q/<Q>", aQ["Y"], true, "Ratio", aR["Y"], 1.},
          {"ChargeXY", "Q/<Q>", aQXY, true, "X/Y", aRXY, 1.},
          {"PositionX", "X [mm]", aP["X"], false, "#DeltaX [mm]", aD["X"], 0.},
          {"PositionY", "Y [mm]", aP["Y"], false, "#DeltaY [mm]", aD["Y"], 0.},
          {"SigmaX", "#sigma_{X} [mm]", aS["X"], false, "#sigma ratio", aSR["X"], 1.},
          {"SigmaY", "#sigma_{Y} [mm]", aS["Y"], false, "#sigma ratio", aSR["Y"], 1.},
        };
        if (coreSigma) {
          allCategories.push_back({"SigmaCoreX", "#sigma_{X} [mm]", aSC["X"], false, "#sigma ratio", aSRC["X"], 1.});
          allCategories.push_back({"SigmaCoreY", "#sigma_{Y} [mm]", aSC["Y"], false, "#sigma ratio", aSRC["Y"], 1.});
        }
        if (hasDraw("Pages")) for (const Category& cat : allCategories) drawCategory(runs, cat, output.get());

        // 3) Run-level summary canvases (RunID - 80000 on X), one PDF.
        TDirectory* sdir = output->mkdir("Summary");
        // const TString spdf = Form("%s/Comparison_Summary.pdf", PDF_DIR);
        const TString spdf = Form("%s/Comparison_Summary.pdf", gPdfDir.Data()); // [CHANGE] per-configuration PDF dir
        if (hasDraw("Summary")) { // [CHANGE] DRAW selection
        // drawSummary(summary, "Summary_RatioX",  "#LTratio#GT / Run4 median", rX,  true, sdir, spdf, "(");
        // drawSummary(summary, "Summary_RatioY",  "#LTratio#GT / Run4 median", rY,  true, sdir, spdf, "");
        // drawSummary(summary, "Summary_RatioXY", "#LTX/Y#GT / Run4 median",   rXY, true, sdir, spdf, "");
        // drawSummary(summary, "Summary_PositionX", "#LTX#GT [mm]", pX, false, sdir, spdf, "");
        // drawSummary(summary, "Summary_PositionY", "#LTY#GT [mm]", pY, false, sdir, spdf, "");
        // drawSummary(summary, "Summary_PositionDiff", "#LTTar-TMM#GT [mm]", {dX, dY}, false, sdir, spdf, "");
        // drawSummary(summary, "Summary_Sigma", "#LT#sigma#GT [mm]",
        //     {sX[0], sX[1], sY[0], sY[1]}, false, sdir, spdf, "");
        // drawSummary(summary, "Summary_SigmaRatio", "#LT#sigma_{Tar}/#sigma_{TMM}#GT", {srX, srY}, false, sdir, spdf, "");
        // [CHANGE] all detectors together (MM curves appended)
        drawSummary(summary, "Summary_RatioX", "#LTratio#GT / Run4 median", aR["X"], true, sdir, spdf, "(");
        drawSummary(summary, "Summary_RatioY", "#LTratio#GT / Run4 median", aR["Y"], true, sdir, spdf, "");
        drawSummary(summary, "Summary_RatioXY", "#LTX/Y#GT / Run4 median", aRXY, true, sdir, spdf, "");
        drawSummary(summary, "Summary_PositionX", "#LTX#GT [mm]", aP["X"], false, sdir, spdf, "");
        drawSummary(summary, "Summary_PositionY", "#LTY#GT [mm]", aP["Y"], false, sdir, spdf, "");
        // X and Y on the same page: MM labels get the coordinate (Tar/TMM ones already have it)
        auto tagXY = [](vector<Curve> v, const string& pre){
          for (Curve& c : v) if (c.label.find("#") != 0) c.label = pre + " " + c.label;
          return v;
        };
        drawSummary(summary, "Summary_PositionDiff", "#LT#Delta#GT vs TMM [mm]", join(join({dX, dY}, tagXY({mmD["X"][0], mmD["X"][1]}, "#DeltaX")), tagXY({mmD["Y"][0], mmD["Y"][1]}, "#DeltaY")), false, sdir, spdf, "");
        drawSummary(summary, "Summary_Sigma", "#LT#sigma#GT [mm]", join(aS["X"], aS["Y"]), false, sdir, spdf, "");
        drawSummary(summary, "Summary_SigmaRatio", "#LT#sigma ratio#GT", join(tagXY(aSR["X"], "#sigma_{X}"), tagXY(aSR["Y"], "#sigma_{Y}")), false, sdir, spdf, "");
        } // [CHANGE] end DRAW Summary (part 1)

        // Extended summary double plots (TOP detectors, BOTTOM comparison).
        // Charge: run-mean charge of each detector / Run4 median (top) and
        // run-mean ratios / Run4 median (bottom).
        auto withPrefix = [](const vector<Curve>& in, const char* from, const char* to) {
            vector<Curve> out;
            for (Curve c : in) { c.key.replace(0, strlen(from), to); out.push_back(c); }
            return out;
        };
        // const vector<Curve> qmX = withPrefix(qX, "Q_", "QM_"), qmY = withPrefix(qY, "Q_", "QM_"), qmXY = withPrefix(qXY, "Q_", "QM_");
        // [CHANGE] all detectors together (MM curves appended)
        const vector<Curve> qmX = withPrefix(aQ["X"], "Q_", "QM_"), qmY = withPrefix(aQ["Y"], "Q_", "QM_"), qmXY = withPrefix(aQXY, "Q_", "QM_");
        const vector<Curve> rXa = aR["X"], rYa = aR["Y"];
        if (hasDraw("Summary")) { // [CHANGE] DRAW selection
        drawSummaryDouble(summary, "Summary_ChargeRatioX",  "#LTQ#GT / median", qmX,  true, "Ratio / med.", rXa,  true, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_ChargeRatioY",  "#LTQ#GT / median", qmY,  true, "Ratio / med.", rYa,  true, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_ChargeRatioXY", "#LTQ#GT / median", qmXY, true, "X/Y / med.",   aRXY, true, sdir, spdf, "");
        // Stability: RMS of the normalized quantity within each run.
        drawSummaryDouble(summary, "Summary_StabilityX",  "RMS Q/<Q>", withPrefix(qmX,  "QM_", "QRMS_"), false,
            "RMS ratio", withPrefix(rXa,  "R_", "RMS_R_"), false, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_StabilityY",  "RMS Q/<Q>", withPrefix(qmY,  "QM_", "QRMS_"), false,
            "RMS ratio", withPrefix(rYa,  "R_", "RMS_R_"), false, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_StabilityXY", "RMS Q/<Q>", withPrefix(qmXY, "QM_", "QRMS_"), false,
            "RMS X/Y",   withPrefix(aRXY, "R_", "RMS_R_"), false, sdir, spdf, "");
        // Position / sigma: raw run means (top) and differences / ratios (bottom), all detectors.
        drawSummaryDouble(summary, "Summary_PositionDiffX", "#LTX#GT [mm]", aP["X"], false, "#DeltaX [mm]", aD["X"], false, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_PositionDiffY", "#LTY#GT [mm]", aP["Y"], false, "#DeltaY [mm]", aD["Y"], false, sdir, spdf, "");
        // drawSummaryDouble(summary, "Summary_SigmaRatioX", "#LT#sigma_{X}#GT [mm]", sX, false, "Tar/TMM", {srX}, false, sdir, spdf, "");
        // drawSummaryDouble(summary, "Summary_SigmaRatioY", "#LT#sigma_{Y}#GT [mm]", sY, false, "Tar/TMM", {srY}, false, sdir, spdf, ")");
        drawSummaryDouble(summary, "Summary_SigmaRatioX", "#LT#sigma_{X}#GT [mm]", aS["X"], false, "#sigma ratio", aSR["X"], false, sdir, spdf, "");
        drawSummaryDouble(summary, "Summary_SigmaRatioY", "#LT#sigma_{Y}#GT [mm]", aS["Y"], false, "#sigma ratio", aSR["Y"], false, sdir, spdf, coreSigma ? "" : ")");
        // [CHANGE] core TMM width (CORE_SIGMA_METHODS): MM/TMM is computed with it
        if (coreSigma) {
          drawSummaryDouble(summary, "Summary_SigmaCoreRatioX", "#LT#sigma_{X}#GT [mm]", aSC["X"], false, "#sigma ratio", aSRC["X"], false, sdir, spdf, "");
          drawSummaryDouble(summary, "Summary_SigmaCoreRatioY", "#LT#sigma_{Y}#GT [mm]", aSC["Y"], false, "#sigma ratio", aSRC["Y"], false, sdir, spdf, ")");
        }
        cout << "  Summary -> " << spdf << '\n';
        } // [CHANGE] end DRAW Summary (part 2)

#if 0 // [CHANGE] previous RunLevel block (TMM whole-run only), replaced below
        // [CHANGE] 4) Run-level plots with the TMM WHOLE-RUN values (AnalysisTMM_v1
        // RunLevel/ TParameters) next to the per-run average over the time bins.
        // Target/LG: always the average over the time bins. Separate PDF, the
        // Summary PDF above is unchanged. "bins" = mean over time bins, "run" = whole run.
        {
            TDirectory* wdir = output->mkdir("RunLevel");
            const TString wpdf = Form("%s/Comparison_RunLevel.pdf", gPdfDir.Data());
            const int cWrX = kOrange + 7, cWrY = kOrange - 3;   // TMM whole-run
            const int cWcX = kPink + 9,   cWcY = kPink + 1;     // TMM whole-run core sigma
            const int cWrD = kRed + 1,    cWrDc = kRed - 7;     // Target vs TMM whole-run
            for (const char* c : {"X", "Y"}) {
                const string C = c;
                const int cTar = C == "X" ? cTarX : cTarY, cTmm = C == "X" ? cTMMX : cTMMY;
                const int cBin = C == "X" ? cTarTmmX : cTarTmmY;
                const int cWr = C == "X" ? cWrX : cWrY, cWc = C == "X" ? cWcX : cWcY;
                const vector<Curve> pTop = {{"P_Target" + C, "Tar" + C + " bins", cTar},
                                            {"P_TMM" + C, "TMM" + C + " bins", cTmm},
                                            {"WR_P_TMM" + C, "TMM" + C + " run", cWr}};
                const vector<Curve> pBot = {{"D_" + C, "Tar-TMM bins", cBin},
                                            {"WR_D_" + C, "Tar-TMM run", cWrD}};
                drawSummaryDouble(summary, Form("RunLevel_Position%s", c), Form("#LT%s#GT [mm]", c), pTop, false,
                                  "Tar-TMM [mm]", pBot, false, wdir, wpdf, C == "X" ? "(" : "");
            }
            for (const char* c : {"X", "Y"}) {
                const string C = c;
                const int cTar = C == "X" ? cTarX : cTarY, cTmm = C == "X" ? cTMMX : cTMMY;
                const int cBin = C == "X" ? cTarTmmX : cTarTmmY;
                const int cWr = C == "X" ? cWrX : cWrY, cWc = C == "X" ? cWcX : cWcY;
                const vector<Curve> sTop = {{"S_Target" + C, "Tar" + C + " bins", cTar},
                                            {"S_TMM" + C, "TMM" + C + " bins", cTmm},
                                            {"WR_S_TMM" + C, "TMM" + C + " run", cWr},
                                            {"WR_SC_TMM" + C, "TMM" + C + " core run", cWc}};
                const vector<Curve> sBot = {{"SR_" + C, "Tar/TMM bins", cBin},
                                            {"WR_SR_" + C, "Tar/TMM run", cWrD},
                                            {"WR_SRC_" + C, "Tar/TMM core run", cWrDc}};
                drawSummaryDouble(summary, Form("RunLevel_Sigma%s", c), Form("#LT#sigma_{%s}#GT [mm]", c), sTop, false,
                                  "Tar/TMM", sBot, false, wdir, wpdf, "");
            }
            // TMM charge: bin average and whole run, each / its Run4 median (top);
            // absolute whole-run / bin-average ratio (bottom).
            drawSummaryDouble(summary, "RunLevel_ChargeTMM", "#LTQ_{TMM}#GT / median",
                              {{"QM_TMMX", "TMMX bins", cTMMX}, {"WR_Q_TMMX", "TMMX run", cWrX},
                               {"QM_TMMY", "TMMY bins", cTMMY}, {"WR_Q_TMMY", "TMMY run", cWrY}}, true,
                              "run / bins", {{"WRB_Q_TMMX", "TMMX", cWrX}, {"WRB_Q_TMMY", "TMMY", cWrY}}, false,
                              wdir, wpdf, "");
            // TMM method consistency: whole-run minus/over bin average, position and sigma.
            drawSummaryDouble(summary, "RunLevel_TMMRunVsBins", "run - bins [mm]",
                              {{"WRB_P_TMMX", "pos. TMMX", cWrX}, {"WRB_P_TMMY", "pos. TMMY", cWrY}}, false,
                              "#sigma run / bins", {{"WRB_S_TMMX", "TMMX", cWrX}, {"WRB_S_TMMY", "TMMY", cWrY}}, false,
                              wdir, wpdf, ")");
            cout << "  RunLevel -> " << wpdf << '\n';
        }
#endif
        // [CHANGE] 4) Run-level plots, WHOLE-RUN values vs per-run average over the
        // time bins, for ALL detectors: TMM from AnalysisTMM_v1 RunLevel/ TParameters,
        // Target/LG from the ChannelChi2 summary/ graphs. Same color per quantity;
        // FULL markers = average over bins ("bins"), OPEN markers = whole run ("run").
        // Separate PDF (Comparison_RunLevel.pdf); the Summary PDF is unchanged.
        // {
        if (hasDraw("RunLevel")) { // [CHANGE] DRAW selection
            TDirectory* wdir = output->mkdir("RunLevel");
            const TString wpdf = Form("%s/Comparison_RunLevel.pdf", gPdfDir.Data());
            // bins + run pair of curves for one quantity (keys <pre>KEY and WR_<pre>KEY)
            // auto pair2 = [](vector<Curve>& v, const string& binKey, const string& runKey, const string& label, int color) {
            //     v.push_back({binKey, label + " bins", color});
            //     v.push_back({runKey, label + " run", color});
            // };
            // [CHANGE] RUN ONLY: the RunLevel PDF shows the WHOLE-RUN values only. The
            // average over the time bins (binKey) is no longer drawn here (it is still
            // computed and drawn in Comparison_Summary.pdf). To restore it, uncomment
            // the bins line below and the "run / bins" panels marked [RUN ONLY].
            auto pair2 = [](vector<Curve>& v, const string& binKey, const string& runKey, const string& label, int color) {
                // v.push_back({binKey, label + " bins", color});
                (void)binKey;
                v.push_back({runKey, label, color});
            };
            bool first = true;
            auto opt = [&first]() { const char* o = first ? "(" : ""; first = false; return o; };

            for (const char* c : {"X", "Y"}) {
                const string C = c;
                const bool isX = C == "X";
                const int cTar = isX ? cTarX : cTarY, cTmm = isX ? cTMMX : cTMMY, cBin = isX ? cTarTmmX : cTarTmmY;
                // Position
                vector<Curve> top, bot;
                pair2(top, "P_Target" + C, "WR_P_Target" + C, "Tar" + C, cTar);
                pair2(top, "P_TMM" + C, "WR_P_TMM" + C, "TMM" + C, cTmm);
                pair2(bot, "D_" + C, "WR_D_" + C, "Tar-TMM", cBin);
                // [CHANGE] MM together with the others: front, back (b, bQ) and their differences
                for (const Curve& m : lastN(mmP[C], 3)) pair2(top, m.key, "WR_" + m.key, m.label, m.color);
                for (const Curve& m : mmD[C]) pair2(bot, m.key, "WR_" + m.key, m.label, m.color);
                // drawSummaryDouble(summary, Form("RunLevel_Position%s", c), Form("#LT%s#GT [mm]", c), top, false,
                //                   "Tar-TMM [mm]", bot, false, wdir, wpdf, opt());
                drawSummaryDouble(summary, Form("RunLevel_Position%s", c), Form("#LT%s#GT [mm]", c), top, false,
                                  Form("#Delta%s [mm]", c), bot, false, wdir, wpdf, opt());
                // Sigma, weighted/default TMM width (g_Sigma, RunLevel Sigma)
                top.clear(); bot.clear();
                pair2(top, "S_Target" + C, "WR_S_Target" + C, "Tar" + C, cTar);
                pair2(top, "S_TMM" + C, "WR_S_TMM" + C, "TMM" + C, cTmm);
                pair2(bot, "SR_" + C, "WR_SR_" + C, "Tar/TMM", cBin);
                // [CHANGE] MM width; MM/TMM here only when the TMM width compared is this one
                for (const Curve& m : lastN(mmS[C], 1)) pair2(top, m.key, "WR_" + m.key, m.label, m.color);
                for (const Curve& m : coreSigma ? lastN(mmSR[C], 1) : mmSR[C]) pair2(bot, m.key, "WR_" + m.key, m.label, m.color);
                // drawSummaryDouble(summary, Form("RunLevel_Sigma%s", c), Form("#LT#sigma_{%s}#GT [mm]", c), top, false,
                //                   "Tar/TMM", bot, false, wdir, wpdf, opt());
                drawSummaryDouble(summary, Form("RunLevel_Sigma%s", c), Form("#LT#sigma_{%s}#GT [mm]", c), top, false,
                                  "#sigma ratio", bot, false, wdir, wpdf, opt());
                // Sigma, CORE TMM width (CORE_SIGMA_METHODS): duplicate page
                if (coreSigma) {
                    top.clear(); bot.clear();
                    pair2(top, "S_Target" + C, "WR_S_Target" + C, "Tar" + C, cTar);
                    pair2(top, "SC_TMM" + C, "WR_SC_TMM" + C, "TMM" + C + " core", cTmm);
                    pair2(bot, "SRC_" + C, "WR_SRC_" + C, "Tar/TMM core", cBin);
                    // [CHANGE] MM width, MM/TMM core and Tar/MM
                    for (const Curve& m : lastN(mmS[C], 1)) pair2(top, m.key, "WR_" + m.key, m.label, m.color);
                    for (const Curve& m : mmSR[C]) pair2(bot, m.key, "WR_" + m.key, m.label, m.color);
                    // drawSummaryDouble(summary, Form("RunLevel_SigmaCore%s", c), Form("#LT#sigma_{%s}#GT [mm]", c), top, false,
                    //                   "Tar/TMM core", bot, false, wdir, wpdf, opt());
                    drawSummaryDouble(summary, Form("RunLevel_SigmaCore%s", c), Form("#LT#sigma_{%s}#GT [mm]", c), top, false,
                                      "#sigma ratio", bot, false, wdir, wpdf, opt());
                }
                // Charge per detector: each / its Run4 median (top), run / bins (bottom)
                // [CHANGE] RUN ONLY: bottom = whole-run charge ratios / their Run4 median
                // (the "run / bins" panel and the separate Ratio page are commented out below)
                top.clear(); bot.clear();
                pair2(top, "QM_LG", "WR_Q_LG", "LG", cLG);
                pair2(top, "QM_Target" + C, "WR_Q_Target" + C, "Tar" + C, cTar);
                pair2(top, "QM_TMM" + C, "WR_Q_TMM" + C, "TMM" + C, cTmm);
                // bot = {{"WRB_Q_LG", "LG", cLG}, {"WRB_Q_Target" + C, "Tar" + C, cTar}, {"WRB_Q_TMM" + C, "TMM" + C, cTmm}};
                // [CHANGE] MM charge too
                const int cMm = isX ? cMMX : cMMY;
                pair2(top, "QM_MM" + C, "WR_Q_MM" + C, "MM" + C, cMm);
                // bot = {{"WRB_Q_LG", "LG", cLG}, {"WRB_Q_Target" + C, "Tar" + C, cTar}, {"WRB_Q_TMM" + C, "TMM" + C, cTmm}, {"WRB_Q_MM" + C, "MM" + C, cMm}};
                // drawSummaryDouble(summary, Form("RunLevel_Charge%s", c), "#LTQ#GT / median", top, true,
                //                   "run / bins", bot, false, wdir, wpdf, opt());
                // Charge ratios: each / its Run4 median (top), run / bins (bottom)
                // top.clear(); bot.clear();
                const vector<pair<string, pair<string, int>>> rr = {
                    {"TMM" + C + "_LG", {"TMM" + C + "/LG", isX ? cTmmLgX : cTmmLgY}},
                    {"Target" + C + "_LG", {"Tar" + C + "/LG", isX ? cTarLgX : cTarLgY}},
                    {"Target" + C + "_TMM" + C, {"Tar" + C + "/TMM" + C, cBin}},
                    // [CHANGE] MM ratios
                    {"MM" + C + "_LG", {"MM" + C + "/LG", isX ? cMmLgX : cMmLgY}},
                    {"MM" + C + "_TMM" + C, {"MM" + C + "/TMM" + C, isX ? cMmTmmX : cMmTmmY}},
                    {"Target" + C + "_MM" + C, {"Tar" + C + "/MM" + C, isX ? cTarMmX : cTarMmY}}};
                // for (const auto& r : rr) {
                //     pair2(top, "R_" + r.first, "WR_R_" + r.first, r.second.first, r.second.second);
                //     bot.push_back({"WRB_R_" + r.first, r.second.first, r.second.second});
                // }
                // drawSummaryDouble(summary, Form("RunLevel_Ratio%s", c), "#LTratio#GT / median", top, true,
                //                   "run / bins", bot, false, wdir, wpdf, opt());
                // [CHANGE] RUN ONLY: one page, whole-run charges (top) and whole-run ratios (bottom)
                for (const auto& r : rr) pair2(bot, "R_" + r.first, "WR_R_" + r.first, r.second.first, r.second.second);
                drawSummaryDouble(summary, Form("RunLevel_Charge%s", c), "Q run / median", top, true,
                                  "ratio run / median", bot, true, wdir, wpdf, opt());
            }
            // X/Y ratios
            {
                vector<Curve> top, bot;
                // pair2(top, "R_TargetX_TargetY", "WR_R_TargetX_TargetY", "TarX/TarY", cTarXY);
                // pair2(top, "R_TMMX_TMMY", "WR_R_TMMX_TMMY", "TMMX/TMMY", cTmmXY);
                // bot = {{"WRB_R_TargetX_TargetY", "TarX/TarY", cTarXY}, {"WRB_R_TMMX_TMMY", "TMMX/TMMY", cTmmXY}};
                // pair2(top, "R_MMX_MMY", "WR_R_MMX_MMY", "MMX/MMY", cMmXY); // [CHANGE] MM
                // bot = {{"WRB_R_TargetX_TargetY", "TarX/TarY", cTarXY}, {"WRB_R_TMMX_TMMY", "TMMX/TMMY", cTmmXY}, {"WRB_R_MMX_MMY", "MMX/MMY", cMmXY}};
                // drawSummaryDouble(summary, "RunLevel_RatioXY", "#LTX/Y#GT / median", top, true,
                //                   "run / bins", bot, false, wdir, wpdf, opt());
                // [CHANGE] RUN ONLY: whole-run X and Y charges (top), whole-run X/Y ratios (bottom)
                for (const char* d : {"Target", "TMM", "MM"}) {
                  for (const char* c : {"X", "Y"}) {
                    const string D = d, C = c;
                    const string lab = (D == "Target" ? "Tar" : D) + C;
                    const int col = D == "Target" ? (C == "X" ? cTarX : cTarY) : D == "TMM" ? (C == "X" ? cTMMX : cTMMY) : (C == "X" ? cMMX : cMMY);
                    pair2(top, "QM_" + D + C, "WR_Q_" + D + C, lab, col);
                  }
                }
                pair2(bot, "R_TargetX_TargetY", "WR_R_TargetX_TargetY", "TarX/TarY", cTarXY);
                pair2(bot, "R_TMMX_TMMY", "WR_R_TMMX_TMMY", "TMMX/TMMY", cTmmXY);
                pair2(bot, "R_MMX_MMY", "WR_R_MMX_MMY", "MMX/MMY", cMmXY);
                drawSummaryDouble(summary, "RunLevel_ChargeXY", "Q run / median", top, true,
                                  "X/Y run / median", bot, true, wdir, wpdf, ")");
            }
            // Consistency of each detector: whole run vs bin average (position, sigma)
            // [CHANGE] RUN ONLY: page disabled (it compares with the bins average); change 0 -> 1 to restore,
            // and pass "" instead of ")" to RunLevel_ChargeXY above.
#if 0
            {
                vector<Curve> top = {{"WRB_P_TargetX", "TarX", cTarX}, {"WRB_P_TargetY", "TarY", cTarY},
                                     {"WRB_P_TMMX", "TMMX", cTMMX}, {"WRB_P_TMMY", "TMMY", cTMMY}};
                vector<Curve> bot = {{"WRB_S_TargetX", "TarX", cTarX}, {"WRB_S_TargetY", "TarY", cTarY},
                                     {"WRB_S_TMMX", "TMMX", cTMMX}, {"WRB_S_TMMY", "TMMY", cTMMY}};
                if (coreSigma) {
                    // bot.push_back({"WRB_SC_TMMX", "TMMX core", kOrange + 7});
                    // bot.push_back({"WRB_SC_TMMY", "TMMY core", kOrange - 3});
                    // [CHANGE] kOrange+7 / kOrange-3 are now MM colors
                    bot.push_back({"WRB_SC_TMMX", "TMMX core", kGreen + 3});
                    bot.push_back({"WRB_SC_TMMY", "TMMY core", kSpring - 6});
                }
                // [CHANGE] MM: front and back positions, front width
                const vector<Curve> mmTop = {{"WRB_P_MMX", "MMXf", cMMX}, {"WRB_P_MMXb", "MMXb", cMMXb}, {"WRB_P_MMXbq", "MMXbQ", cMMXbq}, {"WRB_P_MMY", "MMYf", cMMY}, {"WRB_P_MMYb", "MMYb", cMMYb}, {"WRB_P_MMYbq", "MMYbQ", cMMYbq}};
                top.insert(top.end(), mmTop.begin(), mmTop.end());
                bot.push_back({"WRB_S_MMX", "MMX", cMMX});
                bot.push_back({"WRB_S_MMY", "MMY", cMMY});
                drawSummaryDouble(summary, "RunLevel_RunVsBins", "pos. run - bins [mm]", top, false,
                                  "#sigma run / bins", bot, false, wdir, wpdf, ")");
            }
#endif
            cout << "  RunLevel -> " << wpdf << '\n';
        }

#if 0 // [CHANGE] separate MM PDFs removed: the MM is now in Comparison_Summary.pdf and Comparison_RunLevel.pdf
        // [CHANGE] 5) MM run-level PDFs (run number on X):
        //   Comparison_MM_Summary.pdf  : per-run mean over the time bins (full markers)
        //   Comparison_MM_RunLevel.pdf : whole-run values (open markers) and whole run vs bins
        {
          struct SummaryPage {
            string name, topTitle;
            vector<Curve> top;
            bool topRel;
            string botTitle;
            vector<Curve> bot;
            bool botRel;
          };
          auto withPre = [](const vector<Curve>& in, const string& pre){
            vector<Curve> out;
            for (Curve c : in) {
              c.key = pre + c.key;
              out.push_back(c);
            }
            return out;
          };
          auto drawPages = [&](const vector<SummaryPage>& pages, const char* dirName, const char* pdfName){
            TDirectory* d = output->mkdir(dirName);
            const TString pdf = Form("%s/%s", gPdfDir.Data(), pdfName);
            for (size_t i = 0; i < pages.size(); ++i) {
              const SummaryPage& p = pages[i];
              const char* o = pages.size() == 1 ? "" : i == 0 ? "(" : i + 1 == pages.size() ? ")" : "";
              drawSummaryDouble(summary, p.name.c_str(), p.topTitle.c_str(), p.top, p.topRel, p.botTitle.c_str(), p.bot, p.botRel, d, pdf, o);
            }
            cout << "  " << dirName << " -> " << pdf << '\n';
          };

          vector<SummaryPage> sp;
          for (const char* c : {"X", "Y"}) {
            const string C = c;
            sp.push_back({"MM_Summary_Charge" + C, "#LTQ#GT / median", withPrefix(mmQ[C], "Q_", "QM_"), true, "Ratio / med.", mmR[C], true});
          }
          sp.push_back({"MM_Summary_ChargeXY", "#LTQ#GT / median", withPrefix(mmQXY, "Q_", "QM_"), true, "X/Y / med.", mmRXY, true});
          for (const char* c : {"X", "Y"}) {
            const string C = c;
            sp.push_back({"MM_Summary_Stability" + C, "RMS Q/<Q>", withPrefix(mmQ[C], "Q_", "QRMS_"), false, "RMS ratio", withPre(mmR[C], "RMS_"), false});
          }
          for (const char* c : {"X", "Y"}) {
            const string C = c;
            sp.push_back({"MM_Summary_Position" + C, "#LT" + C + "#GT [mm]", mmP[C], false, "#Delta" + C + " [mm]", mmD[C], false});
            sp.push_back({"MM_Summary_Sigma" + C, "#LT#sigma_{" + C + "}#GT [mm]", mmS[C], false, "#sigma ratio", mmSR[C], false});
          }
          // drawPages(sp, "MM_Summary", "Comparison_MM_Summary.pdf");
          if (hasDraw("MM_Summary")) drawPages(sp, "MM_Summary", "Comparison_MM_Summary.pdf"); // [CHANGE] DRAW selection

          vector<SummaryPage> rp;
          for (const char* c : {"X", "Y"}) {
            const string C = c;
            rp.push_back({"MM_RunLevel_Position" + C, C + " run [mm]", withPre(mmP[C], "WR_"), false, "#Delta" + C + " run [mm]", withPre(mmD[C], "WR_"), false});
            rp.push_back({"MM_RunLevel_Sigma" + C, "#sigma_{" + C + "} run [mm]", withPre(mmS[C], "WR_"), false, "#sigma ratio run", withPre(mmSR[C], "WR_"), false});
            rp.push_back({"MM_RunLevel_Charge" + C, "Q run / median", withPrefix(mmQ[C], "Q_", "WR_Q_"), true, "Ratio run / med.", withPre(mmR[C], "WR_"), true});
          }
          rp.push_back({"MM_RunLevel_ChargeXY", "Q run / median", withPrefix(mmQXY, "Q_", "WR_Q_"), true, "X/Y run / med.", withPre(mmRXY, "WR_"), true});
          // const vector<Curve> rvbTop = {{"WRB_P_MMX", "MMX front", cMMX}, {"WRB_P_MMXb", "MMX back", cMMXb}, {"WRB_P_MMY", "MMY front", cMMY}, {"WRB_P_MMYb", "MMY back", cMMYb}};
          // [CHANGE] charge-weighted back positions (bQ) added
          const vector<Curve> rvbTop = {{"WRB_P_MMX", "MMXf", cMMX}, {"WRB_P_MMXb", "MMXb", cMMXb}, {"WRB_P_MMXbq", "MMXbQ", cMMXbq}, {"WRB_P_MMY", "MMYf", cMMY}, {"WRB_P_MMYb", "MMYb", cMMYb}, {"WRB_P_MMYbq", "MMYbQ", cMMYbq}};
          const vector<Curve> rvbBot = {{"WRB_S_MMX", "#sigma MMX", cMMX}, {"WRB_S_MMY", "#sigma MMY", cMMY}, {"WRB_Q_MMX", "Q MMX", cMmLgX}, {"WRB_Q_MMY", "Q MMY", cMmLgY}};
          rp.push_back({"MM_RunLevel_RunVsBins", "pos. run - bins [mm]", rvbTop, false, "run / bins", rvbBot, false});
          // drawPages(rp, "MM_RunLevel", "Comparison_MM_RunLevel.pdf");
          if (hasDraw("MM_RunLevel")) drawPages(rp, "MM_RunLevel", "Comparison_MM_RunLevel.pdf"); // [CHANGE] DRAW selection
        }
#endif // end of the removed separate MM PDFs

        //  Single TGraphs, as in CompareRun4.C: run-level (Summary/Graphs)
        // and per run (Graphs/run_XXXXXXX).
        // writeSummaryGraphs(summary, sdir);
        // writeRunGraphs(runs, output.get());
        if (hasDraw("Graphs")) { // [CHANGE] DRAW selection
          writeSummaryGraphs(summary, sdir);
          writeRunGraphs(runs, output.get());
        }

// TH1 distribution analysis: disabled (see DO_TH1_DIST at the top).
#if DO_TH1_DIST
        //  Extended per-run analysis: distributions.
        // Double plots: TOP distribution of each detector's normalized charge,
        // BOTTOM bin-by-bin ratio of the distributions.
        // Single plots (no double): distributions of the normalized time-bin ratios.
        // colors/labels of this (disabled) block updated to the new scheme.
        const char* qTitle = "Normalized charge Q/#LTQ#GT";
        const char* rTitle = "Normalized charge ratio";
        const vector<HistCategory> distCategories = {
            {"DistChargeX", qTitle, DIST_MIN, DIST_MAX,
             {{"Q_LG", "LG", cLG}, {"Q_TargetX", "TarX", cTarX}, {"Q_TMMX", "TMMX", cTMMX}},
             {{"Q_TMMX", "Q_LG", "TMM X/LG", cTmmLgX}, {"Q_TargetX", "Q_LG", "Target X/LG", cTarLgX},
              {"Q_TargetX", "Q_TMMX", "Target X/TMM X", cTarTmmX}}},
            {"DistChargeY", qTitle, DIST_MIN, DIST_MAX,
             {{"Q_LG", "LG", cLG}, {"Q_TargetY", "TarY", cTarY}, {"Q_TMMY", "TMMY", cTMMY}},
             {{"Q_TMMY", "Q_LG", "TMMY/LG", cTmmLgY}, {"Q_TargetY", "Q_LG", "TarY/LG", cTarLgY},
              {"Q_TargetY", "Q_TMMY", "TarY/TMMY", cTarTmmY}}},
            {"DistChargeXY", qTitle, DIST_MIN, DIST_MAX,
             {{"Q_TargetX", "TarX", cTarX}, {"Q_TargetY", "Target Y", cTarY},
              {"Q_TMMX", "TMMX", cTMMX}, {"Q_TMMY", "TMM Y", cTMMY}},
             {{"Q_TargetX", "Q_TargetY", "TarX/TarY", cTarXY}, {"Q_TMMX", "Q_TMMY", "TMMX/TMMY", cTmmXY}}},
            {"DistRatioX", rTitle, RDIST_MIN, RDIST_MAX, rX, {}},
            {"DistRatioY", rTitle, RDIST_MIN, RDIST_MAX, rY, {}},
            {"DistRatioXY", rTitle, RDIST_MIN, RDIST_MAX, rXY, {}},
        };
        for (const HistCategory& cat : distCategories) drawHistCategory(runs, cat, output.get());
#endif // end of disabled TH1 block

        output->Close();
        // cout << "\nOutput: " << OUTPUT_FILE << " and " << PDF_DIR << "/*.pdf\n"
        cout << "\nOutput: " << gOutputFile << " and " << gPdfDir << "/*.pdf\n" // [CHANGE]
             << "Runs drawn: " << runs.size() << " of " << runIDs.size() << '\n';
    } catch (const exception& e) {
        cerr << "ERROR: " << e.what() << '\n';
    }
}
