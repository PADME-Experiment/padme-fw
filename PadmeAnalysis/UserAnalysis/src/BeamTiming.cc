#include "BeamTiming.hh"

#include "TRecoEvent.hh"
#include "TTargetRecoBeam.hh"
#include "TRecoVObject.hh"
#include "TRecoVHit.hh"
#include "TRecoVClusCollection.hh"
#include "TRecoVCluster.hh"

#include "TFile.h"
#include "TDirectory.h"
#include "TH1D.h"
#include "TH2F.h"
#include "TProfile.h"
#include "TTree.h"
#include "TVector3.h"
#include "TMath.h"
#include "TF1.h"
#include "TKey.h"
#include "TMatrixD.h"
#include "TVectorD.h"
#include "TDecompSVD.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <fstream>
#include <limits>
#include <sstream>
#include <sys/stat.h>

static BeamTiming ThisAnalyser("BeamTiming");

namespace bt {

  const char* kDetName[kNDet]    = {"SAC", "PVeto", "EVeto", "HEPVeto", "ECal"};
  const char* kDetEnvName[kNDet] = {"SAC", "PVETO", "EVETO", "HEPVETO", "ECAL"};

  void GGEntry::ClearVectors()
  {
    dtSAC.clear(); eSAC.clear(); chSAC.clear();
    dtPV.clear();  ePV.clear();  chPV.clear();
    dtEV.clear();  eEV.clear();  chEV.clear();
    dtHEP.clear(); eHEP.clear(); chHEP.clear();
    dtEC.clear();  eEC.clear();  xEC.clear(); yEC.clear();
  }

  static double EnvD(const char* name, double def)
  {
    const char* v = std::getenv(name);
    if (!v || !*v) return def;
    char* end = nullptr;
    const double x = std::strtod(v, &end);
    return (end && end != v) ? x : def;
  }

  static std::string EnvS(const char* name, const char* def)
  {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : std::string(def);
  }

  static int NChannelBins(int det)
  {
    switch (det) {
      case kSAC:     return 45;
      case kPVeto:   return 100;
      case kEVeto:   return 100;
      case kHEPVeto: return 32;
      default:       return 0;
    }
  }

}

namespace bt {

  const int kNPair = 6;
  const char* kPairName[kNPair] = {"ECalECal", "ECalPVeto", "ECalHEPVeto", "SACPVeto", "SACEVeto", "SACHEPVeto"};
  const char* kPairHist[kNPair] = {"dt_ECalECal_gg", "dt_ECalPVeto_vs_Ch", "dt_ECalHEPVeto_vs_Ch",
                                   "dt_SACPVeto_vs_Ch", "dt_SACEVeto_vs_Ch", "dt_SACHEPVeto_vs_Ch"};
  const int kPairA[kNPair] = {kECal, kECal, kECal, kSAC, kSAC, kSAC};
  const int kPairB[kNPair] = {kECal, kPVeto, kHEPVeto, kPVeto, kEVeto, kHEPVeto};

  struct Core { bool ok = false; double mu = 0., emu = 0., sig = 0., esig = 0.; };

  static TDirectory* RunDir(TFile* f, int run)
  {
    if (!f) return nullptr;
    if (run >= 0) return f->GetDirectory(("run" + std::to_string(run)).c_str());
    TIter next(f->GetListOfKeys());
    while (TKey* k = (TKey*)next())
      if (std::string(k->GetName()).rfind("run", 0) == 0) return f->GetDirectory(k->GetName());
    return nullptr;
  }

  static TH1D* PairDt(TDirectory* d, int k)
  {
    if (!d) return nullptr;
    TObject* o = d->Get(kPairHist[k]);
    if (!o) return nullptr;
    TH1D* p = nullptr;
    if (o->InheritsFrom(TH2::Class())) p = ((TH2*)o)->ProjectionY((std::string(kPairHist[k]) + "_py_tmp").c_str());
    else p = (TH1D*)o->Clone((std::string(kPairHist[k]) + "_tmp").c_str());
    p->SetDirectory(nullptr);
    return p;
  }

  static Core FitCore(TH1D* h, double nsig)
  {
    Core c;
    if (!h || h->GetEntries() < 100) return c;
    double mu = h->GetBinCenter(h->GetMaximumBin()), sig = 1.;
    const double xlo = h->GetXaxis()->GetXmin(), xhi = h->GetXaxis()->GetXmax();
    TF1 f("bt_core", "gaus(0)+pol0(3)", xlo, xhi);
    for (int it = 0; it < 4; ++it) {
      const double half = (it == 0) ? 5. : nsig * sig;
      const double lo = std::max(xlo, mu - half), hi = std::min(xhi, mu + half);
      const double side = 0.5 * (h->GetBinContent(h->FindBin(lo)) + h->GetBinContent(h->FindBin(hi)));
      f.SetRange(lo, hi);
      f.SetParameters(h->GetBinContent(h->FindBin(mu)) - side, mu, sig, side);
      f.SetParLimits(2, 0.01, 20.);
      f.SetParLimits(3, 0., h->GetMaximum());
      if (h->Fit(&f, "QNR0") != 0) return c;
      mu = f.GetParameter(1);
      sig = std::fabs(f.GetParameter(2));
    }
    c.ok = true;
    c.mu = mu;   c.emu = f.GetParError(1);
    c.sig = sig; c.esig = f.GetParError(2);
    return c;
  }

  static bool SolveLSQ(const std::vector<std::vector<double>>& A, const std::vector<double>& b,
                       const std::vector<double>& eb, std::vector<double>& x, std::vector<double>& ex)
  {
    const int m = (int)b.size();
    if (m == 0) return false;
    const int n = (int)A[0].size();
    TMatrixD M(m, n);
    TVectorD v(m);
    for (int i = 0; i < m; ++i) {
      const double w = eb[i] > 0. ? 1. / eb[i] : 1.;
      for (int j = 0; j < n; ++j) M(i, j) = A[i][j] * w;
      v(i) = b[i] * w;
    }
    TDecompSVD svd(M);
    bool ok = false;
    TVectorD sol = svd.Solve(v, ok);
    if (!ok) return false;
    TMatrixD cov(M, TMatrixD::kTransposeMult, M);
    double det = 0.;
    cov.Invert(&det);
    x.assign(n, 0.);
    ex.assign(n, 0.);
    for (int j = 0; j < n; ++j) { x[j] = sol(j); ex[j] = std::sqrt(std::max(0., cov(j, j))); }
    return true;
  }

  static TH1D* DetHisto(const char* name, const char* title)
  {
    TH1D* h = new TH1D(name, title, kNDet, 0., kNDet);
    for (int d = 0; d < kNDet; ++d) h->GetXaxis()->SetBinLabel(d + 1, kDetName[d]);
    return h;
  }

}

using namespace bt;

BeamTiming::BeamTiming(const char* s, int valid, int verb)
  : PadmeVAnalyser(s, valid, verb), fOut(nullptr), fCurRun(-1), fCur(nullptr)
{;}

BeamTiming::BeamTiming(const char* s)
  : PadmeVAnalyser(s), fOut(nullptr), fCurRun(-1), fCur(nullptr)
{;}

BeamTiming::~BeamTiming()
{
}

void BeamTiming::ReadConfig()
{
  fOutDir      = EnvS("BT_OUTDIR", ".");
  fOutFile     = EnvS("BT_OUTFILE", "BeamTiming.root");
  fRequireBeam = EnvD("BT_REQUIRE_BEAM", 1.) != 0.;
  fMinNPoT     = EnvD("BT_MIN_NPOT", 13000.);
  fMCGapCorr   = EnvD("BT_MC_GAPCORR", 1.) != 0.;
  fChunk       = (long long)EnvD("BT_CHUNK", 3000.);
  if (fChunk < 1) fChunk = 3000;
  fGoodChunks  = EnvS("BT_GOODCHUNKS", "");
  fGoodMissingSkip = (EnvS("BT_GOODCHUNKS_MISSING", "skip") != "all");
  fTimingRef     = EnvS("BT_TIMING_REF", "");
  fTimingRefRun  = (int)EnvD("BT_TIMING_REF_RUN", -1.);
  fTimingPrev    = EnvS("BT_TIMING_PREV", "");
  fTimingPrevRun = (int)EnvD("BT_TIMING_PREV_RUN", -1.);
  fFitNSig       = EnvD("BT_FIT_NSIG", 2.5);

  const double eminDef[kNDet] = {3., 0., 0., 0., 20.};
  for (int d = 0; d < kNDet; ++d) {
    fEmin[d] = EnvD(("BT_EMIN_" + std::string(kDetEnvName[d])).c_str(), eminDef[d]);
    fT0[d]   = EnvD(("BT_T0_"   + std::string(kDetEnvName[d])).c_str(), 0.);
  }
  fPairEminECal = EnvD("BT_PAIR_EMIN_ECAL", 50.);
  fPairEminSAC  = EnvD("BT_PAIR_EMIN_SAC", 50.);

  fGGEmin     = EnvD("BT_GG_EMIN", 50.);
  fGGEsumMin  = EnvD("BT_GG_ESUM_MIN", 300.);
  fGGEsumMax  = EnvD("BT_GG_ESUM_MAX", 600.);
  fGGdPhi     = EnvD("BT_GG_DPHI", 0.3);
  fGGRmin     = EnvD("BT_GG_RMIN", 60.);
  fGGRmax     = EnvD("BT_GG_RMAX", 300.);
  fAxisX      = EnvD("BT_AXIS_X", 0.);
  fAxisY      = EnvD("BT_AXIS_Y", 0.);
  fGGdtMax    = EnvD("BT_GG_DTMAX", 50.);
  fGGWindow   = EnvD("BT_GG_WINDOW", 50.);
  fGGMaxPairs = (int)EnvD("BT_GG_MAXPAIRS", 4.);
  fEBeam      = EnvD("BT_EBEAM", 432.5);

  const std::string pd = EnvS("BT_PROFILE_DET", "SAC");
  fProfileDet = kSAC;
  for (int d = 0; d < kNDet; ++d) if (pd == kDetName[d]) fProfileDet = d;

  fSACInner.clear();
  std::stringstream ss(EnvS("BT_SAC_INNER", "11,12,13,21,22,23,31,32,33"));
  std::string tok;
  while (std::getline(ss, tok, ',')) if (!tok.empty()) fSACInner.insert(std::atoi(tok.c_str()));
  fSACCentre = (int)EnvD("BT_SAC_CENTRE", 22.);
}

Bool_t BeamTiming::InitHistos()
{
  ReadConfig();

  TDirectory* prev = gDirectory;
  const std::string name = fOutDir + "/" + fOutFile;
  fOut = TFile::Open(name.c_str(), "RECREATE");
  if (prev) prev->cd();
  if (!fOut || fOut->IsZombie()) {
    std::cerr << "BeamTiming - ERROR - cannot create " << name << std::endl;
    fOut = nullptr;
    return false;
  }

  std::cout << "BeamTiming - output " << name << "\n"
            << "BeamTiming - BEAM trigger required (data): " << (fRequireBeam ? "yes" : "no")
            << ", N_POT >= " << fMinNPoT << (fMCGapCorr ? " (MC: gap-corrected target N_POT)" : "")
            << "\nBeamTiming - good chunks: "
            << (fGoodChunks.empty() ? std::string("not used (all chunks)")
                                    : fGoodChunks + (fGoodMissingSkip ? " (runs without a list are skipped)"
                                                                      : " (runs without a list are kept whole)"))
            << "\n"
            << "BeamTiming - E thresholds [MeV]:";
  for (int d = 0; d < kNDet; ++d) std::cout << " " << kDetName[d] << " " << fEmin[d];
  std::cout << "\nBeamTiming - time offsets [ns]:";
  for (int d = 0; d < kNDet; ++d) std::cout << " " << kDetName[d] << " " << fT0[d];
  std::cout << "\nBeamTiming - gg candidates: E > " << fGGEmin << ", " << fGGEsumMin << " < E1+E2 < " << fGGEsumMax
            << ", |dphi-pi| < " << fGGdPhi << ", " << fGGRmin << " < R < " << fGGRmax
            << " mm around (" << fAxisX << ", " << fAxisY << "), |dt| < " << fGGdtMax
            << " ns, window " << fGGWindow << " ns, max " << fGGMaxPairs << " pairs/event"
            << "\nBeamTiming - BunchProfile from " << kDetName[fProfileDet] << ", SAC centre crystal " << fSACCentre
            << "\nBeamTiming - MC timing match: "
            << (fTimingRef.empty() ? std::string("off") : "reference " + fTimingRef
                + (fTimingPrev.empty() ? std::string(", MC without previous settings") : ", previous settings " + fTimingPrev))
            << std::endl;
  return true;
}

RunHists& BeamTiming::Book(int run)
{
  auto it = fRuns.find(run);
  if (it != fRuns.end()) return it->second;

  RunHists& h = fRuns[run];
  h.run = run;

  TDirectory* prev = gDirectory;
  const std::string dname = "run" + std::to_string(run);
  h.dir = fOut->GetDirectory(dname.c_str());
  if (!h.dir) h.dir = fOut->mkdir(dname.c_str(), ("BeamTiming, run " + std::to_string(run)).c_str());
  h.dir->cd();

  h.chunkSize = fChunk;
  LoadGoodChunks(h);

  h.counters = new TH1D("Counters", "events;;events", 6, 0., 6.);
  const char* lab[6] = {"all", "BEAM", "N_{POT} ok", "good chunk", "selected", "#gamma#gamma pairs"};
  for (int i = 0; i < 6; ++i) h.counters->GetXaxis()->SetBinLabel(i + 1, lab[i]);
  h.nPOT = new TH1D("NPoT", "target N_{POT} of selected events;N_{POT} [e^{+}];events", 240, -10000., 50000.);

  for (int d = 0; d < kNDet; ++d) {
    const std::string n = kDetName[d];
    h.tClus[d] = new TH1D((n + "_ClusTime").c_str(),
                          (n + " cluster time, E > " + std::to_string((int)fEmin[d]) + " MeV;t [ns];clusters / 0.5 ns").c_str(),
                          1200, -200., 400.);
    h.tVsChunk[d] = new TH2F((n + "_ClusTime_vs_Chunk").c_str(),
                             (n + " cluster time vs chunk;t [ns];chunk (event number / " + std::to_string(h.chunkSize) + ")").c_str(),
                             300, -200., 400., 1000, 0., 1000.);
    const int nch = NChannelBins(d);
    if (nch > 0)
      h.tVsCh[d] = new TH2F((n + "_ClusTime_vs_Ch").c_str(), (n + " cluster time vs channel;channel;t [ns]").c_str(),
                            nch, 0., nch, 600, -200., 400.);
    h.hitFirst[d] = new TH1D((n + "_HitTimeFirst").c_str(), (n + " earliest hit time in the event;t [ns];events").c_str(),
                             1500, -500., 1000.);
    h.hitLast[d]  = new TH1D((n + "_HitTimeLast").c_str(),  (n + " latest hit time in the event;t [ns];events").c_str(),
                             1500, -500., 1000.);
    h.nClus[d]    = new TH1D((n + "_NClus").c_str(), (n + " clusters per event (all energies);clusters;events").c_str(),
                             200, 0., 200.);
    const bool veto = (d == kPVeto || d == kEVeto || d == kHEPVeto);
    h.eClus[d] = new TH1D((n + "_ClusE").c_str(), (n + " cluster energy (all clusters);E [MeV];clusters").c_str(),
                          veto ? 400 : 600, 0., veto ? 20. : 600.);
    h.nHitsClus[d] = new TH1D((n + "_ClusNHits").c_str(), (n + " hits per cluster;hits;clusters").c_str(), 50, 0., 50.);
    h.nClusVsNPoT[d] = new TProfile((n + "_NClus_vs_NPoT").c_str(),
                                    (n + " clusters above threshold per event vs N_{POT};N_{POT};clusters / event").c_str(),
                                    50, 0., 50000.);
    h.hitDt[d] = new TH1D((n + "_HitDtSameCh").c_str(),
                          (n + " time between consecutive hits in the same channel;#Deltat [ns];pairs / 0.1 ns").c_str(), 500, 0., 50.);
    if (nch > 0)
      h.hitDtVsCh[d] = new TH2F((n + "_HitDtSameCh_vs_Ch").c_str(),
                                (n + " time between consecutive hits in the same channel;channel;#Deltat [ns]").c_str(),
                                nch, 0., nch, 250, 0., 25.);
  }
  h.sacHitEVsCh = new TH2F("SAC_HitE_vs_Ch", "SAC hit energy vs channel;channel;E [MeV]", 45, 0., 45., 300, 0., 300.);
  h.sacXY = new TH2F("SAC_ClusXY", "SAC cluster position, E above threshold;x [mm];y [mm]", 180, -90., 90., 180, -90., 90.);
  h.sacECentre = new TH1D("SAC_ClusE_centre", "SAC cluster energy, centre crystal (BT_SAC_CENTRE);E [MeV];clusters", 600, 0., 600.);
  h.sacERing   = new TH1D("SAC_ClusE_ring", "SAC cluster energy, inner crystals except the centre;E [MeV];clusters", 600, 0., 600.);
  h.sacEOuter  = new TH1D("SAC_ClusE_outer", "SAC cluster energy, outer crystals;E [MeV];clusters", 600, 0., 600.);
  h.tSACinner = new TH1D("SAC_ClusTime_inner", "SAC cluster time, inner crystals;t [ns];clusters / 0.5 ns", 1200, -200., 400.);
  h.tSACouter = new TH1D("SAC_ClusTime_outer", "SAC cluster time, outer crystals;t [ns];clusters / 0.5 ns", 1200, -200., 400.);

  h.dtGG = new TH1D("dt_ECalECal_gg", "#gamma#gamma candidates (no time cut): t_{1} - t_{2}, E_{1} > E_{2};#Deltat [ns];pairs / 0.05 ns",
                    2000, -50., 50.);
  h.dtGGvsEsum = new TH2F("dt_ECalECal_gg_vs_Esum", "#gamma#gamma candidates: t_{1} - t_{2} vs E_{1}+E_{2};E_{1}+E_{2} [MeV];#Deltat [ns]",
                          60, fGGEsumMin, fGGEsumMax, 500, -25., 25.);
  h.dtECalPV  = new TH2F("dt_ECalPVeto_vs_Ch", "t_{ECal} - t_{PVeto}, E_{ECal} > pair threshold;PVeto channel;#Deltat [ns]",
                         100, 0., 100., 1000, -50., 50.);
  h.dtECalHEP = new TH2F("dt_ECalHEPVeto_vs_Ch", "t_{ECal} - t_{HEPVeto}, E_{ECal} > pair threshold;HEPVeto channel;#Deltat [ns]",
                         32, 0., 32., 1000, -50., 50.);
  h.dtSACPV   = new TH2F("dt_SACPVeto_vs_Ch", "t_{SAC} - t_{PVeto}, E_{SAC} > pair threshold;PVeto channel;#Deltat [ns]",
                         100, 0., 100., 1000, -50., 50.);
  h.dtSACEV   = new TH2F("dt_SACEVeto_vs_Ch", "t_{SAC} - t_{EVeto}, E_{SAC} > pair threshold;EVeto channel;#Deltat [ns]",
                         100, 0., 100., 1000, -50., 50.);
  h.dtSACHEP  = new TH2F("dt_SACHEPVeto_vs_Ch", "t_{SAC} - t_{HEPVeto}, E_{SAC} > pair threshold;HEPVeto channel;#Deltat [ns]",
                         32, 0., 32., 1000, -50., 50.);

  h.gg = new TTree("GG", "gamma-gamma candidates without time cut, with the clusters around them");
  h.gg->Branch("run", &fGG.run);
  h.gg->Branch("event", &fGG.event);
  h.gg->Branch("nPOT", &fGG.nPOT);
  h.gg->Branch("nPair", &fGG.nPair);
  h.gg->Branch("e1", &fGG.e1);  h.gg->Branch("e2", &fGG.e2);
  h.gg->Branch("t1", &fGG.t1);  h.gg->Branch("t2", &fGG.t2);
  h.gg->Branch("x1", &fGG.x1);  h.gg->Branch("y1", &fGG.y1);
  h.gg->Branch("x2", &fGG.x2);  h.gg->Branch("y2", &fGG.y2);
  h.gg->Branch("ch1", &fGG.ch1); h.gg->Branch("ch2", &fGG.ch2);
  h.gg->Branch("dtSAC", &fGG.dtSAC); h.gg->Branch("eSAC", &fGG.eSAC); h.gg->Branch("chSAC", &fGG.chSAC);
  h.gg->Branch("dtPV",  &fGG.dtPV);  h.gg->Branch("ePV",  &fGG.ePV);  h.gg->Branch("chPV",  &fGG.chPV);
  h.gg->Branch("dtEV",  &fGG.dtEV);  h.gg->Branch("eEV",  &fGG.eEV);  h.gg->Branch("chEV",  &fGG.chEV);
  h.gg->Branch("dtHEP", &fGG.dtHEP); h.gg->Branch("eHEP", &fGG.eHEP); h.gg->Branch("chHEP", &fGG.chHEP);
  h.gg->Branch("dtEC",  &fGG.dtEC);  h.gg->Branch("eEC",  &fGG.eEC);
  h.gg->Branch("xEC",   &fGG.xEC);   h.gg->Branch("yEC",  &fGG.yEC);

  if (prev) prev->cd();
  return h;
}

TRecoVClusCollection* BeamTiming::Clusters(int det) const
{
  switch (det) {
    case kSAC:     return evt->SACRecoCl;
    case kPVeto:   return evt->PVetoRecoCl;
    case kEVeto:   return evt->EVetoRecoCl;
    case kHEPVeto: return evt->HEPVetoRecoCl;
    case kECal:    return evt->ECalRecoCl;
    default:       return nullptr;
  }
}

TRecoVObject* BeamTiming::RecoEvent(int det) const
{
  switch (det) {
    case kSAC:     return evt->SACRecoEvent;
    case kPVeto:   return evt->PVetoRecoEvent;
    case kEVeto:   return evt->EVetoRecoEvent;
    case kHEPVeto: return evt->HEPVetoRecoEvent;
    case kECal:    return evt->ECalRecoEvent;
    default:       return nullptr;
  }
}

bool BeamTiming::ReadGoodChunkCsv(const std::string& file, int run, RunHists& h) const
{

  std::ifstream in(file.c_str());
  if (!in) return false;
  std::string line;
  int iRun = -1, iChunk = -1, iSize = -1, iStatus = -1;
  bool found = false;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::vector<std::string> f;
    std::stringstream ss(line);
    std::string tok;
    while (std::getline(ss, tok, ',')) f.push_back(tok);
    if (iRun < 0) {
      for (int i = 0; i < (int)f.size(); ++i) {
        if (f[i] == "run") iRun = i;
        else if (f[i] == "chunk") iChunk = i;
        else if (f[i] == "chunk_size") iSize = i;
        else if (f[i] == "status") iStatus = i;
      }
      if (iRun < 0 || iChunk < 0 || iSize < 0 || iStatus < 0) {
        std::cerr << "BeamTiming - WARNING - " << file << ": no run/chunk/chunk_size/status columns" << std::endl;
        return false;
      }
      continue;
    }
    const int need = std::max(std::max(iRun, iChunk), std::max(iSize, iStatus));
    if ((int)f.size() <= need) continue;
    if (std::atoi(f[iRun].c_str()) != run) continue;
    found = true;
    const long long cs = std::atoll(f[iSize].c_str());
    if (cs > 0) h.chunkSize = cs;
    if (f[iStatus] == "good") h.goodChunks.insert(std::atoll(f[iChunk].c_str()));
  }
  return found;
}

void BeamTiming::LoadGoodChunks(RunHists& h) const
{
  if (fGoodChunks.empty()) return;
  struct stat st;
  const bool isDir = (stat(fGoodChunks.c_str(), &st) == 0) && S_ISDIR(st.st_mode);
  const std::string file = isDir ? fGoodChunks + "/NPoT_goodchunks_run" + std::to_string(h.run) + ".csv" : fGoodChunks;
  std::ifstream test(file.c_str());
  if (test) {
    test.close();

    const bool perRunFile = isDir || file.find("NPoT_goodchunks_run") != std::string::npos;
    const bool rows = ReadGoodChunkCsv(file, h.run, h);
    h.haveGoodList = rows || perRunFile;
  }
  std::cout << "BeamTiming - run " << h.run << ": ";
  if (h.haveGoodList)
    std::cout << h.goodChunks.size() << " good chunks of " << h.chunkSize << " event numbers from " << file << std::endl;
  else
    std::cout << "no good-chunk list in " << file << (fGoodMissingSkip ? ": data events of this run are skipped"
                                                                     : ": all chunks are kept") << std::endl;
}

void BeamTiming::CollectClusters(std::vector<Cluster> (&cl)[kNDet]) const
{
  for (int d = 0; d < kNDet; ++d) {
    cl[d].clear();
    TRecoVClusCollection* coll = Clusters(d);
    if (!coll) continue;
    const int n = coll->GetNElements();
    cl[d].reserve(n);
    for (int i = 0; i < n; ++i) {
      TRecoVCluster* c = coll->Element(i);
      if (!c) continue;
      const TVector3 p = c->GetPosition();
      cl[d].push_back({d, c->GetChannelId(), c->GetTime() - fT0[d], c->GetEnergy(), p.X(), p.Y(), c->GetNHitsInClus()});
    }
  }
}

void BeamTiming::FillProfiles(RunHists& h, const std::vector<Cluster> (&cl)[kNDet], long long event, double nPOT)
{
  const double chunk = (double)(event / h.chunkSize) + 0.5;
  for (int d = 0; d < kNDet; ++d) {
    h.nClus[d]->Fill(cl[d].size());
    int nAbove = 0;
    for (const Cluster& c : cl[d]) {
      h.eClus[d]->Fill(c.e);
      h.nHitsClus[d]->Fill(c.nHits);
      if (d == kSAC) {
        TH1D* he = (c.ch == fSACCentre) ? h.sacECentre : (fSACInner.count(c.ch) ? h.sacERing : h.sacEOuter);
        he->Fill(c.e);
      }
      if (c.e < fEmin[d]) continue;
      ++nAbove;
      if (d == kSAC) h.sacXY->Fill(c.x, c.y);
      h.tClus[d]->Fill(c.t);
      h.tVsChunk[d]->Fill(c.t, chunk);
      if (h.tVsCh[d]) h.tVsCh[d]->Fill(c.ch + 0.5, c.t);
      if (d == kSAC) (fSACInner.count(c.ch) ? h.tSACinner : h.tSACouter)->Fill(c.t);
    }
    if (std::isfinite(nPOT)) h.nClusVsNPoT[d]->Fill(nPOT, nAbove);
  }
}

void BeamTiming::FillHitGaps(RunHists& h) const
{
  std::vector<std::pair<int, double>> v;
  for (int d = 0; d < kNDet; ++d) {
    TRecoVObject* r = RecoEvent(d);
    if (!r) continue;
    const int n = r->GetNHits();
    v.clear();
    v.reserve(n);
    for (int i = 0; i < n; ++i) {
      TRecoVHit* hit = r->Hit(i);
      if (!hit) continue;
      v.push_back({hit->GetChannelId(), hit->GetTime()});
      if (d == kSAC) h.sacHitEVsCh->Fill(hit->GetChannelId() + 0.5, hit->GetEnergy());
    }
    std::sort(v.begin(), v.end());
    for (size_t i = 1; i < v.size(); ++i) {
      if (v[i].first != v[i - 1].first) continue;
      const double dt = v[i].second - v[i - 1].second;
      h.hitDt[d]->Fill(dt);
      if (h.hitDtVsCh[d]) h.hitDtVsCh[d]->Fill(v[i].first + 0.5, dt);
    }
  }
}

void BeamTiming::FillHitWindows(RunHists& h) const
{
  for (int d = 0; d < kNDet; ++d) {
    TRecoVObject* r = RecoEvent(d);
    if (!r) continue;
    const int n = r->GetNHits();
    if (n <= 0) continue;
    double tmin = std::numeric_limits<double>::max(), tmax = -tmin;
    for (int i = 0; i < n; ++i) {
      TRecoVHit* hit = r->Hit(i);
      if (!hit) continue;
      const double t = hit->GetTime() - fT0[d];
      tmin = std::min(tmin, t);
      tmax = std::max(tmax, t);
    }
    if (tmin <= tmax) { h.hitFirst[d]->Fill(tmin); h.hitLast[d]->Fill(tmax); }
  }
}

void BeamTiming::FillPairs(RunHists& h, const std::vector<Cluster> (&cl)[kNDet]) const
{

  auto pairs = [&](int dGamma, double eminGamma, int dVeto, TH2F* hist) {
    for (const Cluster& g : cl[dGamma]) {
      if (g.e < eminGamma) continue;
      for (const Cluster& v : cl[dVeto]) {
        if (v.e < fEmin[dVeto]) continue;
        const double dt = g.t - v.t;
        if (std::fabs(dt) < 50.) hist->Fill(v.ch + 0.5, dt);
      }
    }
  };
  pairs(kECal, fPairEminECal, kPVeto,   h.dtECalPV);
  pairs(kECal, fPairEminECal, kHEPVeto, h.dtECalHEP);
  pairs(kSAC,  fPairEminSAC,  kPVeto,   h.dtSACPV);
  pairs(kSAC,  fPairEminSAC,  kEVeto,   h.dtSACEV);
  pairs(kSAC,  fPairEminSAC,  kHEPVeto, h.dtSACHEP);
}

void BeamTiming::FillGG(RunHists& h, const std::vector<Cluster> (&cl)[kNDet], long long event, double nPOT)
{

  const std::vector<Cluster>& ec = cl[kECal];
  std::vector<int> cand;
  for (int i = 0; i < (int)ec.size(); ++i) {
    const double r = std::hypot(ec[i].x - fAxisX, ec[i].y - fAxisY);
    if (ec[i].e >= fGGEmin && r >= fGGRmin && r <= fGGRmax) cand.push_back(i);
  }

  struct Pair { int i, j; double score; };
  std::vector<Pair> pairs;
  for (size_t a = 0; a < cand.size(); ++a) {
    for (size_t b = a + 1; b < cand.size(); ++b) {
      int i = cand[a], j = cand[b];
      if (ec[j].e > ec[i].e) std::swap(i, j);
      const double esum = ec[i].e + ec[j].e;
      if (esum < fGGEsumMin || esum > fGGEsumMax) continue;
      const double phi1 = std::atan2(ec[i].y - fAxisY, ec[i].x - fAxisX);
      const double phi2 = std::atan2(ec[j].y - fAxisY, ec[j].x - fAxisX);
      double dphi = std::fabs(phi1 - phi2);
      if (dphi > TMath::Pi()) dphi = 2. * TMath::Pi() - dphi;
      if (TMath::Pi() - dphi > fGGdPhi) continue;
      if (std::fabs(ec[i].t - ec[j].t) > fGGdtMax) continue;
      pairs.push_back({i, j, std::fabs(esum - fEBeam)});
    }
  }
  if (pairs.empty()) return;
  std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.score < b.score; });
  if ((int)pairs.size() > fGGMaxPairs) pairs.resize(fGGMaxPairs);

  for (size_t k = 0; k < pairs.size(); ++k) {
    const Cluster& c1 = ec[pairs[k].i];
    const Cluster& c2 = ec[pairs[k].j];
    const double dt = c1.t - c2.t;
    h.dtGG->Fill(dt);
    h.dtGGvsEsum->Fill(c1.e + c2.e, dt);
    h.counters->Fill(5.5);

    fGG.ClearVectors();
    fGG.run = h.run;  fGG.event = event;  fGG.nPOT = nPOT;  fGG.nPair = (int)k;
    fGG.e1 = c1.e;  fGG.e2 = c2.e;  fGG.t1 = c1.t;  fGG.t2 = c2.t;
    fGG.x1 = c1.x;  fGG.y1 = c1.y;  fGG.x2 = c2.x;  fGG.y2 = c2.y;
    fGG.ch1 = c1.ch;  fGG.ch2 = c2.ch;
    const double tgg = 0.5 * (c1.t + c2.t);

    auto store = [&](int d, std::vector<float>& vdt, std::vector<float>& ve, std::vector<int>& vch) {
      for (const Cluster& c : cl[d]) {
        if (c.e < fEmin[d]) continue;
        const double x = c.t - tgg;
        if (std::fabs(x) > fGGWindow) continue;
        vdt.push_back(x); ve.push_back(c.e); vch.push_back(c.ch);
      }
    };
    store(kSAC,     fGG.dtSAC, fGG.eSAC, fGG.chSAC);
    store(kPVeto,   fGG.dtPV,  fGG.ePV,  fGG.chPV);
    store(kEVeto,   fGG.dtEV,  fGG.eEV,  fGG.chEV);
    store(kHEPVeto, fGG.dtHEP, fGG.eHEP, fGG.chHEP);
    for (int i = 0; i < (int)ec.size(); ++i) {
      if (i == pairs[k].i || i == pairs[k].j || ec[i].e < fEmin[kECal]) continue;
      const double x = ec[i].t - tgg;
      if (std::fabs(x) > fGGWindow) continue;
      fGG.dtEC.push_back(x); fGG.eEC.push_back(ec[i].e); fGG.xEC.push_back(ec[i].x); fGG.yEC.push_back(ec[i].y);
    }
    h.gg->Fill();
  }
}

Bool_t BeamTiming::Process()
{
  fResult = true;
  if (!fOut || !evt || !evt->RecoEvent) return fResult;

  const bool isMC = evt->RecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED);
  const int run = evt->RecoEvent->GetRunNumber();
  if (run != fCurRun || !fCur) { fCur = &Book(run); fCurRun = run; }
  RunHists& h = *fCur;
  h.isMC = isMC;

  ++h.nEvents;
  h.counters->Fill(0.5);

  const bool beam = isMC ? true : evt->RecoEvent->GetTriggerMaskBit(TRECOEVENT_TRIGMASKBIT_BEAM);
  if (fRequireBeam && !beam) return fResult;
  h.counters->Fill(1.5);

  double nPOT = std::numeric_limits<double>::quiet_NaN();
  if (evt->TargetRecoBeam) {
    nPOT = evt->TargetRecoBeam->getnPOT();
    if (isMC && fMCGapCorr) nPOT = (nPOT - 2000.) / 0.7225 + 2000.;
  }
  if (fMinNPoT > 0. && !(std::isfinite(nPOT) && nPOT >= fMinNPoT)) return fResult;
  h.counters->Fill(2.5);

  const long long event = evt->RecoEvent->GetEventNumber();
  if (!isMC && !fGoodChunks.empty()) {
    if (h.haveGoodList) {
      if (event < 0 || !h.goodChunks.count(event / h.chunkSize)) return fResult;
    } else if (fGoodMissingSkip) {
      return fResult;
    }
  }
  h.counters->Fill(3.5);
  if (std::isfinite(nPOT)) h.nPOT->Fill(nPOT);

  std::vector<Cluster> cl[kNDet];
  CollectClusters(cl);
  FillProfiles(h, cl, event, nPOT);
  FillHitWindows(h);
  FillHitGaps(h);
  FillPairs(h, cl);
  FillGG(h, cl, event, nPOT);
  h.counters->Fill(4.5);

  return fResult;
}

void BeamTiming::TimingMatch(RunHists& h)
{
  Core mc[kNPair];
  TH1D* cMean = new TH1D("dtCoreMean", "core mean of the pair #Deltat;pair;#mu [ns]", kNPair, 0., kNPair);
  TH1D* cSig  = new TH1D("dtCoreSigma", "core sigma of the pair #Deltat;pair;#sigma [ns]", kNPair, 0., kNPair);
  for (int k = 0; k < kNPair; ++k) {
    cMean->GetXaxis()->SetBinLabel(k + 1, kPairName[k]);
    cSig->GetXaxis()->SetBinLabel(k + 1, kPairName[k]);
    TH1D* p = PairDt(h.dir, k);
    mc[k] = FitCore(p, fFitNSig);
    delete p;
    if (!mc[k].ok) continue;
    cMean->SetBinContent(k + 1, mc[k].mu);  cMean->SetBinError(k + 1, mc[k].emu);
    cSig->SetBinContent(k + 1, mc[k].sig);  cSig->SetBinError(k + 1, mc[k].esig);
  }
  if (!h.isMC || fTimingRef.empty()) return;

  TDirectory* keep = gDirectory;
  TFile* fr = TFile::Open(fTimingRef.c_str(), "READ");
  TDirectory* dr = RunDir(fr, fTimingRefRun);
  if (!dr) {
    std::cerr << "BeamTiming - ERROR - timing reference " << fTimingRef << ": run folder not found" << std::endl;
    if (fr) { fr->Close(); delete fr; }
    if (keep) keep->cd();
    return;
  }
  Core da[kNPair];
  for (int k = 0; k < kNPair; ++k) { TH1D* p = PairDt(dr, k); da[k] = FitCore(p, fFitNSig); delete p; }
  double shift = 0.;
  bool haveShift = false;
  TH1D* refProf = (TH1D*)dr->Get((std::string(kDetName[kECal]) + "_ClusTime").c_str());
  if (refProf && refProf->GetEntries() > 0 && h.tClus[kECal]->GetEntries() > 0) {
    shift = refProf->GetMean() - h.tClus[kECal]->GetMean();
    haveShift = true;
  }
  const std::string refName = std::string(fr->GetName()) + ":" + dr->GetName();
  fr->Close();
  delete fr;

  double prevSig[kNDet] = {0.}, prevOff[kNDet] = {0.};
  bool havePrev = false;
  if (!fTimingPrev.empty()) {
    TFile* fp = TFile::Open(fTimingPrev.c_str(), "READ");
    TDirectory* dp = RunDir(fp, fTimingPrevRun);
    TH1* ps = dp ? (TH1*)dp->Get("DigiTimeSmearing") : nullptr;
    TH1* po = dp ? (TH1*)dp->Get("DigiTimeOffset") : nullptr;
    if (ps && po) {
      for (int d = 0; d < kNDet; ++d) {
        const int bs = ps->GetXaxis()->FindFixBin(kDetName[d]);
        const int bo = po->GetXaxis()->FindFixBin(kDetName[d]);
        if (bs >= 1 && bs <= ps->GetNbinsX()) prevSig[d] = ps->GetBinContent(bs);
        if (bo >= 1 && bo <= po->GetNbinsX()) prevOff[d] = po->GetBinContent(bo);
      }
      havePrev = true;
    } else {
      std::cerr << "BeamTiming - ERROR - previous settings not found in " << fTimingPrev << std::endl;
    }
    if (fp) { fp->Close(); delete fp; }
  }
  if (keep) keep->cd();

  std::vector<std::vector<double>> As, Ao;
  std::vector<double> bs, ebs, bo, ebo;
  std::cout << "   timing match against " << refName << " (core fit +-" << fFitNSig << " sigma)\n"
            << "   pair          mu_data sig_data    mu_MC   sig_MC\n" << std::fixed << std::setprecision(3);
  for (int k = 0; k < kNPair; ++k) {
    std::cout << "   " << std::left << std::setw(12) << kPairName[k] << std::right;
    if (!da[k].ok || !mc[k].ok) { std::cout << "  not fitted\n"; continue; }
    std::cout << std::setw(9) << da[k].mu << std::setw(9) << da[k].sig << std::setw(9) << mc[k].mu << std::setw(9) << mc[k].sig << "\n";
    std::vector<double> rs(kNDet, 0.);
    rs[kPairA[k]] += 1.; rs[kPairB[k]] += 1.;
    As.push_back(rs);
    bs.push_back(da[k].sig * da[k].sig - mc[k].sig * mc[k].sig);
    ebs.push_back(std::hypot(2. * da[k].sig * da[k].esig, 2. * mc[k].sig * mc[k].esig));
    if (kPairA[k] != kPairB[k]) {
      std::vector<double> ro(kNDet - 1, 0.);
      if (kPairA[k] != kECal) ro[kPairA[k]] += 1.;
      if (kPairB[k] != kECal) ro[kPairB[k]] -= 1.;
      Ao.push_back(ro);
      bo.push_back(da[k].mu - mc[k].mu);
      ebo.push_back(std::hypot(da[k].emu, mc[k].emu));
    }
  }
  std::vector<double> s2, es2, off, eoff;
  const bool okS = SolveLSQ(As, bs, ebs, s2, es2);
  const bool okO = SolveLSQ(Ao, bo, ebo, off, eoff);
  if (!okS || !okO) {
    std::cout << "   timing match failed: not enough fitted pairs" << std::defaultfloat << std::setprecision(6) << std::endl;
    return;
  }

  TH1D* hs = DetHisto("DigiTimeSmearing", ("MC digi time smearing to use (ref " + refName + ");;#sigma [ns]").c_str());
  TH1D* ho = DetHisto("DigiTimeOffset", ("MC digi time offset to use (ref " + refName + ");;offset [ns]").c_str());
  std::cout << "   det       sigma [ns]  offset [ns]\n";
  for (int d = 0; d < kNDet; ++d) {
    const double var = prevSig[d] * prevSig[d] + s2[d];
    const double sig = var > 0. ? std::sqrt(var) : 0.;
    const double o = prevOff[d] + (d == kECal ? 0. : off[d]) + shift;
    hs->SetBinContent(d + 1, sig);
    hs->SetBinError(d + 1, sig > 0. ? es2[d] / (2. * sig) : std::sqrt(std::max(0., es2[d])));
    ho->SetBinContent(d + 1, o);
    ho->SetBinError(d + 1, d == kECal ? 0. : eoff[d]);
    std::cout << "   " << std::left << std::setw(8) << kDetName[d] << std::right << std::setw(12) << sig << std::setw(13) << o
              << (var < 0. ? "   (data narrower than MC: set to 0)" : "") << "\n";
  }
  std::cout << "   offsets include a common shift of " << shift << " ns (ECal cluster-time means, data - MC"
            << (haveShift ? ")" : ": not available)") << (havePrev ? "; previous settings added" : "") << "\n"
            << "   PadmeMC: /digi/TimeFromFile " << fOut->GetName() << " " << h.dir->GetName()
            << std::defaultfloat << std::setprecision(6) << std::endl;
}

Bool_t BeamTiming::Finalize()
{
  if (!fOut) return true;
  TDirectory* prev = gDirectory;

  std::cout << "\n==================== BeamTiming summary ====================\n";
  for (auto& kv : fRuns) {
    RunHists& h = kv.second;
    h.dir->cd();

    TH1D* prof = (TH1D*)h.tClus[fProfileDet]->Clone("BunchProfile");
    prof->SetTitle(("bunch time profile from " + std::string(kDetName[fProfileDet]) +
                    " clusters (counts);t [ns];clusters / 0.5 ns").c_str());
    const TH1D* tp = h.tClus[fProfileDet];
    std::cout << "Run " << h.run
              << ": events " << (long long)h.counters->GetBinContent(1)
              << ", BEAM " << (long long)h.counters->GetBinContent(2)
              << ", N_POT ok " << (long long)h.counters->GetBinContent(3)
              << ", good chunk " << (long long)h.counters->GetBinContent(4)
              << ", selected " << (long long)h.counters->GetBinContent(5)
              << ", gg pairs " << (long long)h.counters->GetBinContent(6)
              << (fGoodChunks.empty() ? "  (no good-chunk selection)" :
                  (h.haveGoodList ? "  (" + std::to_string(h.goodChunks.size()) + " good chunks)" : std::string("  (no list)")))
              << "\n"
              << "   " << kDetName[fProfileDet] << " clusters " << (long long)tp->GetEntries()
              << ", mean t " << std::fixed << std::setprecision(1) << tp->GetMean()
              << " ns, rms " << tp->GetRMS() << " ns" << std::defaultfloat << std::setprecision(6) << "\n";
    TimingMatch(h);
  }
  std::cout << "Output: " << fOut->GetName() << "\n"
            << "============================================================" << std::endl;

  fOut->Write("", TObject::kOverwrite);
  fOut->Close();
  delete fOut;
  fOut = nullptr;
  fRuns.clear();
  fCur = nullptr;
  if (prev) prev->cd();
  return true;
}