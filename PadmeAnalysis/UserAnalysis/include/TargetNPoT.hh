#ifndef TargetNPoT_h
#define TargetNPoT_h

#include "PadmeVAnalyser.hh"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace npot {

inline double EnvDouble(const char *name, double def)
{
  const char *v = std::getenv(name);
  if (!v || !*v) return def;
  char *end = nullptr;
  double x = std::strtod(v, &end);
  return (end && end != v) ? x : def;
}

struct Sums {
  long long n = 0;
  long double s1 = 0, s2 = 0, s3 = 0;
  double vmin = std::numeric_limits<double>::max();
  double vmax = -std::numeric_limits<double>::max();

  void Add(double x)
  {
    long double lx = x;
    ++n; s1 += lx; s2 += lx * lx; s3 += lx * lx * lx;
    vmin = std::min(vmin, x); vmax = std::max(vmax, x);
  }
  Sums &operator+=(const Sums &o)
  {
    n += o.n; s1 += o.s1; s2 += o.s2; s3 += o.s3;
    vmin = std::min(vmin, o.vmin); vmax = std::max(vmax, o.vmax);
    return *this;
  }
  double Sum()  const { return (double)s1; }
  double Mean() const { return n ? (double)(s1 / n) : 0.; }
  double Var()  const   
  {
    if (!n) return 0.;
    long double m = s1 / n, v = s2 / n - m * m;
    return v > 0 ? (double)v : 0.;
  }
  double Rms()  const { return std::sqrt(Var()); }
  double Skew() const
  {
    if (!n) return 0.;
    long double m = s1 / n;
    long double m3 = s3 / n - 3 * m * s2 / n + 2 * m * m * m;
    double v = Var();
    return v > 0 ? (double)(m3 / std::pow(v, 1.5)) : 0.;
  }
  double Sem()  const { return n > 1 ? Rms() / std::sqrt((double)n) : 0.; }   
};

struct Calibration {
  double fitSlope = 1.39e-5,  fitSlopeErr = 2.427e-7;      
  double fitIntercept = -0.02785, fitInterceptErr = 0.005268; 

  double rho         = 0.0;    
  double rhoEstimate = -0.9;

  
  double methodSystRel = 0.0;  
  double refSystRel    = 0.0;  

  double eventNoise = 1000.0;

  double RelSlopeErr() const { return fitSlopeErr / fitSlope; }             // ~1.75 %
  double InterceptErrEplus() const { return fitInterceptErr / fitSlope; }   // ~379 e+ per event

  static Calibration FromEnv()
  {
    Calibration c;
    c.rho           = EnvDouble("NPOT_RHO", c.rho);
    c.methodSystRel = EnvDouble("NPOT_METHOD_SYST", c.methodSystRel);
    c.refSystRel    = EnvDouble("NPOT_REF_SYST", c.refSystRel);
    c.eventNoise    = EnvDouble("NPOT_EVENT_NOISE", c.eventNoise);
    return c;
  }
};

struct Uncertainty {
  double sum = 0, nEv = 0;
  double uSlope = 0, uIntercept = 0, uCross = 0;
  double uMethod = 0, uRef = 0, uNoise = 0;
  double total = 0, relTotal = 0;
  bool incomplete = false;
};

inline Uncertainty ComputeUncertainty(const Sums &s, const Calibration &c, double rho)
{
  Uncertainty u;
  u.sum = s.Sum();
  u.nEv = (double)s.n;
  u.uSlope     = u.sum * c.RelSlopeErr();
  u.uIntercept = u.nEv * c.InterceptErrEplus();
  u.uCross     = 2.0 * rho * u.uSlope * u.uIntercept;
  u.uMethod    = u.sum * c.methodSystRel;
  u.uRef       = u.sum * c.refSystRel;
  u.uNoise     = std::sqrt(u.nEv) * c.eventNoise;
  double var = u.uSlope * u.uSlope + u.uIntercept * u.uIntercept + u.uCross +
               u.uMethod * u.uMethod + u.uRef * u.uRef + u.uNoise * u.uNoise;
  u.total      = var > 0 ? std::sqrt(var) : 0.;
  u.relTotal   = u.sum > 0 ? u.total / u.sum : 0.;
  u.incomplete = (c.methodSystRel <= 0. || c.refSystRel <= 0.);
  return u;
}

enum { kNMon = 6 };
inline const char *MonName(int m)
{
  static const char *n[kNMon] = {"ecalE", "sacE", "pvetoHits", "hepvetoHits", "beamX", "beamY"};
  return n[m];
}
inline const char *MonTitle(int m)
{
  static const char *t[kNMon] = {"ECal energy / N_{POT} [MeV/e^{+}]", "SAC energy / N_{POT} [MeV/e^{+}]",
                                 "PVeto hits / N_{POT} [1/e^{+}]", "HEPVeto hits / N_{POT} [1/e^{+}]",
                                 "beam X on target, N_{POT}-weighted [mm]", "beam Y on target, N_{POT}-weighted [mm]"};
  return t[m];
}
inline bool IsPosMon(int m) { return m >= 4; }   

struct EventInfo {
  bool isMC = false;
  bool hasTarget = false;          
  double nPOT = 0.;
  bool allDetectors = false;       
  long long eventNumber = -1;      // -1 = unknown
  bool haveTrigMask = false;
  unsigned long long trigMask = 0;

 
  bool haveMonitors = false;
  double mon[kNMon] = {};           // ECal energy, SAC energy, PVeto hits, HEPVeto hits, beam X x nPOT, beam Y x nPOT

  
  bool haveAlt = false;
  double nPOTAlt = 0.;

 
  bool haveYMax = false;
  int yMaxCh = -1;
  bool yMaxIsCore = false;         

  
  bool beamTrig = true;
  bool trigOK = true;

  bool havePaper = false;
  double nPOTPaper = 0.;

  // tails vs two-neighbour study
  bool haveQ = false;
  double qTailsE = 0.;             // 72000 x Q_tails,  Q_tails = (sum of positive Y charges - Q_core) / 2
  double qNbE = 0.;                // 72000 x Q_nb,     Q_nb = (Q_Y9 + Q_Y11) / 2
  double asymNb = 0.;              // (Q_Y9 - Q_Y11) / (Q_Y9 + Q_Y11)
};

struct RStudy {
  long long n = 0;
  long double sx = 0, sy = 0, sxx = 0, sxy = 0, sR = 0, sR2 = 0, sA = 0;
  void Add(double x, double y, double a)          // x = Q_nb, y = Q_tails 
  {
    if (!(x > 0)) return;
    const long double r = y / x;
    ++n; sx += x; sy += y; sxx += (long double)x * x; sxy += (long double)x * y; sR += r; sR2 += r * r; sA += a;
  }
  double MeanR() const { return n ? (double)(sR / n) : std::numeric_limits<double>::quiet_NaN(); }
  double RmsR() const
  {
    if (!n) return std::numeric_limits<double>::quiet_NaN();
    const long double m = sR / n, v = sR2 / n - m * m;
    return v > 0 ? std::sqrt((double)v) : 0.;
  }
  double MeanAsym() const { return n ? (double)(sA / n) : std::numeric_limits<double>::quiet_NaN(); }
  double Slope() const
  {
    const long double d = n * sxx - sx * sx;
    return (n > 1 && d > 0) ? (double)((n * sxy - sx * sy) / d) : std::numeric_limits<double>::quiet_NaN();
  }
  double Intercept() const
  {
    const double s = Slope();
    return std::isfinite(s) ? (double)((sy - s * sx) / n) : std::numeric_limits<double>::quiet_NaN();
  }
};

struct PaperBins {
  enum { kN = 5000 };
  static constexpr double kLo = -10000., kHi = 90000.;          // 20 e+ per bin
  std::vector<double> cnt, sum;                                 
  void Add(double x)
  {
    if (cnt.empty()) { cnt.assign(kN + 2, 0.); sum.assign(kN + 2, 0.); }
    int ib = (x < kLo) ? 0 : (x >= kHi ? kN + 1 : 1 + (int)((x - kLo) / (kHi - kLo) * kN));
    if (ib > kN) ib = (x >= kHi) ? kN + 1 : kN;
    cnt[ib] += 1.; sum[ib] += x;
  }
  static double Edge(int i) { return kLo + (kHi - kLo) * (i - 1) / kN; }   
  
  void Window(double lo, double hi, long long &n, double &s) const
  {
    n = 0; s = 0.;
    if (cnt.empty()) return;
    for (int i = 1; i <= kN; ++i) {
      const double c = Edge(i) + 0.5 * (kHi - kLo) / kN;
      if (c >= lo && c <= hi) { n += (long long)cnt[i]; s += sum[i]; }
    }
  }
};

// beam position from the 16 strips of one view, for one bunch, recomputed from the target hits
// q[i] = charge of strip i (i = 0..15); strip i sits at firstPos + i * pitch [mm]; only q > 0 is used
struct StripPos {
  bool ok = false;                 // at least one strip with q > 0
  double qSum = 0.;                // sum of the positive charges
  double cent = 0.;                // charge-weighted mean of all positive strips [mm]
  double cent3 = 0.;               // charge-weighted mean of the hottest strip and its two neighbours [mm]
  double hottest = 0.;             // position of the strip with the largest charge [mm]
  double rms = 0.;                 // charge-weighted RMS of all positive strips [mm]
  int iMax = -1;                   // index (0..15) of the hottest strip
};

inline StripPos StripPosition(const double *q, int n, double firstPos, double pitch)
{
  StripPos p;
  long double s0 = 0, s1 = 0, s2 = 0;
  double qMax = 0.;
  for (int i = 0; i < n; ++i) {
    if (!(q[i] > 0.)) continue;
    const double x = firstPos + i * pitch;
    s0 += q[i]; s1 += (long double)q[i] * x; s2 += (long double)q[i] * x * x;
    if (q[i] > qMax) { qMax = q[i]; p.iMax = i; }
  }
  if (!(s0 > 0) || p.iMax < 0) return p;
  p.ok = true;
  p.qSum = (double)s0;
  p.cent = (double)(s1 / s0);
  const double var = (double)(s2 / s0) - p.cent * p.cent;
  p.rms = var > 0 ? std::sqrt(var) : 0.;
  p.hottest = firstPos + p.iMax * pitch;
  long double t0 = 0, t1 = 0;
  for (int i = std::max(0, p.iMax - 1); i <= std::min(n - 1, p.iMax + 1); ++i) {
    if (!(q[i] > 0.)) continue;
    t0 += q[i]; t1 += (long double)q[i] * (firstPos + i * pitch);
  }
  p.cent3 = (double)(t1 / t0);     // t0 > 0: the hottest strip is always included
  return p;
}

// per fine window of event numbers: recomputed centroid and the reconstruction's getX/getY
struct PosWin {
  Sums xCent, yCent, xReco, yReco;
};

// What TargetReconstruction::ReconstructBeam adds to its X profile histogram (hprofileX) for one bunch.
// hits are given in the stored order: ch[i] = channel id, q[i] = hit energy (charge), i = hit index.
// Run II data: positive X hits are filled at their channel id, then the missing charge M = T - Qx at the
// hottest X channel; T = stored nPOT / chargeToNPOT, Qx = positive charges of hit indices 0..15.
// The profile is never reset, so getX + 9 = sum(a) / sum(w) over all bunches of the reco job so far.
struct RecoXTerm {
  double qx = 0.;          // Qx as the reconstruction computes it (hit index 0..15, positive only)
  double t = 0.;           // T = nPOT / chargeToNPOT
  double missing = 0.;     // M = T - Qx
  double qPos = 0.;        // positive charge on X channels 1..16 (what fills the profile)
  double cbar = 0.;        // charge-weighted channel of the positive X hits (0 if none)
  int cmax = 0;            // hottest positive X channel (0 if none: the missing charge then falls outside the histogram)
  double a = 0.;           // this bunch's sum of weight x channel in the profile statistics
  double w = 0.;           // this bunch's sum of weights in the profile statistics
  int nIndexMismatch = 0;  // hits whose index (< 16 or not) disagrees with their channel (X or not)
};

inline RecoXTerm RecoXProfileTerm(const int *ch, const double *q, int n, double nPOT, bool runII)
{
  RecoXTerm r;
  const double chargeToNPOT = 1. / 1.60217662e-7 / 12. / 36.;   // as in ReconstructBeam (nominal CCD 12 um)
  long double sa = 0, sw = 0, sp = 0, spc = 0;
  double qmax = 0.;
  for (int i = 0; i < n; ++i) {
    const bool xByIndex = (i < 16), xByChannel = (ch[i] >= 1 && ch[i] <= 16);
    if (xByIndex != xByChannel) ++r.nIndexMismatch;
    if (xByIndex && (!runII || q[i] > 0.)) r.qx += q[i];
    if (ch[i] < 17) {                                   // the reconstruction's X selection
      if (runII && !(q[i] > 0.)) continue;
      if (xByChannel) { sa += (long double)q[i] * ch[i]; sw += q[i]; }   // in range 0.5-16.5 of hprofileX
      if (q[i] > 0.) {
        if (xByChannel) { sp += q[i]; spc += (long double)q[i] * ch[i]; }
        if (q[i] > qmax) { qmax = q[i]; r.cmax = ch[i]; }
      }
    }
  }
  r.t = nPOT / chargeToNPOT;
  r.missing = runII ? r.t - r.qx : 0.;
  if (runII && r.cmax >= 1 && r.cmax <= 16) { sa += (long double)r.missing * r.cmax; sw += r.missing; }
  r.a = (double)sa;
  r.w = (double)sw;
  r.qPos = (double)sp;
  r.cbar = sp > 0 ? (double)(spc / sp) : 0.;
  return r;
}

enum ChunkStatus { kGood = 0, kBad = 1, kUnrated = 2 };
inline const char *StatusName(int s) { return s == kGood ? "good" : (s == kBad ? "bad" : "unrated"); }

struct ChunkAcc {
  long long key = 0, firstEvent = LLONG_MAX, lastEvent = -1;
  long long nSeen = 0, nValid = 0;
  Sums sel;                       
  Sums selAlt;                  
  long long nMon = 0;              
  double sumNPoTMon = 0;        
  double monSum[kNMon] = {};


  double ratio[kNMon] = {}, pull[kNMon] = {};
  unsigned flagMask = 0;           
  int status = kUnrated;

  double Ratio(int m) const { return sumNPoTMon > 0 ? monSum[m] / sumNPoTMon : 0.; }
};


struct MonFit {
  int nChunks = 0;                 
  double mean = 0, sigma = 0;     
  double robustMean = 0, robustSigma = 0;
  bool fitted = false;             
};

struct RunBook {
  int run = 0;
  bool isMC = false;
  long long nSeen = 0, nNoTarget = 0, nBadValue = 0, nNonMonotonic = 0;
  long long evtMin = LLONG_MAX, evtMax = -1, lastEvt = -1;
  Sums valid, allDet, selected;
  Sums selectedAlt;                
  Sums selectedAltRef;             
  long long nAltMissing = 0;       
  long long nYMax = 0;             
  long long nBeamTrig = 0;        
  Sums paperBeam;                  
  Sums paperMin;                   
  PaperBins paperBins;             
  double paperMean = std::numeric_limits<double>::quiet_NaN(), paperSigma = std::numeric_limits<double>::quiet_NaN();
  bool paperFitOk = false;
  double paperLo = std::numeric_limits<double>::quiet_NaN(), paperHi = std::numeric_limits<double>::quiet_NaN();
  long long paper5sN = 0;          
  double paper5sSum = 0.;          
  RStudy rStudy;                  
  Sums pedTails, pedNb;            
  long long nYMaxOffCore = 0;     
  long long mcEvents = 0;
  double mcGeneratedNominal = 0;   
  std::map<unsigned long long, long long> trig;

  
  std::map<long long, ChunkAcc> chunks;

  enum { kFineBins = 100 };
  static constexpr double kFineMax = 50000.;
  struct FineBin { double sum = 0; long long nSel = 0; std::vector<unsigned> h; };
  std::map<long long, FineBin> fine;
  long long fineKeyMin = LLONG_MAX, fineKeyMax = -1;

  
  MonFit monFit[kNMon];
  bool qcApplicable = false;

  
  double beamXMean = std::numeric_limits<double>::quiet_NaN(), beamXSigma = std::numeric_limits<double>::quiet_NaN();
  double beamYMean = std::numeric_limits<double>::quiet_NaN(), beamYSigma = std::numeric_limits<double>::quiet_NaN();
  int nChunksGood = 0, nChunksBad = 0, nChunksUnrated = 0;
  Sums good, goodAlt, bad, unrated;

  void AddEvent(const EventInfo &e, double minNPoT, double mcPositronsPerBunch, long long chunkSize,
                long long fineSize = 1000)
  {
    ++nSeen;
    if (e.eventNumber >= 0) {
      evtMin = std::min(evtMin, e.eventNumber);
      evtMax = std::max(evtMax, e.eventNumber);
      if (lastEvt >= 0 && e.eventNumber <= lastEvt) ++nNonMonotonic;   // duplicate or re-ordered event
      lastEvt = e.eventNumber;
    }
    if (e.haveTrigMask) ++trig[e.trigMask];
    if (!e.isMC && e.beamTrig) ++nBeamTrig;

    const long long evIndex = (e.eventNumber >= 0 ? e.eventNumber : nSeen - 1);   // fallback: events-seen index
    long long fineKey = -1;
    if (!e.isMC && fineSize > 0) {
      fineKey = evIndex / fineSize;
      fineKeyMin = std::min(fineKeyMin, fineKey);
      fineKeyMax = std::max(fineKeyMax, fineKey);
    }
    ChunkAcc *ch = nullptr;
    if (!e.isMC && chunkSize > 0) {
      const long long key = evIndex / chunkSize;
      ch = &chunks[key];
      ch->key = key;
      ch->firstEvent = std::min(ch->firstEvent, evIndex);
      ch->lastEvent = std::max(ch->lastEvent, evIndex);
      ++ch->nSeen;
    }

    if (e.isMC) {
      isMC = true; ++mcEvents; mcGeneratedNominal += mcPositronsPerBunch;
    } else if (!e.hasTarget) {
      ++nNoTarget;
    } else if (!std::isfinite(e.nPOT)) {
      ++nBadValue;
    } else {
      valid.Add(e.nPOT);
      if (ch) ++ch->nValid;
      if (!e.beamTrig && e.haveQ) { pedTails.Add(e.qTailsE); pedNb.Add(e.qNbE); }
      if (e.beamTrig && e.havePaper && std::isfinite(e.nPOTPaper)) {
        paperBeam.Add(e.nPOTPaper);
        paperBins.Add(e.nPOTPaper);
        if (e.nPOTPaper >= minNPoT) paperMin.Add(e.nPOTPaper);
      }
      if (e.allDetectors) {
        allDet.Add(e.nPOT);
        if (e.nPOT >= minNPoT && e.trigOK) {
          selected.Add(e.nPOT);
          if (e.haveAlt && std::isfinite(e.nPOTAlt)) { selectedAlt.Add(e.nPOTAlt); selectedAltRef.Add(e.nPOT); }
          else ++nAltMissing;
          if (e.haveYMax) { ++nYMax; if (!e.yMaxIsCore) ++nYMaxOffCore; }
          if (e.haveQ) rStudy.Add(e.qNbE, e.qTailsE, e.asymNb);
          if (fineKey >= 0) {
            FineBin &fb = fine[fineKey]; fb.sum += e.nPOT; ++fb.nSel;
            if (fb.h.empty()) fb.h.assign(kFineBins + 1, 0u);              // last bin = overflow
            const int ib = std::min((int)kFineBins, (int)(e.nPOT / kFineMax * kFineBins));
            ++fb.h[ib];
          }
          if (ch) {
            ch->sel.Add(e.nPOT);
            if (e.haveAlt && std::isfinite(e.nPOTAlt)) ch->selAlt.Add(e.nPOTAlt);
            if (e.haveMonitors) {
              ++ch->nMon; ch->sumNPoTMon += e.nPOT;
              for (int m = 0; m < kNMon; ++m) ch->monSum[m] += e.mon[m];
            }
          }
        }
      }
    }
  }
};

struct QcConfig {
  double nSigma = 3.0;
  long long minSelPerChunk = 1000;
  int minChunksForFit = 15;
  unsigned activeMask = 0x3F;      
  double posMinShift = 0.;         

  static QcConfig FromEnv()
  {
    QcConfig q;
    q.nSigma          = EnvDouble("NPOT_QC_NSIGMA", q.nSigma);
    q.minSelPerChunk  = (long long)EnvDouble("NPOT_QC_MINSEL", (double)q.minSelPerChunk);
    q.minChunksForFit = (int)EnvDouble("NPOT_QC_MINCHUNKS", (double)q.minChunksForFit);
    q.activeMask      = (unsigned)EnvDouble("NPOT_QC_MASK", (double)q.activeMask);
    q.posMinShift     = EnvDouble("NPOT_QC_POS_MINSHIFT", q.posMinShift);
    return q;
  }
};

inline double Median(std::vector<double> v)
{
  if (v.empty()) return 0.;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return (n % 2) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

inline void RobustGauss(const std::vector<double> &v, double &mean, double &sigma)
{
  mean = Median(v);
  std::vector<double> ad;
  for (double x : v) ad.push_back(std::fabs(x - mean));
  sigma = 1.4826 * Median(ad);
  for (int it = 0; it < 3 && sigma > 0; ++it) {
    long double s1 = 0, s2 = 0; long long n = 0;
    for (double x : v) if (std::fabs(x - mean) < 2.5 * sigma) { s1 += x; s2 += (long double)x * x; ++n; }
    if (n < 3) break;
    const double m = (double)(s1 / n), var = (double)(s2 / n) - m * m;
    
    mean = m; sigma = var > 0 ? std::sqrt(var) / 0.948 : sigma;
  }
}


inline std::vector<double> RatableRatios(const RunBook &b, const QcConfig &q, int m)
{
  std::vector<double> r;
  for (const auto &kv : b.chunks)
    if (kv.second.nMon >= q.minSelPerChunk && kv.second.sumNPoTMon > 0) r.push_back(kv.second.Ratio(m));
  return r;
}


inline void RateRun(RunBook &b, const QcConfig &q)
{
  b.good = Sums(); b.goodAlt = Sums(); b.bad = Sums(); b.unrated = Sums();
  b.nChunksGood = b.nChunksBad = b.nChunksUnrated = 0;
  int nRatable = 0;
  for (const auto &kv : b.chunks)
    if (kv.second.nMon >= q.minSelPerChunk && kv.second.sumNPoTMon > 0) ++nRatable;
  b.qcApplicable = (nRatable >= q.minChunksForFit);
  

  for (auto &kv : b.chunks) {
    ChunkAcc &c = kv.second;
    c.flagMask = 0; c.status = kUnrated;
    for (int m = 0; m < kNMon; ++m) {
      c.ratio[m] = c.Ratio(m);
      c.pull[m] = b.monFit[m].sigma > 0 ? (c.ratio[m] - b.monFit[m].mean) / b.monFit[m].sigma : 0.;
    }
    if (b.qcApplicable && c.nMon >= q.minSelPerChunk && c.sumNPoTMon > 0) {
      for (int m = 0; m < kNMon; ++m) {
        bool out = std::fabs(c.pull[m]) > q.nSigma;
        if (IsPosMon(m)) out = out && std::fabs(c.ratio[m] - b.monFit[m].mean) > q.posMinShift;
        if (out) c.flagMask |= (1u << m);
      }
      c.status = (c.flagMask & q.activeMask) ? kBad : kGood;
    }
    if (c.status == kGood)     { b.good += c.sel; b.goodAlt += c.selAlt; ++b.nChunksGood; }
    else if (c.status == kBad) { b.bad += c.sel;  ++b.nChunksBad; }
    else                       { b.unrated += c.sel; ++b.nChunksUnrated; }
  }
}

inline void WriteRunsHeader(std::ostream &os, const Calibration &c, double minNPoT, double mcPerBunch)
{
  os << "# TargetNPoT per-run N_POT summary\n"
     << "# primary exposure = event-by-event SUM of stored nPOT over events with: "
        "target beam valid && all 6 reco events present && nPOT >= " << minNPoT << "\n"
     << "# calibration (Oliva Fig 5.16): slope " << c.fitSlope << " +- " << c.fitSlopeErr
     << " pC/e+ , intercept " << c.fitIntercept << " +- " << c.fitInterceptErr << " pC\n"
     << "# rho(nominal)=" << c.rho << " rho(estimate)=" << c.rhoEstimate
     << " methodSystRel=" << c.methodSystRel << " refSystRel=" << c.refSystRel
     << " eventNoise=" << c.eventNoise << "\n";
  if (c.methodSystRel <= 0. || c.refSystRel <= 0.)
    os << "# WARNING: method and/or BTF-reference systematics are NOT included (set to 0): "
          "totals are INCOMPLETE\n";
  os << "# MC nominal positrons per bunch = " << mcPerBunch << " (replace with MC truth)\n";
  os << "run,is_mc,n_seen,n_no_target,n_bad_value,n_valid,sum_valid,sum2_valid,"
        "n_alldet,sum_alldet,sum2_alldet,n_sel,sum_sel,sum2_sel,sum3_sel,"
        "mean_sel,rms_sel,skew_sel,sem_sel,evt_min,evt_max,n_nonmonotonic,"
        "fit_mean_sel,fit_sigma_sel,fitmean_vs_mean_rel,"
        "u_slope,u_intercept,u_noise,u_method,u_ref,"
        "tot_rho_nominal,tot_rho_estimate,tot_rho_plus1,"
        "reltot_rho_nominal,reltot_rho_estimate,reltot_rho_plus1,"
        "n_alt,sum_alt,n_alt_missing,"
        "n_chunks,n_chunks_good,n_chunks_bad,n_chunks_unrated,qc_applicable,"
        "n_good,sum_good,sum2_good,tot_good_rho_nominal,reltot_good_rho_nominal,frac_good,"
        "mc_events,mc_nominal_npot,trig_counts\n";
}

inline std::string TrigString(const RunBook &b)
{
  std::ostringstream t;
  bool first = true;
  for (const auto &kv : b.trig) {
    if (!first) t << ';';
    first = false;
    t << "0x" << std::hex << kv.first << std::dec << ':' << kv.second;
  }
  return t.str();
}

inline void WriteRunRow(std::ostream &os, const RunBook &b, const Calibration &c,
                        double fitMean, double fitSigma)
{
  const Sums &s = b.selected;
  Uncertainty u0 = ComputeUncertainty(s, c, c.rho);
  Uncertainty ue = ComputeUncertainty(s, c, c.rhoEstimate);
  Uncertainty up = ComputeUncertainty(s, c, +1.0);
  const double nan = std::numeric_limits<double>::quiet_NaN();
  double fitRel = (std::isfinite(fitMean) && s.Mean() > 0) ? (fitMean - s.Mean()) / s.Mean() : nan;

  os << std::setprecision(18);
  os << b.run << ',' << (b.isMC ? 1 : 0) << ',' << b.nSeen << ',' << b.nNoTarget << ',' << b.nBadValue << ','
     << b.valid.n << ',' << b.valid.s1 << ',' << b.valid.s2 << ','
     << b.allDet.n << ',' << b.allDet.s1 << ',' << b.allDet.s2 << ','
     << s.n << ',' << s.s1 << ',' << s.s2 << ',' << s.s3 << ','
     << std::setprecision(10)
     << s.Mean() << ',' << s.Rms() << ',' << s.Skew() << ',' << s.Sem() << ','
     << (b.evtMax >= 0 ? b.evtMin : -1) << ',' << b.evtMax << ',' << b.nNonMonotonic << ','
     << fitMean << ',' << fitSigma << ',' << fitRel << ','
     << u0.uSlope << ',' << u0.uIntercept << ',' << u0.uNoise << ',' << u0.uMethod << ',' << u0.uRef << ','
     << u0.total << ',' << ue.total << ',' << up.total << ','
     << u0.relTotal << ',' << ue.relTotal << ',' << up.relTotal << ',';
  Uncertainty ug = ComputeUncertainty(b.good, c, c.rho);
  os << std::setprecision(18) << b.selectedAlt.n << ',' << b.selectedAlt.s1 << ',' << b.nAltMissing << ','
     << b.chunks.size() << ',' << b.nChunksGood << ',' << b.nChunksBad << ',' << b.nChunksUnrated << ','
     << (b.qcApplicable ? 1 : 0) << ','
     << b.good.n << ',' << b.good.s1 << ',' << b.good.s2 << ',' << std::setprecision(10)
     << ug.total << ',' << ug.relTotal << ',' << (s.Sum() > 0 ? b.good.Sum() / s.Sum() : nan) << ','
     << b.mcEvents << ',' << b.mcGeneratedNominal << ',' << TrigString(b) << '\n';
}

inline void WriteChunkHeader(std::ostream &os)
{
  os << "run,chunk,chunk_size,first_event,last_event,n_seen,n_valid,n_sel,sum_npot,sum2_npot,"
        "n_alt,sum_alt,n_mon,sum_npot_mon";
  for (int m = 0; m < kNMon; ++m) os << ",sum_" << MonName(m);
  for (int m = 0; m < kNMon; ++m) os << ",ratio_" << MonName(m) << ",pull_" << MonName(m);
  os << ",flag_mask,status\n";
}

inline void WriteChunkRow(std::ostream &os, int run, long long chunkSize, const ChunkAcc &c)
{
  os << std::setprecision(15) << run << ',' << c.key << ',' << chunkSize << ','
     << (c.lastEvent >= 0 ? c.firstEvent : -1) << ',' << c.lastEvent << ','
     << c.nSeen << ',' << c.nValid << ',' << c.sel.n << ',' << c.sel.Sum() << ',' << (double)c.sel.s2 << ','
     << c.selAlt.n << ',' << c.selAlt.Sum() << ',' << c.nMon << ',' << c.sumNPoTMon;
  for (int m = 0; m < kNMon; ++m) os << ',' << c.monSum[m];
  for (int m = 0; m < kNMon; ++m) os << ',' << c.ratio[m] << ',' << c.pull[m];
  os << ',' << c.flagMask << ',' << StatusName(c.status) << '\n';
}

inline void WriteChunksCsv(std::ostream &os, const std::map<int, RunBook> &books, long long chunkSize)
{
  WriteChunkHeader(os);
  for (const auto &kv : books)
    if (!kv.second.isMC)
      for (const auto &c : kv.second.chunks) WriteChunkRow(os, kv.first, chunkSize, c.second);
}

inline void WriteGoodChunksCsv(std::ostream &os, const RunBook &b, const QcConfig &q, long long chunkSize)
{
  os << "# TargetNPoT good chunks, run " << b.run << "\n"
     << "# chunk = window of " << chunkSize << " event numbers; good = every active monitor within "
     << q.nSigma << " sigma of the fitted mean; min selected events per chunk = " << q.minSelPerChunk
     << "; active monitor mask = " << q.activeMask << "\n";
  for (int m = 0; m < kNMon; ++m)
    os << "# " << MonName(m) << ": mean " << std::setprecision(8) << b.monFit[m].mean << " sigma " << b.monFit[m].sigma
       << (b.monFit[m].fitted ? " (Gaussian fit)" : " (robust estimate)") << " from " << b.monFit[m].nChunks << " chunks\n";
  os << "# qc_applicable = " << (b.qcApplicable ? 1 : 0) << "; good " << b.nChunksGood << ", bad " << b.nChunksBad
     << ", unrated " << b.nChunksUnrated << " chunks\n";
  WriteChunkHeader(os);
  for (const auto &c : b.chunks)
    if (c.second.status == kGood) WriteChunkRow(os, b.run, chunkSize, c.second);
}

struct SummaryField {
  std::string name;
  double value = 0.;
  double error = 0.;
};

inline std::vector<SummaryField> SummaryFields(const RunBook &b, const Calibration &c,
                                               double fitMean, double fitSigma, double minNPoT, long long fineSize,
                                               const QcConfig &q, long long chunkSize, bool requireBeam = false)
{
  std::vector<SummaryField> f;
  auto add = [&f](const std::string &n, double v, double e = 0.) { f.push_back({n, v, e}); };
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const Sums &s = b.selected;
  const long long span = (b.evtMax >= 0) ? (b.evtMax - b.evtMin + 1) : -1;
  const double gaussN = std::isfinite(fitMean) ? fitMean * (double)s.n : nan;
  const double gaussPct = (std::isfinite(fitMean) && s.Sum() > 0) ? 100. * (gaussN - s.Sum()) / s.Sum() : nan;
  Uncertainty u0 = ComputeUncertainty(s, c, c.rho);
  Uncertainty ue = ComputeUncertainty(s, c, c.rhoEstimate);
  Uncertainty up = ComputeUncertainty(s, c, +1.0);
  long long nWin = 0, nEmpty = 0;
  if (b.fineKeyMax >= 0) {
    nWin = b.fineKeyMax - b.fineKeyMin + 1;
    for (long long k = b.fineKeyMin; k <= b.fineKeyMax; ++k) {
      auto it = b.fine.find(k);
      if (it == b.fine.end() || it->second.nSel == 0) ++nEmpty;
    }
  }
  add("run", b.run);
  add("events_seen", b.nSeen);
  add("no_target", b.nNoTarget);
  add("bad_value", b.nBadValue);
  add("valid_n", b.valid.n);
  add("valid_sum", b.valid.Sum());
  add("alldet_n", b.allDet.n);
  add("alldet_sum", b.allDet.Sum());
  add("selected_n", s.n);
  add("selected_sum", s.Sum(), u0.total);
  add("npot_min_cut", minNPoT);
  add("per_bunch_mean", s.Mean(), s.Sem());
  add("per_bunch_rms", s.Rms());
  add("per_bunch_skew", s.Skew());
  add("gauss_core_mean", fitMean);
  add("gauss_core_sigma", fitSigma);
  add("gauss_core_mean_x_N", gaussN);
  add("gauss_vs_sum_pct", gaussPct);
  add("evt_min", b.evtMax >= 0 ? b.evtMin : -1);
  add("evt_max", b.evtMax);
  add("event_span", span);
  add("span_minus_seen", span > 0 ? span - b.nSeen : 0);
  add("warn_gaps", (span > 0 && span != b.nSeen) ? 1 : 0);
  add("n_nonmonotonic", b.nNonMonotonic);
  add("warn_nonmonotonic", b.nNonMonotonic > 0 ? 1 : 0);
  add("unc_rho_nominal", u0.total);
  add("relunc_pct_rho_nominal", 100. * u0.relTotal);
  add("unc_rho_estimate", ue.total);
  add("relunc_pct_rho_estimate", 100. * ue.relTotal);
  add("unc_rho_plus1", up.total);
  add("relunc_pct_rho_plus1", 100. * up.relTotal);
  add("comp_slope", u0.uSlope);
  add("comp_intercept", u0.uIntercept);
  add("comp_noise", u0.uNoise);
  add("comp_method", u0.uMethod);
  add("comp_ref", u0.uRef);
  add("rho_nominal", c.rho);
  add("rho_estimate", c.rhoEstimate);
  add("incomplete", u0.incomplete ? 1 : 0);
  add("fine_window_events", fineSize);
  add("fine_windows", nWin);
  add("fine_empty_windows", nEmpty);
  const double altPct = (b.selectedAltRef.Sum() > 0)
                            ? 100. * (b.selectedAlt.Sum() - b.selectedAltRef.Sum()) / b.selectedAltRef.Sum() : nan;
  add("alt_n", b.selectedAlt.n);
  add("alt_sum", b.selectedAlt.Sum());
  add("alt_missing", b.nAltMissing);
  add("alt_vs_selected_pct", altPct);
  add("chunk_size", chunkSize);
  add("n_chunks", (double)b.chunks.size());
  add("n_chunks_good", b.nChunksGood);
  add("n_chunks_bad", b.nChunksBad);
  add("n_chunks_unrated", b.nChunksUnrated);
  add("qc_applicable", b.qcApplicable ? 1 : 0);
  add("qc_nsigma", q.nSigma);
  for (int m = 0; m < kNMon; ++m) {
    add(std::string("fit_mean_") + MonName(m), b.monFit[m].mean);
    add(std::string("fit_sigma_") + MonName(m), b.monFit[m].sigma);
    add(std::string("fit_ok_") + MonName(m), b.monFit[m].fitted ? 1 : 0);
  }
  Uncertainty g0 = ComputeUncertainty(b.good, c, c.rho);
  Uncertainty ge = ComputeUncertainty(b.good, c, c.rhoEstimate);
  Uncertainty gp = ComputeUncertainty(b.good, c, +1.0);
  add("good_n", b.good.n);
  add("good_sum", b.good.Sum(), g0.total);
  add("good_frac_pct", s.Sum() > 0 ? 100. * b.good.Sum() / s.Sum() : nan);
  add("good_unc_rho_nominal", g0.total);
  add("good_relunc_pct_rho_nominal", 100. * g0.relTotal);
  add("good_unc_rho_estimate", ge.total);
  add("good_relunc_pct_rho_estimate", 100. * ge.relTotal);
  add("good_unc_rho_plus1", gp.total);
  add("good_relunc_pct_rho_plus1", 100. * gp.relTotal);
  add("good_comp_slope", g0.uSlope);
  add("good_comp_intercept", g0.uIntercept);
  add("good_comp_noise", g0.uNoise);
  add("good_alt_sum", b.goodAlt.Sum());
  add("ymax_n", b.nYMax);
  add("ymax_off_core_pct", b.nYMax > 0 ? 100. * (double)b.nYMaxOffCore / (double)b.nYMax : nan);
  add("beam_x_mean", b.beamXMean);
  add("beam_x_sigma", b.beamXSigma);
  add("beam_y_mean", b.beamYMean);
  add("beam_y_sigma", b.beamYSigma);
  add("require_beam", requireBeam ? 1 : 0);
  add("n_beam_trig", b.nBeamTrig);
  add("paper_beam_n", b.paperBeam.n);
  add("paper_beam_sum", b.paperBeam.Sum());
  add("paper_min_n", b.paperMin.n);
  add("paper_min_sum", b.paperMin.Sum());
  add("paper_gauss_mean", b.paperMean);
  add("paper_gauss_sigma", b.paperSigma);
  add("paper_fit_ok", b.paperFitOk ? 1 : 0);
  add("paper_win_lo", b.paperLo);
  add("paper_win_hi", b.paperHi);
  add("paper_5s_n", b.paper5sN);
  add("paper_5s_sum", b.paper5sSum);
  add("r_n", b.rStudy.n);
  add("r_mean", b.rStudy.MeanR(), b.rStudy.n > 1 ? b.rStudy.RmsR() / std::sqrt((double)b.rStudy.n) : 0.);
  add("r_rms", b.rStudy.RmsR());
  add("rfit_slope", b.rStudy.Slope());
  add("rfit_intercept", b.rStudy.Intercept());
  add("nb_asym_mean", b.rStudy.MeanAsym());
  add("ped_n", b.pedTails.n);
  add("ped_tails_mean", b.pedTails.n ? b.pedTails.Mean() : nan, b.pedTails.Sem());
  add("ped_tails_rms", b.pedTails.n ? b.pedTails.Rms() : nan);
  add("ped_nb_mean", b.pedNb.n ? b.pedNb.Mean() : nan, b.pedNb.Sem());
  add("ped_nb_rms", b.pedNb.n ? b.pedNb.Rms() : nan);
  return f;
}

inline void WriteSummaryHeader(std::ostream &os)
{
  const std::vector<SummaryField> f = SummaryFields(RunBook(), Calibration(), 0., 0., 0., 0, QcConfig(), 0);
  for (size_t i = 0; i < f.size(); ++i) os << (i ? "," : "") << f[i].name;
  os << '\n';
}

inline void WriteSummaryRow(std::ostream &os, const RunBook &b, const Calibration &c,
                            double fitMean, double fitSigma, double minNPoT, long long fineSize,
                            const QcConfig &q, long long chunkSize, bool requireBeam = false)
{
  if (b.isMC) return;
  const std::vector<SummaryField> f = SummaryFields(b, c, fitMean, fitSigma, minNPoT, fineSize, q, chunkSize, requireBeam);
  os << std::setprecision(15);
  for (size_t i = 0; i < f.size(); ++i) os << (i ? "," : "") << f[i].value;
  os << '\n';
}

} // namespace npot

class TH1D;
class TH2D;
class TProfile;
class TFile;
class TDirectory;

class TargetNPoT : public PadmeVAnalyser
{
public:
  TargetNPoT(const char *s, int valid, int verb);
  TargetNPoT(const char *s);
  ~TargetNPoT();

  Bool_t InitHistos();
  Bool_t Process();
  Bool_t Finalize();

private:
  void ReadConfig();
  bool AllDetectorsPresent() const;
  void BookRunHistos(int run);
  void FillMonitors(npot::EventInfo &e) const;    
  void FillAltNPoT(npot::EventInfo &e);           
  void FillTargetProfile(npot::EventInfo &e);     
  void FillYCharges(npot::EventInfo &e) const;    
  void FitMonitors(npot::RunBook &b, TDirectory *d); 
  void BookPosHistos(int run);
  void BeamPosition(npot::StripPos &px, npot::StripPos &py) const;
  void FillBeamPosition(const npot::EventInfo &e, int run);
  void WritePosHistos(TFile *f);
  void BookEmulHistos(int run);
  void EmulateRecoX(const npot::EventInfo &e, int run);
  void WriteEmulHistos(TFile *f);
  void WriteSummaryVsRun(const std::map<int, std::vector<npot::SummaryField>> &rows);

  
  int                RunNumber()   const;
  long long          EventNumber() const;
  bool               TrigMask(unsigned long long &mask) const;
  bool               BeamTrigger() const;                

  
  npot::Calibration fCal;
  double            fMinNPoT;           
  double            fMCPositronsPerBunch;
  long long         fChunkSize;         
  long long         fFineChunk;         
  std::string       fOutDir;             
  npot::QcConfig    fQc;                
  bool              fDoAlt;             
  int               fAltCore, fAltNb1, fAltNb2;   
  double            fAltOffset;         
  bool              fRequireBeam;       
  double            fPaperScale;        
  double            fPaperOffset;       
  double            fPaperNSigma;        
  bool              fDoPos;              // NPOT_POS: recompute the beam position from the strips
  double            fPosX0Ch, fPosY0Ch;  // channel id at local X = 0 and Y = 0 (9 and 25, as Target.cfg)
  double            fPosPitch;           // strip pitch [mm]
  double            fPosXShift;          // added to X [mm]; Ruler - 52 gives the reconstruction's frame
  bool              fDoEmul;             // NPOT_XEMUL: rebuild the reconstruction's getX from the hits
  bool              fEmulRunII;          // NPOT_EMUL_RUNII: reconstruction ran with RunIInPOTcalc 1
  double            fEmulRuler;          // NPOT_EMUL_RULER: Ruler of the reconstruction (52)
  double            fEmulTol;            // NPOT_EMUL_TOL: match tolerance [channel units = mm]

  
  std::map<int, npot::RunBook> fBooks;
  std::map<int, TH1D *>        fHistValid;
  std::map<int, TH1D *>        fHistSel;
  std::map<int, TH1D *>        fHistGain;    
  std::map<int, TProfile *>    fHistYProf;   
  std::map<int, TH1D *>        fHistYMax;     
  std::map<int, TH1D *>        fHistBeamX;   
  std::map<int, TH1D *>        fHistBeamY;    
  std::map<int, TH2D *>        fHistBeamXY;   

  std::map<int, TH1D *>        fHistR;       
  std::map<int, TH2D *>        fHistQQ;      
  std::map<int, TProfile *>    fProfRvsN;    
  std::map<int, TProfile *>    fProfRvsY;     
  std::map<int, TProfile *>    fProfRvsW;    
  std::map<int, TProfile *>    fProfRvsA;     
  std::map<int, TH1D *>        fHistAsym;     
  std::map<int, TH1D *>        fHistPedTails; 

  // beam position recomputed from the strips of each bunch
  struct PosHists {
    TH1D *xCent = nullptr, *yCent = nullptr;       // charge-weighted mean, all positive strips
    TH1D *xCent3 = nullptr, *yCent3 = nullptr;     // hottest strip and its two neighbours
    TH1D *xMax = nullptr, *yMax = nullptr;         // hottest strip
    TH1D *xRms = nullptr, *yRms = nullptr;         // charge-weighted RMS
    TH2D *xyCent = nullptr;                        // Y vs X centroid
    TH2D *xRecoVsCent = nullptr, *yRecoVsCent = nullptr;   // getX vs centroid X, getY vs centroid Y
    TH2D *nPotVsXCent = nullptr, *nPotVsYCent = nullptr;   // nPOT vs centroid
  };
  std::map<int, PosHists>                         fPosHists;
  std::map<int, std::map<long long, npot::PosWin>> fPosWin;   // key = event number / fFineChunk

  // rebuild of the reconstruction's getX 
  struct EmulHists {
    TH1D *qOverT = nullptr;          
    TProfile *qOverTvsN = nullptr;  
    TH1D *dC = nullptr;              
    TH1D *cMax = nullptr;            
    TH1D *term = nullptr;            
    TProfile *chargeSigned = nullptr;   
    TProfile *chargePos = nullptr;      
    TH2D *emulVsReco = nullptr;      
    TH1D *resid = nullptr;           
  };
  struct EmulState {
    long double num = 0, den = 0;          
    long double runNum = 0, runDen = 0;    
    long long n = 0, nInJob = 0, resets = 0, matched = 0, unmatched = 0, mismatchHits = 0;
    long long nRatio = 0, nRatioAbove1 = 0;
    long double sumRatio = 0, sumDC = 0;
  };
  std::map<int, EmulHists>     fEmulHists;
  std::map<int, EmulState>     fEmulState;
  int                          fCurRun;
  npot::RunBook               *fCurBook;
  TDirectory                  *fGlobalDir;        
  int                          fRunAxisMin, fRunAxisMax;  
};

#endif