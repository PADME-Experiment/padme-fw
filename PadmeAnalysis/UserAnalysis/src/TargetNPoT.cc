#include "TargetNPoT.hh"
#include "HistoSvc.hh"

#include "TDirectory.h"
#include "TF1.h"
#include "TFile.h"
#include "TH1.h"
#include "TH1D.h"
#include "TH2D.h"
#include "TProfile.h"

#include <unistd.h>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>

static TargetNPoT ThisAnalyser("TargetNPoT");
static TDirectory *RunDir(TFile *f, int run);   // defined below Process


int TargetNPoT::RunNumber() const { return evt->RecoEvent->GetRunNumber(); }
long long TargetNPoT::EventNumber() const { return evt->RecoEvent->GetEventNumber(); }
bool TargetNPoT::TrigMask(unsigned long long &mask) const
{
  mask = evt->RecoEvent->GetTriggerMask();
  return true;
}
bool TargetNPoT::BeamTrigger() const { return evt->RecoEvent->GetTriggerMaskBit(TRECOEVENT_TRIGMASKBIT_BEAM); }


TargetNPoT::TargetNPoT(const char *s, int valid, int verb)
    : PadmeVAnalyser(s, valid, verb), fCurRun(-1), fCurBook(nullptr), fGlobalDir(nullptr)
{
  ReadConfig();
}

TargetNPoT::TargetNPoT(const char *s)
    : PadmeVAnalyser(s), fCurRun(-1), fCurBook(nullptr), fGlobalDir(nullptr)
{
  ReadConfig();
}

TargetNPoT::~TargetNPoT()
{
  for (auto &kv : fHistValid) delete kv.second;
  for (auto &kv : fHistSel) delete kv.second;
  for (auto &kv : fHistGain) delete kv.second;
  for (auto &kv : fHistYProf) delete kv.second;
  for (auto &kv : fHistYMax) delete kv.second;
  for (auto &kv : fHistBeamX) delete kv.second;
  for (auto &kv : fHistBeamY) delete kv.second;
  for (auto &kv : fHistBeamXY) delete kv.second;
  for (auto &kv : fHistR) delete kv.second;
  for (auto &kv : fHistQQ) delete kv.second;
  for (auto &kv : fProfRvsN) delete kv.second;
  for (auto &kv : fProfRvsY) delete kv.second;
  for (auto &kv : fProfRvsW) delete kv.second;
  for (auto &kv : fProfRvsA) delete kv.second;
  for (auto &kv : fHistAsym) delete kv.second;
  for (auto &kv : fHistPedTails) delete kv.second;
  for (auto &kv : fPosHists) {
    PosHists &p = kv.second;
    delete p.xCent; delete p.yCent; delete p.xCent3; delete p.yCent3;
    delete p.xMax; delete p.yMax; delete p.xRms; delete p.yRms;
    delete p.xyCent; delete p.xRecoVsCent; delete p.yRecoVsCent;
    delete p.nPotVsXCent; delete p.nPotVsYCent;
  }
  for (auto &kv : fEmulHists) {
    EmulHists &h = kv.second;
    delete h.qOverT; delete h.qOverTvsN; delete h.dC; delete h.cMax; delete h.term;
    delete h.chargeSigned; delete h.chargePos; delete h.emulVsReco; delete h.resid;
  }
}


void TargetNPoT::ReadConfig()
{
  fCal = npot::Calibration::FromEnv();    // NPOT_RHO, NPOT_METHOD_SYST, NPOT_REF_SYST, NPOT_EVENT_NOISE
  fMinNPoT = npot::EnvDouble("NPOT_MIN", 13000.);
  fMCPositronsPerBunch = npot::EnvDouble("NPOT_MC_POSITRONS", 25000.);
  fChunkSize = (long long)npot::EnvDouble("NPOT_CHUNK", 3000.);
  fFineChunk = (long long)npot::EnvDouble("NPOT_FINECHUNK", 1000.);
  const char *d = std::getenv("NPOT_OUTDIR");
  fOutDir = (d && *d) ? d : ".";
  fQc = npot::QcConfig::FromEnv();        // NPOT_QC_NSIGMA, NPOT_QC_MINSEL, NPOT_QC_MINCHUNKS, NPOT_QC_MASK, NPOT_QC_POS_MINSHIFT
  fDoAlt = npot::EnvDouble("NPOT_ALT", 1.) != 0.;
  fAltCore = (int)npot::EnvDouble("NPOT_ALT_CORE", 25.);   // Y10, beam center
  fAltNb1 = (int)npot::EnvDouble("NPOT_ALT_NB1", 24.);     // Y9
  fAltNb2 = (int)npot::EnvDouble("NPOT_ALT_NB2", 26.);     // Y11
  fAltOffset = npot::EnvDouble("NPOT_ALT_OFFSET", 2000.);
  fRequireBeam = npot::EnvDouble("NPOT_REQUIRE_BEAM", 0.) != 0.;
  fPaperScale = npot::EnvDouble("NPOT_PAPER_SCALE", 72240. / 72000.);
  fPaperOffset = npot::EnvDouble("NPOT_PAPER_OFFSET", 2000.);
  fPaperNSigma = npot::EnvDouble("NPOT_PAPER_NSIGMA", 5.);
  fDoPos = npot::EnvDouble("NPOT_POS", 1.) != 0.;
  fPosX0Ch = npot::EnvDouble("NPOT_POS_X0CH", 9.);      // ChId@LocalX0 in Target.cfg
  fPosY0Ch = npot::EnvDouble("NPOT_POS_Y0CH", 25.);     // ChId@LocalY0 in Target.cfg
  fPosPitch = npot::EnvDouble("NPOT_POS_PITCH", 1.);    // Step1LocalX/Y in Target.cfg [mm]
  fPosXShift = npot::EnvDouble("NPOT_POS_XSHIFT", 0.);  // e.g. Ruler - 52 [mm]
  fDoEmul = npot::EnvDouble("NPOT_XEMUL", 1.) != 0.;
  fEmulRunII = npot::EnvDouble("NPOT_EMUL_RUNII", 1.) != 0.;   // RunIInPOTcalc of the reconstruction
  fEmulRuler = npot::EnvDouble("NPOT_EMUL_RULER", 52.);         // Ruler of the reconstruction
  fEmulTol = npot::EnvDouble("NPOT_EMUL_TOL", 0.002);           // [mm]
  fRunAxisMin = (int)npot::EnvDouble("NPOT_RUNAXIS_MIN", 30000.);
  fRunAxisMax = (int)npot::EnvDouble("NPOT_RUNAXIS_MAX", 31000.);
}


bool TargetNPoT::AllDetectorsPresent() const
{
  return evt->ECalRecoEvent && evt->PVetoRecoEvent && evt->TargetRecoEvent &&
         evt->EVetoRecoEvent && evt->HEPVetoRecoEvent && evt->SACRecoEvent;
}


void TargetNPoT::FillMonitors(npot::EventInfo &e) const
{
  double eEcal = 0., eSac = 0.;
  const int nEcal = evt->ECalRecoEvent->GetNHits();
  for (int i = 0; i < nEcal; ++i) eEcal += evt->ECalRecoEvent->Hit(i)->GetEnergy();
  const int nSac = evt->SACRecoEvent->GetNHits();
  for (int i = 0; i < nSac; ++i) eSac += evt->SACRecoEvent->Hit(i)->GetEnergy();
  e.mon[0] = eEcal;
  e.mon[1] = eSac;
  e.mon[2] = evt->PVetoRecoEvent->GetNHits();
  e.mon[3] = evt->HEPVetoRecoEvent->GetNHits();
  e.mon[4] = evt->TargetRecoBeam->getX() * e.nPOT;   
  e.mon[5] = evt->TargetRecoBeam->getY() * e.nPOT;
  e.haveMonitors = true;
}


void TargetNPoT::FillAltNPoT(npot::EventInfo &e)
{
  if (!fDoAlt || !evt->TargetRecoEvent) return;
  double qY = 0., qCore = 0., qNb1 = 0., qNb2 = 0.;
  bool haveCore = false, haveNb1 = false, haveNb2 = false;
  const int nh = evt->TargetRecoEvent->GetNHits();
  for (int i = 0; i < nh; ++i) {
    const int ch = evt->TargetRecoEvent->Hit(i)->GetChannelId();
    const double q = evt->TargetRecoEvent->Hit(i)->GetEnergy();
    if (ch >= 17 && ch <= 32 && q > 0) qY += q;   // Y strips
    if (ch == fAltCore) { qCore = q; haveCore = true; }
    if (ch == fAltNb1)  { qNb1 = q;  haveNb1 = true; }
    if (ch == fAltNb2)  { qNb2 = q;  haveNb2 = true; }
  }
  if (!(haveCore && haveNb1 && haveNb2)) return;
  const double qTails = 0.5 * (qY - qCore);
  if (!(qTails > 0.)) return;
  const double qNb = 0.5 * (qNb1 + qNb2);
  e.nPOTAlt = (e.nPOT - fAltOffset) * qNb / qTails + fAltOffset;
  e.haveAlt = true;
  auto it = fHistGain.find(RunNumber());
  if (it != fHistGain.end()) it->second->Fill((e.nPOT - fAltOffset) / qTails);
}


void TargetNPoT::FillTargetProfile(npot::EventInfo &e)
{
  if (!evt->TargetRecoEvent) return;
  auto ip = fHistYProf.find(RunNumber());
  auto im = fHistYMax.find(RunNumber());
  double qMax = -std::numeric_limits<double>::max();
  int chMax = -1;
  const int nh = evt->TargetRecoEvent->GetNHits();
  for (int i = 0; i < nh; ++i) {
    const int ch = evt->TargetRecoEvent->Hit(i)->GetChannelId();
    if (ch < 17 || ch > 32) continue;              // Y strips only
    const double q = evt->TargetRecoEvent->Hit(i)->GetEnergy();
    if (ip != fHistYProf.end()) ip->second->Fill(ch, q);
    if (q > qMax) { qMax = q; chMax = ch; }
  }
  if (chMax < 0) return;
  e.haveYMax = true;
  e.yMaxCh = chMax;
  e.yMaxIsCore = (chMax == fAltCore);
  if (im != fHistYMax.end()) im->second->Fill(chMax);
}


void TargetNPoT::FillYCharges(npot::EventInfo &e) const
{
  if (!evt->TargetRecoEvent) return;
  const double k = 72000.;
  double qY = 0., qCore = 0., q1 = 0., q2 = 0.;
  bool haveCore = false, have1 = false, have2 = false;
  const int nh = evt->TargetRecoEvent->GetNHits();
  for (int i = 0; i < nh; ++i) {
    const int ch = evt->TargetRecoEvent->Hit(i)->GetChannelId();
    const double q = evt->TargetRecoEvent->Hit(i)->GetEnergy();
    if (ch >= 17 && ch <= 32 && q > 0) qY += q;
    if (ch == fAltCore) { qCore = q; haveCore = true; }
    if (ch == fAltNb1)  { q1 = q;    have1 = true; }
    if (ch == fAltNb2)  { q2 = q;    have2 = true; }
  }
  if (!(haveCore && have1 && have2)) return;
  e.qTailsE = k * 0.5 * (qY - qCore);
  e.qNbE = k * 0.5 * (q1 + q2);
  e.asymNb = (q1 + q2 > 0) ? (q1 - q2) / (q1 + q2) : 0.;
  e.haveQ = true;
}


Bool_t TargetNPoT::InitHistos(){

  HistoSvc *hSvc = HistoSvc::GetInstance();
  hSvc->makeFileDir(GetName());
  fGlobalDir = gDirectory;

  fBooks.clear();
  fCurRun = -1;
  fCurBook = nullptr;


  hSvc->BookHisto("NPoT_Valid", 240, -10000.0, 50000.0);
  hSvc->BookHisto("NPoT_Selected", 240, -10000.0, 50000.0);
  
  hSvc->BookHisto2("NPoT_vs_TargetX", 50, -25.0, 25.0, 100, 0.0, 50000.0);
  hSvc->BookHisto2("NPoT_vs_TargetY", 50, -25.0, 25.0, 100, 0.0, 50000.0);
  hSvc->BookHistoProf("NPoT_Prof_TargetX", 50, -25.0, 25.0, 0.0, 60000.0);
  hSvc->BookHistoProf("NPoT_Prof_TargetY", 50, -25.0, 25.0, 0.0, 60000.0);
  if (fDoPos) {   // same binning as NPoT_vs_TargetX/Y, for a direct comparison
    hSvc->BookHisto2("NPoT_vs_TargetXcent", 50, -25.0, 25.0, 100, 0.0, 50000.0);
    hSvc->BookHisto2("NPoT_vs_TargetYcent", 50, -25.0, 25.0, 100, 0.0, 50000.0);
  }

  return true;
}


void TargetNPoT::BookRunHistos(int run)
{
  if (fHistValid.count(run)) return;
  std::string nv = "NPoT_valid_run" + std::to_string(run);
  std::string ns = "NPoT_sel_run" + std::to_string(run);
  TH1D *hv = new TH1D(nv.c_str(), "nPOT, valid target events;nPOT [e+];events", 240, -10000., 50000.);
  TH1D *hs = new TH1D(ns.c_str(), "nPOT, selected events;nPOT [e+];events", 240, -10000., 50000.);
  hv->SetDirectory(nullptr);   
  hs->SetDirectory(nullptr);
  fHistValid[run] = hv;
  fHistSel[run] = hs;
  if (fDoAlt) {
    std::string ng = "NPoT_altGain_run" + std::to_string(run);
    
    TH1D *hg = new TH1D(ng.c_str(), "(nPOT - offset) / Q_{tails} (must be one narrow peak);k [e+ per charge unit];events",
                        1000, 0., 0.);
    hg->SetDirectory(nullptr);
    fHistGain[run] = hg;
  }
  // beam centring on the target: Y strips are channel ids 17..32 (physical strip Yn = id n+15)
  const std::string r = std::to_string(run);
  TProfile *hp = new TProfile(("NPoT_yStripCharge_run" + r).c_str(),
                              "mean charge per Y strip, selected events (Y10 = id 25 is the beam centre);Y channel id;mean charge",
                              16, 16.5, 32.5);
  TH1D *hm = new TH1D(("NPoT_yMaxStrip_run" + r).c_str(),
                      "Y strip with the largest charge, selected events (should be id 25);Y channel id;events",
                      16, 16.5, 32.5);
  hp->SetDirectory(nullptr);
  hm->SetDirectory(nullptr);
  fHistYProf[run] = hp;
  fHistYMax[run] = hm;
 
  TH1D *hx = new TH1D(("NPoT_beamX_run" + r).c_str(), "beam X on the target, selected events;X [mm];events", 400, -10., 10.);
  TH1D *hy = new TH1D(("NPoT_beamY_run" + r).c_str(), "beam Y on the target, selected events;Y [mm];events", 400, -10., 10.);
  TH2D *hxy = new TH2D(("NPoT_beamXY_run" + r).c_str(), "beam position on the target, selected events;X [mm];Y [mm]",
                       200, -10., 10., 200, -10., 10.);
  hx->SetDirectory(nullptr);
  hy->SetDirectory(nullptr);
  hxy->SetDirectory(nullptr);
  fHistBeamX[run] = hx;
  fHistBeamY[run] = hy;
  fHistBeamXY[run] = hxy;
  // tails vs two-neighbour study 
  TH1D *hR = new TH1D(("NPoT_R_run" + r).c_str(), "R = Q_{tails} / Q_{nb}, selected events;R;events", 600, 0., 3.);
  TH2D *hQQ = new TH2D(("NPoT_QtailsVsQnb_run" + r).c_str(),
                       "Q_{tails} vs Q_{nb} (x 72000), selected events;72000 #times Q_{nb} [e+];72000 #times Q_{tails} [e+]",
                       200, 0., 60000., 200, 0., 60000.);
  TProfile *pN = new TProfile(("NPoT_RvsNPoT_run" + r).c_str(), "R vs stored nPOT, selected events;nPOT [e+];mean R",
                              37, 13000., 50000.);
  TProfile *pY = new TProfile(("NPoT_RvsBeamY_run" + r).c_str(), "R vs beam Y on the target, selected events;Y [mm];mean R",
                              60, -3., 3.);
  TProfile *pW = new TProfile(("NPoT_RvsBeamYWidth_run" + r).c_str(),
                              "R vs beam Y width on the target, selected events;Y width [mm];mean R", 50, 0., 5.);
  TProfile *pA = new TProfile(("NPoT_RvsNbAsym_run" + r).c_str(),
                              "R vs (Q_{Y9} - Q_{Y11}) / (Q_{Y9} + Q_{Y11}), selected events;asymmetry;mean R", 40, -1., 1.);
  TH1D *hA = new TH1D(("NPoT_NbAsym_run" + r).c_str(),
                      "(Q_{Y9} - Q_{Y11}) / (Q_{Y9} + Q_{Y11}), selected events;asymmetry;events", 200, -1., 1.);
  TH1D *hP = new TH1D(("NPoT_pedTails_run" + r).c_str(),
                      "72000 x Q_{tails} in non-BEAM triggers (noise pedestal);72000 #times Q_{tails} [e+];events",
                      400, -5000., 5000.);
  hR->SetDirectory(nullptr); hQQ->SetDirectory(nullptr); pN->SetDirectory(nullptr); pY->SetDirectory(nullptr);
  pW->SetDirectory(nullptr); pA->SetDirectory(nullptr); hA->SetDirectory(nullptr); hP->SetDirectory(nullptr);
  fHistR[run] = hR; fHistQQ[run] = hQQ; fProfRvsN[run] = pN; fProfRvsY[run] = pY;
  fProfRvsW[run] = pW; fProfRvsA[run] = pA; fHistAsym[run] = hA; fHistPedTails[run] = hP;
  if (fDoPos) BookPosHistos(run);
  if (fDoEmul) BookEmulHistos(run);
}


void TargetNPoT::BookPosHistos(int run)
{
  if (fPosHists.count(run)) return;
  const std::string r = std::to_string(run);
  const std::string sel = ", selected events, recomputed from the strips";
  PosHists p;
  p.xCent  = new TH1D(("NPoT_posX_cent_run" + r).c_str(), ("beam X, charge-weighted mean of all strips" + sel + ";X [mm];events").c_str(), 400, -10., 10.);
  p.yCent  = new TH1D(("NPoT_posY_cent_run" + r).c_str(), ("beam Y, charge-weighted mean of all strips" + sel + ";Y [mm];events").c_str(), 400, -10., 10.);
  p.xCent3 = new TH1D(("NPoT_posX_cent3_run" + r).c_str(), ("beam X, hottest strip and its two neighbours" + sel + ";X [mm];events").c_str(), 400, -10., 10.);
  p.yCent3 = new TH1D(("NPoT_posY_cent3_run" + r).c_str(), ("beam Y, hottest strip and its two neighbours" + sel + ";Y [mm];events").c_str(), 400, -10., 10.);
  p.xMax   = new TH1D(("NPoT_posX_hottest_run" + r).c_str(), ("beam X, strip with the largest charge" + sel + ";X [mm];events").c_str(), 21, -10.5, 10.5);
  p.yMax   = new TH1D(("NPoT_posY_hottest_run" + r).c_str(), ("beam Y, strip with the largest charge" + sel + ";Y [mm];events").c_str(), 21, -10.5, 10.5);
  p.xRms   = new TH1D(("NPoT_posX_rms_run" + r).c_str(), ("beam X width, charge-weighted RMS of all strips" + sel + ";RMS X [mm];events").c_str(), 160, 0., 8.);
  p.yRms   = new TH1D(("NPoT_posY_rms_run" + r).c_str(), ("beam Y width, charge-weighted RMS of all strips" + sel + ";RMS Y [mm];events").c_str(), 160, 0., 8.);
  p.xyCent = new TH2D(("NPoT_posXY_cent_run" + r).c_str(), ("beam position, charge-weighted mean" + sel + ";X [mm];Y [mm]").c_str(),
                      200, -10., 10., 200, -10., 10.);
  p.xRecoVsCent = new TH2D(("NPoT_posX_recoVsCent_run" + r).c_str(),
                           "reconstruction getX vs recomputed X, selected events;recomputed X [mm];TargetRecoBeam getX [mm]",
                           200, -10., 10., 250, -25., 25.);
  p.yRecoVsCent = new TH2D(("NPoT_posY_recoVsCent_run" + r).c_str(),
                           "reconstruction getY vs recomputed Y, selected events;recomputed Y [mm];TargetRecoBeam getY [mm]",
                           200, -10., 10., 250, -25., 25.);
  p.nPotVsXCent = new TH2D(("NPoT_vs_posX_cent_run" + r).c_str(), ("nPOT vs beam X (charge-weighted mean)" + sel + ";X [mm];nPOT [e+]").c_str(),
                           200, -10., 10., 100, 0., 50000.);
  p.nPotVsYCent = new TH2D(("NPoT_vs_posY_cent_run" + r).c_str(), ("nPOT vs beam Y (charge-weighted mean)" + sel + ";Y [mm];nPOT [e+]").c_str(),
                           200, -10., 10., 100, 0., 50000.);
  TH1 *all[] = {p.xCent, p.yCent, p.xCent3, p.yCent3, p.xMax, p.yMax, p.xRms, p.yRms,
                p.xyCent, p.xRecoVsCent, p.yRecoVsCent, p.nPotVsXCent, p.nPotVsYCent};
  for (TH1 *h : all) h->SetDirectory(nullptr);
  fPosHists[run] = p;
}


// strip charges of this bunch -> beam position in the local target frame (no missing-charge term)
// X strips: channel ids 1..16, Y strips: channel ids 17..32
void TargetNPoT::BeamPosition(npot::StripPos &px, npot::StripPos &py) const
{
  px = npot::StripPos();
  py = npot::StripPos();
  if (!evt->TargetRecoEvent) return;
  double qx[16] = {}, qy[16] = {};
  const int nh = evt->TargetRecoEvent->GetNHits();
  for (int i = 0; i < nh; ++i) {
    const int ch = evt->TargetRecoEvent->Hit(i)->GetChannelId();
    const double q = evt->TargetRecoEvent->Hit(i)->GetEnergy();
    if (ch >= 1 && ch <= 16) qx[ch - 1] += q;
    else if (ch >= 17 && ch <= 32) qy[ch - 17] += q;
  }
  px = npot::StripPosition(qx, 16, (1. - fPosX0Ch) * fPosPitch + fPosXShift, fPosPitch);
  py = npot::StripPosition(qy, 16, (17. - fPosY0Ch) * fPosPitch, fPosPitch);
}


void TargetNPoT::FillBeamPosition(const npot::EventInfo &e, int run)
{
  auto it = fPosHists.find(run);
  if (it == fPosHists.end()) return;
  PosHists &p = it->second;
  npot::StripPos px, py;
  BeamPosition(px, py);
  const double xReco = evt->TargetRecoBeam->getX();
  const double yReco = evt->TargetRecoBeam->getY();
  HistoSvc *hSvc = HistoSvc::GetInstance();
  if (px.ok) {
    p.xCent->Fill(px.cent); p.xCent3->Fill(px.cent3); p.xMax->Fill(px.hottest); p.xRms->Fill(px.rms);
    p.xRecoVsCent->Fill(px.cent, xReco);
    p.nPotVsXCent->Fill(px.cent, e.nPOT);
    hSvc->FillHisto2("NPoT_vs_TargetXcent", px.cent, e.nPOT);
  }
  if (py.ok) {
    p.yCent->Fill(py.cent); p.yCent3->Fill(py.cent3); p.yMax->Fill(py.hottest); p.yRms->Fill(py.rms);
    p.yRecoVsCent->Fill(py.cent, yReco);
    p.nPotVsYCent->Fill(py.cent, e.nPOT);
    hSvc->FillHisto2("NPoT_vs_TargetYcent", py.cent, e.nPOT);
  }
  if (px.ok && py.ok) p.xyCent->Fill(px.cent, py.cent);

  // the same windows as NPoT_perChunk_*: event number / fFineChunk
  if (fFineChunk > 0 && fCurBook) {
    const long long evIndex = (e.eventNumber >= 0 ? e.eventNumber : fCurBook->nSeen - 1);
    npot::PosWin &w = fPosWin[run][evIndex / fFineChunk];
    if (px.ok) w.xCent.Add(px.cent);
    if (py.ok) w.yCent.Add(py.cent);
    w.xReco.Add(xReco);
    w.yReco.Add(yReco);
  }
}


void TargetNPoT::WritePosHistos(TFile *f)
{
  if (!f) return;
  for (auto &kv : fPosHists) {
    TDirectory *d = RunDir(f, kv.first);
    PosHists &p = kv.second;
    TH1 *all[] = {p.xCent, p.yCent, p.xCent3, p.yCent3, p.xMax, p.yMax, p.xRms, p.yRms,
                  p.xyCent, p.xRecoVsCent, p.yRecoVsCent, p.nPotVsXCent, p.nPotVsYCent};
    for (TH1 *h : all) d->WriteTObject(h);
  }
  // mean position per window of fFineChunk event numbers: recomputed vs reconstruction
  for (auto &kv : fPosWin) {
    if (kv.second.empty()) continue;
    const long long k0 = kv.second.begin()->first, k1 = kv.second.rbegin()->first;
    const int nb = (int)(k1 - k0 + 1);
    const double lo = (double)(k0 * fFineChunk), hi = (double)((k1 + 1) * fFineChunk);
    const std::string r = std::to_string(kv.first), w = std::to_string(fFineChunk);
    const char *name[4] = {"NPoT_posX_cent_vsEvent_run", "NPoT_posX_reco_vsEvent_run",
                           "NPoT_posY_cent_vsEvent_run", "NPoT_posY_reco_vsEvent_run"};
    const char *what[4] = {"recomputed X", "TargetRecoBeam getX", "recomputed Y", "TargetRecoBeam getY"};
    for (int j = 0; j < 4; ++j) {
      const std::string title = std::string("mean ") + what[j] + " of selected events per " + w +
                                " event numbers;event number;mean " + what[j] + " [mm]";
      TH1D *h = new TH1D((name[j] + r).c_str(), title.c_str(), nb, lo, hi);
      h->SetDirectory(nullptr);
      for (const auto &kw : kv.second) {
        const npot::Sums &s = (j == 0 ? kw.second.xCent : j == 1 ? kw.second.xReco : j == 2 ? kw.second.yCent : kw.second.yReco);
        if (s.n == 0) continue;
        const int bin = (int)(kw.first - k0) + 1;
        h->SetBinContent(bin, s.Mean());
        h->SetBinError(bin, s.Sem());
      }
      RunDir(f, kv.first)->WriteTObject(h);
      delete h;
    }
  }
}


void TargetNPoT::BookEmulHistos(int run)
{
  if (fEmulHists.count(run)) return;
  const std::string r = std::to_string(run);
  EmulHists h;
  h.qOverT = new TH1D(("NPoT_xQoverT_run" + r).c_str(),
                      "Q_{x} / T per bunch (T = nPOT / 14448), nPOT above the cut;Q_{x} / T;events", 600, 0., 30.);
  h.qOverTvsN = new TProfile(("NPoT_xQoverT_vsNPoT_run" + r).c_str(), "Q_{x} / T vs nPOT;nPOT [e+];mean Q_{x} / T",
                             50, 0., 50000.);
  h.dC = new TH1D(("NPoT_xCbarMinusCmax_run" + r).c_str(),
                  "charge-weighted X channel minus hottest X channel, nPOT above the cut;#bar{c} - c_{max} [channels];events",
                  320, -8., 8.);
  h.cMax = new TH1D(("NPoT_xHottestChannel_run" + r).c_str(),
                    "hottest positive X channel, nPOT above the cut (0 = none);channel id;events", 17, -0.5, 16.5);
  h.term = new TH1D(("NPoT_xRecoTermSingleBunch_run" + r).c_str(),
                    "reconstruction X profile mean of one bunch alone, nPOT above the cut;X [mm];events", 500, -50., 50.);
  h.chargeSigned = new TProfile(("NPoT_stripChargeSigned_run" + r).c_str(),
                                "mean hit charge per channel, all signs, all data events;channel id;mean charge", 32, 0.5, 32.5);
  h.chargePos = new TProfile(("NPoT_stripChargePositive_run" + r).c_str(),
                             "mean positive hit charge per channel (negative as 0), all data events;channel id;mean charge",
                             32, 0.5, 32.5);
  h.emulVsReco = new TH2D(("NPoT_getX_rebuiltVsStored_run" + r).c_str(),
                          "rebuilt vs stored TargetRecoBeam getX, all data events;stored getX [mm];rebuilt getX [mm]",
                          250, -25., 25., 250, -25., 25.);
  h.resid = new TH1D(("NPoT_getX_storedMinusRebuilt_run" + r).c_str(),
                     "stored minus rebuilt getX, all data events;stored - rebuilt [mm];events", 400, -2., 2.);
  TH1 *all[] = {h.qOverT, h.qOverTvsN, h.dC, h.cMax, h.term, h.chargeSigned, h.chargePos, h.emulVsReco, h.resid};
  for (TH1 *x : all) x->SetDirectory(nullptr);
  fEmulHists[run] = h;
}


// Rebuild the reconstruction's getX: ReconstructBeam fills a never-reset X profile, so getX is the running
// mean over the reco job. A new job (new raw file) is recognised when the stored getX matches this bunch
// alone and not the running sum.
void TargetNPoT::EmulateRecoX(const npot::EventInfo &e, int run)
{
  if (!evt->TargetRecoEvent || !evt->TargetRecoBeam) return;
  auto ih = fEmulHists.find(run);
  if (ih == fEmulHists.end()) return;
  EmulHists &h = ih->second;
  EmulState &st = fEmulState[run];

  const int nh = std::min(evt->TargetRecoEvent->GetNHits(), 64);
  int ch[64];
  double q[64];
  for (int i = 0; i < nh; ++i) {
    ch[i] = evt->TargetRecoEvent->Hit(i)->GetChannelId();
    q[i] = evt->TargetRecoEvent->Hit(i)->GetEnergy();
    h.chargeSigned->Fill(ch[i], q[i]);
    h.chargePos->Fill(ch[i], q[i] > 0. ? q[i] : 0.);
  }
  const npot::RecoXTerm t = npot::RecoXProfileTerm(ch, q, nh, e.nPOT, fEmulRunII);
  st.mismatchHits += t.nIndexMismatch;

  const double off = -9. + (fEmulRuler - 52.);                 // ChId@LocalX0 9, pitch 1 mm, Ruler shift
  if (e.nPOT >= fMinNPoT && t.t > 0.) {
    const double ratio = t.qx / t.t;
    h.qOverT->Fill(ratio);
    h.qOverTvsN->Fill(e.nPOT, ratio);
    h.cMax->Fill(t.cmax);
    if (t.qPos > 0. && t.cmax > 0) { h.dC->Fill(t.cbar - t.cmax); st.sumDC += t.cbar - t.cmax; }
    if (t.w != 0.) h.term->Fill(t.a / t.w + off);
    ++st.nRatio; st.sumRatio += ratio;
    if (ratio > 1.) ++st.nRatioAbove1;
  }
  st.runNum += t.a;
  st.runDen += t.w;

  const double stored = evt->TargetRecoBeam->getX();
  const double cont = (st.den + t.w != 0) ? (double)((st.num + t.a) / (st.den + t.w)) + off : 0. + off;
  const double fresh = (t.w != 0.) ? t.a / t.w + off : 0. + off;
  bool restart = (st.nInJob == 0);
  if (!restart && std::fabs(stored - fresh) < fEmulTol && std::fabs(stored - cont) >= fEmulTol) restart = true;
  if (restart) { st.num = t.a; st.den = t.w; st.nInJob = 1; ++st.resets; }
  else { st.num += t.a; st.den += t.w; ++st.nInJob; }
  const double rebuilt = restart ? fresh : cont;
  ++st.n;
  if (std::fabs(stored - rebuilt) < fEmulTol) ++st.matched; else ++st.unmatched;
  h.emulVsReco->Fill(stored, rebuilt);
  h.resid->Fill(stored - rebuilt);
}


void TargetNPoT::WriteEmulHistos(TFile *f)
{
  if (!f) return;
  for (auto &kv : fEmulHists) {
    TDirectory *d = RunDir(f, kv.first);
    EmulHists &h = kv.second;
    TH1 *all[] = {h.qOverT, h.qOverTvsN, h.dC, h.cMax, h.term, h.chargeSigned, h.chargePos, h.emulVsReco, h.resid};
    for (TH1 *x : all) d->WriteTObject(x);
  }
}


Bool_t TargetNPoT::Process(){
    fResult = true;                       // bookkeeping only: never veto events for other analysers
  if (!evt || !evt->RecoEvent) return fResult;

  const bool isMC = evt->RecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED);
  const int run = RunNumber();

  if (run != fCurRun || !fCurBook) {
    fCurBook = &fBooks[run];            // std::map nodes are stable: the pointer stays valid
    fCurBook->run = run;
    fCurRun = run;
    if (!isMC) BookRunHistos(run);
  }

  npot::EventInfo e;
  e.isMC = isMC;
  e.eventNumber = EventNumber();
  e.haveTrigMask = TrigMask(e.trigMask);
  e.hasTarget = (evt->TargetRecoEvent && evt->TargetRecoBeam);
  if (e.hasTarget && !isMC) e.nPOT = evt->TargetRecoBeam->getnPOT();  
  e.allDetectors = AllDetectorsPresent();
  e.beamTrig = isMC ? true : BeamTrigger();
  e.trigOK = !fRequireBeam || e.beamTrig;
  if (!isMC && e.hasTarget) FillYCharges(e);              // tails vs two-neighbour study, all data events
  if (!isMC && e.hasTarget && std::isfinite(e.nPOT)) {   // the nPOT the gg paper's reconstruction stored
    e.nPOTPaper = (e.nPOT - fPaperOffset) * fPaperScale;
    e.havePaper = true;
  }
  // monitors and the alternative nPOT are only needed for events that can be selected
  if (!isMC && e.hasTarget && std::isfinite(e.nPOT) && e.allDetectors && e.nPOT >= fMinNPoT && e.trigOK) {
    FillMonitors(e);
    FillAltNPoT(e);
    FillTargetProfile(e);
  }

  fCurBook->AddEvent(e, fMinNPoT, fMCPositronsPerBunch, fChunkSize, fFineChunk);

 
  if (!isMC && e.hasTarget && std::isfinite(e.nPOT)) {
    if (fDoEmul) EmulateRecoX(e, run);                      // every data event, in reading order
    HistoSvc *hSvc = HistoSvc::GetInstance();
    hSvc->FillHisto("NPoT_Valid", e.nPOT);
    fHistValid[run]->Fill(e.nPOT);
    if (!e.beamTrig && e.haveQ) fHistPedTails[run]->Fill(e.qTailsE);
    if (e.allDetectors && e.nPOT >= fMinNPoT && e.trigOK) {
      const double xt = evt->TargetRecoBeam->getX();
      const double yt = evt->TargetRecoBeam->getY();
      hSvc->FillHisto("NPoT_Selected", e.nPOT);
      hSvc->FillHisto2("NPoT_vs_TargetX", xt, e.nPOT);
      hSvc->FillHisto2("NPoT_vs_TargetY", yt, e.nPOT);
      hSvc->FillHistoProf("NPoT_Prof_TargetX", xt, e.nPOT);
      hSvc->FillHistoProf("NPoT_Prof_TargetY", yt, e.nPOT);
      fHistSel[run]->Fill(e.nPOT);
      fHistBeamX[run]->Fill(xt);
      fHistBeamY[run]->Fill(yt);
      fHistBeamXY[run]->Fill(xt, yt);
      if (fDoPos) FillBeamPosition(e, run);
      if (e.haveQ && e.qNbE > 0) {
        const double rr = e.qTailsE / e.qNbE;
        fHistR[run]->Fill(rr);
        fHistQQ[run]->Fill(e.qNbE, e.qTailsE);
        fProfRvsN[run]->Fill(e.nPOT, rr);
        fProfRvsY[run]->Fill(yt, rr);
        fProfRvsW[run]->Fill(evt->TargetRecoBeam->getYWidth(), rr);
        fProfRvsA[run]->Fill(e.asymNb, rr);
        fHistAsym[run]->Fill(e.asymNb);
      }
    }
  }
  return fResult;

}


static bool FitGaussAround(TH1D *h, double m0, double r0, double &mean, double &sigma, bool keep)
{
  if (!h || h->GetEntries() < 200 || !(r0 > 0)) return false;
  TF1 g("g_npot_paper", "gaus", m0 - 2. * r0, m0 + 2. * r0);
  g.SetParameters(h->GetMaximum(), m0, r0);
  const int status = h->Fit(&g, keep ? "QR" : "QNR");
  if (status != 0) return false;
  mean = g.GetParameter(1);
  sigma = std::fabs(g.GetParameter(2));
  return sigma > 0;
}

static bool FitCore(TH1D *h, double &mean, double &sigma, bool keep = false)
{
  if (!h || h->GetEntries() < 200) return false;
  const double m = h->GetMean(), r = h->GetRMS();
  TF1 g("g_npot_core", "gaus", m - 2. * r, m + 2. * r);
  g.SetParameters(h->GetMaximum(), m, r);
  const int status = h->Fit(&g, keep ? "QR" : "QNR");
  if (status != 0) return false;
  mean = g.GetParameter(1);
  sigma = std::fabs(g.GetParameter(2));
  return true;
}

static TDirectory *RunDir(TFile *f, int run)
{
  if (!f) return nullptr;
  const std::string name = "run" + std::to_string(run);
  TDirectory *d = f->GetDirectory(name.c_str());
  if (!d) d = f->mkdir(name.c_str(), ("histograms of run " + std::to_string(run)).c_str());
  return d;
}


void TargetNPoT::FitMonitors(npot::RunBook &b, TDirectory *d)
{
  const std::string r = std::to_string(b.run);
  for (int m = 0; m < npot::kNMon; ++m) {
    npot::MonFit &mf = b.monFit[m];
    mf = npot::MonFit();
    std::vector<double> v = npot::RatableRatios(b, fQc, m);
    mf.nChunks = (int)v.size();
    if (v.empty()) continue;
    npot::RobustGauss(v, mf.robustMean, mf.robustSigma);
    mf.mean = mf.robustMean;
    mf.sigma = mf.robustSigma;
    if (!(mf.robustSigma > 0)) continue;               

    const double lo = mf.robustMean - 8. * mf.robustSigma, hi = mf.robustMean + 8. * mf.robustSigma;
    const int nb = std::max(20, std::min(100, (int)(2. * std::sqrt((double)v.size()))));
    const std::string name = std::string("NPoT_qc_") + npot::MonName(m) + "_run" + r;
    const std::string title = std::string("chunk ratios, run ") + r + ";" + npot::MonTitle(m) + ";chunks";
    TH1D *h = new TH1D(name.c_str(), title.c_str(), nb, lo, hi);
    h->SetDirectory(nullptr);
    for (double x : v) h->Fill(x);
    if ((int)v.size() >= fQc.minChunksForFit) {
      TF1 g(("g_" + name).c_str(), "gaus", mf.robustMean - 2.5 * mf.robustSigma, mf.robustMean + 2.5 * mf.robustSigma);
      g.SetParameters(h->GetMaximum(), mf.robustMean, mf.robustSigma);
      const int status = h->Fit(&g, "QR");            
      const double fm = g.GetParameter(1), fs = std::fabs(g.GetParameter(2));
      if (status == 0 && fs > 0 && std::fabs(fm - mf.robustMean) < mf.robustSigma && fs < 3. * mf.robustSigma) {
        mf.mean = fm; mf.sigma = fs; mf.fitted = true;
      }
    }
    if (d) d->WriteTObject(h);
    delete h;
  }

  npot::RateRun(b, fQc);

  if (!d || b.chunks.empty()) return;
  //one bin per chink
  const long long k0 = b.chunks.begin()->first, k1 = b.chunks.rbegin()->first;
  const int nb = (int)(k1 - k0 + 1);
  const double lo = (double)(k0 * fChunkSize), hi = (double)((k1 + 1) * fChunkSize);
  for (int m = 0; m < npot::kNMon; ++m) {
    const std::string name = std::string("NPoT_qc_") + npot::MonName(m) + "_vsEvent_run" + r;
    const std::string title = std::string("chunk ratio vs event number, run ") + r + ";event number;" + npot::MonTitle(m);
    TH1D *h = new TH1D(name.c_str(), title.c_str(), nb, lo, hi);
    h->SetDirectory(nullptr);
    for (const auto &kv : b.chunks)
      if (kv.second.sumNPoTMon > 0) h->SetBinContent((int)(kv.first - k0) + 1, kv.second.ratio[m]);
    d->WriteTObject(h);
    delete h;
  }
  TH1D *hs = new TH1D(("NPoT_qc_status_vsEvent_run" + r).c_str(),
                      ("chunk status (1 good, 2 bad, 3 unrated), run " + r + ";event number;status").c_str(), nb, lo, hi);
  hs->SetDirectory(nullptr);
  for (const auto &kv : b.chunks) hs->SetBinContent((int)(kv.first - k0) + 1, kv.second.status + 1);
  d->WriteTObject(hs);
  delete hs;
}


void TargetNPoT::WriteSummaryVsRun(const std::map<int, std::vector<npot::SummaryField>> &rows)
{
  if (rows.empty()) return;
  if (!fGlobalDir) {
    std::cout << "TargetNPoT: no global output directory (InitHistos not called), summary-vs-run histograms not written\n";
    return;
  }
  TDirectory *d = fGlobalDir->GetDirectory("summaryVsRun");
  if (!d) d = fGlobalDir->mkdir("summaryVsRun", "every summary CSV column vs run number");
  if (!d) return;
  const int nb = fRunAxisMax - fRunAxisMin + 1;
  const double lo = fRunAxisMin - 0.5, hi = fRunAxisMax + 0.5;
  for (const auto &kv : rows)
    if (kv.first < fRunAxisMin || kv.first > fRunAxisMax)
      std::cout << "TargetNPoT: WARNING run " << kv.first << " outside the summary-vs-run axis [" << fRunAxisMin
                << ", " << fRunAxisMax << "] (set NPOT_RUNAXIS_MIN/MAX)\n";
  TDirectory *prev = gDirectory;
  TH1D *present = new TH1D("NPoT_vsRun_present", "1 for every run in this file;run;present", nb, lo, hi);
  present->SetDirectory(d);
  for (const auto &kv : rows) present->SetBinContent(present->FindBin(kv.first), 1.);
  const std::vector<npot::SummaryField> &first = rows.begin()->second;
  for (size_t k = 1; k < first.size(); ++k) {   // field 0 is the run number itself
    const std::string &col = first[k].name;
    TH1D *h = new TH1D(("NPoT_vsRun_" + col).c_str(), (col + " vs run;run;" + col).c_str(), nb, lo, hi);
    h->SetDirectory(d);
    for (const auto &kv : rows) {
      if (k >= kv.second.size()) continue;
      const npot::SummaryField &sf = kv.second[k];
      if (!std::isfinite(sf.value)) continue;
      const int bin = h->FindBin(kv.first);
      h->SetBinContent(bin, sf.value);
      h->SetBinError(bin, (std::isfinite(sf.error) && sf.error > 0.) ? sf.error : 0.);
    }
  }
  if (prev) prev->cd();
  std::cout << "summary-vs-run histograms: " << first.size() - 1 << " in " << d->GetPath() << "\n";
}


Bool_t TargetNPoT::Finalize()
{
  std::cerr << "=== TargetNPoT::Finalize ===" << std::endl;
  if (fBooks.empty()) return true;

  const std::string tag = std::to_string(getpid());
  const std::string csvName = fOutDir + "/NPoT_runs_" + tag + ".csv";
  const std::string chunkName = fOutDir + "/NPoT_chunks_" + tag + ".csv";
  const std::string summaryName = fOutDir + "/NPoT_summary_" + tag + ".csv";
  const std::string rootName = fOutDir + "/NPoT_hists_" + tag + ".root";
  const double nan = std::numeric_limits<double>::quiet_NaN();

  // the ROOT file is opened first: the chunk rating writes its fits into it
  TDirectory *prev = gDirectory;
  TFile *f = TFile::Open(rootName.c_str(), "RECREATE");
  if (f && f->IsZombie()) { delete f; f = nullptr; }
  if (prev) prev->cd();

  std::ofstream csv(csvName.c_str());
  npot::WriteRunsHeader(csv, fCal, fMinNPoT, fMCPositronsPerBunch);

  std::ofstream sumcsv(summaryName.c_str());   // one row per DATA run: everything printed below
  npot::WriteSummaryHeader(sumcsv);

  npot::Sums grand, grandGood;           // all data runs of this job, merged
  std::map<int, std::vector<npot::SummaryField>> summaryRows;
  bool anyIncomplete = false;

  std::cout << "\n==================== TargetNPoT summary ====================\n";
  for (auto &kv : fBooks) {
    const int run = kv.first;
    npot::RunBook &b = kv.second;

    double fm = nan, fs = nan;
    if (!b.isMC && fHistSel.count(run)) { if (!FitCore(fHistSel[run], fm, fs)) { fm = nan; fs = nan; } }
    if (!b.isMC) FitMonitors(b, RunDir(f, run));   // chunk quality: must come before the CSV rows
    if (!b.isMC && fHistBeamX.count(run)) {        // beam position of the run (event by event)
      double mu = nan, sg = nan;
      if (FitCore(fHistBeamX[run], mu, sg, true)) { b.beamXMean = mu; b.beamXSigma = sg; }
      if (FitCore(fHistBeamY[run], mu, sg, true)) { b.beamYMean = mu; b.beamYSigma = sg; }
    }
    if (!b.isMC && b.paperBeam.n > 0) {             // gg paper convention: Gaussian peak and the +-5 sigma window
      typedef npot::PaperBins PB;
      TH1D *hp = new TH1D(("NPoT_paper_run" + std::to_string(run)).c_str(),
                          "nPOT, paper convention ((nPOT - 2000) x 72240/72000), BEAM-triggered events;nPOT_{paper} [e+];events",
                          (int)PB::kN, PB::kLo, PB::kHi);
      hp->SetDirectory(nullptr);
      for (int i = 0; i <= (int)PB::kN + 1; ++i) hp->SetBinContent(i, b.paperBins.cnt[i]);
      hp->SetEntries((double)b.paperBeam.n);
      // start from the events above the nPOT cut, so that empty and cosmic triggers do not pull the start values
      double mu = nan, sg = nan;
      b.paperFitOk = FitGaussAround(hp, b.paperMin.Mean(), b.paperMin.Rms(), mu, sg, true);
      if (b.paperFitOk) { b.paperMean = mu; b.paperSigma = sg; }
      else if (b.paperMin.n > 0) { b.paperMean = b.paperMin.Mean(); b.paperSigma = b.paperMin.Rms(); }
      if (std::isfinite(b.paperMean) && b.paperSigma > 0) {
        b.paperLo = b.paperMean - fPaperNSigma * b.paperSigma;
        b.paperHi = b.paperMean + fPaperNSigma * b.paperSigma;
        b.paperBins.Window(b.paperLo, b.paperHi, b.paper5sN, b.paper5sSum);
      }
      if (TDirectory *d = RunDir(f, run)) d->WriteTObject(hp);
      delete hp;
    }
    npot::WriteRunRow(csv, b, fCal, fm, fs);
    npot::WriteSummaryRow(sumcsv, b, fCal, fm, fs, fMinNPoT, fFineChunk, fQc, fChunkSize, fRequireBeam);   // returns at once for MC
    if (!b.isMC) summaryRows[run] = npot::SummaryFields(b, fCal, fm, fs, fMinNPoT, fFineChunk, fQc, fChunkSize, fRequireBeam);

    std::cout << "Run " << run << (b.isMC ? "  [MC]" : "") << "\n"
              << "  events seen            : " << b.nSeen << "\n";
    if (b.isMC) {
      std::cout << "  MC events              : " << b.mcEvents << "  (nominal N_POT " << b.mcGeneratedNominal
                << " -- replace by MC truth)\n";
      continue;
    }
    const long long span = (b.evtMax >= 0) ? (b.evtMax - b.evtMin + 1) : -1;
    std::cout << "  no target / bad value  : " << b.nNoTarget << " / " << b.nBadValue << "\n"
              << "  valid                  : " << b.valid.n << "   sum " << std::setprecision(10) << b.valid.Sum() << "\n"
              << "  + all detectors        : " << b.allDet.n << "   sum " << b.allDet.Sum() << "\n"
              << "  + nPOT >= " << fMinNPoT << " (SELECTED): " << b.selected.n << "   sum " << b.selected.Sum() << "\n"
              << "  per-bunch mean/rms/skew: " << b.selected.Mean() << " / " << b.selected.Rms() << " / " << b.selected.Skew() << "\n"
              << "  gaussian-core mean x N : " << (std::isfinite(fm) ? fm * (double)b.selected.n : nan)
              << "  (vs exact sum: " << (std::isfinite(fm) && b.selected.Sum() > 0 ? 100. * (fm * b.selected.n - b.selected.Sum()) / b.selected.Sum() : nan) << " %)\n";
    if (span > 0 && span != b.nSeen)
      std::cout << "  WARNING: event-number span " << span << " != events seen " << b.nSeen << " (gaps or partial run)\n";
    if (b.nNonMonotonic > 0)
      std::cout << "  WARNING: " << b.nNonMonotonic << " non-increasing event numbers (duplicates / re-ordering?)\n";

    const double rhos[3] = {fCal.rho, fCal.rhoEstimate, 1.0};
    const char *lab[3] = {"rho=nominal", "rho=estimate", "rho=+1 (max)"};
    for (int i = 0; i < 3; ++i) {
      npot::Uncertainty u = npot::ComputeUncertainty(b.selected, fCal, rhos[i]);
      std::cout << "  N_POT = " << u.sum << " +- " << u.total << " (" << std::setprecision(4) << 100. * u.relTotal
                << " %)   [" << lab[i] << std::setprecision(10) << "]\n";
      if (i == 0)
        std::cout << "      components: slope " << u.uSlope << ", intercept " << u.uIntercept
                  << ", noise " << u.uNoise << ", method " << u.uMethod << ", BTF ref " << u.uRef << "\n";
      if (u.incomplete) anyIncomplete = true;
    }
    if (fDoAlt)
      std::cout << "  two-neighbour definition: N_POT_alt = " << b.selectedAlt.Sum() << " on " << b.selectedAlt.n
                << " events ("
                << (b.selectedAltRef.Sum() > 0 ? 100. * (b.selectedAlt.Sum() - b.selectedAltRef.Sum()) / b.selectedAltRef.Sum() : nan)
                << " % vs stored), " << b.nAltMissing << " selected events without it\n";
    std::cout << "  BEAM-triggered events: " << b.nBeamTrig << (fRequireBeam ? "  (required for SELECTED)" : "") << "\n"
              << "  paper convention (nPOT - " << fPaperOffset << ") x " << std::setprecision(6) << fPaperScale
              << std::setprecision(10) << ", BEAM-triggered events:\n"
              << "      all            : " << b.paperBeam.n << " events, N_POT " << b.paperBeam.Sum() << "\n"
              << "      nPOT >= " << fMinNPoT << "  : " << b.paperMin.n << " events, N_POT " << b.paperMin.Sum() << "\n"
              << "      Gaussian peak  : " << b.paperMean << " +- " << b.paperSigma << (b.paperFitOk ? " (fit)" : " (mean/RMS)") << "\n"
              << "      +-" << fPaperNSigma << " sigma window [" << b.paperLo << ", " << b.paperHi << "]: "
              << b.paper5sN << " events, N_POT " << b.paper5sSum << "\n";
    std::cout << "  tails vs two-neighbour (selected events): R = Q_tails/Q_nb mean " << std::setprecision(5)
              << b.rStudy.MeanR() << " rms " << b.rStudy.RmsR() << " on " << b.rStudy.n << " events; line Q_tails = "
              << b.rStudy.Slope() << " x Q_nb + " << std::setprecision(6) << b.rStudy.Intercept() << " e+\n"
              << "      noise pedestal (non-BEAM triggers, " << b.pedTails.n << " events): 72000 x Q_tails "
              << (b.pedTails.n ? b.pedTails.Mean() : nan) << " e+, 72000 x Q_nb " << (b.pedNb.n ? b.pedNb.Mean() : nan)
              << " e+" << std::setprecision(10) << "\n";
    std::cout << "  beam position (Gaussian fit, selected events): X " << b.beamXMean << " +- " << b.beamXSigma
              << " mm, Y " << b.beamYMean << " +- " << b.beamYSigma << " mm\n";
    if (fPosHists.count(run)) {
      const PosHists &p = fPosHists[run];
      std::cout << "  beam position recomputed from the strips (selected events, mean / RMS of the per-bunch values):\n"
                << std::setprecision(4)
                << "      X: all strips " << p.xCent->GetMean() << " / " << p.xCent->GetRMS()
                << "   3 strips " << p.xCent3->GetMean() << " / " << p.xCent3->GetRMS()
                << "   hottest strip " << p.xMax->GetMean() << " / " << p.xMax->GetRMS()
                << "   width " << p.xRms->GetMean() << " mm\n"
                << "      Y: all strips " << p.yCent->GetMean() << " / " << p.yCent->GetRMS()
                << "   3 strips " << p.yCent3->GetMean() << " / " << p.yCent3->GetRMS()
                << "   hottest strip " << p.yMax->GetMean() << " / " << p.yMax->GetRMS()
                << "   width " << p.yRms->GetMean() << " mm\n"
                << "      reconstruction getX / getY: " << p.xRecoVsCent->GetMean(2) << " / " << p.yRecoVsCent->GetMean(2)
                << " mm   (X shift applied: " << fPosXShift << " mm)" << std::setprecision(10) << "\n";
    }
    if (fEmulState.count(run)) {
      const EmulState &st = fEmulState[run];
      std::cout << "  reconstruction getX rebuilt from the hits (all data events, " << (fEmulRunII ? "Run II" : "Run I")
                << " formula, Ruler " << fEmulRuler << "):\n" << std::setprecision(4)
                << "      events " << st.n << ", reco jobs (profile restarts) " << st.resets
                << ", stored getX reproduced within " << fEmulTol << " mm in "
                << (st.n > 0 ? 100. * (double)st.matched / (double)st.n : nan) << " %\n"
                << "      Qx/T (nPOT >= " << fMinNPoT << "): mean " << (st.nRatio ? (double)(st.sumRatio / st.nRatio) : nan)
                << ", above 1 in " << (st.nRatio ? 100. * (double)st.nRatioAbove1 / (double)st.nRatio : nan)
                << " %; cbar - cmax mean " << (st.nRatio ? (double)(st.sumDC / st.nRatio) : nan) << " channels\n"
                << "      getX the whole run would converge to: "
                << (st.runDen != 0 ? (double)(st.runNum / st.runDen) - 9. + (fEmulRuler - 52.) : nan) << " mm";
      if (st.mismatchHits > 0) std::cout << "   (WARNING: " << st.mismatchHits << " hits with index/channel mismatch)";
      std::cout << std::setprecision(10) << "\n";
    }
    std::cout << "  beam centring: largest Y strip is not the core (id " << fAltCore << ") in "
              << (b.nYMax > 0 ? 100. * (double)b.nYMaxOffCore / (double)b.nYMax : nan) << " % of "
              << b.nYMax << " selected events\n";

    std::cout << "  chunk quality (" << b.chunks.size() << " chunks of " << fChunkSize << " event numbers, "
              << fQc.nSigma << " sigma, mask " << fQc.activeMask << "):\n";
    for (int m = 0; m < npot::kNMon; ++m)
      std::cout << "      " << std::setw(12) << npot::MonName(m) << ": mean " << std::setprecision(6) << b.monFit[m].mean
                << "  sigma " << b.monFit[m].sigma << (b.monFit[m].fitted ? "  (fit)" : "  (robust)")
                << "  from " << b.monFit[m].nChunks << " chunks\n";
    std::cout << std::setprecision(10);
    if (!b.qcApplicable)
      std::cout << "      NOT APPLICABLE (fewer than " << fQc.minChunksForFit << " ratable chunks): no good exposure for this run\n";
    std::cout << "      good " << b.nChunksGood << "  bad " << b.nChunksBad << "  unrated " << b.nChunksUnrated << "\n";
    npot::Uncertainty ug = npot::ComputeUncertainty(b.good, fCal, fCal.rho);
    std::cout << "  GOOD N_POT = " << ug.sum << " +- " << ug.total << " (" << std::setprecision(4) << 100. * ug.relTotal
              << " %), " << (b.selected.Sum() > 0 ? 100. * b.good.Sum() / b.selected.Sum() : nan)
              << " % of the selected exposure" << std::setprecision(10) << "\n";

    const std::string goodName = fOutDir + "/NPoT_goodchunks_run" + std::to_string(run) + ".csv";
    std::ofstream gc(goodName.c_str());
    npot::WriteGoodChunksCsv(gc, b, fQc, fChunkSize);
    gc.close();
    std::cout << "  good-chunk list: " << goodName << "\n";

    grand += b.selected;
    grandGood += b.good;
  }

  if (grand.n > 0 && fBooks.size() > 1) {
    npot::Uncertainty u = npot::ComputeUncertainty(grand, fCal, fCal.rho);
    npot::Uncertainty ug = npot::ComputeUncertainty(grandGood, fCal, fCal.rho);
    std::cout << "TOTAL (merged, calibration terms fully correlated): N_POT = " << std::setprecision(10) << u.sum
              << " +- " << u.total << " (" << std::setprecision(4) << 100. * u.relTotal << " %)\n"
              << "TOTAL GOOD (merged): N_POT = " << std::setprecision(10) << ug.sum
              << " +- " << ug.total << " (" << std::setprecision(4) << 100. * ug.relTotal << " %)\n";
  }
  if (anyIncomplete)
    std::cout << "\n*** INCOMPLETE: method (tails-sum vs calibrated quantity, beam width/position) and BTF-reference\n"
                 "*** systematics are not included. Set NPOT_METHOD_SYST / NPOT_REF_SYST once they are measured.\n";
  std::cout << "============================================================\n"
            << "csv: " << csvName << "\n"
            << "summary csv (one row per run): " << summaryName << "\n"
            << "chunk csv (all chunks, all runs): " << chunkName << "\n" << std::endl;
  csv.close();
  sumcsv.close();
  WriteSummaryVsRun(summaryRows);

  std::ofstream cc(chunkName.c_str());
  npot::WriteChunksCsv(cc, fBooks, fChunkSize);
  cc.close();

  // per-run histograms in a private file, one folder per ru; leave gDirectory as we found it
  if (f) {
    for (auto &kv : fHistValid) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistSel) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistGain) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistYProf) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistYMax) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistBeamX) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistBeamY) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistBeamXY) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistR) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistQQ) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fProfRvsN) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fProfRvsY) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fProfRvsW) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fProfRvsA) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistAsym) RunDir(f, kv.first)->WriteTObject(kv.second);
    for (auto &kv : fHistPedTails) RunDir(f, kv.first)->WriteTObject(kv.second);
    WritePosHistos(f);
    WriteEmulHistos(f);

    for (auto &kv : fBooks) {
      const npot::RunBook &b = kv.second;
      if (b.isMC || b.fineKeyMax < 0) continue;
      const long long k0 = b.fineKeyMin, k1 = b.fineKeyMax;
      const int nb = (int)(k1 - k0 + 1);
      const double lo = (double)(k0 * fFineChunk), hi = (double)((k1 + 1) * fFineChunk);
      const std::string r = std::to_string(kv.first), w = std::to_string(fFineChunk);
      const std::string ax = ";event number;";
      TH1D *hsum = new TH1D(("NPoT_perChunk_sum_run" + r).c_str(),
                            ("sum of nPOT of selected events per " + w + " event numbers" + ax + "sum nPOT [e+]").c_str(), nb, lo, hi);
      TH1D *hmean = new TH1D(("NPoT_perChunk_mean_run" + r).c_str(),
                             ("mean nPOT of selected events per " + w + " event numbers" + ax + "mean nPOT [e+]").c_str(), nb, lo, hi);
      TH1D *hn = new TH1D(("NPoT_perChunk_nsel_run" + r).c_str(),
                          ("selected events per " + w + " event numbers" + ax + "selected events").c_str(), nb, lo, hi);
      // nPOT of every selected event versus its event number (one x bin per fine window)
      TH2D *h2 = new TH2D(("NPoT_vsEvent_run" + r).c_str(),
                          ("nPOT of selected events vs event number" + ax + "nPOT [e+]").c_str(),
                          nb, lo, hi, (int)npot::RunBook::kFineBins, 0., npot::RunBook::kFineMax);
      hsum->SetDirectory(nullptr); hmean->SetDirectory(nullptr); hn->SetDirectory(nullptr); h2->SetDirectory(nullptr);
      for (long long k = k0; k <= k1; ++k) {
        auto it = b.fine.find(k);
        if (it == b.fine.end() || it->second.nSel == 0) continue;     // empty window: leave the bin at 0
        const int bin = (int)(k - k0) + 1;
        hsum->SetBinContent(bin, it->second.sum);
        hmean->SetBinContent(bin, it->second.sum / (double)it->second.nSel);
        hn->SetBinContent(bin, (double)it->second.nSel);
        for (int iy = 0; iy < (int)it->second.h.size(); ++iy)
          if (it->second.h[iy]) h2->SetBinContent(bin, iy + 1, (double)it->second.h[iy]);   // last = overflow
      }
      TDirectory *d = RunDir(f, kv.first);
      d->WriteTObject(hsum); d->WriteTObject(hmean); d->WriteTObject(hn); d->WriteTObject(h2);
      delete hsum; delete hmean; delete hn; delete h2;
    }
    f->Close();
    delete f;
  }
  if (prev) prev->cd();
  return true;
}