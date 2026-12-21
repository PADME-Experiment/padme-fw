#!/usr/bin/env python3
"""Run4 beam-monitor comparison: LG, Target and TMM (Python port of CompareRun4.C).

For each RunID in the database:
  - save all available normalized charge trends and their pairwise X ratios;
  - copy all available position and sigma trends WITHOUT normalization;
  - collect the arithmetic mean of each RAW physical quantity for run trends.
Missing ROOT files/graphs never block the remaining detectors or runs.

Output:
  Comparison_Parallel_v0_allRuns.root
    run_0080534/{Charge,Position,Sigma}/...
    RunSummary/{Charge,Position,Sigma}/... (RunID on X)

Execute (ROOT environment needed, e.g. source Configure/padme_init_cvmfs_alma9.sh):
  python3 CompareRun4.py
No canvases, pol0 fits, interpolation or charge rebinning.
"""

import math
import os
import sys
from dataclasses import dataclass, field

import ROOT

ROOT.gROOT.SetBatch(True)  # same as "root -b": never open graphics windows

# ========================== USER CONFIGURATION ============================
RUN_LIST = "/home/mancinima/BeamMonitorRun4/padme-fw/UserAnalysis/config/run_level_offline_db_2025_full_withTMM.txt"
TARGET_LG_PATTERN = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTargetLG_Parallel/AnalysisTarget_v0_run{run:07d}.root"
TMM_PATTERN       = "/data9Vd1/padme/mancinima/RecoRun4_v0/AnalysisTMM/AnalysisTMM_v0_{run:07d}.root"
OUTPUT_FILE       = "Comparison_Parallel_v0_allRuns.root"

LG_CHARGE_PATH  = "trends_time/gQLG_time"
TARGET_X_CHARGE = "trends_time/gQXTot_target_cal_time"
TARGET_Y_CHARGE = "trends_time/gQYTot_target_raw_time"  # optional
TMM_X_CHARGE    = "TimeTrends/Calib_external/Direct/X/g_ChargePerEvent"
TMM_Y_CHARGE    = "TimeTrends/Calib_external/Direct/Y/g_ChargePerEvent"  # optional

# For RAW charge ratios only; matching is by overlap of [x-ex, x+ex].
MIN_OVERLAP_FRACTION = 0.70
CENTER_TOL_SECONDS   = 1.0  # used only when ex is missing
# Zero-charge protection for the ratios: bins where numerator or denominator
# reads 0 are written as normalized ratio = 1 with this error (100%), and are
# EXCLUDED from the arithmetic mean used for the normalization.
ZERO_RATIO_ERROR     = 1.0

# Human-readable time axis. X values stay UNIX time [s]; only the display changes.
TIME_FORMAT = "#splitline{%H:%M}{%d/%m/%y}"
TIME_OFFSET = "gmt"  # "gmt" -> UTC, "local" -> machine time zone
# ==========================================================================


# ----------------------------- Data structures -----------------------------
@dataclass
class Point:
    x: float
    y: float
    ex: float = 0.0
    ey: float = 0.0


# "Points" = dict {time x: Point}. Like the C++ std::map, one entry per x;
# unlike std::map a dict is not sorted, so we sort with sorted() when needed.


@dataclass
class MeanResult:
    value: float = 0.0
    sem: float = 0.0
    n: int = 0


@dataclass
class RunAverage:
    run: int
    mean: float
    sem: float


@dataclass
class RunSeries:
    y_title: str = ""
    color: int = ROOT.kBlack
    data: list = field(default_factory=list)  # list of RunAverage


@dataclass
class RunSummary:
    charge: dict = field(default_factory=dict)    # name -> RunSeries
    position: dict = field(default_factory=dict)
    sigma: dict = field(default_factory=dict)


@dataclass
class Counts:
    charge: int = 0
    position: int = 0
    sigma: int = 0


# ------------------------------ Input helpers -------------------------------
def read_run_ids(filename):
    """Return the list of unique positive RunIDs (first column of the run list)."""
    if not os.path.exists(filename):
        raise RuntimeError(f"Cannot open run list: {filename}")
    runs = []
    seen = set()
    with open(filename) as f:
        for line in f:
            fields = line.split()
            if not fields:
                continue                     # empty line
            try:
                run = int(fields[0])
            except ValueError:
                continue                     # header, comments, non-numeric first field
            if run > 0 and run not in seen:
                seen.add(run)
                runs.append(run)
    if not runs:
        raise RuntimeError("No RunIDs found in run list")
    return runs


def open_if_present(filename, label):
    """Open a ROOT file for reading, or return None (with a message) if not possible."""
    if not os.path.exists(filename):
        print(f"  MISSING {label} file: {filename}")
        return None
    f = ROOT.TFile.Open(filename, "READ")
    if not f or f.IsZombie():
        print(f"  WARNING: cannot open {label} file: {filename}", file=sys.stderr)
        return None
    return f


def find_graph(file, paths, label):
    """Return the first TGraph found among 'paths' inside 'file', else None."""
    if not file:
        return None  # no other-detector warnings when its file is absent
    for path in paths:
        obj = file.Get(path)
        if obj and isinstance(obj, ROOT.TGraph):
            return obj
    print(f"  WARNING: missing {label} in {file.GetName()}", file=sys.stderr)
    return None


def read_points(graph):
    """Copy the points of a TGraph / TGraphErrors / TGraphAsymmErrors into a dict."""
    pts = {}
    if not graph:
        return pts
    is_asymm = isinstance(graph, ROOT.TGraphAsymmErrors)
    is_errors = isinstance(graph, ROOT.TGraphErrors)
    for i in range(graph.GetN()):
        p = Point(graph.GetPointX(i), graph.GetPointY(i))
        if is_asymm:
            p.ex = 0.5 * (graph.GetErrorXlow(i) + graph.GetErrorXhigh(i))
            p.ey = 0.5 * (graph.GetErrorYlow(i) + graph.GetErrorYhigh(i))
        elif is_errors:
            p.ex = graph.GetErrorX(i)
            p.ey = graph.GetErrorY(i)
        values = (p.x, p.y, p.ex, p.ey)
        if not all(math.isfinite(v) for v in values) or p.ex < 0 or p.ey < 0:
            continue
        if p.x in pts:
            print(f"  WARNING: repeated time {p.x:.15g} in {graph.GetName()} (keeping first)",
                  file=sys.stderr)
            continue
        pts[p.x] = p
    return pts


# ------------------------------- Statistics --------------------------------
def arithmetic_mean(pts):
    """Unweighted mean of ALL points (zeros included).
    Error = SEM from the bin-to-bin spread; for N=1 use the input ey."""
    out = MeanResult(n=len(pts))
    if out.n == 0:
        return out
    ys = [p.y for p in pts.values()]
    out.value = sum(ys) / out.n
    if out.n == 1:
        out.sem = next(iter(pts.values())).ey
    else:
        sq = sum((y - out.value) ** 2 for y in ys)
        out.sem = math.sqrt(max(0.0, sq / (out.n * (out.n - 1))))
    return out


def add_run_mean(series, name, y_title, color, run, points):
    """Append this run's mean of 'points' to series[name] (creating it if needed)."""
    m = arithmetic_mean(points)
    if not m.n or not math.isfinite(m.value) or not math.isfinite(m.sem):
        return
    s = series.setdefault(name, RunSeries())
    s.y_title = y_title
    s.color = color
    s.data.append(RunAverage(run, m.value, m.sem))
    print(f"    {name}: N={m.n}, run mean={m.value:g} +/- {m.sem:g} (SEM)")


# ------------------------------ Graph helpers -------------------------------
def set_time_axis(g):
    """Show the X axis (UNIX time) as date/time. Call AFTER filling points."""
    ax = g.GetXaxis()
    ax.SetTimeDisplay(1)
    ax.SetTimeFormat(TIME_FORMAT)
    ax.SetTimeOffset(0, TIME_OFFSET)
    ax.SetLabelOffset(0.02)
    ax.SetNdivisions(505)


def make_time_graph(name, pts, y_title, color):
    """Build a TGraphErrors from the points, ordered by time."""
    g = ROOT.TGraphErrors()
    g.SetName(name)
    g.SetTitle(f"{name};Time ({TIME_OFFSET});{y_title}")
    g.SetMarkerStyle(20)
    g.SetMarkerColor(color)
    g.SetLineColor(color)
    for x in sorted(pts):
        p = pts[x]
        i = g.GetN()
        g.SetPoint(i, p.x, p.y)
        g.SetPointError(i, p.ex, p.ey)
    if g.GetN():
        set_time_axis(g)
    return g


def write_normalized(directory, name, pts, color, y_title, fixed=None):
    """Divide each point by the arithmetic mean of 'pts' and write the graph.
    'fixed' points are added AFTER normalization, unchanged, and do not enter
    the mean (used for the zero-charge ratio bins, already set to 1)."""
    if fixed is None:
        fixed = {}
    if not pts:
        return 0
    m = arithmetic_mean(pts)
    if not math.isfinite(m.value) or m.value <= 0:
        print(f"    WARNING: {name}: non-positive normalization mean; skipped", file=sys.stderr)
        return 0
    norm = {}
    for x, p in pts.items():
        norm[x] = Point(p.x, p.y / m.value, p.ex, p.ey / abs(m.value))
    for x, p in fixed.items():
        norm.setdefault(x, p)  # like std::map::emplace: do not overwrite
    g = make_time_graph(name, norm, y_title, color)
    directory.cd()
    g.Write()
    extra = f" (+{len(fixed)} fixed at 1)" if fixed else ""
    print(f"    {name}: {len(pts)} bins{extra}, normalization={m.value:g} [ARITHMETIC MEAN]")
    return 1


def find_time_bin(other, a):
    """Best matching time bin of 'other' for point 'a'. No interpolation or rebinning."""
    best = None
    best_overlap = 0.0
    best_dt = math.inf
    for x in sorted(other):
        b = other[x]
        dt = abs(a.x - b.x)
        if a.ex > 0 and b.ex > 0:
            overlap = max(0.0, min(a.x + a.ex, b.x + b.ex) - max(a.x - a.ex, b.x - b.ex))
            frac = overlap / max(2 * a.ex, 2 * b.ex)
            if frac < MIN_OVERLAP_FRACTION:
                continue
        else:
            if dt > CENTER_TOL_SECONDS:
                continue
            frac = 1.0
        if best is None or frac > best_overlap or (frac == best_overlap and dt < best_dt):
            best, best_overlap, best_dt = b, frac, dt
    return best


def write_normalized_ratio(directory, name, numerator, denominator, color):
    """Bin-by-bin ratio numerator/denominator, normalized to its own mean."""
    if not numerator or not denominator:
        return 0
    ratios = {}
    zero_bins = {}
    reused = set()
    unmatched = zeros = repeated = 0
    for x in sorted(numerator):
        a = numerator[x]
        b = find_time_bin(denominator, a)
        if b is None:
            unmatched += 1
            continue
        if b.x in reused:
            repeated += 1
        reused.add(b.x)
        # If EITHER detector reads 0, keep the bin as a neutral placeholder.
        if a.y == 0 or b.y == 0:
            zeros += 1
            zero_bins[a.x] = Point(a.x, 1.0, a.ex, ZERO_RATIO_ERROR)
            continue
        r = a.y / b.y
        ey = math.hypot(a.ey / b.y, a.y * b.ey / (b.y * b.y))
        if not math.isfinite(r) or not math.isfinite(ey):
            continue
        ratios[a.x] = Point(a.x, r, a.ex, ey)
    print(f"    {name}: matched={len(ratios)}, unmatched={unmatched}, "
          f"zero charge (ratio set to 1)={zeros}, reused denominator bins={repeated}")
    if repeated:
        print(f"    WARNING: denominator time bin reused in {name}", file=sys.stderr)
    return write_normalized(directory, name, ratios, color, "Normalized charge ratio", zero_bins)


def save_raw_observable(directory, graph, name, y_title, color, run, series):
    """Copy a position/sigma graph unchanged (only style/title) and store its run mean."""
    if not graph:
        return 0
    pts = read_points(graph)
    if not pts:
        return 0
    g = graph.Clone(name)
    if not g:
        return 0
    g.SetTitle(f"{name};Time ({TIME_OFFSET});{y_title}")
    g.SetMarkerColor(color)
    g.SetLineColor(color)
    g.SetMarkerStyle(20)
    if g.GetN():
        set_time_axis(g)
    directory.cd()
    g.Write()
    add_run_mean(series, name, y_title, color, run, pts)
    return 1


def save_charge(directory, pts, norm_name, mean_name, absolute_title,
                normalized_title, color, run, means):
    if not pts:
        return 0
    add_run_mean(means, mean_name, absolute_title, color, run, pts)
    return write_normalized(directory, norm_name, pts, color, normalized_title)


# ------------------------------ Run summary ---------------------------------
def write_run_series(directory, trends):
    """One TGraphErrors per quantity: run mean vs RunID."""
    directory.cd()
    for name, trend in trends.items():
        if not trend.data:
            continue
        g = ROOT.TGraphErrors()
        g.SetName(name)
        g.SetTitle(f"{name};Run ID;{trend.y_title}")
        g.SetMarkerStyle(20)
        g.SetMarkerColor(trend.color)
        g.SetLineColor(trend.color)
        for row in sorted(trend.data, key=lambda r: r.run):
            i = g.GetN()
            g.SetPoint(i, row.run, row.mean)
            g.SetPointError(i, 0.0, row.sem)
        g.Write()
        print(f"  RunSummary/{directory.GetName()}/{name}: {g.GetN()} runs")


def write_summary(output, summary):
    root_dir = output.mkdir("RunSummary")
    write_run_series(root_dir.mkdir("Charge"), summary.charge)
    write_run_series(root_dir.mkdir("Position"), summary.position)
    write_run_series(root_dir.mkdir("Sigma"), summary.sigma)


# ------------------------------- One run ------------------------------------
def process_run(run, output, summary):
    f_target = open_if_present(TARGET_LG_PATTERN.format(run=run), "Target/LG")
    f_tmm = open_if_present(TMM_PATTERN.format(run=run), "TMM")
    if not f_target and not f_tmm:
        return Counts()  # skip only when nothing is available

    run_dir = output.mkdir(f"run_{run:07d}")
    charge_dir = run_dir.mkdir("Charge")
    position_dir = run_dir.mkdir("Position")
    sigma_dir = run_dir.mkdir("Sigma")
    c = Counts()

    # Charge trends. Y channels are optional and do not affect the three
    # pairwise X ratios (TMM/LG, Target/LG, Target/TMM).
    lg   = read_points(find_graph(f_target, [LG_CHARGE_PATH], "LG charge"))
    tarX = read_points(find_graph(f_target, [TARGET_X_CHARGE], "Target X charge"))
    tarY = read_points(find_graph(f_target, [TARGET_Y_CHARGE], "Target Y charge"))
    tmmX = read_points(find_graph(f_tmm, [TMM_X_CHARGE], "TMM X charge"))
    tmmY = read_points(find_graph(f_tmm, [TMM_Y_CHARGE], "TMM Y charge"))

    # (points, normalized name, mean name, absolute title, normalized title, color)
    charges = [
        (lg,   "gLG_norm",      "gLG_charge_mean",      "LG charge [pC]",                  "Normalized LG charge",       ROOT.kBlue),
        (tarX, "gTargetX_norm", "gTargetX_charge_mean", "Target X calibrated charge [pC]", "Normalized Target X charge", ROOT.kGreen),
        (tarY, "gTargetY_norm", "gTargetY_charge_mean", "Target Y raw charge [pC]",        "Normalized Target Y charge", ROOT.kTeal),
        (tmmX, "gTMMX_norm",    "gTMMX_charge_mean",    "TMM X charge [input units]",      "Normalized TMM X charge",    ROOT.kMagenta),
        (tmmY, "gTMMY_norm",    "gTMMY_charge_mean",    "TMM Y charge [input units]",      "Normalized TMM Y charge",    ROOT.kViolet),
    ]
    for pts, norm_name, mean_name, abs_title, norm_title, color in charges:
        c.charge += save_charge(charge_dir, pts, norm_name, mean_name,
                                abs_title, norm_title, color, run, summary.charge)

    c.charge += write_normalized_ratio(charge_dir, "gTMMoverLG_norm", tmmX, lg, ROOT.kRed + 2)
    c.charge += write_normalized_ratio(charge_dir, "gTargetoverLG_norm", tarX, lg, ROOT.kGreen + 2)
    c.charge += write_normalized_ratio(charge_dir, "gTargetoverTMM_norm", tarX, tmmX, ROOT.kBlue + 2)

    # Position and sigma trends: original Y and error bars, plus per-run means.
    # (file, candidate paths, label, output name, y title, color)
    positions = [
        (f_target, ["trends_period/gXTar_wmean_time", "trends_time/gXTar_wmean_time"],
         "Target X position", "gTargetX_position", "Target X position [mm]", ROOT.kGreen),
        (f_target, ["trends_period/gYTar_wmean_raw_time", "trends_time/gYTar_wmean_raw_time"],
         "Target Y position", "gTargetY_position", "Target Y position [mm]", ROOT.kTeal),
        (f_tmm, ["TimeTrends/Calib_external/Direct/X/g_PositionMean"],
         "TMM X position", "gTMMX_position", "TMM X position [mm]", ROOT.kMagenta),
        (f_tmm, ["TimeTrends/Calib_external/Direct/Y/g_PositionMean"],
         "TMM Y position", "gTMMY_position", "TMM Y position [mm]", ROOT.kViolet),
    ]
    sigmas = [
        (f_target, ["trends_period/gsigmaXtar_time", "trends_time/gsigmaXtar_time"],
         "Target X sigma", "gTargetX_sigma", "Target X sigma [mm]", ROOT.kGreen),
        (f_target, ["trends_period/gsigmaYtar_raw_time", "trends_time/gsigmaYtar_raw_time"],
         "Target Y sigma", "gTargetY_sigma", "Target Y sigma [mm]", ROOT.kTeal),
        (f_tmm, ["TimeTrends/Calib_external/Direct/X/g_SigmaRMS"],
         "TMM X sigma", "gTMMX_sigma", "TMM X sigma [mm]", ROOT.kMagenta),
        (f_tmm, ["TimeTrends/Calib_external/Direct/Y/g_SigmaRMS"],
         "TMM Y sigma", "gTMMY_sigma", "TMM Y sigma [mm]", ROOT.kViolet),
    ]
    for f, paths, label, name, y_title, color in positions:
        c.position += save_raw_observable(position_dir, find_graph(f, paths, label),
                                          name, y_title, color, run, summary.position)
    for f, paths, label, name, y_title, color in sigmas:
        c.sigma += save_raw_observable(sigma_dir, find_graph(f, paths, label),
                                       name, y_title, color, run, summary.sigma)

    print(f"  Saved: Charge={c.charge}/8, Position={c.position}/4, Sigma={c.sigma}/4")
    for f in (f_target, f_tmm):
        if f:
            f.Close()
    return c


# --------------------------------- Main -------------------------------------
def compare_run4():
    try:
        runs = read_run_ids(RUN_LIST)
        print(f"RunIDs in database: {len(runs)}")
        output = ROOT.TFile.Open(OUTPUT_FILE, "RECREATE")
        if not output or output.IsZombie():
            raise RuntimeError(f"Cannot create output ROOT file: {OUTPUT_FILE}")

        total = Counts()
        summary = RunSummary()
        processed = skipped = 0
        for run in runs:
            print(f"\n======== Run {run} ========")
            try:
                c = process_run(run, output, summary)
                total.charge += c.charge
                total.position += c.position
                total.sigma += c.sigma
                if c.charge + c.position + c.sigma:
                    processed += 1
                else:
                    skipped += 1
            except Exception as e:
                print(f"  ERROR run {run}: {e} (continuing with next run)", file=sys.stderr)
                skipped += 1

        print("\nWriting run-by-run mean trends...")
        write_summary(output, summary)
        output.Close()
        print(f"\nOutput: {OUTPUT_FILE}"
              f"\nRuns with saved graphs: {processed}, skipped: {skipped}"
              f"\nTotal saved per-run graphs: Charge={total.charge}, "
              f"Position={total.position}, Sigma={total.sigma}")
    except Exception as e:
        print(f"ERROR: {e}", file=sys.stderr)


if __name__ == "__main__":
    compare_run4()
