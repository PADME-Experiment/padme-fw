// analyzeBkgComponents.C
//
// Parametrization of the beam background components identified by the energy loss
// along the line (branches lossPulsed, losseIoni, lossBrem of the BeamFlag tree),
// to be used as input of the beam MC. For NFlag == flag:
//   beam   : lossPulsed == 0 && losseIoni <  1 && lossBrem <  1   (counted, not parametrized)
//   brem   : lossPulsed == 0 && losseIoni == 0 && lossBrem >  1
//   eIoni  : lossPulsed == 0 && losseIoni >  1 && lossBrem == 0
//   pulsed : lossPulsed >  0                                       (the triangles)
// Files with the collimator branches (lossCollimator, flagCollimator) also give
//   collim1     : lossCollimator > 1 && flagCollimator == 1
//   collimOther : lossCollimator > 1 && flagCollimator != 1  (collimators 2, 4 and both: 6)
// and the collimator components take precedence: beam, brem, eIoni and pulsed are then
// selected among the events with lossCollimator <= 1 only, so no event is counted twice.
// NB: in those files the flagCollimator leaf sits in a branch also named "lossPulsed";
// both are read through their leaf names.
//
// Each background component gets its own smooth 5D density in v = (x, y, PX/p, PY/p, p):
// an adaptive Gaussian-kernel density, one kernel per event, with covariance
//     C_i = bw^2 * (covariance of the event and its k nearest neighbours)
// (neighbours searched in robustly scaled coordinates). The kernels follow the local
// structure of each component (thin point-source lines, the two eIoni branches, the
// edges of the triangles) and become wide in the sparse diffuse tails; the density is
// cut to the box spanned by the data. No functional form is imposed, so the same
// method works for the three very different components, and every generated event is
// a new point of a continuous density (no re-use of the data events).
//
// Isolated events: for the components listed in isoComponents (default: collim1, which
// has only ~130 events) events whose nearest-neighbour distance in 5D (robustly scaled
// coordinates) exceeds isoCut times the median of the component are not used for the
// shape (a lone kernel would otherwise make a spurious blob). They are still counted in
// the normalization (fraction) of the component.
//
// Validation (per component, events generated with the stand-alone BeamBkgSampler.h
// from the written parameter file):
//   - 1D distributions + KS p-values, all 10 2D projections, data vs parametrization
//   - oversampling check: distance of each generated event to the nearest data event,
//     compared with the leave-one-out nearest-neighbour distance of the data events.
//     A sampler that copies (or barely smears) the data gives much smaller distances.
//
// Usage:
//   root -l -b -q 'analyzeBkgComponents.C'                    // current dir, flag 3
//   root -l -b -q 'analyzeBkgComponents.C("path", 3, 15, 1.1)'
//   root -l -b -q 'analyzeBkgComponents.C(".", 3, 15, 1.1, "collimators")'
//
// Arguments:
//   dir   folder with the input files: beamfile_*<E>*_<type>.root, E with a decimal point
//   flag  NFlag value to select
//   kNN   number of neighbours for the local covariance of each kernel
//   bw    bandwidth factor (kernel width relative to the neighbourhood spread)
//   type  input file type: "losspulsed" (default) or e.g. "collimators"
//   isoComponents  comma-separated components cleaned of isolated events ("" = none)
//   isoCut         isolation threshold, in units of the median nearest-neighbour distance
//   file           optional: name of one input file in dir (any name, with the energy as
//                  _<E>_ in it); the directory is then not scanned
//
// Output (in dir; <sfx> is empty for type "losspulsed", "_<type>" otherwise):
//   bkgParam_E<E>MeV_flag<flag><sfx>.txt   parametrization (read by BeamBkgSampler.h)
//   bkgComponents_flag<flag><sfx>.pdf      validation plots
//   bkgComponents_flag<flag><sfx>.root     selected events and validation histograms

#include <TFile.h>
#include <TTree.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TCanvas.h>
#include <TStyle.h>
#include <TROOT.h>
#include <TSystemDirectory.h>
#include <TSystem.h>
#include <TList.h>
#include <TPRegexp.h>
#include <TObjArray.h>
#include <TObjString.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TMath.h>
#include <TRandom3.h>
#include <TLeaf.h>
#include <map>
#include <vector>
#include <array>
#include <numeric>
#include <algorithm>
#include <fstream>
#include <iostream>

#include "BeamBkgSampler.h"

namespace bkg {

const int kD = 5;
const char* kName[kD]  = {"x", "y", "tx", "ty", "p"};
const char* kTitle[kD] = {"X [mm]", "Y [mm]", "P_{X}/p", "P_{Y}/p", "p [MeV/c]"};
typedef std::array<double, kD> Vec;

double Quantile(std::vector<double> v, double f)
{
   if (v.empty()) return 0;
   size_t k = std::min(v.size() - 1, (size_t)(f * v.size()));
   std::nth_element(v.begin(), v.begin() + k, v.end());
   return v[k];
}

double EnergyFromName(const TString& name)
{
   TPRegexp re("_([0-9]{3}\\.[0-9]+)_");   // e.g. beamfile_271.3_losspulsed, beamfile_25_286.85_80619_collimators
   TObjArray* m = re.MatchS(name);
   double e = -1;
   if (m->GetEntriesFast() > 1) e = ((TObjString*)m->At(1))->GetString().Atof();
   delete m;
   return e;
}

struct Component {
   TString name, selection;
   std::vector<Vec> ev;
   Long64_t count = 0;
   Long64_t nSelected = 0;              // all selected events (normalization)
   std::vector<Vec> removed;            // isolated events not used for the shape
   // model
   double lo[kD], hi[kD], med[kD], scale[kD];
   std::vector<Vec> c;
   std::vector<std::array<double, 15>> L;
};

// Cholesky of a 5x5 symmetric matrix, lower triangle row-wise into l[15]
bool Cholesky(const double A[kD][kD], std::array<double, 15>& l)
{
   double M[kD][kD] = {};
   for (int i = 0; i < kD; ++i)
      for (int j = 0; j <= i; ++j) {
         double s = A[i][j];
         for (int k = 0; k < j; ++k) s -= M[i][k] * M[j][k];
         if (i == j) { if (s <= 0) return false; M[i][i] = TMath::Sqrt(s); }
         else M[i][j] = s / M[j][j];
      }
   for (int i = 0, k = 0; i < kD; ++i)
      for (int j = 0; j <= i; ++j, ++k) l[k] = M[i][j];
   return true;
}

std::vector<Vec> Scaled(const Component& C, const std::vector<Vec>& ev)
{
   std::vector<Vec> u(ev.size());
   for (size_t i = 0; i < ev.size(); ++i)
      for (int d = 0; d < kD; ++d) u[i][d] = (ev[i][d] - C.med[d]) / C.scale[d];
   return u;
}

double Dist2(const Vec& a, const Vec& b)
{
   double s = 0;
   for (int d = 0; d < kD; ++d) s += (a[d] - b[d]) * (a[d] - b[d]);
   return s;
}

void BuildKernels(Component& C, int kNN, double bw)
{
   const size_t N = C.ev.size();
   for (int d = 0; d < kD; ++d) {
      std::vector<double> v;
      for (auto& e : C.ev) v.push_back(e[d]);
      C.lo[d] = *std::min_element(v.begin(), v.end());
      C.hi[d] = *std::max_element(v.begin(), v.end());
      C.med[d] = Quantile(v, 0.5);
      C.scale[d] = 0.5 * (Quantile(v, 0.84) - Quantile(v, 0.16));
      if (C.scale[d] <= 0) C.scale[d] = TMath::Max(1e-12, (C.hi[d] - C.lo[d]) / 10);
   }
   std::vector<Vec> u = Scaled(C, C.ev);
   const int k = std::min<int>(kNN, N - 1);
   C.c = C.ev;
   C.L.assign(N, {});
   std::vector<std::pair<double, size_t>> dist(N);
   for (size_t i = 0; i < N; ++i) {
      for (size_t j = 0; j < N; ++j) dist[j] = {j == i ? 1e300 : Dist2(u[i], u[j]), j};
      std::nth_element(dist.begin(), dist.begin() + k, dist.end());
      // local covariance of the event and its k neighbours (scaled coordinates)
      double m[kD] = {}, S[kD][kD] = {};
      std::vector<size_t> nb = {i};
      for (int q = 0; q < k; ++q) nb.push_back(dist[q].second);
      for (size_t j : nb) for (int a = 0; a < kD; ++a) m[a] += u[j][a] / nb.size();
      for (size_t j : nb)
         for (int a = 0; a < kD; ++a)
            for (int b = 0; b <= a; ++b) S[a][b] += (u[j][a] - m[a]) * (u[j][b] - m[b]) / (nb.size() - 1);
      // physical units, bandwidth, small regularization for (near) degenerate neighbourhoods
      double A[kD][kD];
      for (double reg = 1e-6; ; reg *= 10) {
         for (int a = 0; a < kD; ++a)
            for (int b = 0; b <= a; ++b)
               A[a][b] = A[b][a] = bw * bw * (S[a][b] + (a == b ? reg : 0)) * C.scale[a] * C.scale[b];
         if (Cholesky(A, C.L[i]) || reg > 1) break;
      }
   }
}

void WriteParamFile(const TString& fname, double E, int flag, double z, Long64_t ntot, Long64_t nbeam,
                    const std::vector<Component>& comps, int kNN, double bw)
{
   std::ofstream o(fname.Data());
   o << "# Beam background components - parametrization from analyzeBkgComponents.C\n"
     << "# read with BeamBkgSampler.h\n"
     << "# variables v = (x [mm], y [mm], tx = PX/p, ty = PY/p, p [MeV/c])\n"
     << "# density of each component: mixture of Gaussian kernels, one per data event,\n"
     << "#   kernel line: c[5] L[15] (centre, Cholesky factor of the covariance, lower triangle row-wise)\n"
     << "#   cut to the box lo..hi\n"
     << Form("# kNN = %d, bandwidth factor = %.3f\n", kNN, bw)
     << Form("# beam component (not parametrized): %lld events (%.6e of all)\n", nbeam, (double)nbeam / ntot)
     << "# fraction = events in the component / all events with NFlag==flag\n";
   o << "BEAMBKG 1\n";
   o << Form("energy %.4f\nflag %d\nz %.6g\nntotal %lld\nncomponents %zu\n", E, flag, z, ntot, comps.size());
   for (auto& C : comps) {
      o << "\ncomponent " << C.name << "\n";
      o << "selection " << C.selection << "\n";
      if (!C.removed.empty())
         o << Form("# %zu isolated event(s) not used for the shape, still counted in the fraction\n", C.removed.size());
      o << Form("nevents %zu\nfraction %.6e\n", C.ev.size(), (double)C.nSelected / ntot);
      o << "lo"; for (int d = 0; d < kD; ++d) o << Form(" %.9g", C.lo[d]); o << "\n";
      o << "hi"; for (int d = 0; d < kD; ++d) o << Form(" %.9g", C.hi[d]); o << "\n";
      o << "kernels " << C.c.size() << "\n";
      for (size_t i = 0; i < C.c.size(); ++i) {
         for (int d = 0; d < kD; ++d) o << Form("%.9g ", C.c[i][d]);
         for (int q = 0; q < 15; ++q) o << Form(" %.6g", C.L[i][q]);
         o << "\n";
      }
      o << "endcomponent\n";
   }
}

} // namespace bkg

void analyzeBkgComponents(const char* dir = ".", int flag = 3, int kNN = 15, double bw = 1.1,
                          const char* type = "losspulsed", const char* isoComponents = "collim1",
                          double isoCut = 6., const char* file = "")
{
   using namespace bkg;
   gStyle->SetOptStat(0);
   gStyle->SetPalette(kBird);
   gStyle->SetNumberContours(100);
   gStyle->SetPadLeftMargin(0.16);
   gStyle->SetPadBottomMargin(0.13);
   gStyle->SetTitleOffset(1.5, "Y");
   gStyle->SetPaperSize(28., 20.);

   std::vector<std::pair<double, TString>> files;
   if (file && file[0]) {
      // a single input file given explicitly: any name, energy still read from it
      TString n = gSystem->BaseName(file);
      double e = EnergyFromName(n);
      if (e < 0) { std::cerr << "No energy (_NNN.d_) in the file name " << n << std::endl; return; }
      files.push_back({e, TString(dir) + "/" + n});
   }
   TSystemDirectory sd("d", dir);
   TList* l = files.empty() ? sd.GetListOfFiles() : new TList;
   if (!l) { std::cerr << "Cannot read directory " << dir << std::endl; return; }
   TIter next(l);
   while (auto* f = (TSystemFile*)next()) {
      TString n = f->GetName();
      if (f->IsDirectory() || !n.BeginsWith("beamfile_") || !n.EndsWith(TString("_") + type + ".root")) continue;
      double e = EnergyFromName(n);
      if (e < 0) continue;
      files.push_back({e, TString(dir) + "/" + n});
   }
   delete l;
   std::sort(files.begin(), files.end());
   if (files.empty()) { std::cerr << "No beamfile_*<E>*_" << type << ".root files in " << dir << std::endl; return; }

   const TString sfx = TString(type) == "losspulsed" ? TString("") : TString("_") + type;
   TString outBase = Form("%s/bkgComponents_flag%d%s", dir, flag, sfx.Data());
   TString pdf = outBase + ".pdf";
   TFile* fout = TFile::Open(outBase + ".root", "RECREATE");
   TCanvas* c = new TCanvas("c", "c", 1400, 1000);
   c->Print(pdf + "[");

   struct Row { double E; Long64_t n, nbeam, nother; std::vector<std::pair<TString, Long64_t>> comp; };
   std::vector<Row> table;

   for (auto& [E, fname] : files) {
      std::cout << "\n=== " << fname << "  (E = " << E << " MeV)" << std::endl;
      TFile* fin = TFile::Open(fname);
      if (!fin || fin->IsZombie()) { std::cerr << "  cannot open" << std::endl; continue; }
      TTree* t = (TTree*)fin->Get("BeamFlag");
      if (!t) { std::cerr << "  no BeamFlag tree" << std::endl; fin->Close(); continue; }

      int nflag = 0, fc = 0; double p, px, py, x, y, z, lp, le, lb, lc = 0;
      // read every variable through its leaf (in the collimator files two branches are
      // called "lossPulsed": the loss (leaf lossPulsed) and the flag (leaf flagCollimator))
      t->SetBranchStatus("*", 0);
      auto bind = [&](const char* leaf, void* addr) {
         TLeaf* lf = t->GetLeaf(leaf);
         if (!lf) return false;
         lf->GetBranch()->SetStatus(1);
         lf->GetBranch()->SetAddress(addr);
         return true;
      };
      bool ok = bind("NFlag", &nflag) && bind("p", &p) && bind("PX", &px) && bind("PY", &py) && bind("x", &x)
                && bind("y", &y) && bind("z", &z) && bind("lossPulsed", &lp) && bind("losseIoni", &le) && bind("lossBrem", &lb);
      if (!ok) { std::cerr << "  missing branches" << std::endl; fin->Close(); continue; }
      const bool hasColl = t->GetLeaf("lossCollimator") && t->GetLeaf("flagCollimator");
      if (hasColl) { bind("lossCollimator", &lc); bind("flagCollimator", &fc); }
      const TString notColl = hasColl ? " && !(lossCollimator>1)" : "";

      std::vector<Component> comps(hasColl ? 5 : 3);
      comps[0].name = "brem";   comps[0].selection = "lossPulsed==0 && losseIoni==0 && lossBrem>1" + notColl;
      comps[1].name = "eIoni";  comps[1].selection = "lossPulsed==0 && losseIoni>1 && lossBrem==0" + notColl;
      comps[2].name = "pulsed"; comps[2].selection = "lossPulsed>0" + notColl;
      if (hasColl) {
         comps[3].name = "collim1";     comps[3].selection = "lossCollimator>1 && flagCollimator==1";
         comps[4].name = "collimOther"; comps[4].selection = "lossCollimator>1 && flagCollimator!=1";
      }
      std::map<int, Long64_t> nFlagColl;
      Long64_t n = 0, nbeam = 0, nother = 0;
      double zsum = 0;
      const Long64_t nent = t->GetEntries();
      for (Long64_t i = 0; i < nent; ++i) {
         t->GetEntry(i);
         if (nflag != flag || p <= 0) continue;
         ++n; zsum += z;
         int ic = -1;
         if (hasColl && lc > 1) {
            ic = fc == 1 ? 3 : 4;
            nFlagColl[fc]++;
            comps[ic].ev.push_back({x, y, px / p, py / p, p});
            continue;
         }
         if      (lp == 0 && le < 1 && lb < 1)   { ++nbeam; continue; }
         else if (lp == 0 && le == 0 && lb > 1)  ic = 0;
         else if (lp == 0 && le > 1 && lb == 0)  ic = 1;
         else if (lp > 0)                        ic = 2;
         if (ic < 0) { ++nother; continue; }
         comps[ic].ev.push_back({x, y, px / p, py / p, p});
      }
      fin->Close();
      if (n == 0) { std::cerr << "  no events with NFlag==" << flag << std::endl; continue; }
      const double zPlane = zsum / n;
      printf("  NFlag==%d: %lld events;  beam %lld (%.4f), not in any category %lld\n", flag, n, nbeam, (double)nbeam / n, nother);
      if (hasColl) {
         printf("  collimator events (lossCollimator > 1) by flagCollimator:");
         for (auto& [k, v] : nFlagColl) printf("  %d: %lld", k, v);
         printf("\n");
      }

      Row row{E, n, nbeam, nother, {}};
      TString tag = Form("E%.2f", E);
      for (auto& C : comps) {
         printf("  %-7s: %zu events (%.3e of all)\n", C.name.Data(), C.ev.size(), (double)C.ev.size() / n);
         row.comp.push_back({C.name, (Long64_t)C.ev.size()});
      }
      table.push_back(row);
      comps.erase(std::remove_if(comps.begin(), comps.end(), [](const Component& C) { return C.ev.size() < 50; }), comps.end());
      for (auto& C : comps) C.nSelected = C.ev.size();
      // isolated events of the listed components: not used for the shape
      {
         TObjArray* lst = TString(isoComponents).Tokenize(",");
         for (auto& C : comps) {
            bool use = false;
            for (auto* o : *lst) if (((TObjString*)o)->GetString().Strip(TString::kBoth) == C.name) use = true;
            if (!use || isoCut <= 0) continue;
            const size_t N = C.ev.size();
            double sc[kD];
            for (int d = 0; d < kD; ++d) {
               std::vector<double> v;
               for (auto& e : C.ev) v.push_back(e[d]);
               sc[d] = 0.5 * (Quantile(v, 0.84) - Quantile(v, 0.16));
               if (sc[d] <= 0) sc[d] = 1;
            }
            std::vector<double> nn(N);
            for (size_t i = 0; i < N; ++i) {
               double best = 1e300;
               for (size_t j = 0; j < N; ++j) {
                  if (j == i) continue;
                  double q = 0;
                  for (int d = 0; d < kD; ++d) q += TMath::Sq((C.ev[i][d] - C.ev[j][d]) / sc[d]);
                  best = std::min(best, q);
               }
               nn[i] = TMath::Sqrt(best);
            }
            const double med = Quantile(nn, 0.5);
            std::vector<Vec> kept;
            for (size_t i = 0; i < N; ++i) {
               if (nn[i] > isoCut * med) {
                  C.removed.push_back(C.ev[i]);
                  printf("  %-7s: isolated event removed from the shape (NN distance %.1f x median): x=%.2f y=%.2f PX/p=%+.4f PY/p=%+.4f p=%.2f\n",
                         C.name.Data(), nn[i] / med, C.ev[i][0], C.ev[i][1], C.ev[i][2], C.ev[i][3], C.ev[i][4]);
               } else kept.push_back(C.ev[i]);
            }
            C.ev.swap(kept);
         }
         delete lst;
      }
      for (auto& C : comps) BuildKernels(C, kNN, bw);

      TString parFile = Form("%s/bkgParam_E%.2fMeV_flag%d%s.txt", dir, E, flag, sfx.Data());
      WriteParamFile(parFile, E, flag, zPlane, n, nbeam, comps, kNN, bw);
      BeamBkgSampler sampler;
      if (!sampler.Load(parFile.Data())) { std::cerr << "  cannot reload " << parFile << std::endl; continue; }

      // ---- validation, one component at a time
      TRandom3 rng(4357);
      for (auto& C : comps) {
         const size_t N = C.ev.size();
         int ic = sampler.Index(C.name.Data());
         const size_t nGen = std::max<size_t>(100000, 20 * N);
         std::vector<Vec> G;
         G.reserve(nGen);
         for (size_t i = 0; i < nGen; ++i) {
            double gx, gy, gpx, gpy, gpz;
            if (!sampler.Generate(ic, [&] { return rng.Rndm(); }, gx, gy, gpx, gpy, gpz)) continue;
            double gp = TMath::Sqrt(gpx * gpx + gpy * gpy + gpz * gpz);
            G.push_back({gx, gy, gpx / gp, gpy / gp, gp});
         }
         TString ctag = C.name + "_" + tag;
         TString ctxt = Form("E = %.2f MeV, %s", E, C.name.Data());

         // oversampling check: nearest data event, generated vs leave-one-out data
         std::vector<Vec> ud = Scaled(C, C.ev);
         std::vector<Vec> ug = Scaled(C, std::vector<Vec>(G.begin(), G.begin() + std::min(G.size(), N)));
         std::vector<double> dData(N), dGen(ug.size());
         for (size_t i = 0; i < N; ++i) {
            double best = 1e300;
            for (size_t j = 0; j < N; ++j) if (j != i) best = std::min(best, Dist2(ud[i], ud[j]));
            dData[i] = TMath::Sqrt(best);
         }
         for (size_t i = 0; i < ug.size(); ++i) {
            double best = 1e300;
            for (size_t j = 0; j < N; ++j) best = std::min(best, Dist2(ug[i], ud[j]));
            dGen[i] = TMath::Sqrt(best);
         }
         double mData = Quantile(dData, 0.5), mGen = Quantile(dGen, 0.5);

         double lo[kD], hi[kD];
         for (int d = 0; d < kD; ++d) {
            std::vector<double> v;
            for (auto& e : C.ev) v.push_back(e[d]);
            lo[d] = Quantile(v, 0.005); hi[d] = Quantile(v, 0.995);
            double m = 0.08 * (hi[d] - lo[d]); lo[d] -= m; hi[d] += m;
         }

         // page 1: 1D + nearest-neighbour distances
         c->Clear();
         c->Divide(3, 2);
         TLatex lt; lt.SetNDC(); lt.SetTextSize(0.045);
         printf("  %-7s validation (%zu data, %zu generated): KS p-values", C.name.Data(), N, G.size());
         for (int d = 0; d < kD; ++d) {
            int nb = TMath::Max(20, TMath::Min(80, (int)TMath::Sqrt((double)N)));
            TH1D* hd = new TH1D("hData_" + TString(kName[d]) + "_" + ctag, ctxt + ";" + kTitle[d] + ";events", nb, lo[d], hi[d]);
            TH1D* hm = new TH1D("hGen_" + TString(kName[d]) + "_" + ctag, "", nb, lo[d], hi[d]);
            for (auto& e : C.ev) hd->Fill(e[d]);
            for (auto& e : G) hm->Fill(e[d]);
            if (hm->Integral() > 0) hm->Scale(hd->Integral() / hm->Integral());
            c->cd(d + 1);
            hd->SetMarkerStyle(20); hd->SetMarkerSize(0.6);
            hd->SetMinimum(0);
            hd->SetMaximum(1.3 * TMath::Max(hd->GetMaximum(), hm->GetMaximum()));
            hd->Draw("E1");
            hm->SetLineColor(kRed); hm->SetLineWidth(2);
            hm->Draw("hist same");
            hd->Draw("E1 same");
            if (d == 0) {
               TLegend* lg = new TLegend(0.55, 0.78, 0.88, 0.9);
               lg->AddEntry(hd, "data", "pe"); lg->AddEntry(hm, "parametrization", "l"); lg->Draw();
            }
            std::vector<double> a, b;
            for (auto& e : C.ev) a.push_back(e[d]);
            size_t step = std::max<size_t>(1, G.size() / N);
            for (size_t k = 0; k < G.size(); k += step) b.push_back(G[k][d]);
            std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
            double ks = TMath::KolmogorovTest(a.size(), a.data(), b.size(), b.data(), "");
            printf("  %s=%.2f", kName[d], ks);
            lt.DrawLatex(0.2, 0.92, Form("KS p = %.2f", ks));
            fout->cd(); hd->Write(); hm->Write();
         }
         printf("\n");
         c->cd(6); gPad->SetLogx();
         double dlo = 0.5 * TMath::Min(Quantile(dData, 0.001), Quantile(dGen, 0.001)), dhi = 2 * TMath::Max(Quantile(dData, 0.999), Quantile(dGen, 0.999));
         dlo = TMath::Max(dlo, 1e-4 * dhi);
         std::vector<double> edges;
         for (int k = 0; k <= 50; ++k) edges.push_back(dlo * TMath::Power(dhi / dlo, k / 50.));
         TH1D* hnd = new TH1D("hNNdata_" + ctag, ctxt + ";distance to the nearest data event (scaled units);events", 50, edges.data());
         TH1D* hng = new TH1D("hNNgen_" + ctag, "", 50, edges.data());
         for (double v : dData) hnd->Fill(v);
         for (double v : dGen) hng->Fill(v);
         if (hng->Integral() > 0) hng->Scale(hnd->Integral() / hng->Integral());
         hnd->SetMarkerStyle(20); hnd->SetMarkerSize(0.6);
         hnd->SetMaximum(1.3 * TMath::Max(hnd->GetMaximum(), hng->GetMaximum()));
         hnd->Draw("E1");
         hng->SetLineColor(kRed); hng->SetLineWidth(2);
         hng->Draw("hist same");
         lt.SetTextSize(0.04);
         lt.DrawLatex(0.2, 0.92, Form("median: data (leave-one-out) %.3f, generated %.3f", mData, mGen));
         printf("            nearest data event, median distance: data (leave-one-out) %.3f  generated %.3f  (ratio %.2f)\n",
                mData, mGen, mGen / mData);
         fout->cd(); hnd->Write(); hng->Write();
         c->Print(pdf, "Title:" + ctag + " 1D");

         // pages 2-3: all 10 pairs, data and parametrization
         for (int src = 0; src < 2; ++src) {
            const std::vector<Vec>& S = src == 0 ? C.ev : G;
            c->Clear();
            c->Divide(5, 2);
            int ip = 0;
            for (int i = 0; i < kD; ++i)
               for (int j = i + 1; j < kD; ++j) {
                  c->cd(++ip); gPad->SetRightMargin(0.03); gPad->SetLeftMargin(0.2); gPad->SetLogz();
                  TH2D* h2 = new TH2D(Form("h2%s_%s_%s_%s", src ? "Gen" : "Data", kName[j], kName[i], ctag.Data()),
                                      Form("%s %s;%s;%s", C.name.Data(), src ? "parametrization" : "data", kTitle[i], kTitle[j]),
                                      40, lo[i], hi[i], 40, lo[j], hi[j]);
                  for (auto& e : S) h2->Fill(e[i], e[j]);
                  h2->GetYaxis()->SetTitleOffset(1.9);
                  h2->Draw("col");
                  fout->cd(); h2->Write();
               }
            c->Print(pdf, "Title:" + ctag + (src ? " 2D param" : " 2D data"));
         }

         fout->cd();
         TTree* tw = new TTree("events_" + ctag, "selected events, " + C.name + ": " + C.selection);
         double b[kD];
         for (int d = 0; d < kD; ++d) tw->Branch(kName[d], &b[d]);
         for (auto& e : C.ev) { for (int d = 0; d < kD; ++d) b[d] = e[d]; tw->Fill(); }
         tw->Write();
         delete tw;
         if (!C.removed.empty()) {
            TTree* tr = new TTree("removed_" + ctag, "isolated events not used for the shape, " + C.name);
            for (int d = 0; d < kD; ++d) tr->Branch(kName[d], &b[d]);
            for (auto& e : C.removed) { for (int d = 0; d < kD; ++d) b[d] = e[d]; tr->Fill(); }
            tr->Write();
            delete tr;
         }
      }
      std::cout << "  -> " << parFile << std::endl;
   }

   c->Print(pdf + "]");
   fout->Close();

   printf("\nFractions of all NFlag==%d events\n%-9s %-10s %-10s", flag, "E [MeV]", "N", "beam");
   if (!table.empty()) for (auto& [nm, k] : table[0].comp) printf(" %-18s", nm.Data());
   printf(" %s\n", "other");
   for (auto& r : table) {
      printf("%-9.2f %-10lld %-10.6f", r.E, r.n, (double)r.nbeam / r.n);
      for (auto& [nm, k] : r.comp) printf(" %6lld (%.3e)  ", k, (double)k / r.n);
      printf(" %lld\n", r.nother);
   }
   std::cout << "\nOutput: " << pdf << "\n        " << outBase << ".root\n"
             << "        " << dir << "/bkgParam_E*MeV_flag" << flag << sfx << ".txt  (read with BeamBkgSampler.h)" << std::endl;
}
