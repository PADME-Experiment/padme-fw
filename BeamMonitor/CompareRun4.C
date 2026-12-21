
// Run4 beam-monitor comparison: LG, Target and TMM.
//
// For each RunID in the database:
//   - save all available normalized charge trends and their pairwise X ratios;
//   - copy all available position and sigma trends WITHOUT normalization;
//   - collect the arithmetic mean of each RAW physical quantity for run trends.
// Missing ROOT files/graphs never block the remaining detectors or runs.
//
// Output:
//   Comparison_v0_allRuns.root
//     run_0080534/{Charge,Position,Sigma}/...
//     RunSummary/{Charge,Position,Sigma}/... (RunID on X)
//
// Execute: root -l -b -q 'CompareRun4.C'
// No canvases, pol0 fits, interpolation or charge rebinning.

#include <TFile.h>
#include <TDirectory.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TGraphAsymmErrors.h>
#include <TString.h>
#include <TColor.h>
#include <TAxis.h> // [CHANGE] needed for the human-readable time axis (setTimeAxis)
#include <TSystem.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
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

namespace {

// ========================== USER CONFIGURATION ============================
const char* RUN_LIST = "/home/mancinima/BeamMonitorRun4/padme-fw/UserAnalysis/config/run_level_offline_db_2025_full_withTMM.txt";
const char* TARGET_LG_PATTERN = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTargetLG_Parallel/AnalysisTarget_v0_run%07d.root";
const char* TMM_PATTERN       = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTMM/AnalysisTMM_v0_%07d.root";
const char* OUTPUT_FILE       = "Comparison_Parallel_v0_allRuns.root";

const char* LG_CHARGE_PATH      = "trends_time/gQLG_time";
const char* TARGET_X_CHARGE    = "trends_time/gQXTot_target_cal_time";
const char* TARGET_Y_CHARGE    = "trends_time/gQYTot_target_raw_time"; // optional
const char* TMM_X_CHARGE       = "TimeTrends/Calib_external/Direct/X/g_ChargePerEvent";
const char* TMM_Y_CHARGE       = "TimeTrends/Calib_external/Direct/Y/g_ChargePerEvent"; // optional

// For RAW charge ratios only; matching is by overlap of [x-ex, x+ex].
constexpr double MIN_OVERLAP_FRACTION = 0.70;
constexpr double CENTER_TOL_SECONDS   = 1.0; // used only when ex is missing
// [CHANGE] Zero-charge protection for the ratios: when the numerator or the denominator detector reads 0 in a matched time bin,
// the ratio would be 0 or infinite and would bias the normalization mean. Such bins are written as normalized ratio = 1 (i.e. exactly the mean) with this large error (100%) 
// and they are EXCLUDED from the arithmetic mean used for the normalization.
constexpr double ZERO_RATIO_ERROR     = 1.0;

// [CHANGE] Human-readable time axis. X values stay UNIX time [s]; only the axis display changes. TIME_FORMAT draws "HH:MM" over "dd/mm/yy".
// TIME_OFFSET "gmt" shows UTC; use "local" for the machine time zone.
const char* TIME_FORMAT  = "#splitline{%H:%M}{%d/%m/%y}";
const char* TIME_OFFSET  = "gmt"; // "gmt" -> UTC, "local" -> machine time zone
// ==========================================================================

struct Point { double x, y, ex, ey; };
using Points = map<double, Point>;

struct MeanResult {
    double value = 0.;
    double sem = 0.;
    size_t n = 0;
};

struct RunAverage {
    int run;
    double mean;
    double sem; 
};

struct RunSeries {
    string yTitle;
    int color = kBlack;
    vector<RunAverage> data;
};

using SeriesCollection = map<string, RunSeries>;

struct RunSummary {
    SeriesCollection charge;
    SeriesCollection position;
    SeriesCollection sigma;
};

struct Counts {
    int charge = 0;
    int position = 0;
    int sigma = 0; 
};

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
            if (used == first.size() && run > 0 && seen.insert(run).second){
                runs.push_back(run);
            }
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
    if (!file) return nullptr; // no other-detector warnings when its file is absent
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
        if (!pts.emplace(p.x, p).second){
            cerr << "  WARNING: repeated time " << setprecision(15) << p.x  << " in " << graph->GetName() << " (keeping first)\n" << setprecision(6);
        }
    }
    return pts;
}

// Unweighted arithmetic mean of ALL finite points, including zero values.
// Error = SEM estimated from the bin-to-bin spread; for N=1 use the input ey.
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

void addRunMean(SeriesCollection& series, const char* name, const char* yTitle, int color, int run, const Points& points) {
    const MeanResult m = arithmeticMean(points);
    if (!m.n || !isfinite(m.value) || !isfinite(m.sem)) return;
    RunSeries& s = series[name];
    s.yTitle = yTitle;
    s.color = color;
    s.data.push_back({run, m.value, m.sem});
    cout << "    " << name << ": N=" << m.n << ", run mean=" << m.value << " +/- " << m.sem << " (SEM)\n";
}

// [CHANGE] Turn the X axis of a time graph into a date/time axis.
// GetXaxis() creates the graph's internal histogram (fHistogram), which is
// saved together with the graph on Write(), so the time display is kept when
// the graph is reopened from the output ROOT file. Call it AFTER filling points.
void setTimeAxis(TGraph* g) {
    TAxis* ax = g->GetXaxis();
    ax->SetTimeDisplay(1);
    ax->SetTimeFormat(TIME_FORMAT);
    ax->SetTimeOffset(0, TIME_OFFSET);
    ax->SetLabelOffset(0.02);
    ax->SetNdivisions(505);
}

unique_ptr<TGraphErrors> makeTimeGraph(const char* name, const Points& pts, const char* yTitle, int color) {
    auto g = make_unique<TGraphErrors>();
    g->SetName(name);
    // g->SetTitle(Form("%s;UNIX time [s];%s", name, yTitle));
    // [CHANGE] X title now refers to the human-readable time axis.
    g->SetTitle(Form("%s;Time (%s);%s", name, TIME_OFFSET, yTitle));
    g->SetMarkerStyle(20);
    g->SetMarkerColor(color);
    g->SetLineColor(color);
    for (const auto& kv : pts) {
        const Point& p = kv.second;
        const int i = g->GetN();
        g->SetPoint(i, p.x, p.y);
        g->SetPointError(i, p.ex, p.ey);
    }
    // [CHANGE] Human-readable date/time on the X axis.
    if (g->GetN()) setTimeAxis(g.get());
    return g;
}

// Each charge/ratio is normalized by ITS OWN simple arithmetic mean.
// No fit, no fit-based error, as requested.
// optional argument "fixed": points added AFTER normalization with
// their Y and errors unchanged, NOT entering the mean (used for the zero-charge
// ratio bins, already set to 1). Default empty -> old behaviour for charges.
int writeNormalized(TDirectory* dir, const char* name, const Points& pts, int color, const char* yTitle, const Points& fixed = Points()) {
    if (pts.empty()) return 0;
    const MeanResult m = arithmeticMean(pts);
    if (!isfinite(m.value) || m.value <= 0.) {
        cerr << "    WARNING: " << name << ": non-positive normalization mean; skipped\n";
        return 0;
    }
    Points norm;
    for (const auto& kv : pts) {
        Point p = kv.second;
        p.y /= m.value;
        p.ey /= fabs(m.value);
        norm.emplace(p.x, p);
    }
    // Append the zero-charge placeholders (ratio = 1, large error).
    for (const auto& kv : fixed) norm.emplace(kv.first, kv.second);
    auto g = makeTimeGraph(name, norm, yTitle, color);
    dir->cd();
    g->Write();
    
    // report how many placeholder bins were fixed at 1.
    cout << "    " << name << ": " << pts.size() << " bins" << (fixed.empty() ? "" : Form(" (+%zu fixed at 1)", fixed.size())) << ", normalization=" << m.value << " [ARITHMETIC MEAN]\n";
    return 1;
}

// Match the best common time bin.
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

int writeNormalizedRatio(TDirectory* dir, const char* name, const Points& numerator, const Points& denominator, int color) {
    if (numerator.empty() || denominator.empty()) return 0;
    // zeroBins collects the bins where one detector reads 0.
    Points ratios, zeroBins;
    set<double> reused;
    int unmatched = 0, zeros = 0, repeated = 0;
    for (const auto& kv : numerator) {
        const Point& a = kv.second;
        const Point* b = findTimeBin(denominator, a);
        if (!b) { ++unmatched; continue; }
        if (!reused.insert(b->x).second) ++repeated;
        // if a detector reads 0, keep the bin as a neutral placeholder: ratio = 1
        // with error ZERO_RATIO_ERROR, excluded from the normalization mean.
        if (a.y == 0. || b->y == 0.) {
            ++zeros;
            zeroBins.emplace(a.x, Point{a.x, 1., a.ex, ZERO_RATIO_ERROR});
            continue;
        }
        const double r = a.y / b->y;
        const double ey = hypot(a.ey / b->y, a.y * b->ey / (b->y * b->y));
        if (!isfinite(r) || !isfinite(ey)) continue;
        ratios.emplace(a.x, Point{a.x, r, a.ex, ey});
    }
    cout << "    " << name << ": matched=" << ratios.size()
         << ", unmatched=" << unmatched << ", zero charge (ratio set to 1)=" << zeros
         << ", reused denominator bins=" << repeated << '\n';
    if (repeated) cerr << "    WARNING: denominator time bin reused in " << name << '\n';

    return writeNormalized(dir, name, ratios, color, "Normalized charge ratio", zeroBins);
}

// For positions/sigmas save the original graph, with unchanged Y and errors. Add not normalized per-run mean to the global summary.
int saveRawObservable(TDirectory* dir, TGraph* input, const char* name, const char* yTitle, int color, int run, SeriesCollection& series) {
    if (!input) return 0;
    const Points pts = readPoints(input);
    if (pts.empty()) return 0;
    unique_ptr<TGraph> g(dynamic_cast<TGraph*>(input->Clone(name)));
    if (!g) return 0;
    
    // g->SetTitle(Form("%s;UNIX time [s];%s", name, yTitle));
    // X title now refers to the human-readable time axis.
    g->SetTitle(Form("%s;Time (%s);%s", name, TIME_OFFSET, yTitle));
    g->SetMarkerColor(color);
    g->SetLineColor(color);
    g->SetMarkerStyle(20);

    if (g->GetN()) setTimeAxis(g.get());
    dir->cd();
    g->Write();
    addRunMean(series, name, yTitle, color, run, pts);
    return 1;
}

int saveCharge(TDirectory* dir, const Points& pts,
               const char* normName, const char* meanName,
               const char* absoluteTitle, const char* normalizedTitle,
               int color, int run, SeriesCollection& means) {
    if (pts.empty()) return 0;
    addRunMean(means, meanName, absoluteTitle, color, run, pts);
    return writeNormalized(dir, normName, pts, color, normalizedTitle);
}

void writeRunSeries(TDirectory* dir, const SeriesCollection& trends) {
    dir->cd();
    for (const auto& kv : trends) {
        const string& name = kv.first;
        const RunSeries& trend = kv.second;
        if (trend.data.empty()) continue;
        auto g = make_unique<TGraphErrors>();
        g->SetName(name.c_str());
        g->SetTitle(Form("%s;Run ID;%s", name.c_str(), trend.yTitle.c_str()));
        g->SetMarkerStyle(20);
        g->SetMarkerColor(trend.color);
        g->SetLineColor(trend.color);
        vector<RunAverage> ordered = trend.data;
        sort(ordered.begin(), ordered.end(), [](const RunAverage& a, const RunAverage& b) { return a.run < b.run; });
        for (const RunAverage& row : ordered) {
            const int i = g->GetN();
            g->SetPoint(i, row.run, row.mean);
            g->SetPointError(i, 0., row.sem);
        }
        g->Write();
        cout << "  RunSummary/" << dir->GetName() << "/" << name << ": " << g->GetN() << " runs\n";
    }
}

void writeSummary(TFile* output, const RunSummary& summary) {
    TDirectory* root = output->mkdir("RunSummary");
    writeRunSeries(root->mkdir("Charge"), summary.charge);
    writeRunSeries(root->mkdir("Position"), summary.position);
    writeRunSeries(root->mkdir("Sigma"), summary.sigma);
}

Counts processRun(int run, TFile* output, RunSummary& summary) {
    const TString targetFilename = Form(TARGET_LG_PATTERN, run);
    const TString tmmFilename = Form(TMM_PATTERN, run);
    auto fTarget = openIfPresent(targetFilename, "Target/LG");
    auto fTMM = openIfPresent(tmmFilename, "TMM");
    if (!fTarget && !fTMM) return {}; // skip only when nothing is available

    TDirectory* runDir = output->mkdir(Form("run_%07d", run));
    TDirectory* chargeDir = runDir->mkdir("Charge");
    TDirectory* positionDir = runDir->mkdir("Position");
    TDirectory* sigmaDir = runDir->mkdir("Sigma");
    Counts c;

    // Charge trends. Y channels are optional and do not affect the three
    // original pairwise X ratios (TMM/LG, Target/LG, Target/TMM).
    const Points lg = readPoints(findGraph(fTarget.get(), {LG_CHARGE_PATH}, "LG charge"));
    const Points tarX = readPoints(findGraph(fTarget.get(), {TARGET_X_CHARGE}, "Target X charge"));
    const Points tarY = readPoints(findGraph(fTarget.get(), {TARGET_Y_CHARGE}, "Target Y charge"));
    const Points tmmX = readPoints(findGraph(fTMM.get(), {TMM_X_CHARGE}, "TMM X charge"));
    const Points tmmY = readPoints(findGraph(fTMM.get(), {TMM_Y_CHARGE}, "TMM Y charge"));

    c.charge += saveCharge(chargeDir, lg, "gLG_norm", "gLG_charge_mean",
                           "LG charge [pC]", "Normalized LG charge", kCyan, run, summary.charge);
    c.charge += saveCharge(chargeDir, tarX, "gTargetX_norm", "gTargetX_charge_mean",
                           "Target X calibrated charge [pC]", "Normalized Target X charge", kBlue, run, summary.charge);
    c.charge += saveCharge(chargeDir, tarY, "gTargetY_norm", "gTargetY_charge_mean",
                           "Target Y raw charge [pC]", "Normalized Target Y charge", kViolet, run, summary.charge);
    c.charge += saveCharge(chargeDir, tmmX, "gTMMX_norm", "gTMMX_charge_mean",
                           "TMM X charge [input units]", "Normalized TMM X charge", kMagenta, run, summary.charge);
    c.charge += saveCharge(chargeDir, tmmY, "gTMMY_norm", "gTMMY_charge_mean",
                           "TMM Y charge [input units]", "Normalized TMM Y charge", kOrange, run, summary.charge);

    c.charge += writeNormalizedRatio(chargeDir, "gTMMoverLG_norm", tmmX, lg, kRed+2);
    c.charge += writeNormalizedRatio(chargeDir, "gTargetoverLG_norm", tarX, lg, kBlue+2);
    c.charge += writeNormalizedRatio(chargeDir, "gTargetoverTMM_norm", tarX, tmmX, kGreen+2);

    // Position trends: original Y and error bars, plus per-run means.
    c.position += saveRawObservable(positionDir,
        findGraph(fTarget.get(), {"trends_period/gXTar_wmean_time", "trends_time/gXTar_wmean_time"}, "Target X position"),
        "gTargetX_position", "Target X position [mm]",  kBlue, run, summary.position);
    c.position += saveRawObservable(positionDir,
        findGraph(fTarget.get(), {"trends_period/gYTar_wmean_raw_time", "trends_time/gYTar_wmean_raw_time"}, "Target Y position"),
        "gTargetY_position", "Target Y position [mm]", kViolet, run, summary.position);
    c.position += saveRawObservable(positionDir,
        findGraph(fTMM.get(), {"TimeTrends/Calib_external/Direct/X/g_PositionMean"}, "TMM X position"),
        "gTMMX_position", "TMM X position [mm]", kMagenta, run, summary.position);
    c.position += saveRawObservable(positionDir,
        findGraph(fTMM.get(), {"TimeTrends/Calib_external/Direct/Y/g_PositionMean"}, "TMM Y position"),
        "gTMMY_position", "TMM Y position [mm]", kOrange, run, summary.position);

    // Sigma trends: original Y and error bars, plus per-run means.
    c.sigma += saveRawObservable(sigmaDir,
        findGraph(fTarget.get(), {"trends_period/gsigmaXtar_time", "trends_time/gsigmaXtar_time"}, "Target X sigma"),
        "gTargetX_sigma", "Target X sigma [mm]", kBlue, run, summary.sigma);
    c.sigma += saveRawObservable(sigmaDir,
        findGraph(fTarget.get(), {"trends_period/gsigmaYtar_raw_time", "trends_time/gsigmaYtar_raw_time"}, "Target Y sigma"),
        "gTargetY_sigma", "Target Y sigma [mm]", kViolet, run, summary.sigma);
    c.sigma += saveRawObservable(sigmaDir,
        findGraph(fTMM.get(), {"TimeTrends/Calib_external/Direct/X/g_SigmaRMS"}, "TMM X sigma"),
        "gTMMX_sigma", "TMM X sigma [mm]", kMagenta, run, summary.sigma);
    c.sigma += saveRawObservable(sigmaDir,
        findGraph(fTMM.get(), {"TimeTrends/Calib_external/Direct/Y/g_SigmaRMS"}, "TMM Y sigma"),
        "gTMMY_sigma", "TMM Y sigma [mm]", kOrange, run, summary.sigma);

    cout << "  Saved: Charge=" << c.charge << "/8, Position=" << c.position << "/4, Sigma=" << c.sigma << "/4\n";
    return c;
}

} // namespace

void CompareRun4() {
    try {
        const vector<int> runs = readRunIDs(RUN_LIST);
        cout << "RunIDs in database: " << runs.size() << '\n';
        unique_ptr<TFile> output(TFile::Open(OUTPUT_FILE, "RECREATE"));
        if (!output || output->IsZombie())
            throw runtime_error(string("Cannot create output ROOT file: ") + OUTPUT_FILE);

        Counts total;
        RunSummary summary;
        int processed = 0, skipped = 0;
        for (int run : runs) {
            cout << "\n======== Run " << run << " ========\n";
            try {
                const Counts c = processRun(run, output.get(), summary);
                total.charge += c.charge;
                total.position += c.position;
                total.sigma += c.sigma;
                if (c.charge + c.position + c.sigma) ++processed;
                else ++skipped;
            } catch (const exception& e) {
                cerr << "  ERROR run " << run << ": " << e.what() << " (continuing with next run)\n";
                ++skipped;
            }
        }

        cout << "\nWriting run-by-run mean trends...\n";
        writeSummary(output.get(), summary);
        output->Close();
        cout << "\nOutput: " << OUTPUT_FILE
             << "\nRuns with saved graphs: " << processed
             << ", skipped: " << skipped
             << "\nTotal saved per-run graphs: Charge=" << total.charge
             << ", Position=" << total.position
             << ", Sigma=" << total.sigma << '\n';
    } catch (const exception& e) {
        cerr << "ERROR: " << e.what() << '\n';
    }
}
