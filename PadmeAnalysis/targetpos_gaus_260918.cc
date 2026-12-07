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
#include "TMatrixD.h"

#include <vector>
#include <fstream>
#include <iostream>
#include <cmath>

using namespace std;

struct ClusterPair
{
  double e1, x1, y1, z1;
  double e2, x2, y2, z2;
};

std::vector<ClusterPair> pairs;

double g_manual_xt = 0.0;
double g_manual_yt = 0.0;
bool g_manual_valid = false;

bool MIRROR = false;

bool DRAW_GAUSS_WIDE = false; // FitTarget(): hNLL / c1
bool DRAW_GAUSS_MAP2 = true; // FitTarget(): hNLL2 / c2
bool DRAW_GAUSS_ZOOM = false; // FitTarget(): hNLL2zoom / c3

bool DRAW_WEIGHTED_WIDE = true; // FitTarget_Weighted(): hNLL_w / c_w
bool DRAW_WEIGHTED_MAP2 = true; // FitTarget_Weighted(): hNLL_w2 / c_w2
bool DRAW_WEIGHTED_ZOOM = false; // FitTarget_Weighted(): hZoom_w / c_w3

bool DRAW_OA_WIDE = true; // FitTarget_OpeningAngle(): hNLL_oa / c_oa
bool DRAW_OA_ZOOM = true; // FitTarget_OpeningAngle(): hZoom_oa / c_oa_zoom

bool DRAW_EP_WIDE = true; // FitTarget_ErrorPropagated(): hNLL_e / c_e
bool DRAW_EP_MAP2 = true; // FitTarget_ErrorPropagated(): hdNLL_e / c_e2
bool DRAW_EP_ZOOM = true; // FitTarget_ErrorPropagated(): hZoom_e / c_e3

TLorentzVector ComputeCMMomentum(double Energy,
                                 double xt, double yt,
                                 double PosX, double PosY, double PosZ)
{
  const double fMe = 0.511;
  const double fBeamMomentum = 286.85;
  //  const double fBeamMomentum = 431.5;
  // const double zt = -1028;
  const double zt = -732.47;

  double sqrts = sqrt(2. * fMe * fMe + 2. * fBeamMomentum * fMe);
  double betagamma = fBeamMomentum / sqrts;
  double gamma = sqrt(betagamma * betagamma + 1.);
  double beta = betagamma / gamma;

  TVector3 cluPos(PosX, (PosY-5.32),  2650.57);
  TVector3 targetPos(xt, yt, zt);

  TVector3 cluMom = cluPos - targetPos;
  cluMom *= 1.0 / cluMom.Mag();

  // TVector3 COGPos(2.1, 0.67, 2508.31);
  // TVector3 COGPos(0., 0., 2508.31);
  TVector3 COGPos( 6.3038, (-5.46915),  2650.57);

  TVector3 boost = COGPos - targetPos;
  boost *= beta / boost.Mag();

  // cout << "LAB theta: " << cluMom.Theta() << endl;
  // TVector3 boost(0, 0, beta);  // beam axis

  double cosa = cluMom.Dot(boost);

  double Elab =
      0.5 * sqrts /
      sqrt(1. - cosa * cosa + pow(gamma * cosa, 2) - 2. * betagamma * gamma * cosa + betagamma * betagamma);

  // cluMom *= Elab;
  cluMom *= Energy;
  ;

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
  double sum_phi2 = 0.0;
  int N = 0;

  for (const auto &p : pairs)
  {

    auto p1 = ComputeCMMomentum(p.e1, xt, yt, p.x1, p.y1, p.z1);
    auto p2 = ComputeCMMomentum(p.e2, xt, yt, p.x2, p.y2, p.z2);

    double thsum = p1.Vect().Theta() + p2.Vect().Theta();
    // cout << "Theta sum: " <<thsum << endl;

    double dtheta = thsum - PI;

    double dphi = fabs(p1.Phi() - p2.Phi());

    // cout << "DPhi: " <<dphi << endl;
    // if (dphi > PI) dphi = 2.*PI - dphi;
    double dphi_shift = dphi - PI;


    if (thsum < 3.16 || thsum > 3.20 )//|| dphi < 3.07 || dphi > 3.21)
      continue;

    sum_theta2 += dtheta * dtheta;
    sum_phi2 += dphi_shift * dphi_shift;
    N++;
  }
  //cout << "Number of pairs used: " <<N<< endl;
  if (N < 10)
  {
    static bool once = true;
    if (once)
    {
      cout << "WARNING: N < 10 → returning 1e12" << endl;
      once = false;
    }
    return 1e12;
  }

  double var_theta = sum_theta2 / N;
  double var_phi = sum_phi2 / N;

  if (var_theta <= 0 || var_phi <= 0)
    return 1e12;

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

double NLL_OpeningAngle(const double *par)
{
  const double xt = par[0];
  const double yt = par[1];

  double sum_alpha2 = 0.0;
  int N = 0;

  for (const auto &p : pairs)
  {

    auto p1 = ComputeCMMomentum(p.e1, xt, yt, p.x1, p.y1, p.z1);
    auto p2 = ComputeCMMomentum(p.e2, xt, yt, p.x2, p.y2, p.z2);

    // unit vectors in CM frame
    TVector3 v1 = p1.Vect().Unit();
    TVector3 v2 = p2.Vect().Unit();

    // cosine of opening angle — should be -1 if back-to-back
    double cosAlpha = v1.Dot(v2);

    // residual: cos(alpha) + 1, should be 0
    double delta = cosAlpha + 1.0;

    // optional quality cut — equivalent to the theta sum cut in NLL_Gaussian
    // keeps only pairs that are roughly back-to-back in the lab too
    double thsum = p1.Vect().Theta() + p2.Vect().Theta();
    if (thsum < 3.21 || thsum > 3.25)
      continue;

    sum_alpha2 += delta * delta;
    N++;
  }

  if (N < 10)
    return 1e12;

  double var_alpha = sum_alpha2 / N;
  if (var_alpha <= 0)
    return 1e12;

  // profile NLL: one variance term so (1 + log(V)) not (2 + log(V) + log(V))
  return 0.5 * N * (1.0 + log(var_alpha));
}

double NLL_Weighted(const double *par)
{
  const double xt = par[0];
  const double yt = par[1];
  const double PI = TMath::Pi();

 
  // from Elisa's fits of the sumtheta and deltaphi distributions
  const double sigma_theta = 0.0636; // rad
  const double sigma_phi = 0.0956;   // rad

  const double inv_var_theta = 1.0 / (sigma_theta * sigma_theta);
  const double inv_var_phi = 1.0 / (sigma_phi * sigma_phi);

  double sum = 0.0;
  int N = 0;

  for (const auto &p : pairs)
  {

    auto p1 = ComputeCMMomentum(p.e1, xt, yt, p.x1, p.y1, p.z1);
    auto p2 = ComputeCMMomentum(p.e2, xt, yt, p.x2, p.y2, p.z2);

    double thsum = p1.Vect().Theta() + p2.Vect().Theta();
    if (thsum < 3.12 || thsum > 3.16)
      continue;

    double dtheta = thsum - PI;

    double dphi = fabs(p1.Phi() - p2.Phi());
    double dphi_shift = dphi - PI;

    // each pair contributes chi2-like terms with known sigmas
    sum += dtheta * dtheta * inv_var_theta + dphi_shift * dphi_shift * inv_var_phi;

    N++;
  }

  if (N < 10)
    return 1e12;

  // the 0.5 factor comes from the Gaussian exponent
  return 0.5 * sum;
}

double ComputeNLL_Minuit(double xt, double yt)
{
  double par[2] = {xt, yt};
  return NLL_Gaussian(par);
}

void FitTarget()
{
  pairs.clear();

  // ifstream in("gamma_gamma_coord_MC_1501369.txt");
  // ifstream in("gamma_gamma_coord.txt");
  ifstream in("gamma_gamma_coord_1492624.txt");
  ClusterPair cp;

  while (in >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    pairs.push_back(cp);

  cout << "Loaded " << pairs.size() << " pairs\n";

  auto *min =
      ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad");

  ROOT::Math::Functor f(&NLL_Gaussian, 2);
  min->SetFunction(f);

  min->SetLimitedVariable(0, "xt", 0.0, 0.001, -100.0, 100.0);
  min->SetLimitedVariable(1, "yt", 0.0, 0.001, -100.0, 100.0);

  min->Minimize();

  const double *x = min->X();
  double NLL_min = min->MinValue();

  cout << "\n Minuit results \n";
  cout << "xt = " << x[0] << "\n";
  cout << "yt = " << x[1] << "\n";
  cout << "zt = -1028 (fixed)\n";
  cout << "NLL_min = " << NLL_min << "\n";

  // calculate 1sigma uncertainty from dNLL = 0.5

  double xt0 = x[0];
  double yt0 = x[1];

  double sigma_xt_low = 0, sigma_xt_high = 0;
  double sigma_yt_low = 0, sigma_yt_high = 0;

  const double scanStep = 0.0005; // 0.5 micron
  const double targetDelta = 0.5;

  double par[2];

  // xt positive direction
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0 + i * scanStep;
    par[1] = yt0;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta)
    {
      sigma_xt_high = i * scanStep;
      break;
    }
  }

  // xt negative direction
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0 - i * scanStep;
    par[1] = yt0;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta)
    {
      sigma_xt_low = i * scanStep;
      break;
    }
  }

  // yt positive direction
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0;
    par[1] = yt0 + i * scanStep;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta)
    {
      sigma_yt_high = i * scanStep;
      break;
    }
  }

  // yt negative direction
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0;
    par[1] = yt0 - i * scanStep;
    double dNLL = NLL_Gaussian(par) - NLL_min;
    if (dNLL >= targetDelta)
    {
      sigma_yt_low = i * scanStep;
      break;
    }
  }

  cout << "\n Minuit 1sigma uncertainties from dNLL = 0.5 \n";
  cout << "xt = " << xt0
       << " +" << sigma_xt_high
       << " -" << sigma_xt_low << "\n";

  cout << "yt = " << yt0
       << " +" << sigma_yt_high
       << " -" << sigma_yt_low << "\n";

  double NLL0 = NLL_min;

  cout << "\n Local dNLL contour scan for the Minuit result \n";

  double best_xt = xt0;
  double best_yt = yt0;
  double best_dNLL = 1e99;

  const double step = 0.002; // 2 micron scale
  const int Nscan = 30;      // +-0.06 mm region

  for (int ix = -Nscan; ix <= Nscan; ix++)
  {
    for (int iy = -Nscan; iy <= Nscan; iy++)
    {

      double xt = xt0 + ix * step;
      double yt = yt0 + iy * step;

      double nll = ComputeNLL_Minuit(xt, yt);
      double dNLL = nll - NLL0;

      if (dNLL < best_dNLL)
      {
        best_dNLL = dNLL;
        best_xt = xt;
        best_yt = yt;
      }

      // if (fabs(dNLL) < 0.01) {
      //   cout << "xt = " << xt
      //        << " yt = " << yt
      //        << " ΔNLL = " << dNLL << "\n";
      // }
    }
  }

  cout << "\n dNLL scan minimum \n";
  cout << "xt = " << best_xt
       << " yt = " << best_yt
       << " dNLL = " << best_dNLL << "\n";

  if (DRAW_GAUSS_WIDE)
  {
    cout << "\n Building map of raw NLL values \n";

    gStyle->SetOptStat(0);

    const double rangeX = 7;
    const double rangeY = 7;
    const int nBinsX = 500;
    const int nBinsY = 500;

    TH2D *hNLL = new TH2D("hNLL", "2D #DeltaNLL; xt [mm]; yt [mm]",
                          nBinsX, -100, 100,
                          nBinsY, -100, 100);

    for (int ix = 1; ix <= nBinsX; ix++)
    {
      if (ix % 10 == 0 || ix == 1 || ix == nBinsX)
      {
        double progress = 100.0 * ix / nBinsX;
        cout << "[Map build] ix = " << ix << "/" << nBinsX
             << " (" << progress << "%)" << endl;
      }

      double xt_draw = hNLL->GetXaxis()->GetBinCenter(ix);
      double xt = MIRROR ? -xt_draw : xt_draw;

      for (int iy = 1; iy <= nBinsY; iy++)
      {
        double yt = hNLL->GetYaxis()->GetBinCenter(iy);

        double par[2] = {xt, yt};
        double nll = NLL_Gaussian(par);
        double dNLL = nll - NLL_min;

        hNLL->SetBinContent(ix, iy, -(nll));

        if (dNLL < abs(best_dNLL))
        {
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

    cout << "\n Best point from 2D manual scan \n";
    cout << "xt = " << best_xt << "  yt = " << best_yt
         << "  ΔNLL = " << best_dNLL << "\n";

    TCanvas *c1 = new TCanvas("c1", "DeltaNLL Contour", 900, 800);

    hNLL->SetContour(500);
    hNLL->Draw("COLZ");

    // Minuit point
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
    lx2->SetLineColor(kGreen + 2);
    ly2->SetLineColor(kGreen + 2);
    lx2->SetLineWidth(1);
    ly2->SetLineWidth(1);
    lx2->Draw();
    ly2->Draw();

    TLine *lxm = nullptr, *lym = nullptr;

    // Mark manual minimizer result (from MinimizeTargetPosition)
    if (g_manual_valid)
    {

      lxm = new TLine(-g_manual_xt, yMin, -g_manual_xt, yMax);
      lym = new TLine(xMin, g_manual_yt, xMax, g_manual_yt);

      lxm->SetLineColor(kMagenta + 2);
      lym->SetLineColor(kMagenta + 2);
      lxm->SetLineWidth(2);
      lym->SetLineWidth(2);
      lxm->SetLineStyle(2);
      lym->SetLineStyle(2);

      lxm->Draw();
      lym->Draw();

      cout << "Manual minimizer drawn at xt = "
           << g_manual_xt << " yt = " << g_manual_yt << endl;
    }

    TLegend *leg = new TLegend(0.15, 0.75, 0.45, 0.90);
    leg->SetBorderSize(0);
    leg->SetFillStyle(0);
    leg->SetTextSize(0.03);

    leg->AddEntry(lx, "Minuit minimum", "l");
    leg->AddEntry(lx2, "Grid best point", "l");

    if (g_manual_valid)
      leg->AddEntry(lxm, "Manual minimizer", "l");

    leg->Draw();

    TLine *r1_edge1 = new TLine(-19.887, 19.161, 30.547, 18.631);
    TLine *r1_edge2 = new TLine(30.547, 18.631, 30.158, -21.011);
    TLine *r1_edge3 = new TLine(30.158, -21.011, -20.229, -20.478);
    TLine *r1_edge4 = new TLine(-20.229, -20.478, -19.887, 19.161);

    for (TLine *l : {r1_edge1, r1_edge2, r1_edge3, r1_edge4})
    {
      l->SetLineColor(kOrange + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2); // dashed
      l->Draw();
    }

    TLine *r2_edge1 = new TLine(-9.817, 9.151, 10.183, 9.151);
    TLine *r2_edge2 = new TLine(10.183, 9.151, 10.183, -10.849);
    TLine *r2_edge3 = new TLine(10.183, -10.849, -9.817, -10.849);
    TLine *r2_edge4 = new TLine(-9.817, -10.849, -9.817, 9.151);

    for (TLine *l : {r2_edge1, r2_edge2, r2_edge3, r2_edge4})
    {
      l->SetLineColor(kCyan + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    leg->AddEntry(r1_edge1, "PCB", "l");
    leg->AddEntry(r2_edge1, "Target", "l");
    leg->Draw();

    c1->Update();
  }
  const int nBinsX2 = 500;
  const int nBinsY2 = 500;
  const double mapRange2 = 100.0;

  double centroid_xt_draw = 0, centroid_yt2 = 0, centroid_xt_phys = 0;
  double NLL_robustBin = 0, dNLL_centroid = 0, actualMax = 0;

  if (DRAW_GAUSS_MAP2)
  {

    TH2D *hNLL2 = new TH2D("hNLL2", "2D #DeltaNLL; xt [mm]; yt [mm]",
                           nBinsX2, -mapRange2, mapRange2,
                           nBinsY2, -mapRange2, mapRange2);

    // PASS 1: fill the histogram with raw NLL values
    cout << "\n[Map2] Pass 1: filling histogram\n";

    for (int ix = 1; ix <= nBinsX2; ix++)
    {
      if (ix % 10 == 0 || ix == 1 || ix == nBinsX2)
      {
        cout << "[Map2 Pass1] " << 100 * ix / nBinsX2 << "%" << endl;
      }

      double xt_draw = hNLL2->GetXaxis()->GetBinCenter(ix);
      double xt = MIRROR ? -xt_draw : xt_draw;

      for (int iy = 1; iy <= nBinsY2; iy++)
      {
        double yt = hNLL2->GetYaxis()->GetBinCenter(iy);

        double par2[2] = {xt, yt};
        double nll2 = NLL_Gaussian(par2);

        hNLL2->SetBinContent(ix, iy, nll2);
      }
    }

    // PASS 2: get rid of one-bin glitches by finding the bin with the lowest median-filtered NLL in a 3x3 neighborhood

    cout << "\n[Map2] Pass 2: robust minimum (3x3 neighbourhood average) \n";

    double robustMin = 1e99;
    int robustBinX = 1, robustBinY = 1;

    for (int ix = 2; ix <= nBinsX2 - 1; ix++)
    {
      for (int iy = 2; iy <= nBinsY2 - 1; iy++)
      {

        double nbAvg = 0.0;
        int nbN = 0;

        for (int dx = -1; dx <= 1; dx++)
        {
          for (int dy = -1; dy <= 1; dy++)
          {
            double v = hNLL2->GetBinContent(ix + dx, iy + dy);
            if (v > 1e11)
              continue;
            nbAvg += v;
            nbN++;
          }
        }

        if (nbN < 5)
          continue;
        nbAvg /= nbN;

        if (nbAvg < robustMin)
        {
          robustMin = nbAvg;
          robustBinX = ix;
          robustBinY = iy;
        }
      }
    }

    double robust_xt_draw = hNLL2->GetXaxis()->GetBinCenter(robustBinX);
    double robust_yt = hNLL2->GetYaxis()->GetBinCenter(robustBinY);
    double robust_xt_phys = -robust_xt_draw;

    cout << "[Map2] Sensible minimum at xt_draw = " << robust_xt_draw
         << "  yt = " << robust_yt << "\n";
    cout << "[Map2] Physical xt = " << robust_xt_phys << "\n";
    cout << "[Map2] 3x3 avg NLL = " << robustMin << "\n";

    // PASS 3: convert to dNLL relative to robust minimum

    NLL_robustBin = hNLL2->GetBinContent(robustBinX, robustBinY);

    for (int ix = 1; ix <= nBinsX2; ix++)
    {
      for (int iy = 1; iy <= nBinsY2; iy++)
      {
        double v = hNLL2->GetBinContent(ix, iy);
        if (v > 1e11)
          hNLL2->SetBinContent(ix, iy, 1e12);
        else
          hNLL2->SetBinContent(ix, iy, v - NLL_robustBin);
      }
    }

    // PASS 4: weighted centroid of low-dNLL region
    cout << "\n[Map2] Pass 4: computing weighted centroid \n";

    const double threshold2 = 2.0; // 1sigma=1.15, 2sigma=3.09, 3sigma=5.92

    double sum_w2 = 0.0;
    double sum_wx2 = 0.0;
    double sum_wy2 = 0.0;
    int nCentroidBins = 0;

    for (int ix = 1; ix <= nBinsX2; ix++)
    {
      for (int iy = 1; iy <= nBinsY2; iy++)
      {
        double dv = hNLL2->GetBinContent(ix, iy);

        if (dv > threshold2)
          continue;
        if (dv > 1e11)
          continue;

        double w = exp(-dv);
        double xt_draw = hNLL2->GetXaxis()->GetBinCenter(ix);
        double yt = hNLL2->GetYaxis()->GetBinCenter(iy);

        sum_w2 += w;
        sum_wx2 += w * xt_draw;
        sum_wy2 += w * yt;
        nCentroidBins++;
      }
    }

    centroid_xt_draw = (sum_w2 > 0) ? sum_wx2 / sum_w2 : robust_xt_draw;
    centroid_yt2 = (sum_w2 > 0) ? sum_wy2 / sum_w2 : robust_yt;
    centroid_xt_phys = -centroid_xt_draw;

    cout << "[Map2] Centroid computed from " << nCentroidBins << " bins\n";
    cout << "[Map2] Centroid xt (display)  = " << centroid_xt_draw << "\n";
    cout << "[Map2] Centroid xt (physical) = " << centroid_xt_phys << "\n";
    cout << "[Map2] Centroid yt            = " << centroid_yt2 << "\n";

    // PASS 5: reanchor dNLL to centroid
    cout << "\n[Map2] Pass 5: reanchoring to centroid \n";

    double par_centroid[2] = {centroid_xt_phys, centroid_yt2};
    double NLL_centroid = NLL_Gaussian(par_centroid);
    dNLL_centroid = NLL_centroid - NLL_robustBin;

    cout << "[Map2] NLL at centroid        = " << NLL_centroid << "\n";

    cout << "[Map2] NLL at map minimum     = " << NLL_robustBin << "\n";
    cout << "[Map2] Centroid dNLL offset   = " << dNLL_centroid << "\n";

    for (int ix = 1; ix <= nBinsX2; ix++)
    {
      for (int iy = 1; iy <= nBinsY2; iy++)
      {
        double v = hNLL2->GetBinContent(ix, iy);
        if (v > 1e11)
          continue;
        hNLL2->SetBinContent(ix, iy, v - dNLL_centroid);
      }
    }

    // find  max dNLL in the map for scaling the z axis, excluding the huge glitches from low event-number cases
    actualMax = 0.0;
    for (int ix = 1; ix <= nBinsX2; ix++)
    {
      for (int iy = 1; iy <= nBinsY2; iy++)
      {
        double v = hNLL2->GetBinContent(ix, iy);
        if (v > 1e11)
          continue;
        if (v > actualMax)
          actualMax = v;
      }
    }

    cout << "[Map2] Actual max dNLL in map = " << actualMax << "\n";

    //hNLL2->SetMinimum(-0.1 * actualMax); // small negative margin
    //hNLL2->SetMaximum(actualMax);

    TH2D *hCont2 = (TH2D *)hNLL2->Clone("hCont2");
    double levels2[3] = {1.15, 3.09, 5.92};
    hCont2->SetContour(3, levels2);

    TCanvas *c2 = new TCanvas("c2", "DeltaNLL — second map", 900, 800);
    gStyle->SetOptStat(0);

    hNLL2->Draw("COLZ");
    hCont2->SetLineWidth(2);
    hCont2->SetLineColor(kBlack);
    hCont2->Draw("CONT3 SAME");

    double xMin2 = hNLL2->GetXaxis()->GetXmin();
    double xMax2 = hNLL2->GetXaxis()->GetXmax();
    double yMin2 = hNLL2->GetYaxis()->GetXmin();
    double yMax2 = hNLL2->GetYaxis()->GetXmax();

    // centroid — the meaningful reference point
    TLine *lx2_cen = new TLine(centroid_xt_draw, yMin2, centroid_xt_draw, yMax2);
    TLine *ly2_cen = new TLine(xMin2, centroid_yt2, xMax2, centroid_yt2);
    lx2_cen->SetLineColor(kBlue + 1);
    lx2_cen->SetLineWidth(2);
    ly2_cen->SetLineColor(kBlue + 1);
    ly2_cen->SetLineWidth(2);
    lx2_cen->Draw();
    ly2_cen->Draw();

    // Minuit result
    TLine *lx2_min = new TLine(-xt0, yMin2, -xt0, yMax2);
    TLine *ly2_min = new TLine(xMin2, yt0, xMax2, yt0);
    lx2_min->SetLineColor(kRed);
    lx2_min->SetLineWidth(2);
    ly2_min->SetLineColor(kRed);
    ly2_min->SetLineWidth(2);
    lx2_min->Draw();
    ly2_min->Draw();

    // manual minimiser if available
    TLine *lx2_man = nullptr, *ly2_man = nullptr;
    if (g_manual_valid)
    {
      lx2_man = new TLine(-g_manual_xt, yMin2, -g_manual_xt, yMax2);
      ly2_man = new TLine(xMin2, g_manual_yt, xMax2, g_manual_yt);
      lx2_man->SetLineColor(kMagenta + 2);
      lx2_man->SetLineWidth(2);
      ly2_man->SetLineColor(kMagenta + 2);
      ly2_man->SetLineWidth(2);
      lx2_man->SetLineStyle(2);
      ly2_man->SetLineStyle(2);
      lx2_man->Draw();
      ly2_man->Draw();
    }

    TLine *rectA1_g2 = new TLine(-19.887, 19.161, 30.547, 18.631);
    TLine *rectA2_g2 = new TLine(30.547, 18.631, 30.158, -21.011);
    TLine *rectA3_g2 = new TLine(30.158, -21.011, -20.229, -20.478);
    TLine *rectA4_g2 = new TLine(-20.229, -20.478, -19.887, 19.161);
    for (TLine *l : {rectA1_g2, rectA2_g2, rectA3_g2, rectA4_g2})
    {
      l->SetLineColor(kOrange + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    TLine *rectB1_g2 = new TLine(-9.817, 9.151, 10.183, 9.151);
    TLine *rectB2_g2 = new TLine(10.183, 9.151, 10.183, -10.849);
    TLine *rectB3_g2 = new TLine(10.183, -10.849, -9.817, -10.849);
    TLine *rectB4_g2 = new TLine(-9.817, -10.849, -9.817, 9.151);
    for (TLine *l : {rectB1_g2, rectB2_g2, rectB3_g2, rectB4_g2})
    {
      l->SetLineColor(kCyan + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    // dummy lines for contour legend entries
    TLine *leg2_1sig = new TLine(0, 0, 0, 0);
    TLine *leg2_2sig = new TLine(0, 0, 0, 0);
    TLine *leg2_3sig = new TLine(0, 0, 0, 0);
    leg2_1sig->SetLineColor(kBlack);
    leg2_1sig->SetLineWidth(2);
    leg2_2sig->SetLineColor(kBlack);
    leg2_2sig->SetLineWidth(2);
    leg2_3sig->SetLineColor(kBlack);
    leg2_3sig->SetLineWidth(2);

    TLegend *leg2 = new TLegend(0.12, 0.65, 0.50, 0.90);
    leg2->SetBorderSize(0);
    leg2->SetFillStyle(0);
    leg2->SetTextSize(0.03);
    leg2->AddEntry(lx2_cen, "Weighted centroid", "l");
    leg2->AddEntry(lx2_min, "Minuit minimum", "l");
    if (g_manual_valid)
      leg2->AddEntry(lx2_man, "Manual minimizer", "l");
    leg2->AddEntry(leg2_1sig, "1#sigma (68.3%)", "l");
    leg2->AddEntry(leg2_2sig, "2#sigma (95.4%)", "l");
    leg2->AddEntry(leg2_3sig, "3#sigma (99.7%)", "l");
    leg2->Draw();

    cout << "\n[Map2] Done.\n";
    cout << "FINAL RESULT (weighted centroid) \n";
    cout << "xt = " << centroid_xt_phys << " mm\n";
    cout << "yt = " << centroid_yt2 << " mm\n";

    c2->Update();
  }
  // zoomed map
  const double zoomRange = 2.0; // +-3 mm around center
  const int nBinsZoom = 1000;
  if (DRAW_GAUSS_ZOOM)
  {
    TH2D *hNLL2zoom = new TH2D("hNLL2zoom",
                               "2D #DeltaNLL (zoomed); xt [mm]; yt [mm]",
                               nBinsZoom,
                               centroid_xt_draw - zoomRange,
                               centroid_xt_draw + zoomRange,
                               nBinsZoom,
                               centroid_yt2 - zoomRange,
                               centroid_yt2 + zoomRange);

    cout << "\n[Map2] Filling zoomed histogram \n";

    for (int ix = 1; ix <= nBinsZoom; ix++)
    {
      if (ix % 100 == 0 || ix == 1 || ix == nBinsZoom)
        cout << "[Zoom fill] " << 100 * ix / nBinsZoom << "%\n";

      double xt_draw_z = hNLL2zoom->GetXaxis()->GetBinCenter(ix);
      double xt_z = MIRROR ? -xt_draw_z : xt_draw_z;

      for (int iy = 1; iy <= nBinsZoom; iy++)
      {
        double yt_z = hNLL2zoom->GetYaxis()->GetBinCenter(iy);

        double parz[2] = {xt_z, yt_z};
        double nllz = NLL_Gaussian(parz);

        // anchor to centroid
        double dNLLz = (nllz > 1e11) ? 1e12 : (nllz - NLL_robustBin - dNLL_centroid);

        hNLL2zoom->SetBinContent(ix, iy, dNLLz);
      }
    }

    double zoomMin = 1e99, zoomMax = -1e99;
    for (int ix = 1; ix <= nBinsZoom; ix++)
    {
      for (int iy = 1; iy <= nBinsZoom; iy++)
      {
        double v = hNLL2zoom->GetBinContent(ix, iy);
        if (v > 1e11)
          continue;
        if (v < zoomMin)
          zoomMin = v;
        if (v > zoomMax && v < 1e11)
          zoomMax = v;
      }
    }
    cout << "[Zoom] min ΔNLL in zoomed map = " << zoomMin << "\n";
    cout << "[Zoom] max ΔNLL in zoomed map = " << zoomMax << "\n";

    hNLL2zoom->SetMinimum(-0.1 * actualMax);
    hNLL2zoom->SetMaximum(actualMax);

    TH2D *hContzoom = (TH2D *)hNLL2zoom->Clone("hContzoom");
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

    // centroid
    TLine *lz_cen_x = new TLine(centroid_xt_draw, yMinZ, centroid_xt_draw, yMaxZ);
    TLine *lz_cen_y = new TLine(xMinZ, centroid_yt2, xMaxZ, centroid_yt2);
    lz_cen_x->SetLineColor(kBlue + 1);
    lz_cen_x->SetLineWidth(2);
    lz_cen_y->SetLineColor(kBlue + 1);
    lz_cen_y->SetLineWidth(2);
    lz_cen_x->Draw();
    lz_cen_y->Draw();

    // Minuit
    TLine *lz_min_x = new TLine(-xt0, yMinZ, -xt0, yMaxZ);
    TLine *lz_min_y = new TLine(xMinZ, yt0, xMaxZ, yt0);
    lz_min_x->SetLineColor(kRed);
    lz_min_x->SetLineWidth(2);
    lz_min_y->SetLineColor(kRed);
    lz_min_y->SetLineWidth(2);
    // only draw if inside zoom range
    if (-xt0 > xMinZ && -xt0 < xMaxZ)
      lz_min_x->Draw();
    if (yt0 > yMinZ && yt0 < yMaxZ)
      lz_min_y->Draw();

    // manual minimiser
    TLine *lz_man_x = nullptr, *lz_man_y = nullptr;
    if (g_manual_valid)
    {
      lz_man_x = new TLine(-g_manual_xt, yMinZ, -g_manual_xt, yMaxZ);
      lz_man_y = new TLine(xMinZ, g_manual_yt, xMaxZ, g_manual_yt);
      lz_man_x->SetLineColor(kMagenta + 2);
      lz_man_x->SetLineWidth(2);
      lz_man_y->SetLineColor(kMagenta + 2);
      lz_man_y->SetLineWidth(2);
      lz_man_x->SetLineStyle(2);
      lz_man_y->SetLineStyle(2);
      if (-g_manual_xt > xMinZ && -g_manual_xt < xMaxZ)
        lz_man_x->Draw();
      if (g_manual_yt > yMinZ && g_manual_yt < yMaxZ)
        lz_man_y->Draw();
    }

    TLine *lz_1sig = new TLine(0, 0, 0, 0);
    TLine *lz_2sig = new TLine(0, 0, 0, 0);
    TLine *lz_3sig = new TLine(0, 0, 0, 0);
    lz_1sig->SetLineColor(kBlack);
    lz_1sig->SetLineWidth(2);
    lz_2sig->SetLineColor(kBlack);
    lz_2sig->SetLineWidth(2);
    lz_3sig->SetLineColor(kBlack);
    lz_3sig->SetLineWidth(2);

    TLegend *legz = new TLegend(0.12, 0.65, 0.50, 0.90);
    legz->SetBorderSize(0);
    legz->SetFillStyle(0);
    legz->SetTextSize(0.03);
    legz->AddEntry(lz_cen_x, "Weighted centroid", "l");
    legz->AddEntry(lz_min_x, "Minuit minimum", "l");
    if (g_manual_valid)
      legz->AddEntry(lz_man_x, "Manual minimizer", "l");
    legz->AddEntry(lz_1sig, "1#sigma (68.3%)", "l");
    legz->AddEntry(lz_2sig, "2#sigma (95.4%)", "l");
    legz->AddEntry(lz_3sig, "3#sigma (99.7%)", "l");
    legz->Draw();

    c3->Update();
  }
  delete min;
}

void MinimizeTargetPosition()
{
  vector<ClusterPair> data;

  // ifstream fin("gamma_gamma_coord_MC_1501369.txt");
  // ifstream fin("gamma_gamma_coord.txt");
  ifstream fin("gamma_gamma_coord_1492624.txt");
  ClusterPair cp;

  while (fin >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    data.push_back(cp);

  const double PI = TMath::Pi();
  const double zt = -1028.0;

  auto ComputeNLL = [&](double xt, double yt)
  {
    double sum_theta2 = 0.0;
    double sum_phi2 = 0.0;
    int N = 0;

    for (const auto &p : data)
    {

      auto p1 = ComputeCMMomentum(p.e1, xt, yt,
                                  p.x1, p.y1, p.z1);
      auto p2 = ComputeCMMomentum(p.e2, xt, yt,
                                  p.x2, p.y2, p.z2);

      double thsum = p1.Vect().Theta() + p2.Vect().Theta();
      if (thsum < 3.0 || thsum > 3.3)
        continue;

      double dtheta = thsum - PI;

      double dphi = fabs(p1.Phi() - p2.Phi());
      // if (dphi > PI) dphi = 2.*PI - dphi;
      double dphi_shift = dphi - PI;

      sum_theta2 += dtheta * dtheta;
      sum_phi2 += dphi_shift * dphi_shift;
      N++;
    }

    if (N < 10)
      return 1e12;

    double var_theta = sum_theta2 / N;
    double var_phi = sum_phi2 / N;
    if (var_theta <= 0 || var_phi <= 0)
      return 1e12;
    return var_theta + var_phi;
    // return 0.5 * N * (2.0 + log(var_theta) + log(var_phi));
  };

  double best_xt = 0, best_yt = 0;
  double bestNLL = 1e99;

  for (double xt = -20; xt <= 20; xt += 0.5)
  {
    // std::cout<<"Initial scan: xt = "<<xt<<std::endl;
    for (double yt = -20; yt <= 20; yt += 0.5)
    {

      double nll = ComputeNLL(xt, yt);
      if (nll < bestNLL)
      {
        bestNLL = nll;
        best_xt = xt;
        best_yt = yt;
      }
    }
  }

  cout << "\nFine scan\n";
  cout << "xt = " << best_xt
       << " yt = " << best_yt
       << " NLL = " << bestNLL << "\n";

  double fine_xt = best_xt;
  double fine_yt = best_yt;
  double fineNLL = bestNLL;

  const double fineStep = 0.05;
  const int fineN = 20;

  for (int ix = -fineN; ix <= fineN; ix++)
  {
    // std::cout<<"Super fine scan: ix = "<<ix<<std::endl;
    for (int iy = -fineN; iy <= fineN; iy++)
    {

      double xt = best_xt + ix * fineStep;
      double yt = best_yt + iy * fineStep;

      double nll = ComputeNLL(xt, yt);
      if (nll < fineNLL)
      {
        fineNLL = nll;
        fine_xt = xt;
        fine_yt = yt;
      }
    }
  }

  cout << "\nSuper fine scan\n";
  cout << "xt = " << fine_xt
       << " yt = " << fine_yt
       << " NLL = " << fineNLL << "\n";

  g_manual_xt = fine_xt;
  g_manual_yt = fine_yt;
  g_manual_valid = true;

  cout << "\nStored manual minimizer result\n";
  cout << "xt = " << g_manual_xt << "  yt = " << g_manual_yt << endl;

  cout << "\n dNLL (ultra-fine) \n";

  const double ultraStep = 0.005;
  const int ultraN = 20;

  for (int ix = -ultraN; ix <= ultraN; ix++)
  {

    // std::cout<<"Ultra fine scan: ix = "<<ix<<std::endl;
    for (int iy = -ultraN; iy <= ultraN; iy++)
    {

      double xt = fine_xt + ix * ultraStep;
      double yt = fine_yt + iy * ultraStep;

      double dNLL = ComputeNLL(xt, yt) - fineNLL;

      if (abs(dNLL) < 0.001)
      {
        cout << "xt = " << xt
             << " yt = " << yt
             << " dNLL = " << dNLL << "\n";
      }
    }
  }

  cout << "\nBest point:\n";
  cout << "xt = " << fine_xt << "\n";
  cout << "yt = " << fine_yt << "\n";
  cout << "zt = -1028 (fixed)\n";
}

void FitTarget_Weighted()
{
  pairs.clear();

  ifstream in("gamma_gamma_coord_1492624.txt");
  ClusterPair cp;
  while (in >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    pairs.push_back(cp);

  cout << "Loaded " << pairs.size() << " pairs\n";

  // ── Weighted NLL minimisation ────────────────────────────────────
  cout << "\n=== Weighted NLL fit (fixed sigma_theta, sigma_phi) ===\n";

  auto *min_w = ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad");
  ROOT::Math::Functor f_w(&NLL_Weighted, 2);
  min_w->SetFunction(f_w);
  min_w->SetLimitedVariable(0, "xt", 0.0, 0.001, -20.0, 20.0);
  min_w->SetLimitedVariable(1, "yt", 0.0, 0.001, -20.0, 20.0);
  min_w->Minimize();

  const double *xw = min_w->X();
  double NLL_min_w = min_w->MinValue();
  double xt0_w = xw[0];
  double yt0_w = xw[1];

  cout << "xt = " << xt0_w << "\n";
  cout << "yt = " << yt0_w << "\n";
  cout << "NLL_min = " << NLL_min_w << "\n";

  // 1sigma scan
  double sxh_w = 0, sxl_w = 0, syh_w = 0, syl_w = 0;
  double parw[2];

  for (int i = 1; i < 2000; i++)
  {
    parw[0] = xt0_w + i * 0.0005;
    parw[1] = yt0_w;
    if (NLL_Weighted(parw) - NLL_min_w >= 0.5)
    {
      sxh_w = i * 0.0005;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    parw[0] = xt0_w - i * 0.0005;
    parw[1] = yt0_w;
    if (NLL_Weighted(parw) - NLL_min_w >= 0.5)
    {
      sxl_w = i * 0.0005;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    parw[0] = xt0_w;
    parw[1] = yt0_w + i * 0.0005;
    if (NLL_Weighted(parw) - NLL_min_w >= 0.5)
    {
      syh_w = i * 0.0005;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    parw[0] = xt0_w;
    parw[1] = yt0_w - i * 0.0005;
    if (NLL_Weighted(parw) - NLL_min_w >= 0.5)
    {
      syl_w = i * 0.0005;
      break;
    }
  }

  cout << "xt = " << xt0_w << " +" << sxh_w << " -" << sxl_w << "\n";
  cout << "yt = " << yt0_w << " +" << syh_w << " -" << syl_w << "\n";

  double best_xt_w = xt0_w;
  double best_yt_w = yt0_w;
  double best_dNLL_w = 1e99;

  delete min_w;

  const int nBinsX_w = 100, nBinsY_w = 100;
  const double mapRange_w = 100.0;

  // Pointer declared here — outside any if() — so Pass 2-5 below can use it
  TH2D *hNLL_w = new TH2D("hNLL_w", "2D #DeltaNLL (weighted); xt [mm]; yt [mm]",
                          nBinsX_w, -mapRange_w, mapRange_w,
                          nBinsY_w, -mapRange_w, mapRange_w);

  for (int ix = 1; ix <= nBinsX_w; ix++)
  {
    if (ix % 1 == 0 || ix == 1 || ix == nBinsX_w)
      cout << "[hNLL_w fill] " << 100 * ix / nBinsX_w << "%\n";

    double xt_draw_w = hNLL_w->GetXaxis()->GetBinCenter(ix);
    double xt_w = MIRROR ? -xt_draw_w : xt_draw_w;
    for (int iy = 1; iy <= nBinsY_w; iy++)
    {
      double yt_w = hNLL_w->GetYaxis()->GetBinCenter(iy);
      double parw2[2] = {xt_w, yt_w};
      hNLL_w->SetBinContent(ix, iy, NLL_Weighted(parw2));
    }
  }

  if (DRAW_WEIGHTED_WIDE)
  {
    TH2D *hNLL_w_raw = (TH2D *)hNLL_w->Clone("hNLL_w_raw");
    for (int ix = 1; ix <= nBinsX_w; ix++)
    {
      if (ix % 10 == 0 || ix == 1 || ix == nBinsX_w)
        cout << "[hNLL_w_raw negate] " << 100 * ix / nBinsX_w << "%\n";
      for (int iy = 1; iy <= nBinsY_w; iy++)
      {
        double v = hNLL_w_raw->GetBinContent(ix, iy);
        hNLL_w_raw->SetBinContent(ix, iy, v);
      }
    }
    // for (int ix = 1; ix <= nBinsX_w; ix++) {
    //   double xt_draw_w = hNLL_w->GetXaxis()->GetBinCenter(ix);
    //   double xt_w = MIRROR ? -xt_draw_w : xt_draw_w;
    //   for (int iy = 1; iy <= nBinsY_w; iy++) {
    //     double yt_w = hNLL_w->GetYaxis()->GetBinCenter(iy);
    //     double parw2[2] = {xt_w, yt_w};
    //     double nll_w = NLL_Weighted(parw2);
    //     double dNLL_w = nll_w - NLL_min_w;
    //     hNLL_w->SetBinContent(ix, iy, -(nll_w));
    //     if (dNLL_w < abs(best_dNLL_w)) { best_dNLL_w = dNLL_w; best_xt_w = xt_w; best_yt_w = yt_w; }
    //   }
    // }

    double xMin_w = hNLL_w->GetXaxis()->GetBinLowEdge(1);
    double xMax_w = hNLL_w->GetXaxis()->GetBinUpEdge(hNLL_w->GetNbinsX());
    double yMin_w = hNLL_w->GetYaxis()->GetBinLowEdge(1);
    double yMax_w = hNLL_w->GetYaxis()->GetBinUpEdge(hNLL_w->GetNbinsY());

    TCanvas *c_w = new TCanvas("c_w", "Weighted NLL — wide map (raw)", 900, 800);
    gStyle->SetOptStat(0);
    hNLL_w_raw->SetContour(500);
    hNLL_w_raw->Draw("COLZ");

    TLine *lw_min_x = new TLine(-xt0_w, yMin_w, -xt0_w, yMax_w);
    TLine *lw_min_y = new TLine(xMin_w, yt0_w, xMax_w, yt0_w);
    lw_min_x->SetLineColor(kRed);
    lw_min_x->SetLineWidth(1);
    lw_min_x->Draw();
    lw_min_y->SetLineColor(kRed);
    lw_min_y->SetLineWidth(1);
    lw_min_y->Draw();

    TLine *lw_best_x = new TLine(-best_xt_w, yMin_w, -best_xt_w, yMax_w);
    TLine *lw_best_y = new TLine(xMin_w, best_yt_w, xMax_w, best_yt_w);
    lw_best_x->SetLineColor(kGreen + 2);
    lw_best_x->SetLineWidth(1);
    lw_best_x->Draw();
    lw_best_y->SetLineColor(kGreen + 2);
    lw_best_y->SetLineWidth(1);
    lw_best_y->Draw();

    TLine *lw_man_x = nullptr, *lw_man_y = nullptr;
    if (g_manual_valid)
    {
      lw_man_x = new TLine(-g_manual_xt, yMin_w, -g_manual_xt, yMax_w);
      lw_man_y = new TLine(xMin_w, g_manual_yt, xMax_w, g_manual_yt);
      lw_man_x->SetLineColor(kMagenta + 2);
      lw_man_x->SetLineWidth(2);
      lw_man_x->SetLineStyle(2);
      lw_man_x->Draw();
      lw_man_y->SetLineColor(kMagenta + 2);
      lw_man_y->SetLineWidth(2);
      lw_man_y->SetLineStyle(2);
      lw_man_y->Draw();
    }

    TLegend *leg_w = new TLegend(0.15, 0.75, 0.45, 0.90);
    leg_w->SetBorderSize(0);
    leg_w->SetFillStyle(0);
    leg_w->SetTextSize(0.03);
    leg_w->AddEntry(lw_min_x, "Minuit minimum", "l");
    leg_w->AddEntry(lw_best_x, "Grid best point", "l");
    if (g_manual_valid)
      leg_w->AddEntry(lw_man_x, "Manual minimizer", "l");

    TLine *wr1e1 = new TLine(-19.887, 19.161, 30.547, 18.631);
    TLine *wr1e2 = new TLine(30.547, 18.631, 30.158, -21.011);
    TLine *wr1e3 = new TLine(30.158, -21.011, -20.229, -20.478);
    TLine *wr1e4 = new TLine(-20.229, -20.478, -19.887, 19.161);
    for (TLine *l : {wr1e1, wr1e2, wr1e3, wr1e4})
    {
      l->SetLineColor(kOrange + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }
    TLine *wr2e1 = new TLine(-9.817, 9.151, 10.183, 9.151);
    TLine *wr2e2 = new TLine(10.183, 9.151, 10.183, -10.849);
    TLine *wr2e3 = new TLine(10.183, -10.849, -9.817, -10.849);
    TLine *wr2e4 = new TLine(-9.817, -10.849, -9.817, 9.151);
    for (TLine *l : {wr2e1, wr2e2, wr2e3, wr2e4})
    {
      l->SetLineColor(kCyan + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }
    leg_w->AddEntry(wr1e1, "PCB", "l");
    leg_w->AddEntry(wr2e1, "Target", "l");
    leg_w->Draw();

    c_w->Update();
  }

  // Pass 2: get minimum in 3x3 window
  cout << "\n[W Map] Pass 2: robust minimum\n";
  double robustMin_w  = 1e99;
  int    robustBinX_w = 1, robustBinY_w = 1;

  for (int ix = 2; ix <= nBinsX_w-1; ix++) {
    for (int iy = 2; iy <= nBinsY_w-1; iy++) {
      double nbAvg_w = 0.0; int nbN_w = 0;
      for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++) {
          double v = hNLL_w->GetBinContent(ix+dx, iy+dy);
          if (v > 1e11) continue;
          nbAvg_w += v; nbN_w++;
        }
      if (nbN_w < 5) continue;
      nbAvg_w /= nbN_w;
      if (nbAvg_w < robustMin_w) {
        robustMin_w  = nbAvg_w;
        robustBinX_w = ix;
        robustBinY_w = iy;
      }
    }
  }

  double robust_xt_draw_w = hNLL_w->GetXaxis()->GetBinCenter(robustBinX_w);
  double robust_yt_w      = hNLL_w->GetYaxis()->GetBinCenter(robustBinY_w);
  double NLL_robustBin_w  = hNLL_w->GetBinContent(robustBinX_w, robustBinY_w);

  cout << "[W] Robust min at xt_draw = " << robust_xt_draw_w
       << "  yt = " << robust_yt_w << " with value " <<  NLL_robustBin_w << "\n";

  // Pass 3: convert to ΔNLL

  TH2D *hdNLL_w = (TH2D *)hNLL_w->Clone("hdNLLL_w");

  for (int ix = 1; ix <= nBinsX_w; ix++)
    for (int iy = 1; iy <= nBinsY_w; iy++) {
      double v = hNLL_w->GetBinContent(ix, iy);
      hdNLL_w->SetBinContent(ix, iy, v > 1e11 ? 1e12 : v - NLL_robustBin_w);
      cout << "[W] Pass 3: setting dNLL histo value at X = " << ix << " Y = " << iy << " to " << v - NLL_robustBin_w << "\n";
    }

  // Pass 4: weighted centroid
  cout << "\n[W Map] Pass 4: centroid\n";
  double sum_w_wm = 0, sum_wx_wm = 0, sum_wy_wm = 0;
  const double threshold_w = 2000.0;

  for (int ix = 1; ix <= nBinsX_w; ix++)
    for (int iy = 1; iy <= nBinsY_w; iy++) {
      double dv = hdNLL_w->GetBinContent(ix, iy);
      //cout << "dNLL : " << dv << "\n";
      if (dv > threshold_w || dv > 1e11) continue;
      cout << "[W] Pass 4: Found dNLL less than threshold = " << threshold_w << " with value " << dv << "\n";
      // Changing from exp(-dv) to exp (dv) because we have positive values of NLL in this case so I'm flipping the sign
      //double ww = exp(-dv);
      double ww = exp(dv);
      cout << "[W] Pass 4: exp (dv) = " << ww << "\n";
      sum_w_wm  += ww;
      sum_wx_wm += ww * hNLL_w->GetXaxis()->GetBinCenter(ix);
      sum_wy_wm += ww * hNLL_w->GetYaxis()->GetBinCenter(iy);
    }

  double centroid_xt_draw_w = (sum_w_wm > 0) ? sum_wx_wm/sum_w_wm : robust_xt_draw_w;
  double centroid_yt_w      = (sum_w_wm > 0) ? sum_wy_wm/sum_w_wm : robust_yt_w;
  double centroid_xt_phys_w = -centroid_xt_draw_w;

  cout << "[W] Centroid xt (display)  = " << centroid_xt_draw_w << "\n";
  cout << "[W] Centroid xt (physical) = " << centroid_xt_phys_w << "\n";
  cout << "[W] Centroid yt            = " << centroid_yt_w      << "\n";

  // Pass 5: reanchor to centroid
  cout << "\n[W Map] Pass 5: reanchoring\n";
  double par_cen_w[2]  = {centroid_xt_phys_w, centroid_yt_w};
  double NLL_cen_w     = NLL_Weighted(par_cen_w);
  double dNLL_cen_w    = NLL_cen_w - NLL_robustBin_w;

  cout << "[W] NLL at centroid    = " << NLL_cen_w    << "\n";
  cout << "[W] NLL at map minimum = " << NLL_robustBin_w << "\n";
  cout << "[W] Centroid offset    = " << dNLL_cen_w   << "\n";

  for (int ix = 1; ix <= nBinsX_w; ix++)
    for (int iy = 1; iy <= nBinsY_w; iy++) {
      double v = hdNLL_w->GetBinContent(ix, iy);
      if (v > 1e11) continue;
      hdNLL_w->SetBinContent(ix, iy, v - dNLL_cen_w);
    }

  double actualMax_w = 0;
  for (int ix = 1; ix <= nBinsX_w; ix++)
    for (int iy = 1; iy <= nBinsY_w; iy++) {
      double v = hdNLL_w->GetBinContent(ix, iy);
      if (v > 1e11) continue;
      if (v > actualMax_w) actualMax_w = v;
    }

  cout << "[W] Actual max ΔNLL = " << actualMax_w << "\n";

  //hdNLL_w->SetMinimum(-0.1 * actualMax_w);
  //hdNLL_w->SetMaximum(actualMax_w);

  // centroid_xt_draw_w = 0, centroid_yt_w = 0, centroid_xt_phys_w = 0;
  // NLL_robustBin_w = 0;
  // dNLL_cen_w = 0;
  // double actualMax_w = 0;
  double levels_w[3] = {1.15, 3.09, 5.92};

  if (DRAW_WEIGHTED_MAP2)
  {

    // // Pass 2: use Minuit result as anchor — robust for weighted NLL
    // // The robust neighbourhood finder breaks for NLL_Weighted because
    // // the scale is ~4e6, not ~-225000, so we anchor to the known minimum
    // double par_w_min[2] = {xt0_w, yt0_w};
    // NLL_robustBin_w = NLL_Weighted(par_w_min);

    // cout << "[W] NLL at Minuit minimum = " << NLL_robustBin_w << "\n";
    // cout << "[W] Minuit position: xt_phys = " << xt0_w << "  yt = " << yt0_w << "\n";

    // // Pass 3: convert to ΔNLL relative to Minuit minimum
    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double v = hNLL_w->GetBinContent(ix, iy);
    //     hNLL_w->SetBinContent(ix, iy, v > 1e11 ? 1e12 : v - NLL_robustBin_w);
    //   }

    // // Pass 4: find the actual map minimum after subtraction
    // // and use it to set a sensible threshold for the centroid
    // double mapMin_w = 1e99;
    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double v = hNLL_w->GetBinContent(ix, iy);
    //     if (v > 1e11)
    //       continue;
    //     if (v < mapMin_w)
    //       mapMin_w = v;
    //   }

    // cout << "[W] Map minimum after subtraction = " << mapMin_w << "\n";

    // // threshold: include bins within 0.5% of the NLL range above the map minimum
    // // For NLL_Weighted the landscape is steeper so use a wider threshold
    // // expressed as a fraction of the total NLL variation
    // double mapMax_raw_w = 0;
    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double v = hNLL_w->GetBinContent(ix, iy);
    //     if (v > 1e11)
    //       continue;
    //     if (v > mapMax_raw_w)
    //       mapMax_raw_w = v;
    //   }

    // // use fixed ΔNLL thresholds — same as for NLL_Gaussian maps
    // // but note NLL_Weighted values are on a chi2 scale directly
    // // so Wilks still applies: 1sigma contour is at ΔNLL=0.5 per parameter
    // // The centroid threshold needs to be wider to catch the region
    // double threshold_w = mapMin_w + 0.01 * (mapMax_raw_w - mapMin_w);
    // // cap at 50 to avoid including the whole flat map
    // if (threshold_w > 50.0)
    //   threshold_w = 50.0;
    // if (threshold_w < 1.0)
    //   threshold_w = 1.0;

    // cout << "[W] Centroid threshold = " << threshold_w << "\n";

    // double sum_w_wm = 0, sum_wx_wm = 0, sum_wy_wm = 0;
    // int nCentroidBins_w = 0;

    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double dv = hNLL_w->GetBinContent(ix, iy);
    //     if (dv > threshold_w || dv > 1e11)
    //       continue;
    //     double ww = exp(-dv / threshold_w); // normalise exponent to threshold
    //     sum_w_wm += ww;
    //     sum_wx_wm += ww * hNLL_w->GetXaxis()->GetBinCenter(ix);
    //     sum_wy_wm += ww * hNLL_w->GetYaxis()->GetBinCenter(iy);
    //     nCentroidBins_w++;
    //   }

    // //double centroid_xt_draw_w, centroid_yt_w;

    // if (sum_w_wm > 0)
    // {
    //   centroid_xt_draw_w = sum_wx_wm / sum_w_wm;
    //   centroid_yt_w = sum_wy_wm / sum_w_wm;
    // }
    // else
    // {
    //   // fallback to Minuit position in display coordinates
    //   centroid_xt_draw_w = -xt0_w;
    //   centroid_yt_w = yt0_w;
    //   cout << "[W] WARNING: centroid fallback to Minuit position\n";
    // }

    // centroid_xt_phys_w = -centroid_xt_draw_w;

    // cout << "[W] Centroid from " << nCentroidBins_w << " bins\n";
    // cout << "[W] Centroid xt (display)  = " << centroid_xt_draw_w << "\n";
    // cout << "[W] Centroid xt (physical) = " << centroid_xt_phys_w << "\n";
    // cout << "[W] Centroid yt            = " << centroid_yt_w << "\n";

    // // Pass 5: reanchor to centroid
    // double par_cen_w[2] = {centroid_xt_phys_w, centroid_yt_w};
    // double NLL_cen_w = NLL_Weighted(par_cen_w);
    // dNLL_cen_w = NLL_cen_w - NLL_robustBin_w;

    // cout << "[W] NLL at centroid    = " << NLL_cen_w << "\n";
    // cout << "[W] NLL at anchor      = " << NLL_robustBin_w << "\n";
    // cout << "[W] Centroid offset    = " << dNLL_cen_w << "\n";

    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double v = hNLL_w->GetBinContent(ix, iy);
    //     if (v > 1e11)
    //       continue;
    //     hNLL_w->SetBinContent(ix, iy, v - dNLL_cen_w);
    //   }

    // actualMax_w = 0;
    // for (int ix = 1; ix <= nBinsX_w; ix++)
    //   for (int iy = 1; iy <= nBinsY_w; iy++)
    //   {
    //     double v = hNLL_w->GetBinContent(ix, iy);
    //     if (v > 1e11)
    //       continue;
    //     if (v > actualMax_w)
    //       actualMax_w = v;
    //   }

    // cout << "[W] Actual max ΔNLL = " << actualMax_w << "\n";

    // // for NLL_Weighted the contour levels are still at 1.15, 3.09, 5.92
    // // because Wilks theorem applies regardless of the NLL formula
    // // BUT the scale is different — clip tightly so the minimum region is visible
    // // double clipMax_w = min(actualMax_w, 20.0);   // never show more than 20 units above centroid
    // double clipMax_w = std::min(actualMax_w, 20.0);
    // hNLL_w->SetMinimum(-0.5);
    // hNLL_w->SetMaximum(clipMax_w);

    TH2D *hCont_w = (TH2D *)hdNLL_w->Clone("hCont_w");
    double levels_w[3] = {1.15, 3.09, 5.92};
    hCont_w->SetContour(3, levels_w);

    TCanvas *c_w2p = new TCanvas("c_w2p", "Weighted NLL — wide map", 900, 800);
    gStyle->SetOptStat(0);
    hdNLL_w->Draw("COLZ");
    hCont_w->SetLineWidth(2);
    hCont_w->SetLineColor(kBlack);
    hCont_w->Draw("CONT3 SAME");

    double xMin_w = hNLL_w->GetXaxis()->GetXmin();
    double xMax_w = hNLL_w->GetXaxis()->GetXmax();
    double yMin_w = hNLL_w->GetYaxis()->GetXmin();
    double yMax_w = hNLL_w->GetYaxis()->GetXmax();

    TLine *lw_cen_x = new TLine(centroid_xt_draw_w, yMin_w, centroid_xt_draw_w, yMax_w);
    TLine *lw_cen_y = new TLine(xMin_w, centroid_yt_w, xMax_w, centroid_yt_w);
    lw_cen_x->SetLineColor(kBlue + 1);
    lw_cen_x->SetLineWidth(2);
    lw_cen_x->Draw();
    lw_cen_y->SetLineColor(kBlue + 1);
    lw_cen_y->SetLineWidth(2);
    lw_cen_y->Draw();

    TLine *lw_min_x = new TLine(-xt0_w, yMin_w, -xt0_w, yMax_w);
    TLine *lw_min_y = new TLine(xMin_w, yt0_w, xMax_w, yt0_w);
    lw_min_x->SetLineColor(kRed);
    lw_min_x->SetLineWidth(2);
    lw_min_x->Draw();
    lw_min_y->SetLineColor(kRed);
    lw_min_y->SetLineWidth(2);
    lw_min_y->Draw();

    if (g_manual_valid)
    {
      TLine *lw_man_x = new TLine(-g_manual_xt, yMin_w, -g_manual_xt, yMax_w);
      TLine *lw_man_y = new TLine(xMin_w, g_manual_yt, xMax_w, g_manual_yt);
      lw_man_x->SetLineColor(kMagenta + 2);
      lw_man_x->SetLineWidth(2);
      lw_man_x->SetLineStyle(2);
      lw_man_x->Draw();
      lw_man_y->SetLineColor(kMagenta + 2);
      lw_man_y->SetLineWidth(2);
      lw_man_y->SetLineStyle(2);
      lw_man_y->Draw();
    }

    // rectangles
    TLine *wr1e1 = new TLine(-19.887, 19.161, 30.547, 18.631);
    TLine *wr1e2 = new TLine(30.547, 18.631, 30.158, -21.011);
    TLine *wr1e3 = new TLine(30.158, -21.011, -20.229, -20.478);
    TLine *wr1e4 = new TLine(-20.229, -20.478, -19.887, 19.161);
    for (TLine *l : {wr1e1, wr1e2, wr1e3, wr1e4})
    {
      l->SetLineColor(kOrange + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    TLine *wr2e1 = new TLine(-9.817, 9.151, 10.183, 9.151);
    TLine *wr2e2 = new TLine(10.183, 9.151, 10.183, -10.849);
    TLine *wr2e3 = new TLine(10.183, -10.849, -9.817, -10.849);
    TLine *wr2e4 = new TLine(-9.817, -10.849, -9.817, 9.151);
    for (TLine *l : {wr2e1, wr2e2, wr2e3, wr2e4})
    {
      l->SetLineColor(kCyan + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    TLine *wl_1s = new TLine(0, 0, 0, 0);
    wl_1s->SetLineColor(kBlack);
    wl_1s->SetLineWidth(2);
    TLine *wl_2s = new TLine(0, 0, 0, 0);
    wl_2s->SetLineColor(kBlack);
    wl_2s->SetLineWidth(2);
    TLine *wl_3s = new TLine(0, 0, 0, 0);
    wl_3s->SetLineColor(kBlack);
    wl_3s->SetLineWidth(2);

    TLegend *leg_w = new TLegend(0.12, 0.60, 0.50, 0.90);
    leg_w->SetBorderSize(0);
    leg_w->SetFillStyle(0);
    leg_w->SetTextSize(0.03);
    leg_w->AddEntry(lw_cen_x, "Weighted centroid", "l");
    leg_w->AddEntry(lw_min_x, "Minuit minimum", "l");
    leg_w->AddEntry(wl_1s, "1#sigma (68.3%)", "l");
    leg_w->AddEntry(wl_2s, "2#sigma (95.4%)", "l");
    leg_w->AddEntry(wl_3s, "3#sigma (99.7%)", "l");
    leg_w->AddEntry(wr1e1, "PCB", "l");
    leg_w->AddEntry(wr2e1, "Target", "l");
    leg_w->Draw();

    c_w2p->Update();

    // ── Second map (ΔNLL, centroid-anchored, same range as hNLL2) ───
    // This is the "proper" second map equivalent for NLL_Weighted,
    // identical to hNLL2 but using NLL_Weighted. We reuse the already
    // computed centroid and robust minimum from the wide map above.

    const int nBinsX_w2 = 100;
    const int nBinsY_w2 = 100;

    TH2D *hNLL_w2 = new TH2D("hNLL_w2",
                             "2D #DeltaNLL (weighted, centroid); xt [mm]; yt [mm]",
                             nBinsX_w2, -mapRange_w, mapRange_w,
                             nBinsY_w2, -mapRange_w, mapRange_w);

    cout << "\n[W Map2] Filling second map\n";
    for (int ix = 1; ix <= nBinsX_w2; ix++)
    {
      if (ix % 10 == 0 || ix == 1 || ix == nBinsX_w2)
        cout << "[W Map2] " << 100 * ix / nBinsX_w2 << "%\n";

      double xt_draw_w2 = hNLL_w2->GetXaxis()->GetBinCenter(ix);
      double xt_w2 = MIRROR ? -xt_draw_w2 : xt_draw_w2;

      for (int iy = 1; iy <= nBinsY_w2; iy++)
      {
        double yt_w2 = hNLL_w2->GetYaxis()->GetBinCenter(iy);
        double parw3[2] = {xt_w2, yt_w2};
        double nll_w2 = NLL_Weighted(parw3);
        double dNLL_w2 = (nll_w2 > 1e11) ? 1e12 : (nll_w2 - NLL_robustBin_w - dNLL_cen_w);
        hNLL_w2->SetBinContent(ix, iy, dNLL_w2);
      }
    }

    hNLL_w2->SetMinimum(-0.1 * actualMax_w);
    hNLL_w2->SetMaximum(actualMax_w);

    TH2D *hCont_w2 = (TH2D *)hNLL_w2->Clone("hCont_w2");
    hCont_w2->SetContour(3, levels_w);

    TCanvas *c_w2 = new TCanvas("c_w2", "Weighted NLL — second map", 900, 800);
    gStyle->SetOptStat(0);
    hNLL_w2->Draw("COLZ");
    hCont_w2->SetLineWidth(2);
    hCont_w2->SetLineColor(kBlack);
    hCont_w2->Draw("CONT3 SAME");

    double xMin_w2 = hNLL_w2->GetXaxis()->GetXmin();
    double xMax_w2 = hNLL_w2->GetXaxis()->GetXmax();
    double yMin_w2 = hNLL_w2->GetYaxis()->GetXmin();
    double yMax_w2 = hNLL_w2->GetYaxis()->GetXmax();

    TLine *lw2_cen_x = new TLine(centroid_xt_draw_w, yMin_w2, centroid_xt_draw_w, yMax_w2);
    TLine *lw2_cen_y = new TLine(xMin_w2, centroid_yt_w, xMax_w2, centroid_yt_w);
    lw2_cen_x->SetLineColor(kBlue + 1);
    lw2_cen_x->SetLineWidth(2);
    lw2_cen_x->Draw();
    lw2_cen_y->SetLineColor(kBlue + 1);
    lw2_cen_y->SetLineWidth(2);
    lw2_cen_y->Draw();

    TLine *lw2_min_x = new TLine(-xt0_w, yMin_w2, -xt0_w, yMax_w2);
    TLine *lw2_min_y = new TLine(xMin_w2, yt0_w, xMax_w2, yt0_w);
    lw2_min_x->SetLineColor(kRed);
    lw2_min_x->SetLineWidth(2);
    lw2_min_x->Draw();
    lw2_min_y->SetLineColor(kRed);
    lw2_min_y->SetLineWidth(2);
    lw2_min_y->Draw();

    if (g_manual_valid)
    {
      TLine *lw2_man_x = new TLine(-g_manual_xt, yMin_w2, -g_manual_xt, yMax_w2);
      TLine *lw2_man_y = new TLine(xMin_w2, g_manual_yt, xMax_w2, g_manual_yt);
      lw2_man_x->SetLineColor(kMagenta + 2);
      lw2_man_x->SetLineWidth(2);
      lw2_man_x->SetLineStyle(2);
      lw2_man_x->Draw();
      lw2_man_y->SetLineColor(kMagenta + 2);
      lw2_man_y->SetLineWidth(2);
      lw2_man_y->SetLineStyle(2);
      lw2_man_y->Draw();
    }

    TLine *w2r1e1 = new TLine(-19.887, 19.161, 30.547, 18.631);
    TLine *w2r1e2 = new TLine(30.547, 18.631, 30.158, -21.011);
    TLine *w2r1e3 = new TLine(30.158, -21.011, -20.229, -20.478);
    TLine *w2r1e4 = new TLine(-20.229, -20.478, -19.887, 19.161);
    for (TLine *l : {w2r1e1, w2r1e2, w2r1e3, w2r1e4})
    {
      l->SetLineColor(kOrange + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    TLine *w2r2e1 = new TLine(-9.817, 9.151, 10.183, 9.151);
    TLine *w2r2e2 = new TLine(10.183, 9.151, 10.183, -10.849);
    TLine *w2r2e3 = new TLine(10.183, -10.849, -9.817, -10.849);
    TLine *w2r2e4 = new TLine(-9.817, -10.849, -9.817, 9.151);
    for (TLine *l : {w2r2e1, w2r2e2, w2r2e3, w2r2e4})
    {
      l->SetLineColor(kCyan + 2);
      l->SetLineWidth(2);
      l->SetLineStyle(2);
      l->Draw();
    }

    TLine *wl2_1s = new TLine(0, 0, 0, 0);
    wl2_1s->SetLineColor(kBlack);
    wl2_1s->SetLineWidth(2);
    TLine *wl2_2s = new TLine(0, 0, 0, 0);
    wl2_2s->SetLineColor(kBlack);
    wl2_2s->SetLineWidth(2);
    TLine *wl2_3s = new TLine(0, 0, 0, 0);
    wl2_3s->SetLineColor(kBlack);
    wl2_3s->SetLineWidth(2);

    TLegend *leg_w2 = new TLegend(0.12, 0.60, 0.50, 0.90);
    leg_w2->SetBorderSize(0);
    leg_w2->SetFillStyle(0);
    leg_w2->SetTextSize(0.03);
    leg_w2->AddEntry(lw2_cen_x, "Weighted centroid", "l");
    leg_w2->AddEntry(lw2_min_x, "Minuit minimum", "l");
    leg_w2->AddEntry(wl2_1s, "1#sigma (68.3%)", "l");
    leg_w2->AddEntry(wl2_2s, "2#sigma (95.4%)", "l");
    leg_w2->AddEntry(wl2_3s, "3#sigma (99.7%)", "l");
    leg_w2->AddEntry(w2r1e1, "PCB", "l");
    leg_w2->AddEntry(w2r2e1, "Target", "l");
    leg_w2->Draw();

    c_w2->Update();
  }
  // ── Zoomed map ───────────────────────────────────────────────────
  const double zoomRange_w = 2.0;
  const int nBinsZoom_w = 200;
  if (DRAW_WEIGHTED_ZOOM)
  {
    TH2D *hZoom_w = new TH2D("hZoom_w",
                             "2D #DeltaNLL zoomed (weighted); xt [mm]; yt [mm]",
                             nBinsZoom_w,
                             centroid_xt_draw_w - zoomRange_w,
                             centroid_xt_draw_w + zoomRange_w,
                             nBinsZoom_w,
                             centroid_yt_w - zoomRange_w,
                             centroid_yt_w + zoomRange_w);

    cout << "\n[W Zoom] Filling\n";
    for (int ix = 1; ix <= nBinsZoom_w; ix++)
    {
      if (ix % 20 == 0 || ix == 1 || ix == nBinsZoom_w)
        cout << "[W Zoom] " << 100 * ix / nBinsZoom_w << "%\n";

      double xt_draw_wz = hZoom_w->GetXaxis()->GetBinCenter(ix);
      double xt_wz = MIRROR ? -xt_draw_wz : xt_draw_wz;

      for (int iy = 1; iy <= nBinsZoom_w; iy++)
      {
        double yt_wz = hZoom_w->GetYaxis()->GetBinCenter(iy);
        double parwz[2] = {xt_wz, yt_wz};
        double nll_wz = NLL_Weighted(parwz);
        double dNLL_wz = (nll_wz > 1e11) ? 1e12 : (nll_wz - NLL_robustBin_w - dNLL_cen_w);
        hZoom_w->SetBinContent(ix, iy, dNLL_wz);
      }
    }

    // reanchor zoom to its own minimum
    double zoomMin_w = 1e99;
    for (int ix = 1; ix <= nBinsZoom_w; ix++)
      for (int iy = 1; iy <= nBinsZoom_w; iy++)
      {
        double v = hZoom_w->GetBinContent(ix, iy);
        if (v < 1e11 && v < zoomMin_w)
          zoomMin_w = v;
      }

    cout << "[W Zoom] min ΔNLL = " << zoomMin_w << "\n";

    for (int ix = 1; ix <= nBinsZoom_w; ix++)
      for (int iy = 1; iy <= nBinsZoom_w; iy++)
      {
        double v = hZoom_w->GetBinContent(ix, iy);
        if (v > 1e11)
          continue;
        hZoom_w->SetBinContent(ix, iy, v - zoomMin_w);
      }

    hZoom_w->SetMinimum(-0.5);
    hZoom_w->SetMaximum(6.5);

    TH2D *hZoomCont_w = (TH2D *)hZoom_w->Clone("hZoomCont_w");
    hZoomCont_w->SetContour(3, levels_w);

    TCanvas *c_w3 = new TCanvas("c_w3", "Weighted NLL — zoomed", 900, 800);
    gStyle->SetOptStat(0);
    hZoom_w->Draw("COLZ");
    hZoomCont_w->SetLineWidth(2);
    hZoomCont_w->SetLineColor(kBlack);
    hZoomCont_w->Draw("CONT3 SAME");

    double xMinZ_w = hZoom_w->GetXaxis()->GetXmin();
    double xMaxZ_w = hZoom_w->GetXaxis()->GetXmax();
    double yMinZ_w = hZoom_w->GetYaxis()->GetXmin();
    double yMaxZ_w = hZoom_w->GetYaxis()->GetXmax();

    TLine *lwz_cen_x = new TLine(centroid_xt_draw_w, yMinZ_w, centroid_xt_draw_w, yMaxZ_w);
    TLine *lwz_cen_y = new TLine(xMinZ_w, centroid_yt_w, xMaxZ_w, centroid_yt_w);
    lwz_cen_x->SetLineColor(kBlue + 1);
    lwz_cen_x->SetLineWidth(2);
    lwz_cen_x->Draw();
    lwz_cen_y->SetLineColor(kBlue + 1);
    lwz_cen_y->SetLineWidth(2);
    lwz_cen_y->Draw();

    TLine *lwz_min_x = new TLine(-xt0_w, yMinZ_w, -xt0_w, yMaxZ_w);
    TLine *lwz_min_y = new TLine(xMinZ_w, yt0_w, xMaxZ_w, yt0_w);
    lwz_min_x->SetLineColor(kRed);
    lwz_min_x->SetLineWidth(2);
    lwz_min_y->SetLineColor(kRed);
    lwz_min_y->SetLineWidth(2);
    if (-xt0_w > xMinZ_w && -xt0_w < xMaxZ_w)
      lwz_min_x->Draw();
    if (yt0_w > yMinZ_w && yt0_w < yMaxZ_w)
      lwz_min_y->Draw();

    if (g_manual_valid)
    {
      TLine *lwz_man_x = new TLine(-g_manual_xt, yMinZ_w, -g_manual_xt, yMaxZ_w);
      TLine *lwz_man_y = new TLine(xMinZ_w, g_manual_yt, xMaxZ_w, g_manual_yt);
      lwz_man_x->SetLineColor(kMagenta + 2);
      lwz_man_x->SetLineWidth(2);
      lwz_man_x->SetLineStyle(2);
      lwz_man_y->SetLineColor(kMagenta + 2);
      lwz_man_y->SetLineWidth(2);
      lwz_man_y->SetLineStyle(2);
      if (-g_manual_xt > xMinZ_w && -g_manual_xt < xMaxZ_w)
        lwz_man_x->Draw();
      if (g_manual_yt > yMinZ_w && g_manual_yt < yMaxZ_w)
        lwz_man_y->Draw();
    }

    TLine *wlz_1s = new TLine(0, 0, 0, 0);
    wlz_1s->SetLineColor(kBlack);
    wlz_1s->SetLineWidth(2);
    TLine *wlz_2s = new TLine(0, 0, 0, 0);
    wlz_2s->SetLineColor(kBlack);
    wlz_2s->SetLineWidth(2);
    TLine *wlz_3s = new TLine(0, 0, 0, 0);
    wlz_3s->SetLineColor(kBlack);
    wlz_3s->SetLineWidth(2);

    TLegend *legz_w = new TLegend(0.12, 0.65, 0.50, 0.90);
    legz_w->SetBorderSize(0);
    legz_w->SetFillStyle(0);
    legz_w->SetTextSize(0.03);
    legz_w->AddEntry(lwz_cen_x, "Weighted centroid", "l");
    legz_w->AddEntry(lwz_min_x, "Minuit minimum", "l");
    legz_w->AddEntry(wlz_1s, "1#sigma (68.3%)", "l");
    legz_w->AddEntry(wlz_2s, "2#sigma (95.4%)", "l");
    legz_w->AddEntry(wlz_3s, "3#sigma (99.7%)", "l");
    legz_w->Draw();

    c_w3->Update();
  }
  cout << "\n=== FINAL RESULT (weighted NLL, centroid) ===\n";
  cout << "xt = " << centroid_xt_phys_w << " mm\n";
  cout << "yt = " << centroid_yt_w << " mm\n";
}

void FitTarget_OpeningAngle()
{
  pairs.clear();

  ifstream in("gamma_gamma_coord_1492624.txt");
  ClusterPair cp;
  while (in >> cp.e1 >> cp.x1 >> cp.y1 >> cp.z1 >> cp.e2 >> cp.x2 >> cp.y2 >> cp.z2)
    pairs.push_back(cp);

  cout << "Loaded " << pairs.size() << " pairs\n";

  // ── Minuit minimisation ──────────────────────────────────────────
  auto *min = ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad");

  ROOT::Math::Functor f(&NLL_OpeningAngle, 2);
  min->SetFunction(f);

  min->SetLimitedVariable(0, "xt", 0.0, 0.001, -100.0, 100.0);
  min->SetLimitedVariable(1, "yt", 0.0, 0.001, -100.0, 100.0);

  min->Minimize();

  const double *x = min->X();
  double NLL_min_oa = min->MinValue();

  double xt0_oa = x[0];
  double yt0_oa = x[1];

  cout << "\n=== Opening-angle NLL fit ===\n";
  cout << "xt = " << xt0_oa << "\n";
  cout << "yt = " << yt0_oa << "\n";
  cout << "NLL_min = " << NLL_min_oa << "\n";

  // ── 1σ uncertainties from ΔNLL = 0.5 ────────────────────────────
  double sigma_xt_low = 0, sigma_xt_high = 0;
  double sigma_yt_low = 0, sigma_yt_high = 0;

  const double scanStep = 0.0005;
  const double targetDelta = 0.5;
  double par[2];

  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0_oa + i * scanStep;
    par[1] = yt0_oa;
    if (NLL_OpeningAngle(par) - NLL_min_oa >= targetDelta)
    {
      sigma_xt_high = i * scanStep;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0_oa - i * scanStep;
    par[1] = yt0_oa;
    if (NLL_OpeningAngle(par) - NLL_min_oa >= targetDelta)
    {
      sigma_xt_low = i * scanStep;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0_oa;
    par[1] = yt0_oa + i * scanStep;
    if (NLL_OpeningAngle(par) - NLL_min_oa >= targetDelta)
    {
      sigma_yt_high = i * scanStep;
      break;
    }
  }
  for (int i = 1; i < 2000; i++)
  {
    par[0] = xt0_oa;
    par[1] = yt0_oa - i * scanStep;
    if (NLL_OpeningAngle(par) - NLL_min_oa >= targetDelta)
    {
      sigma_yt_low = i * scanStep;
      break;
    }
  }

  cout << "\n=== 1sigma uncertainties (opening angle) ===\n";
  cout << "xt = " << xt0_oa
       << " +" << sigma_xt_high << " -" << sigma_xt_low << "\n";
  cout << "yt = " << yt0_oa
       << " +" << sigma_yt_high << " -" << sigma_yt_low << "\n";

  // ── Wide map ─────────────────────────────────────────────────────
  const int nBinsX_oa = 100;
  const int nBinsY_oa = 100;
  const double mapRange_oa = 100.0;

  TH2D *hNLL_oa = new TH2D("hNLL_oa",
                           "2D #DeltaNLL (opening angle); xt [mm]; yt [mm]",
                           nBinsX_oa, -mapRange_oa, mapRange_oa,
                           nBinsY_oa, -mapRange_oa, mapRange_oa);

  cout << "\n[OA Map] Pass 1: filling\n";
  for (int ix = 1; ix <= nBinsX_oa; ix++)
  {
    if (ix % 10 == 0 || ix == 1 || ix == nBinsX_oa)
      cout << "[OA Pass1] " << 100 * ix / nBinsX_oa << "%\n";

    double xt_draw = hNLL_oa->GetXaxis()->GetBinCenter(ix);
    double xt = MIRROR ? -xt_draw : xt_draw;

    for (int iy = 1; iy <= nBinsY_oa; iy++)
    {
      double yt = hNLL_oa->GetYaxis()->GetBinCenter(iy);
      double par2[2] = {xt, yt};
      hNLL_oa->SetBinContent(ix, iy, NLL_OpeningAngle(par2));
    }
  }

  // Pass 2: robust minimum
  // double robustMin_oa = 1e99;
  // int robustBinX_oa = 1, robustBinY_oa = 1;

  // for (int ix = 2; ix <= nBinsX_oa - 1; ix++)
  // {
  //   for (int iy = 2; iy <= nBinsY_oa - 1; iy++)
  //   {
  //     double nbAvg = 0.0;
  //     int nbN = 0;
  //     for (int dx = -1; dx <= 1; dx++)
  //       for (int dy = -1; dy <= 1; dy++)
  //       {
  //         double v = hNLL_oa->GetBinContent(ix + dx, iy + dy);
  //         if (v > 1e11)
  //           continue;
  //         nbAvg += v;
  //         nbN++;
  //       }
  //     if (nbN < 5)
  //       continue;
  //     nbAvg /= nbN;
  //     if (nbAvg < robustMin_oa)
  //     {
  //       robustMin_oa = nbAvg;
  //       robustBinX_oa = ix;
  //       robustBinY_oa = iy;
  //     }
  //   }
  // }

  // double robust_xt_draw_oa = hNLL_oa->GetXaxis()->GetBinCenter(robustBinX_oa);
  // double robust_yt_oa = hNLL_oa->GetYaxis()->GetBinCenter(robustBinY_oa);
  // double NLL_robustBin_oa = hNLL_oa->GetBinContent(robustBinX_oa, robustBinY_oa);

  // cout << "[OA] Robust min at xt_draw = " << robust_xt_draw_oa
  //      << "  yt = " << robust_yt_oa << "\n";

  // // Pass 3: convert to ΔNLL
  // for (int ix = 1; ix <= nBinsX_oa; ix++)
  //   for (int iy = 1; iy <= nBinsY_oa; iy++)
  //   {
  //     double v = hNLL_oa->GetBinContent(ix, iy);
  //     //hNLL_oa->SetBinContent(ix, iy, v > 1e11 ? 1e12 : v - NLL_robustBin_oa);
  //   }

  // // Pass 4: weighted centroid
  // double sum_w_oa = 0, sum_wx_oa = 0, sum_wy_oa = 0;
  // const double threshold_oa = 2.0;

  // for (int ix = 1; ix <= nBinsX_oa; ix++)
  //   for (int iy = 1; iy <= nBinsY_oa; iy++)
  //   {
  //     double dv = hNLL_oa->GetBinContent(ix, iy);
  //     if (dv > threshold_oa || dv > 1e11)q
  //       continue;
  //     double w = exp(-dv);
  //     sum_w_oa += w;
  //     sum_wx_oa += w * hNLL_oa->GetXaxis()->GetBinCenter(ix);
  //     sum_wy_oa += w * hNLL_oa->GetYaxis()->GetBinCenter(iy);
  //   }

  // double centroid_xt_draw_oa = (sum_w_oa > 0) ? sum_wx_oa / sum_w_oa : robust_xt_draw_oa;
  // double centroid_yt_oa = (sum_w_oa > 0) ? sum_wy_oa / sum_w_oa : robust_yt_oa;
  // double centroid_xt_phys_oa = -centroid_xt_draw_oa;

  // cout << "[OA] Centroid xt (display) = " << centroid_xt_draw_oa << "\n";
  // cout << "[OA] Centroid xt (physical)= " << centroid_xt_phys_oa << "\n";
  // cout << "[OA] Centroid yt           = " << centroid_yt_oa << "\n";

  // // Pass 5: reanchor to centroid
  // double par_cen_oa[2] = {centroid_xt_phys_oa, centroid_yt_oa};
  // double NLL_cen_oa = NLL_OpeningAngle(par_cen_oa);
  // double dNLL_cen_oa = NLL_cen_oa - NLL_robustBin_oa;

  // for (int ix = 1; ix <= nBinsX_oa; ix++)
  //   for (int iy = 1; iy <= nBinsY_oa; iy++)
  //   {
  //     double v = hNLL_oa->GetBinContent(ix, iy);
  //     if (v > 1e11)
  //       continue;
  //    // hNLL_oa->SetBinContent(ix, iy, v - dNLL_cen_oa);
  //   }

  // double actualMax_oa = 0;
  // for (int ix = 1; ix <= nBinsX_oa; ix++)
  //   for (int iy = 1; iy <= nBinsY_oa; iy++)
  //   {
  //     double v = hNLL_oa->GetBinContent(ix, iy);
  //     if (v > 1e11)
  //       continue;
  //     if (v > actualMax_oa)
  //       actualMax_oa = v;
  //   }

  // //hNLL_oa->SetMinimum(-0.1 * actualMax_oa);
  // //hNLL_oa->SetMaximum(actualMax_oa);

  TH2D *hCont_oa = (TH2D *)hNLL_oa->Clone("hCont_oa");
  double levels_oa[3] = {1.15, 3.09, 5.92};
  hCont_oa->SetContour(3, levels_oa);

  TCanvas *c_oa = new TCanvas("c_oa", "Opening angle NLL", 900, 800);
  gStyle->SetOptStat(0);
  hNLL_oa->Draw("COLZ");
  hCont_oa->SetLineWidth(2);
  hCont_oa->SetLineColor(kBlack);
  //hCont_oa->Draw("CONT3 SAME");

  double xMin_oa = hNLL_oa->GetXaxis()->GetXmin();
  double xMax_oa = hNLL_oa->GetXaxis()->GetXmax();
  double yMin_oa = hNLL_oa->GetYaxis()->GetXmin();
  double yMax_oa = hNLL_oa->GetYaxis()->GetXmax();

  // TLine *loa_cen_x = new TLine(centroid_xt_draw_oa, yMin_oa, centroid_xt_draw_oa, yMax_oa);
  // TLine *loa_cen_y = new TLine(xMin_oa, centroid_yt_oa, xMax_oa, centroid_yt_oa);
  // loa_cen_x->SetLineColor(kBlue + 1);
  // loa_cen_x->SetLineWidth(2);
  // loa_cen_x->Draw();
  // loa_cen_y->SetLineColor(kBlue + 1);
  // loa_cen_y->SetLineWidth(2);
  // loa_cen_y->Draw();

  TLine *loa_min_x = new TLine(-xt0_oa, yMin_oa, -xt0_oa, yMax_oa);
  TLine *loa_min_y = new TLine(xMin_oa, yt0_oa, xMax_oa, yt0_oa);
  loa_min_x->SetLineColor(kRed);
  loa_min_x->SetLineWidth(2);
  loa_min_x->Draw();
  loa_min_y->SetLineColor(kRed);
  loa_min_y->SetLineWidth(2);
  loa_min_y->Draw();

  TLegend *leg_oa = new TLegend(0.12, 0.70, 0.50, 0.90);
  leg_oa->SetBorderSize(0);
  leg_oa->SetFillStyle(0);
  leg_oa->SetTextSize(0.03);
  //leg_oa->AddEntry(loa_cen_x, "Weighted centroid", "l");
  leg_oa->AddEntry(loa_min_x, "Minuit minimum", "l");

  TLine *loa_1s = new TLine(0, 0, 0, 0);
  loa_1s->SetLineColor(kBlack);
  loa_1s->SetLineWidth(2);
  TLine *loa_2s = new TLine(0, 0, 0, 0);
  loa_2s->SetLineColor(kBlack);
  loa_2s->SetLineWidth(2);
  TLine *loa_3s = new TLine(0, 0, 0, 0);
  loa_3s->SetLineColor(kBlack);
  loa_3s->SetLineWidth(2);
  leg_oa->AddEntry(loa_1s, "1#sigma (68.3%)", "l");
  leg_oa->AddEntry(loa_2s, "2#sigma (95.4%)", "l");
  leg_oa->AddEntry(loa_3s, "3#sigma (99.7%)", "l");
  leg_oa->Draw();

  // rectangles on wide opening-angle map
  TLine *oa_r1e1 = new TLine(-19.887, 19.161, 30.547, 18.631);
  TLine *oa_r1e2 = new TLine(30.547, 18.631, 30.158, -21.011);
  TLine *oa_r1e3 = new TLine(30.158, -21.011, -20.229, -20.478);
  TLine *oa_r1e4 = new TLine(-20.229, -20.478, -19.887, 19.161);

  for (TLine *l : {oa_r1e1, oa_r1e2, oa_r1e3, oa_r1e4})
  {
    l->SetLineColor(kOrange + 2);
    l->SetLineWidth(2);
    l->SetLineStyle(2);
    l->Draw();
  }

  TLine *oa_r2e1 = new TLine(-9.817, 9.151, 10.183, 9.151);
  TLine *oa_r2e2 = new TLine(10.183, 9.151, 10.183, -10.849);
  TLine *oa_r2e3 = new TLine(10.183, -10.849, -9.817, -10.849);
  TLine *oa_r2e4 = new TLine(-9.817, -10.849, -9.817, 9.151);

  for (TLine *l : {oa_r2e1, oa_r2e2, oa_r2e3, oa_r2e4})
  {
    l->SetLineColor(kCyan + 2);
    l->SetLineWidth(2);
    l->SetLineStyle(2);
    l->Draw();
  }

  leg_oa->AddEntry(oa_r1e1, "PCB", "l");
  leg_oa->AddEntry(oa_r2e1, "Target", "l");
  leg_oa->Draw();

  // ── Zoomed map ───────────────────────────────────────────────────
  // const double zoomRange_oa = 2.0;
  // const int nBinsZoom_oa = 200;

  // TH2D *hZoom_oa = new TH2D("hZoom_oa",
  //                           "2D #DeltaNLL zoomed (opening angle); xt [mm]; yt [mm]",
  //                           nBinsZoom_oa,
  //                           centroid_xt_draw_oa - zoomRange_oa,
  //                           centroid_xt_draw_oa + zoomRange_oa,
  //                           nBinsZoom_oa,
  //                           centroid_yt_oa - zoomRange_oa,
  //                           centroid_yt_oa + zoomRange_oa);

  // cout << "\n[OA Zoom] Filling\n";
  // for (int ix = 1; ix <= nBinsZoom_oa; ix++)
  // {
  //   if (ix % 20 == 0 || ix == 1 || ix == nBinsZoom_oa)
  //     cout << "[OA Zoom] " << 100 * ix / nBinsZoom_oa << "%\n";

  //   double xt_draw_z = hZoom_oa->GetXaxis()->GetBinCenter(ix);
  //   double xt_z = MIRROR ? -xt_draw_z : xt_draw_z;

  //   for (int iy = 1; iy <= nBinsZoom_oa; iy++)
  //   {
  //     double yt_z = hZoom_oa->GetYaxis()->GetBinCenter(iy);
  //     double parz[2] = {xt_z, yt_z};
  //     double nllz = NLL_OpeningAngle(parz);
  //     double dNLLz = (nllz > 1e11) ? 1e12 : (nllz - NLL_robustBin_oa - dNLL_cen_oa);
  //     hZoom_oa->SetBinContent(ix, iy, dNLLz);
  //   }
  // }

  // // find zoom min and reanchor
  // double zoomMin_oa = 1e99;
  // for (int ix = 1; ix <= nBinsZoom_oa; ix++)
  //   for (int iy = 1; iy <= nBinsZoom_oa; iy++)
  //   {
  //     double v = hZoom_oa->GetBinContent(ix, iy);
  //     if (v < 1e11 && v < zoomMin_oa)
  //       zoomMin_oa = v;
  //   }

  // cout << "[OA Zoom] min ΔNLL = " << zoomMin_oa << "\n";

  // for (int ix = 1; ix <= nBinsZoom_oa; ix++)
  //   for (int iy = 1; iy <= nBinsZoom_oa; iy++)
  //   {
  //     double v = hZoom_oa->GetBinContent(ix, iy);
  //     if (v > 1e11)
  //       continue;
  //     hZoom_oa->SetBinContent(ix, iy, v - zoomMin_oa);
  //   }

  // hZoom_oa->SetMinimum(-0.5);
  // hZoom_oa->SetMaximum(6.5);

  // TH2D *hZoomCont_oa = (TH2D *)hZoom_oa->Clone("hZoomCont_oa");
  // hZoomCont_oa->SetContour(3, levels_oa);

  // TCanvas *c_oa_zoom = new TCanvas("c_oa_zoom", "Opening angle NLL — zoomed", 900, 800);
  // gStyle->SetOptStat(0);
  // hZoom_oa->Draw("COLZ");
  // hZoomCont_oa->SetLineWidth(2);
  // hZoomCont_oa->SetLineColor(kBlack);
  // hZoomCont_oa->Draw("CONT3 SAME");

  // double xMinZ_oa = hZoom_oa->GetXaxis()->GetXmin();
  // double xMaxZ_oa = hZoom_oa->GetXaxis()->GetXmax();
  // double yMinZ_oa = hZoom_oa->GetYaxis()->GetXmin();
  // double yMaxZ_oa = hZoom_oa->GetYaxis()->GetXmax();

  // TLine *lz_oa_cx = new TLine(centroid_xt_draw_oa, yMinZ_oa, centroid_xt_draw_oa, yMaxZ_oa);
  // TLine *lz_oa_cy = new TLine(xMinZ_oa, centroid_yt_oa, xMaxZ_oa, centroid_yt_oa);
  // lz_oa_cx->SetLineColor(kBlue + 1);
  // lz_oa_cx->SetLineWidth(2);
  // lz_oa_cx->Draw();
  // lz_oa_cy->SetLineColor(kBlue + 1);
  // lz_oa_cy->SetLineWidth(2);
  // lz_oa_cy->Draw();

  // TLine *lz_oa_mx = new TLine(-xt0_oa, yMinZ_oa, -xt0_oa, yMaxZ_oa);
  // TLine *lz_oa_my = new TLine(xMinZ_oa, yt0_oa, xMaxZ_oa, yt0_oa);
  // lz_oa_mx->SetLineColor(kRed);
  // lz_oa_mx->SetLineWidth(2);
  // lz_oa_my->SetLineColor(kRed);
  // lz_oa_my->SetLineWidth(2);
  // if (-xt0_oa > xMinZ_oa && -xt0_oa < xMaxZ_oa)
  //   lz_oa_mx->Draw();
  // if (yt0_oa > yMinZ_oa && yt0_oa < yMaxZ_oa)
  //   lz_oa_my->Draw();

  // TLegend *legz_oa = new TLegend(0.12, 0.70, 0.50, 0.90);
  // legz_oa->SetBorderSize(0);
  // legz_oa->SetFillStyle(0);
  // legz_oa->SetTextSize(0.03);
  // legz_oa->AddEntry(lz_oa_cx, "Weighted centroid", "l");
  // legz_oa->AddEntry(lz_oa_mx, "Minuit minimum", "l");
  // legz_oa->AddEntry(loa_1s, "1#sigma (68.3%)", "l");
  // legz_oa->AddEntry(loa_2s, "2#sigma (95.4%)", "l");
  // legz_oa->AddEntry(loa_3s, "3#sigma (99.7%)", "l");
  // legz_oa->Draw();

  // c_oa_zoom->Update();
  // c_oa->Update();

  // cout << "\n=== FINAL RESULT (opening angle, weighted centroid) ===\n";
  // cout << "xt = " << centroid_xt_phys_oa << " mm\n";
  // cout << "yt = " << centroid_yt_oa << " mm\n";

  delete min;
}
