#include "Math/Minimizer.h"
#include "Math/Factory.h"
#include "Math/Functor.h"
#include "TLorentzVector.h"
#include "TVector3.h"
#include "TMath.h"
#include "TH2D.h"
#include "TCanvas.h"
#include "TStyle.h"
#include "TLine.h"
#include "TLegend.h"

#include <vector>
#include <fstream>
#include <iostream>
#include <cmath>

using namespace std;

struct ClusterPair {
  double e1, x1, y1, z1;
  double e2, x2, y2, z2;
};

std::vector<ClusterPair> pairs;

double g_manual_xt = 0.0;
double g_manual_yt = 0.0;
bool   g_manual_valid = false;

TLorentzVector ComputeCMMomentum(double Energy,
                                 double xt, double yt,
                                 double PosX, double PosY, double PosZ)
{
  const double fMe = 0.511;
  //onst double fBeamMomentum = 281.5;
  const double fBeamMomentum = 431.5;
  const double zt = -1028;
  //const double zt = -732.47;

  double sqrts = sqrt(2.*fMe*fMe + 2.*fBeamMomentum*fMe);
  double betagamma = fBeamMomentum / sqrts;
  double gamma = sqrt(betagamma*betagamma + 1.);
  double beta = betagamma / gamma;

  TVector3 cluPos(PosX, PosY, 2577.77+(6.5*11.2));
  TVector3 targetPos(xt, yt, zt);

  TVector3 cluMom = cluPos - targetPos;
  cluMom *= 1.0 / cluMom.Mag();

  TVector3 COGPos(2.1, 0.67, 2508.31);
  //TVector3 COGPos(0., 0., 2508.31);
  //TVector3 COGPos(7.021, (4.112-5.32),  2577.77+(6.5*11.2));
  
  TVector3 boost = COGPos - targetPos;
  boost *= beta / boost.Mag();
  

  //cout << "LAB theta: " << cluMom.Theta() << endl;
  //TVector3 boost(0, 0, beta);  // beam axis

  double cosa = cluMom.Dot(boost);

  double Elab =
    0.5 * sqrts /
    sqrt(1. - cosa*cosa
         + pow(gamma*cosa,2)
         - 2.*betagamma*gamma*cosa
         + betagamma*betagamma);

  //cluMom *= Elab;
  cluMom *= Energy;;

  TLorentzVector p4;
  p4.SetVectM(cluMom, 0.);
  p4.Boost(-boost);

  return p4;
}

double NLL_Gaussian(const double *par)
{
  const double xt = par[0];
  const double yt = par[1];
  const double PI = TMath::Pi();

  double sum_theta2 = 0.0;
  double sum_phi2   = 0.0;
  int N = 0;

  for (const auto &p : pairs) {

    auto p1 = ComputeCMMomentum(p.e1, xt, yt, p.x1, p.y1, p.z1);
    auto p2 = ComputeCMMomentum(p.e2, xt, yt, p.x2, p.y2, p.z2);

    double thsum = p1.Vect().Theta() + p2.Vect().Theta();
    //cout << "Theta sum: " <<thsum << endl;
    if (thsum < 3.0 || thsum > 3.3) continue;

    double dtheta = thsum - PI;

    double dphi = fabs(p1.Phi() - p2.Phi());
    
    // cout << "DPhi: " <<dphi << endl;
    //if (dphi > PI) dphi = 2.*PI - dphi;
    double dphi_shift = dphi - PI;

    sum_theta2 += dtheta * dtheta;
    sum_phi2   += dphi_shift * dphi_shift;
    N++;
  }

 if (N < 10) {
  static bool once = true;
  if (once) {
    cout << "WARNING: N < 10 → returning 1e12" << endl;
    once = false;
  }
  return 1e12;
}

  double var_theta = sum_theta2 / N;
  double var_phi   = sum_phi2   / N;

  if (var_theta <= 0 || var_phi <= 0) return 1e12;
  
  double result = 0.5 * N * (2.0 + log(var_theta) + log(var_phi));

  // static int callCount = 0;
  // ++callCount;
  // cout << "[NLL call #" << callCount << "]"
  //      << "  xt = "        << par[0]
  //      << "  yt = "        << par[1]
  //      << "  N = "         << N
  //      << "  Vtheta = "    << var_theta
  //      << "  Vphi = "      << var_phi
  //      << "  NLL = "       << result
  //      << endl;

  return result;
}

double ComputeNLL_Minuit(double xt, double yt)
{
  double par[2] = {xt, yt};
  return NLL_Gaussian(par);
}

void FitTarget()
{
  pairs.clear();

  ifstream in("gammaFiles/gamma_gamma_coord_MC_1501369.txt");
  //ifstream in("gammaFiles/gamma_gamma_coord.txt");
  //ifstream in("gamma_gamma_coord_465637.txt");
  ClusterPair cp;

  while (in >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1
         >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    pairs.push_back(cp);

  cout << "Loaded " << pairs.size() << " pairs\n";

  auto *min =
    ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad");

  ROOT::Math::Functor f(&NLL_Gaussian, 2);
  min->SetFunction(f);

  min->SetLimitedVariable(0, "xt", 0.0, 0.001, -20.0, 20.0);
  min->SetLimitedVariable(1, "yt", 0.0, 0.001, -20.0, 20.0);

  min->Minimize();

  const double *x = min->X();
  double NLL_min = min->MinValue();

  cout << "\n=== Minuit Gaussian NLL fit ===\n";
  cout << "xt = " << x[0] << "\n";
  cout << "yt = " << x[1] << "\n";
  cout << "zt = -1028 (fixed)\n";
  cout << "NLL_min = " << NLL_min << "\n";

  // 1σ uncertainty extraction via ΔNLL = 0.5

  double xt0 = x[0];
  double yt0 = x[1];

  double sigma_xt_low = 0, sigma_xt_high = 0;
  double sigma_yt_low = 0, sigma_yt_high = 0;

  const double scanStep = 0.0005;  // 0.5 micron
  const double targetDelta = 0.5;

  double par[2];

  // --- xt positive direction ---
  for (int i = 1; i < 2000; i++) {
    par[0] = xt0 + i * scanStep;
    par[1] = yt0;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta) {
      sigma_xt_high = i * scanStep;
      break;
    }
  }

  // --- xt negative direction ---
  for (int i = 1; i < 2000; i++) {
    par[0] = xt0 - i * scanStep;
    par[1] = yt0;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta) {
      sigma_xt_low = i * scanStep;
      break;
    }
  }

  // --- yt positive direction ---
  for (int i = 1; i < 2000; i++) {
    par[0] = xt0;
    par[1] = yt0 + i * scanStep;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta) {
      sigma_yt_high = i * scanStep;
      break;
    }
  }

  // --- yt negative direction ---
  for (int i = 1; i < 2000; i++) {
    par[0] = xt0;
    par[1] = yt0 - i * scanStep;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta) {
      sigma_yt_low = i * scanStep;
      break;
    }
  }

  cout << "\n=== 1σ uncertainties from ΔNLL = 0.5 ===\n";
  cout << "xt = " << xt0
       << " +" << sigma_xt_high
       << " -" << sigma_xt_low << "\n";

  cout << "yt = " << yt0
       << " +" << sigma_yt_high
       << " -" << sigma_yt_low << "\n";

  //double xt0 = x[0];
  // double yt0 = x[1];
  double NLL0 = NLL_min;

  cout << "\n=== Local ΔNLL contour scan (Minuit-based) ===\n";

  double best_xt = xt0;
  double best_yt = yt0;
  double best_dNLL = 1e99;

  const double step = 0.002;   // 2 micron scale
  const int    Nscan = 30;     // ±0.06 mm region

  for (int ix = -Nscan; ix <= Nscan; ix++) {
    for (int iy = -Nscan; iy <= Nscan; iy++) {

      double xt = xt0 + ix * step;
      double yt = yt0 + iy * step;

      double nll = ComputeNLL_Minuit(xt, yt);
      double dNLL = nll - NLL0;

      if (dNLL < best_dNLL) {
        best_dNLL = dNLL;
        best_xt = xt;
        best_yt = yt;
      }


      if (fabs(dNLL) < 0.01) {
        cout << "xt = " << xt
             << " yt = " << yt
             << " ΔNLL = " << dNLL << "\n";
      }
    }
  }

  cout << "\n[ΔNLL scan minimum]\n";
  cout << "xt = " << best_xt
       << " yt = " << best_yt
       << " ΔNLL = " << best_dNLL << "\n";

  // auto refine_parabolic = [&](double x0, double y0, double step, bool refineX)
  // {
  //   double f_m, f_0, f_p;

  //   if (refineX) {
  //     f_m = ComputeNLL_Minuit(x0 - step, y0);
  //     f_0 = ComputeNLL_Minuit(x0,        y0);
  //     f_p = ComputeNLL_Minuit(x0 + step, y0);
  //   } else {
  //     f_m = ComputeNLL_Minuit(x0, y0 - step);
  //     f_0 = ComputeNLL_Minuit(x0, y0);
  //     f_p = ComputeNLL_Minuit(x0, y0 + step);
  //   }

  //   double denom = (f_m - 2.0*f_0 + f_p);
  //   if (fabs(denom) < 1e-14) return 0.0;

  //   double delta = 0.5 * (f_m - f_p) / denom;
  //   return delta * step;
  // };

  // double refined_xt = best_xt;
  // double refined_yt = best_yt;

  // for (int iter = 0; iter < 6; iter++) {

  //   double dx = refine_parabolic(refined_xt, refined_yt, 0.002, true);
  //   refined_xt += dx;

  //   double dy = refine_parabolic(refined_xt, refined_yt, 0.002, false);
  //   refined_yt += dy;
  // }

  // double refinedNLL = ComputeNLL_Minuit(refined_xt, refined_yt);
  // double refined_dNLL = refinedNLL - NLL0;

  // cout << "\n=== FINAL REFINED (Minuit-based) RESULT ===\n";
  // cout << "xt = " << refined_xt << "\n";
  // cout << "yt = " << refined_yt << "\n";
  // cout << "zt = -1028 (fixed)\n";
  // cout << "NLL = " << refinedNLL << "\n";
  // cout << "ΔNLL = " << refined_dNLL << "\n";

  cout << "\n=== Building map ===\n";

  gStyle->SetOptStat(0);

  const double rangeX = 7;  
  const double rangeY = 7;
  const int    nBinsX = 100;
  const int    nBinsY = 100;

  // TH2D *hNLL = new TH2D("hNLL", "2D #DeltaNLL; xt [mm]; yt [mm]",
  //                       nBinsX, xt0 - rangeX, xt0 + rangeX,
  //                       nBinsY, yt0 - rangeY, yt0 + rangeY);

  TH2D *hNLL = new TH2D("hNLL", "2D #DeltaNLL; xt [mm]; yt [mm]",
			nBinsX, -20, 20,
			nBinsY, -20, 20);

  //double best_dNLL = 1e99;
  //double best_xt = xt0;
  //double best_yt = yt0;

  for (int ix = 1; ix <= nBinsX; ix++) {
    if (ix % 10 == 0 || ix == 1 || ix == nBinsX) {
    double progress = 100.0 * ix / nBinsX;
    cout << "[Map build] ix = " << ix << "/" << nBinsX
         << " (" << progress << "%)" << endl;
  }

    double xt_draw = hNLL->GetXaxis()->GetBinCenter(ix);
    double xt = -xt_draw;   // use mirrored coordinate for evaluation

    for (int iy = 1; iy <= nBinsY; iy++) {
      double yt = hNLL->GetYaxis()->GetBinCenter(iy);

      double par[2] = {xt, yt};
      double nll = NLL_Gaussian(par);
      double dNLL = nll - NLL_min;  // ALWAYS compute ΔNLL

      hNLL->SetBinContent(ix, iy, -(nll));

      if (dNLL < abs(best_dNLL)) {
	best_dNLL = dNLL;
	best_xt = xt;
	best_yt = yt;
      }
    }
  }

  double xMin = hNLL->GetXaxis()->GetBinLowEdge(1);
  double xMax = hNLL->GetXaxis()->GetBinUpEdge(hNLL->GetNbinsX());
  double yMin = hNLL->GetYaxis()->GetBinLowEdge(1);
  double yMax = hNLL->GetYaxis()->GetBinUpEdge(hNLL->GetNbinsY());



  cout << "\n[Best point from 2D scan]\n";
  cout << "xt = " << best_xt << "  yt = " << best_yt
       << "  ΔNLL = " << best_dNLL << "\n";

  TCanvas *c1 = new TCanvas("c1", "DeltaNLL Contour", 900, 800);

  hNLL->SetContour(500);
  hNLL->Draw("COLZ");

  // Draw contour lines for specific ΔNLL levels
  double levels[4] = {0.5, 1.0, 2.0, 4.0};
  //double levels[4] = {0.0001, 0.001, 0.01, 0.1};
  //hNLL->SetContour(4, levels);
  //hNLL->Draw("CONT3 SAME");

  // Mark Minuit point
  TLine *lx = new TLine(-xt0, yMin, -xt0, yMax);
  TLine *ly = new TLine(xMin, yt0, xMax, yt0);
  lx->SetLineColor(kRed);
  ly->SetLineColor(kRed);
  lx->SetLineWidth(1);
  ly->SetLineWidth(1);
  lx->Draw();
  ly->Draw();

  // Mark best grid point
  TLine *lx2 = new TLine(-best_xt, yMin, -best_xt, yMax);
  TLine *ly2 = new TLine(xMin, best_yt, xMax, best_yt);
  lx2->SetLineColor(kGreen+2);
  ly2->SetLineColor(kGreen+2);
  lx2->SetLineWidth(1);
  ly2->SetLineWidth(1);
  lx2->Draw();
  ly2->Draw();

  // Mark best grid point
  // TLine *lx3 = new TLine(refined_xt, yMin, refined_xt, yMax);
  // TLine *ly3 = new TLine(xMin, refined_yt, xMax, refined_yt);
  // lx3->SetLineColor(kBlue+2);
  // ly3->SetLineColor(kBlue+2);
  // lx3->SetLineWidth(1);
  // ly3->SetLineWidth(1);
  // lx3->Draw();
  // ly3->Draw();

  TLine *lxm = nullptr, *lym = nullptr;

  // Mark manual minimizer result (from MinimizeTargetPosition)
  if (g_manual_valid) {

    lxm = new TLine(-g_manual_xt, yMin, -g_manual_xt, yMax);
    lym = new TLine(xMin, g_manual_yt, xMax, g_manual_yt);

    lxm->SetLineColor(kMagenta+2);
    lym->SetLineColor(kMagenta+2);
    lxm->SetLineWidth(2);
    lym->SetLineWidth(2);
    lxm->SetLineStyle(2);   // dashed
    lym->SetLineStyle(2);   // dashed

    lxm->Draw();
    lym->Draw();

    cout << "[Overlay] Manual minimizer drawn at xt = "
	 << g_manual_xt << " yt = " << g_manual_yt << endl;
  }

  TLegend *leg = new TLegend(0.15, 0.75, 0.45, 0.90);
  leg->SetBorderSize(0);
  leg->SetFillStyle(0);
  leg->SetTextSize(0.03);

  leg->AddEntry(lx,  "Minuit minimum",        "l");
  leg->AddEntry(lx2, "Grid best point",       "l");
  //leg->AddEntry(lx3, "Parabolic refined",     "l");

  if (g_manual_valid)
    leg->AddEntry(lxm, "Manual minimizer",    "l");

  leg->Draw();

  c1->Update();


  const int    nBinsX2  = 100;
  const int    nBinsY2  = 100;
  const double mapRange2 = 20.0;

  TH2D *hNLL2 = new TH2D("hNLL2", "2D #DeltaNLL; xt [mm]; yt [mm]",
                           nBinsX2, -mapRange2, mapRange2,
                           nBinsY2, -mapRange2, mapRange2);

  // ── PASS 1: fill the histogram with raw NLL values ──────────────
  cout << "\n[Map2] Pass 1: filling histogram...\n";

  for (int ix = 1; ix <= nBinsX2; ix++) {
    if (ix % 10 == 0 || ix == 1 || ix == nBinsX2) {
      cout << "[Map2 Pass1] " << 100*ix/nBinsX2 << "%" << endl;
    }

    double xt_draw = hNLL2->GetXaxis()->GetBinCenter(ix);
    double xt      = -xt_draw;   // sign flip preserved

    for (int iy = 1; iy <= nBinsY2; iy++) {
      double yt = hNLL2->GetYaxis()->GetBinCenter(iy);

      double par2[2] = {xt, yt};
      double nll2    = NLL_Gaussian(par2);

      hNLL2->SetBinContent(ix, iy, nll2);   // store raw NLL for now
    }
  }

    // ── PASS 2 (robust): find initial estimate as the bin with the
  //    lowest median-filtered NLL, i.e. the bin whose 3x3 neighbourhood
  //    has the lowest average — this suppresses single-bin glitches ──

  cout << "\n[Map2] Pass 2: robust minimum (3x3 neighbourhood average)...\n";

  double robustMin     = 1e99;
  int    robustBinX    = 1, robustBinY = 1;

  for (int ix = 2; ix <= nBinsX2-1; ix++) {
    for (int iy = 2; iy <= nBinsY2-1; iy++) {

      // compute average of 3x3 neighbourhood
      double nbAvg = 0.0;
      int    nbN   = 0;

      for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
          double v = hNLL2->GetBinContent(ix+dx, iy+dy);
          if (v > 1e11) continue;   // skip sentinels
          nbAvg += v;
          nbN++;
        }
      }

      if (nbN < 5) continue;   // skip bins where too many neighbours are sentinel
      nbAvg /= nbN;

      if (nbAvg < robustMin) {
        robustMin  = nbAvg;
        robustBinX = ix;
        robustBinY = iy;
      }
    }
  }

  double robust_xt_draw = hNLL2->GetXaxis()->GetBinCenter(robustBinX);
  double robust_yt      = hNLL2->GetYaxis()->GetBinCenter(robustBinY);
  double robust_xt_phys = -robust_xt_draw;

  cout << "[Map2] Robust minimum at xt_draw = " << robust_xt_draw
       << "  yt = " << robust_yt << "\n";
  cout << "[Map2] Physical xt = " << robust_xt_phys << "\n";
  cout << "[Map2] 3x3 avg NLL = " << robustMin << "\n";

  // ── PASS 3: convert to ΔNLL relative to robust minimum ──────────
  // Use the actual NLL value at the robust bin (not the neighbourhood
  // average) as the subtraction reference

  double NLL_robustBin = hNLL2->GetBinContent(robustBinX, robustBinY);

  for (int ix = 1; ix <= nBinsX2; ix++) {
    for (int iy = 1; iy <= nBinsY2; iy++) {
      double v = hNLL2->GetBinContent(ix, iy);
      if (v > 1e11)
        hNLL2->SetBinContent(ix, iy, 1e12);
      else
        hNLL2->SetBinContent(ix, iy, v - NLL_robustBin);
    }
  }

  // ── PASS 4: weighted centroid of low-ΔNLL region ────────────────
  cout << "\n[Map2] Pass 4: computing weighted centroid...\n";

  const double threshold2 = 2.0;   // tune: 1.15=1σ, 3.09=2σ, 5.92=3σ

  double sum_w2  = 0.0;
  double sum_wx2 = 0.0;
  double sum_wy2 = 0.0;
  int    nCentroidBins = 0;

  for (int ix = 1; ix <= nBinsX2; ix++) {
    for (int iy = 1; iy <= nBinsY2; iy++) {
      double dv = hNLL2->GetBinContent(ix, iy);

      if (dv > threshold2) continue;
      if (dv > 1e11)       continue;   // skip sentinels

      double w       = exp(-dv);
      double xt_draw = hNLL2->GetXaxis()->GetBinCenter(ix);
      double yt      = hNLL2->GetYaxis()->GetBinCenter(iy);

      sum_w2  += w;
      sum_wx2 += w * xt_draw;
      sum_wy2 += w * yt;
      nCentroidBins++;
    }
  }

  double centroid_xt_draw = (sum_w2 > 0) ? sum_wx2 / sum_w2 : robust_xt_draw;
  double centroid_yt2     = (sum_w2 > 0) ? sum_wy2 / sum_w2 : robust_yt;
  double centroid_xt_phys = -centroid_xt_draw;

  cout << "[Map2] Centroid computed from " << nCentroidBins << " bins\n";
  cout << "[Map2] Centroid xt (display)  = " << centroid_xt_draw << "\n";
  cout << "[Map2] Centroid xt (physical) = " << centroid_xt_phys << "\n";
  cout << "[Map2] Centroid yt            = " << centroid_yt2     << "\n";

  // ── PASS 5: reanchor ΔNLL to centroid ───────────────────────────
  cout << "\n[Map2] Pass 5: reanchoring to centroid...\n";

  double par_centroid[2] = {centroid_xt_phys, centroid_yt2};
  double NLL_centroid    = NLL_Gaussian(par_centroid);
  double dNLL_centroid   = NLL_centroid - NLL_robustBin;

  cout << "[Map2] NLL at centroid        = " << NLL_centroid   << "\n";
  
  cout << "[Map2] NLL at map minimum     = " << NLL_robustBin  << "\n";
  cout << "[Map2] Centroid ΔNLL offset   = " << dNLL_centroid  << "\n";

  for (int ix = 1; ix <= nBinsX2; ix++) {
    for (int iy = 1; iy <= nBinsY2; iy++) {
      double v = hNLL2->GetBinContent(ix, iy);
      if (v > 1e11) continue;   // leave sentinels alone
      hNLL2->SetBinContent(ix, iy, v - dNLL_centroid);
    }
  }

  // ── DRAWING ─────────────────────────────────────────────────────
  //hNLL2->SetMinimum(-1.0);   // small negative margin so centroid=0 is visible
  //hNLL2->SetMaximum(6.0);    // shows up to just beyond 3σ

    // find actual max ΔNLL in the map (excluding sentinels)
  double actualMax = 0.0;
  for (int ix = 1; ix <= nBinsX2; ix++) {
    for (int iy = 1; iy <= nBinsY2; iy++) {
      double v = hNLL2->GetBinContent(ix, iy);
      if (v > 1e11) continue;
      if (v > actualMax) actualMax = v;
    }
  }

  cout << "[Map2] Actual max ΔNLL in map = " << actualMax << "\n";

  hNLL2->SetMinimum(-0.1 * actualMax);   // small negative margin
  hNLL2->SetMaximum(actualMax);
  
  TH2D *hCont2 = (TH2D*)hNLL2->Clone("hCont2");
  double levels2[3] = {1.15, 3.09, 5.92};
  hCont2->SetContour(3, levels2);

  TCanvas *c2 = new TCanvas("c2", "DeltaNLL — second map", 900, 800);
  gStyle->SetOptStat(0);

  hNLL2->Draw("COLZ");
  hCont2->SetLineWidth(2);
  hCont2->SetLineColor(kBlack);
  hCont2->Draw("CONT3 SAME");

  // axis ranges for lines
  double xMin2 = hNLL2->GetXaxis()->GetXmin();
  double xMax2 = hNLL2->GetXaxis()->GetXmax();
  double yMin2 = hNLL2->GetYaxis()->GetXmin();
  double yMax2 = hNLL2->GetYaxis()->GetXmax();

  // centroid (blue, solid) — the meaningful reference point
  TLine *lx2_cen = new TLine(centroid_xt_draw, yMin2, centroid_xt_draw, yMax2);
  TLine *ly2_cen = new TLine(xMin2, centroid_yt2, xMax2, centroid_yt2);
  lx2_cen->SetLineColor(kBlue+1); lx2_cen->SetLineWidth(2);
  ly2_cen->SetLineColor(kBlue+1); ly2_cen->SetLineWidth(2);
  lx2_cen->Draw();
  ly2_cen->Draw();

  // Minuit result (red)
  TLine *lx2_min = new TLine(-xt0, yMin2, -xt0, yMax2);
  TLine *ly2_min = new TLine(xMin2, yt0,  xMax2, yt0);
  lx2_min->SetLineColor(kRed); lx2_min->SetLineWidth(2);
  ly2_min->SetLineColor(kRed); ly2_min->SetLineWidth(2);
  lx2_min->Draw();
  ly2_min->Draw();

  // manual minimiser (magenta dashed) if available
  TLine *lx2_man = nullptr, *ly2_man = nullptr;
  if (g_manual_valid) {
    lx2_man = new TLine(-g_manual_xt, yMin2, -g_manual_xt, yMax2);
    ly2_man = new TLine(xMin2, g_manual_yt, xMax2, g_manual_yt);
    lx2_man->SetLineColor(kMagenta+2); lx2_man->SetLineWidth(2);
    ly2_man->SetLineColor(kMagenta+2); ly2_man->SetLineWidth(2);
    lx2_man->SetLineStyle(2);
    ly2_man->SetLineStyle(2);
    lx2_man->Draw();
    ly2_man->Draw();
  }

  // dummy lines for contour legend entries
  TLine *leg2_1sig = new TLine(0,0,0,0);
  TLine *leg2_2sig = new TLine(0,0,0,0);
  TLine *leg2_3sig = new TLine(0,0,0,0);
  leg2_1sig->SetLineColor(kBlack); leg2_1sig->SetLineWidth(2);
  leg2_2sig->SetLineColor(kBlack); leg2_2sig->SetLineWidth(2);
  leg2_3sig->SetLineColor(kBlack); leg2_3sig->SetLineWidth(2);

  TLegend *leg2 = new TLegend(0.12, 0.65, 0.50, 0.90);
  leg2->SetBorderSize(0);
  leg2->SetFillStyle(0);
  leg2->SetTextSize(0.03);
  leg2->AddEntry(lx2_cen,  "Weighted centroid",   "l");
  leg2->AddEntry(lx2_min,  "Minuit minimum",       "l");
  if (g_manual_valid)
    leg2->AddEntry(lx2_man, "Manual minimizer",    "l");
  leg2->AddEntry(leg2_1sig, "1#sigma (68.3%)",     "l");
  leg2->AddEntry(leg2_2sig, "2#sigma (95.4%)",     "l");
  leg2->AddEntry(leg2_3sig, "3#sigma (99.7%)",     "l");
  leg2->Draw();

  cout << "\n[Map2] Done.\n";
  cout << "=== FINAL RESULT (weighted centroid) ===\n";
  cout << "xt = " << centroid_xt_phys << " mm\n";
  cout << "yt = " << centroid_yt2     << " mm\n";

  c2->Update();

  // ── END OF SECOND MAP ───────────────────────────────────────────

    // ── ZOOMED MAP — high resolution around centroid ─────────────────
  const double zoomRange = 2.0;   // ±3 mm around centroid, tune this
  const int    nBinsZoom = 200;

  TH2D *hNLL2zoom = new TH2D("hNLL2zoom",
                              "2D #DeltaNLL (zoomed); xt [mm]; yt [mm]",
                              nBinsZoom,
                              centroid_xt_draw - zoomRange,
                              centroid_xt_draw + zoomRange,
                              nBinsZoom,
                              centroid_yt2 - zoomRange,
                              centroid_yt2 + zoomRange);

  cout << "\n[Map2] Filling zoomed histogram (" << nBinsZoom
       << "x" << nBinsZoom << " bins, ±" << zoomRange << " mm)...\n";

  for (int ix = 1; ix <= nBinsZoom; ix++) {
    if (ix % 20 == 0 || ix == 1 || ix == nBinsZoom)
      cout << "[Zoom fill] " << 100*ix/nBinsZoom << "%\n";

    double xt_draw_z = hNLL2zoom->GetXaxis()->GetBinCenter(ix);
    double xt_z      = -xt_draw_z;   // sign flip preserved

    for (int iy = 1; iy <= nBinsZoom; iy++) {
      double yt_z = hNLL2zoom->GetYaxis()->GetBinCenter(iy);

      double parz[2] = {xt_z, yt_z};
      double nllz    = NLL_Gaussian(parz);

      // anchor to centroid exactly as the wide map
      double dNLLz = (nllz > 1e11) ? 1e12 : (nllz - NLL_robustBin - dNLL_centroid);

      hNLL2zoom->SetBinContent(ix, iy, dNLLz);
    }
  }

  double zoomMin = 1e99, zoomMax = -1e99;
  for (int ix = 1; ix <= nBinsZoom; ix++) {
    for (int iy = 1; iy <= nBinsZoom; iy++) {
      double v = hNLL2zoom->GetBinContent(ix, iy);
      if (v > 1e11) continue;
      if (v < zoomMin) zoomMin = v;
      if (v > zoomMax && v < 1e11) zoomMax = v;
    }
  }
  cout << "[Zoom] min ΔNLL in zoomed map = " << zoomMin << "\n";
  cout << "[Zoom] max ΔNLL in zoomed map = " << zoomMax << "\n";

  //hNLL2zoom->SetMinimum(-0.5);
  //hNLL2zoom->SetMaximum(6.0);

  hNLL2zoom->SetMinimum(-0.1 * actualMax);
  hNLL2zoom->SetMaximum(actualMax);  // 6 units above the zoom minimum

  TH2D *hContzoom = (TH2D*)hNLL2zoom->Clone("hContzoom");
  double levelszoom[3] = {1.15, 3.09, 5.92};
  hContzoom->SetContour(3, levelszoom);

  TCanvas *c3 = new TCanvas("c3", "DeltaNLL — zoomed", 900, 800);
  gStyle->SetOptStat(0);

  hNLL2zoom->Draw("COLZ");
  hContzoom->SetLineWidth(2);
  hContzoom->SetLineColor(kBlack);
  hContzoom->Draw("CONT3 SAME");

  double xMinZ = hNLL2zoom->GetXaxis()->GetXmin();
  double xMaxZ = hNLL2zoom->GetXaxis()->GetXmax();
  double yMinZ = hNLL2zoom->GetYaxis()->GetXmin();
  double yMaxZ = hNLL2zoom->GetYaxis()->GetXmax();

  // centroid (blue)
  TLine *lz_cen_x = new TLine(centroid_xt_draw, yMinZ, centroid_xt_draw, yMaxZ);
  TLine *lz_cen_y = new TLine(xMinZ, centroid_yt2, xMaxZ, centroid_yt2);
  lz_cen_x->SetLineColor(kBlue+1); lz_cen_x->SetLineWidth(2);
  lz_cen_y->SetLineColor(kBlue+1); lz_cen_y->SetLineWidth(2);
  lz_cen_x->Draw();
  lz_cen_y->Draw();

  // Minuit (red)
  TLine *lz_min_x = new TLine(-xt0, yMinZ, -xt0, yMaxZ);
  TLine *lz_min_y = new TLine(xMinZ, yt0, xMaxZ, yt0);
  lz_min_x->SetLineColor(kRed); lz_min_x->SetLineWidth(2);
  lz_min_y->SetLineColor(kRed); lz_min_y->SetLineWidth(2);
  // only draw if inside zoom range
  if (-xt0 > xMinZ && -xt0 < xMaxZ) lz_min_x->Draw();
  if (yt0  > yMinZ && yt0  < yMaxZ) lz_min_y->Draw();

  // manual minimiser (magenta dashed)
  TLine *lz_man_x = nullptr, *lz_man_y = nullptr;
  if (g_manual_valid) {
    lz_man_x = new TLine(-g_manual_xt, yMinZ, -g_manual_xt, yMaxZ);
    lz_man_y = new TLine(xMinZ, g_manual_yt, xMaxZ, g_manual_yt);
    lz_man_x->SetLineColor(kMagenta+2); lz_man_x->SetLineWidth(2);
    lz_man_y->SetLineColor(kMagenta+2); lz_man_y->SetLineWidth(2);
    lz_man_x->SetLineStyle(2);
    lz_man_y->SetLineStyle(2);
    if (-g_manual_xt > xMinZ && -g_manual_xt < xMaxZ) lz_man_x->Draw();
    if (g_manual_yt  > yMinZ && g_manual_yt  < yMaxZ) lz_man_y->Draw();
  }

  // legend
  TLine *lz_1sig = new TLine(0,0,0,0);
  TLine *lz_2sig = new TLine(0,0,0,0);
  TLine *lz_3sig = new TLine(0,0,0,0);
  lz_1sig->SetLineColor(kBlack); lz_1sig->SetLineWidth(2);
  lz_2sig->SetLineColor(kBlack); lz_2sig->SetLineWidth(2);
  lz_3sig->SetLineColor(kBlack); lz_3sig->SetLineWidth(2);

  TLegend *legz = new TLegend(0.12, 0.65, 0.50, 0.90);
  legz->SetBorderSize(0);
  legz->SetFillStyle(0);
  legz->SetTextSize(0.03);
  legz->AddEntry(lz_cen_x, "Weighted centroid",  "l");
  legz->AddEntry(lz_min_x, "Minuit minimum",      "l");
  if (g_manual_valid)
    legz->AddEntry(lz_man_x, "Manual minimizer",  "l");
  legz->AddEntry(lz_1sig,  "1#sigma (68.3%)",     "l");
  legz->AddEntry(lz_2sig,  "2#sigma (95.4%)",     "l");
  legz->AddEntry(lz_3sig,  "3#sigma (99.7%)",     "l");
  legz->Draw();

  c3->Update();

  // ── END OF ZOOMED MAP ────────────────────────────────────────────

  c2->Update();   // <-- this was already here, keep it

  delete min;
}


double ComputeNLL_At(double xt, double yt,
                     const std::vector<ClusterPair> &data)
{
  const double PI = TMath::Pi();

  double sum_theta2 = 0.0;
  double sum_phi2   = 0.0;
  int N = 0;

  for (const auto &p : data) {

    auto p1 = ComputeCMMomentum(p.e1, xt, yt, p.x1, p.y1, p.z1);
    auto p2 = ComputeCMMomentum(p.e2, xt, yt, p.x2, p.y2, p.z2);

    double thsum = p1.Vect().Theta() + p2.Vect().Theta();
    if (thsum < 3.0 || thsum > 3.3) continue;

    double dtheta = thsum - PI;

    double dphi = fabs(p1.Phi() - p2.Phi());
    double dphi_shift = dphi - PI;

    sum_theta2 += dtheta * dtheta;
    sum_phi2   += dphi_shift * dphi_shift;
    N++;
  }

  if (N < 10) return 1e12;

  double var_theta = sum_theta2 / N;
  double var_phi   = sum_phi2   / N;

  if (var_theta <= 0 || var_phi <= 0) return 1e12;

  return 0.5 * N * (2.0 + log(var_theta) + log(var_phi));
}

void MinimizeTargetPosition_dNLL()
{
  vector<ClusterPair> data;

  ifstream fin("gamma_gamma_coord.txt");
  ClusterPair cp;

  while (fin >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1
	 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    data.push_back(cp);

  double best_xt = 0.0, best_yt = 0.0;
  double bestNLL = 1e99;

  // -------------------------
  // COARSE SCAN
  // -------------------------
  for (double xt = -20; xt <= 20; xt += 0.5) {
    cout<< "Manual scan: xt = " << xt << endl;
    for (double yt = -20; yt <= 20; yt += 0.5) {

      double nll = ComputeNLL_At(xt, yt, data);
      if (nll < bestNLL) {
	bestNLL = nll;
	best_xt = xt;
	best_yt = yt;
      }
    }
  }

  cout << "[Coarse] xt = " << best_xt << " yt = " << best_yt
       << " NLL = " << bestNLL << endl;

  // -------------------------
  // FINE SCAN
  // -------------------------
  double fine_xt = best_xt;
  double fine_yt = best_yt;
  double fineNLL = bestNLL;

  const double fineStep = 0.05;

  for (int ix = -20; ix <= 20; ix++) {
    cout<< "Fine manual scan: ix = " << ix << endl;
    for (int iy = -20; iy <= 20; iy++) {

      double xt = best_xt + ix * fineStep;
      double yt = best_yt + iy * fineStep;

      double nll = ComputeNLL_At(xt, yt, data);
      if (nll < fineNLL) {
	fineNLL = nll;
	fine_xt = xt;
	fine_yt = yt;
      }
    }
  }

  cout << "[Fine]   xt = " << fine_xt << " yt = " << fine_yt
       << " NLL = " << fineNLL << endl;

  g_manual_xt = fine_xt;
  g_manual_yt = fine_yt;
  g_manual_valid = true;

  cout << "\n[Stored manual minimizer result]\n";
  cout << "xt = " << g_manual_xt << "  yt = " << g_manual_yt << endl;


  const double NLL0 = fineNLL;

  cout << "\n=== ΔNLL ultra-fine scan ===\n";

  double best2_xt = fine_xt;
  double best2_yt = fine_yt;
  double best2_dNLL = 1e99;

  const double ultraStep = 0.002;  // 2 micron scale
  const int ultraN = 25;           // ±0.05 region

  for (int ix = -ultraN; ix <= ultraN; ix++) {
    for (int iy = -ultraN; iy <= ultraN; iy++) {

      double xt = fine_xt + ix * ultraStep;
      double yt = fine_yt + iy * ultraStep;

      double nll = ComputeNLL_At(xt, yt, data);
      double dNLL = nll - NLL0;

      if (dNLL < best2_dNLL) {
	best2_dNLL = dNLL;
	best2_xt = xt;
	best2_yt = yt;
      }
    }
  }

  cout << "[Ultra]  xt = " << best2_xt << " yt = " << best2_yt
       << " ΔNLL = " << best2_dNLL << endl;


  // auto refine_parabolic = [&](double x0, double y0, double step, bool refineX)
  // {
  //   double f_m, f_0, f_p;

  //   if (refineX) {
  //     f_m = ComputeNLL_At(x0 - step, y0, data);
  //     f_0 = ComputeNLL_At(x0,        y0, data);
  //     f_p = ComputeNLL_At(x0 + step, y0, data);
  //   } else {
  //     f_m = ComputeNLL_At(x0, y0 - step, data);
  //     f_0 = ComputeNLL_At(x0, y0,        data);
  //     f_p = ComputeNLL_At(x0, y0 + step, data);
  //   }

  //   double denom = (f_m - 2*f_0 + f_p);
  //   if (fabs(denom) < 1e-12) return 0.0;

  //   double delta = 0.5 * (f_m - f_p) / denom;
  //   return delta * step;
  // };

  // double refined_xt = best2_xt;
  // double refined_yt = best2_yt;

  // for (int iter = 0; iter < 5; iter++) {

  //   double dx = refine_parabolic(refined_xt, refined_yt, 0.002, true);
  //   refined_xt += dx;

  //   double dy = refine_parabolic(refined_xt, refined_yt, 0.002, false);
  //   refined_yt += dy;
  // }

  // double finalNLL = ComputeNLL_At(refined_xt, refined_yt, data);

  // cout << "\n=== FINAL REFINED RESULT ===\n";
  // cout << "xt = " << refined_xt << endl;
  // cout << "yt = " << refined_yt << endl;
  // cout << "zt = -1028 (fixed)\n";
  // cout << "NLL = " << finalNLL << endl;
  // cout << "ΔNLL = " << finalNLL - NLL0 << endl;
}




void MinimizeTargetPosition()
{
  vector<ClusterPair> data;

  //ifstream fin("gamma_gamma_coord_MC_1501369.txt");
  //ifstream fin("gamma_gamma_coord.txt");
  ifstream fin("gamma_gamma_coord_465637.txt");
  ClusterPair cp;

  while (fin >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1
	 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    data.push_back(cp);

  const double PI = TMath::Pi();
  const double zt = -1028.0;

  auto ComputeNLL = [&](double xt, double yt) {

    double sum_theta2 = 0.0;
    double sum_phi2   = 0.0;
    int N = 0;

    for (const auto &p : data) {

      auto p1 = ComputeCMMomentum(p.e1, xt, yt,
                                  p.x1, p.y1, p.z1);
      auto p2 = ComputeCMMomentum(p.e2, xt, yt,
                                  p.x2, p.y2, p.z2);

      double thsum = p1.Vect().Theta() + p2.Vect().Theta();
      if (thsum < 3.0 || thsum > 3.3) continue;

      double dtheta = thsum - PI;

      double dphi = fabs(p1.Phi() - p2.Phi());
      //if (dphi > PI) dphi = 2.*PI - dphi;
      double dphi_shift = dphi - PI;

      sum_theta2 += dtheta * dtheta;
      sum_phi2   += dphi_shift * dphi_shift;
      N++;
    }

    if (N < 10) return 1e12;

    double var_theta = sum_theta2 / N;
    double var_phi   = sum_phi2   / N;
    if (var_theta <= 0 || var_phi <= 0) return 1e12;
    return var_theta + var_phi;
    //return 0.5 * N * (2.0 + log(var_theta) + log(var_phi));
  };


  double best_xt = 0, best_yt = 0;
  double bestNLL = 1e99;

  for (double xt = -20; xt <= 20; xt += 0.5) {
    std::cout<<"Initial scan: xt = "<<xt<<std::endl;
    for (double yt = -20; yt <= 20; yt += 0.5) {

      double nll = ComputeNLL(xt, yt);
      if (nll < bestNLL) {
        bestNLL = nll;
        best_xt = xt;
        best_yt = yt;
      }
    }
  }

  cout << "\n[Coarse scan]\n";
  cout << "xt = " << best_xt
       << " yt = " << best_yt
       << " NLL = " << bestNLL << "\n";



  double fine_xt = best_xt;
  double fine_yt = best_yt;
  double fineNLL = bestNLL;

  const double fineStep = 0.05;
  const int    fineN = 20;   // ±1.0 region

  for (int ix = -fineN; ix <= fineN; ix++) {
    std::cout<<"Fine scan: ix = "<<ix<<std::endl;
    for (int iy = -fineN; iy <= fineN; iy++) {
      
      double xt = best_xt + ix * fineStep;
      double yt = best_yt + iy * fineStep;

      double nll = ComputeNLL(xt, yt);
      if (nll < fineNLL) {
        fineNLL = nll;
        fine_xt = xt;
        fine_yt = yt;
      }
    }
  }

  cout << "\n[Fine scan]\n";
  cout << "xt = " << fine_xt
       << " yt = " << fine_yt
       << " NLL = " << fineNLL << "\n";

  g_manual_xt = fine_xt;
  g_manual_yt = fine_yt;
  g_manual_valid = true;

  cout << "\n[Stored manual minimizer result]\n";
  cout << "xt = " << g_manual_xt << "  yt = " << g_manual_yt << endl;

  cout << "\n=== ΔNLL (ultra-fine) ===\n";

  const double ultraStep = 0.005;
  const int    ultraN = 20;

  for (int ix = -ultraN; ix <= ultraN; ix++) {
    
    std::cout<<"Ultra fine scan: ix = "<<ix<<std::endl;
    for (int iy = -ultraN; iy <= ultraN; iy++) {

      double xt = fine_xt + ix * ultraStep;
      double yt = fine_yt + iy * ultraStep;

      double dNLL = ComputeNLL(xt, yt) - fineNLL;

      if (abs(dNLL) < 0.001) {
        cout << "xt = " << xt
             << " yt = " << yt
             << " ΔNLL = " << dNLL << "\n";
      }
    }
  }

  cout << "\nBest point:\n";
  cout << "xt = " << fine_xt << "\n";
  cout << "yt = " << fine_yt << "\n";
  cout << "zt = -1028 (fixed)\n";

  
}


void LoadSimulatedEvents(const std::string &fname)
{
  ifstream fin(fname);
  if (!fin.is_open()) {
    cerr << "ERROR: cannot open " << fname << endl;
    return;
  }

  cout << "Reading simulated events from " << fname << endl;

  // skip header
  std::string line;
  size_t header_skip = 12;
  for (size_t i = 0; i < header_skip && std::getline(fin, line); ++i) {
    cout << "Header: " << line << endl;
  }

  size_t parsed = 0;
  while (std::getline(fin, line)) {

    if (line.find("|") == std::string::npos) continue;
    if (line.find_first_not_of(" \t") == std::string::npos) continue;

    std::stringstream left( line.substr(0, line.find("|")) );
    std::stringstream right( line.substr(line.find("|")+1) );

    double ev, P1_3, P2_3;
    double P3_1,P3_2,P3_3;
    double P4_1,P4_2,P4_3;

    if (!(left >> ev >> P1_3 >> P2_3
	  >> P3_1 >> P3_2 >> P3_3
	  >> P4_1 >> P4_2 >> P4_3))
      continue;

    double Q_factor, alpha_QCD;
    if (!(right >> Q_factor >> alpha_QCD))
      continue;

    TVector3 v1(P3_1, P3_2, P3_3);
    TVector3 v2(P4_1, P4_2, P4_3);

    double zECal = 3536.0;

    double zt = 2508.31;
	
    ClusterPair sp;
    sp.e1 = 1000.0 * std::sqrt(P3_1*P3_1 + P3_2*P3_2 + P3_3*P3_3);
    sp.e2 = 1000.0 * std::sqrt(P4_1*P4_1 + P4_2*P4_2 + P4_3*P4_3);
    sp.x1 = P3_1 / (P3_3 * zECal);
    sp.x2 = P4_1 / (P4_3 * zECal);
    sp.y1 = P3_2 / (P3_3 * zECal);
    sp.y2 = P4_2 / (P4_3 * zECal);
    sp.z1 =  zt;
    sp.z2 =  zt;
	  

    pairs.push_back(sp);
    parsed++;
  }

  fin.close();
  cout << "Loaded " << parsed << " simulated photon pairs." << endl;
}

void FitSimulatedTarget()
{
  cout << std::setprecision(10);
  LoadSimulatedEvents("/padmesf/PADME/2020/events_1.txt");

  auto *min =
    ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad");

  ROOT::Math::Functor f(&NLL_Gaussian, 2);
  min->SetFunction(f);

  min->SetLimitedVariable(0, "xt", 0.0, 0.001, -20.0, 20.0);
  min->SetLimitedVariable(1, "yt", 0.0, 0.001, -20.0, 20.0);

  min->Minimize();

  const double *x = min->X();
  double NLL_min = min->MinValue();

  cout << "\n=== Minuit Gaussian NLL fit ===\n";
  cout << "xt = " << x[0] << "\n";
  cout << "yt = " << x[1] << "\n";
  cout << "zt = -1028 (fixed)\n";
  cout << "NLL_min = " << NLL_min << "\n";


  cout << "\n--- Local ΔNLL scan (fine grid) ---\n";

  const double step = 0.001;   // 1 micron–level scan
  const int    Nscan = 10;     // ±10 steps around minimum

  // for (int ix = -Nscan; ix <= Nscan; ix++) {
  //   for (int iy = -Nscan; iy <= Nscan; iy++) {

  //     double xt = x[0] + ix * step;
  //     double yt = x[1] + iy * step;

  //     double par[2] = {xt, yt};
  //     double nll = NLL_Gaussian(par);
  //     double dNLL = nll - NLL_min;

  //     // Print only interesting region
  //     if (abs(dNLL) < 0.001) {
  //       cout << std::setprecision(10) << "xt = " << xt
  //            << " yt = " << yt
  //            << " ΔNLL = " << dNLL << "\n";
  //     }
  //   }
  //}

  cout << "\n=== Building 2D map (simulation) ===\n";

  gStyle->SetOptStat(0);

  const int nBinsX = 10;
  const int nBinsY = 10;

  TH2D *hNLL = new TH2D("hNLL_sim", "Simulated 2D NLL; xt [mm]; yt [mm]",
			nBinsX, -20, 20,
			nBinsY, -20, 20);

  double xt0 = x[0];
  double yt0 = x[1];

  double best_xt = xt0;
  double best_yt = yt0;
  double best_dNLL = 1e99;

  for (int ix = 1; ix <= nBinsX; ix++) {

    double xt_draw = hNLL->GetXaxis()->GetBinCenter(ix);
    double xt = -xt_draw;

    // Outer loop progress
    if (ix % 5 == 0 || ix == 1 || ix == nBinsX) {
      cout << "[Row] ix = " << ix << "/" << nBinsX
	   << " (xt = " << xt << ")" << endl;
    }

    for (int iy = 1; iy <= nBinsY; iy++) {

      double yt = hNLL->GetYaxis()->GetBinCenter(iy);

      double par[2] = {xt, yt};
      double nll = NLL_Gaussian(par);
      double dNLL = nll - NLL_min;

      hNLL->SetBinContent(ix, iy, -nll);

      if (dNLL < best_dNLL) {
	best_dNLL = dNLL;
	best_xt = xt;
	best_yt = yt;

	// Print ONLY when a new best is found (very informative)
	cout << "  [NEW BEST] xt = " << xt
	     << " yt = " << yt
	     << " ΔNLL = " << dNLL << endl;
      }

      // Inner loop sampling (controlled)
      if (iy % 1 == 0) {
	cout << "    iy = " << iy << "/" << nBinsY
	     << " (yt = " << yt << ")"
	     << " current ΔNLL = " << dNLL << endl;


	  cout << "DEBUG: NLL = " << nll << endl;
	
      }
    }
  }

  cout << "\n[Best point from sim 2D scan]\n";
  cout << "xt = " << best_xt
       << " yt = " << best_yt
       << " ΔNLL = " << best_dNLL << "\n";

  TCanvas *c1 = new TCanvas("c1_sim", "Simulated DeltaNLL", 900, 800);

  hNLL->SetContour(500);
  hNLL->Draw("COLZ");

  double xMin = hNLL->GetXaxis()->GetXmin();
  double xMax = hNLL->GetXaxis()->GetXmax();
  double yMin = hNLL->GetYaxis()->GetXmin();
  double yMax = hNLL->GetYaxis()->GetXmax();

  TLine *lx = new TLine(-xt0, yMin, -xt0, yMax);
  TLine *ly = new TLine(xMin, yt0, xMax, yt0);

  lx->SetLineColor(kRed);
  ly->SetLineColor(kRed);

  lx->Draw();
  ly->Draw();

  TLine *lx2 = new TLine(-best_xt, yMin, -best_xt, yMax);
  TLine *ly2 = new TLine(xMin, best_yt, xMax, best_yt);

  lx2->SetLineColor(kGreen+2);
  ly2->SetLineColor(kGreen+2);

  lx2->Draw();
  ly2->Draw();

  TLegend *leg = new TLegend(0.15, 0.75, 0.45, 0.90);
  leg->SetBorderSize(0);
  leg->SetFillStyle(0);

  leg->AddEntry(lx,  "Minuit minimum",  "l");
  leg->AddEntry(lx2, "Grid best point", "l");

  leg->Draw();

  delete min;
}
