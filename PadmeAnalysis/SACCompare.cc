#include "TFile.h"
#include "TDirectory.h"
#include "TKey.h"
#include "TH1D.h"
#include "TH2F.h"
#include "TCanvas.h"
#include "TLegend.h"
#include <cstdio>
#include <string>

static TDirectory* SCRunDir(TFile* f, int run)
{
  if (run >= 0) return f->GetDirectory(Form("run%d", run));
  TIter next(f->GetListOfKeys());
  while (TKey* k = (TKey*)next())
    if (std::string(k->GetName()).rfind("run", 0) == 0) return f->GetDirectory(k->GetName());
  return nullptr;
}

void SACCompare(const char* dataFile, const char* mcFile, int runData, int runMC = -1, const char* det = "SAC")
{
  TFile* fd = TFile::Open(dataFile);
  TFile* fm = TFile::Open(mcFile);
  TDirectory* dd = fd ? SCRunDir(fd, runData) : nullptr;
  TDirectory* dm = fm ? SCRunDir(fm, runMC) : nullptr;
  if (!dd || !dm) { printf("SACCompare: cannot find the run folders\n"); return; }
  const double nd = ((TH1D*)dd->Get("Counters"))->GetBinContent(5);
  const double nm = ((TH1D*)dm->Get("Counters"))->GetBinContent(5);
  printf("%s: data %s:%s (%.0f events), MC %s:%s (%.0f events)\n", det, dataFile, dd->GetName(), nd, mcFile, dm->GetName(), nm);

  TH1D* td = (TH1D*)dd->Get(Form("%s_ClusTime", det));
  TH1D* tm = (TH1D*)dm->Get(Form("%s_ClusTime", det));
  printf("clusters per event above threshold: data %.2f  MC %.2f  MC/data %.3f\n",
         td->GetEntries() / nd, tm->GetEntries() / nm, (tm->GetEntries() / nm) / (td->GetEntries() / nd));

  if (std::string(det) == "SAC") {
    TH1D* id = (TH1D*)dd->Get("SAC_ClusTime_inner"); TH1D* od = (TH1D*)dd->Get("SAC_ClusTime_outer");
    TH1D* im = (TH1D*)dm->Get("SAC_ClusTime_inner"); TH1D* om = (TH1D*)dm->Get("SAC_ClusTime_outer");
    printf("inner 3x3 per event: data %.2f MC %.2f  MC/data %.3f\n", id->GetEntries() / nd, im->GetEntries() / nm,
           (im->GetEntries() / nm) / (id->GetEntries() / nd));
    printf("outer     per event: data %.2f MC %.2f  MC/data %.3f\n", od->GetEntries() / nd, om->GetEntries() / nm,
           (om->GetEntries() / nm) / (od->GetEntries() / nd));

    TH2F* cd = (TH2F*)dd->Get("SAC_ClusTime_vs_Ch");
    TH2F* cm = (TH2F*)dm->Get("SAC_ClusTime_vs_Ch");
    TH1D* pd = cd->ProjectionX("pd_ch"); TH1D* pm = cm->ProjectionX("pm_ch");
    printf("\nper channel (seed ChId = 10*row + col): MC/data of clusters per event\n      ");
    for (int c = 0; c < 5; ++c) printf("   col%d ", c);
    printf("\n");
    for (int r = 0; r < 5; ++r) {
      printf("row%d  ", r);
      for (int c = 0; c < 5; ++c) {
        const int b = pd->FindBin(10 * r + c + 0.5);
        const double a = pd->GetBinContent(b) / nd, m = pm->GetBinContent(b) / nm;
        if (a > 0) printf(" %6.3f ", m / a); else printf("   -    ");
      }
      printf("\n");
    }
    printf("\nper channel, clusters per event (data / MC)\n");
    for (int r = 0; r < 5; ++r) {
      printf("row%d  ", r);
      for (int c = 0; c < 5; ++c) {
        const int b = pd->FindBin(10 * r + c + 0.5);
        printf(" %5.2f/%5.2f", pd->GetBinContent(b) / nd, pm->GetBinContent(b) / nm);
      }
      printf("\n");
    }
  }

  TH1D* a = (TH1D*)td->Clone("t_data"); a->SetDirectory(nullptr); a->Rebin(10); a->Scale(1. / nd);
  TH1D* b = (TH1D*)tm->Clone("t_mc");   b->SetDirectory(nullptr); b->Rebin(10); b->Scale(1. / nm);
  TH1D* r = (TH1D*)b->Clone("t_ratio"); r->SetDirectory(nullptr); r->Divide(a);
  printf("\nMC/data per event vs time (5 ns bins, where data has > 0.05 clusters per bin):\n");
  for (int i = 1; i <= a->GetNbinsX(); ++i)
    if (a->GetBinContent(i) > 0.05) printf("  t = %6.1f ns  data %6.3f  MC %6.3f  ratio %5.2f\n", a->GetBinCenter(i), a->GetBinContent(i), b->GetBinContent(i), r->GetBinContent(i));

  TCanvas* c = new TCanvas("c_cmp", "", 900, 900);
  c->Divide(1, 2);
  c->cd(1);
  a->SetTitle(Form("%s cluster time per event;t [ns];clusters / event / 5 ns", det));
  a->SetLineColor(kBlack); b->SetLineColor(kRed);
  a->SetMaximum(1.15 * std::max(a->GetMaximum(), b->GetMaximum()));
  a->Draw("hist"); b->Draw("hist same");
  TLegend* l = new TLegend(0.7, 0.75, 0.88, 0.88); l->AddEntry(a, "data", "l"); l->AddEntry(b, "MC", "l"); l->Draw();
  c->cd(2);
  r->SetTitle("MC / data;t [ns];ratio"); r->SetMinimum(0.); r->SetMaximum(4.); r->Draw("hist");
  c->Print(Form("%sCompare.png", det));
  printf("\nplot: %sCompare.png\n", det);
}
