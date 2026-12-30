#include <iostream>
#include <TGraph.h>
#include <TGraphErrors.h>
#include "UserAnalysis.hh"
#include "NPoTAnalysis.hh"
#include "GeneralInfo.hh" //TS
#include "ECalSel.hh" //TS
#include "TagAndProbe.hh" //EDM
#include "RunIVSelection.hh" //EDM
#include "ETagAn.hh" //TS
#include "ECalETagMatching.hh" //EDM
#include "ECalCalib.hh"
#include "ECalCalib22.hh" //EDM
#include "NPoTAnalysis.hh" //MR
//#include "IsGGAnalysis.hh" //MR
#include "Is22GGAnalysis.hh" //MR
//#include "Is3GAnalysis.hh" //MR
#include "ETagAnalysis.hh" //AF
#include "DataQuality.hh" //EDM TS
#include "MCTruth.hh"     //MR
#include "MCTruthECal.hh"     //EDM
#include "MCTruthImprovedECal.hh"     //EDM TS
#include "MMTrackDevel.hh" //MM study
#include "MMFindBestTrack.hh" //EDM TS
#include "HistoSvc.hh"
#include "TempCorr.hh"

UserAnalysis::UserAnalysis(TString cfgFile, Int_t verbose)
{
  fVerbose = verbose;
  if (fVerbose) {
    printf("---> Creating UserAnalysis\n");
    printf("     Configuration file %s\n",cfgFile.Data());
    if (fVerbose>1) printf("     Verbose level %d\n",fVerbose);
  }
  fHS = HistoSvc::GetInstance();
  fCfgParser    = new utl::ConfigParser((const std::string)cfgFile.Data());
  TString cfgvalue = TString(fCfgParser->GetSingleArg("GENERAL", "UseMM"));
  fUseMM = false;
  if (cfgvalue=="1") fUseMM = true;
  else fUseMM = false;
  
  fECalCalib    = ECalCalib::GetInstance();
  fECalCalib22    = ECalCalib22::GetInstance();
  //  fMCTruth      = new MCTruth(cfgFile,fVerbose);
  fMCTruth      = MCTruth::GetInstance();
  fMCTruthECal      = MCTruthECal::GetInstance();
  fMCTruthImprovedECal = MCTruthImprovedECal::GetInstance();

  //Physics analysis last reviewed by M. Raggi 05/22
  fNPoTAnalysis = NPoTAnalysis::GetInstance();
  fGeneralInfo = GeneralInfo::GetInstance();
  fECalSel = ECalSel::GetInstance();
  fTagAndProbe = TagAndProbe::GetInstance();
  fRunIVSelection = RunIVSelection::GetInstance();
  //  fECalETagMatching  = ECalETagMatching::GetInstance();
  //  fETagAn  = ETagAn::GetInstance();
  fDataQuality = DataQuality::GetInstance();
  if(fUseMM){
    fMMTrackDevel = MMTrackDevel::GetInstance();
    fMMFindBestTrack = MMFindBestTrack::GetInstance();
  }
  
  //  fIsGGAnalysis = new IsGGAnalysis(cfgFile,fVerbose);
//  fETagAnalysis = new ETagAnalysis(cfgFile,fVerbose);
//  fIs22GGAnalysis = new Is22GGAnalysis(cfgFile,fVerbose);
//  fIs3GAnalysis = new Is3GAnalysis(cfgFile,fVerbose);

  fETagHitsAvail = kFALSE;
  fETagClusAvail = kFALSE;
}

UserAnalysis::~UserAnalysis(){
  delete fCfgParser;
  delete fECalCalib;
  delete fNPoTAnalysis;
  delete fGeneralInfo;
  delete fECalSel;
  delete fTagAndProbe;
  delete fRunIVSelection;
  //  delete fETagAn;
  //  delete fIsGGAnalysis;
  //  delete fETagAnalysis;
  //  delete fIs22GGAnalysis;
  delete fDataQuality;
  //  delete fECalETagMatching;
  delete fMMTrackDevel;
  delete fMMFindBestTrack;
//  delete fIs3GAnalysis;
}

Bool_t UserAnalysis::Init(PadmeAnalysisEvent* event, Bool_t HistoMode, TString InputHistofile, Int_t DBRunNumber){
  if (event->ETagRecoEvent) fETagHitsAvail = kTRUE; // ETag hits are available
  if (event->ETagRecoCl) fETagClusAvail = kTRUE; // ETag hits are available
  fHistoMode = HistoMode;

  if (fVerbose) printf("---> Initializing UserAnalysis\n");
  fEvent = event;
  InitHistos();
  fECalCalib->Init();

  if(fEvent->MCTruthEvent){
     fMCTruth->Init(fEvent);
     fMCTruthECal->Init(fEvent);
     fMCTruthImprovedECal->Init(fEvent);
  }
  fGeneralInfo->Init(fEvent, DBRunNumber);
  fNPoTAnalysis->Init(fEvent);
  if(!fEvent->MCTruthEvent) fECalCalib22->Init(fHistoMode,InputHistofile);
  fDataQuality->Init(fEvent,fHistoMode,InputHistofile);
  fECalSel->Init(fEvent,fHistoMode,InputHistofile);
  
  //TAG AND PROBE VA CHIAMATA DOPO!!!!

//  if (fETagHitsAvail) fETagAn->Init(fEvent);
//  if (fETagHitsAvail) fECalETagMatching->Init(fEvent);
  if(fUseMM){
    fMMTrackDevel->Init(fEvent,fHistoMode,InputHistofile);
    fMMFindBestTrack->Init(fEvent);
  }
  fTagAndProbe->Init(fEvent,fHistoMode,InputHistofile);
  fRunIVSelection->Init(fEvent,fHistoMode,InputHistofile);

  //  fIsGGAnalysis->Init(fEvent);
  //if (fETagHitsAvail && fETagClusAvail)   fETagAnalysis->Init(fEvent);
  //fIs22GGAnalysis->Init(fEvent);
//  fIs3GAnalysis->Init(fEvent);
  return true;
}

Bool_t UserAnalysis::InitHistos(){

  // This will go to the top directory in the output file
  fHS->BookHistoList("TOP","TestTOP",10,0.,10.);

  // No list defined: this will go the EXTRA directory in the output file
  fHS->BookHisto("Test",10,0.,10.);
  fHS->CreateList("MyHistos");
  fHS->BookHistoList("MyHistos","Trigger Mask",256,0.,256.);
  fHS->BookHistoList("MyHistos","Triggers",8,0.,8.);
  fHS->BookHistoList("MyHistos","NPoTs",500,0.,50000.);
  fHS->BookHisto2List("MyHistos","Test2D",10,0.,10.,10,0.,10.);

  // Histograms for MCTruth information
  fHS->CreateList("MCTruth");
  fHS->BookHistoList("MCTruth","Vertices",10,0.,10.); // Number of vertices in event
  fHS->BookHistoList("MCTruth","Vertex Type",10,0.,10.); // 0:eBrem - 1:eIoni - 2:annihil - 9:other
  fHS->BookHistoList("MCTruth","Bremstrahlung Gamma Energy",1000,0.,1000.);

  return true;
}

#define ABS(x)  ((x) > 0 ? (x):(-x))

Bool_t UserAnalysis::Process(){

  UInt_t trigMask = fEvent->RecoEvent->GetTriggerMask();
  if(fEvent->RecoEvent->GetEventNumber() % 1000 == 0) {
    printf("Processing event %d \n", fEvent->RecoEvent->GetEventNumber());
  }
  fHS->FillHistoList("MyHistos","Trigger Mask",trigMask,1.);
  for (int i=0;i<8;i++) { if (trigMask & (1 << i)) fHS->FillHistoList("MyHistos","Triggers",i,1.); }
  fGeneralInfo->Process();
  if(fEvent->MCTruthEvent) fMCTruthECal->Process();
  if(fEvent->MCTruthEvent) fMCTruthImprovedECal->Process();
  fNPoTAnalysis->Process();

  //  if(fNPoTAnalysis->GetNPoT()<5000.) return true;   //cut on events with less than 5000 POTs //Commented by Beth 20/9/21 for X17 analysis
  fECalCalib->Process(fEvent);
  if(!(fEvent->RecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED))){
    fDataQuality->Process();
    fECalCalib22->Process(fEvent);
  }
  if(fUseMM){
    fMMFindBestTrack->Process();
  }

  fECalSel->ProcessForCalib();

  fECalSel->Process();
//  if (fETagHitsAvail) {
//    fETagAn->Process();
//    fECalETagMatching->Process();
//  }
  if(fUseMM){
    fMMTrackDevel->Process();
  }
  fTagAndProbe->Process();
  fRunIVSelection->Process();

  //  fIsGGAnalysis->Process();
  //fIs22GGAnalysis->Process();
//  fIs3GAnalysis->Process();   
  //if (fETagHitsAvail && fETagClusAvail) fETagAnalysis->Process();

  /*
  for(int ipv = 0;ipv <  fEvent->PVetoRecoEvent->GetNHits(); ipv++) {
    double tPv = fEvent->PVetoRecoEvent->Hit(ipv)->GetTime();
    int chPV = fEvent->PVetoRecoEvent->Hit(ipv)->GetChannelId();
    //Correct the PVeto timing:
    // linear inyterpolation 
    //tPv = tPv - (30.9219 + 0.137262*chPV);
    // channel by channel 
    tPv = tPv - timeOffsetPVeto[chPV];
    fEvent->PVetoRecoEvent->Hit(ipv)->SetTime(tPv);
  }
  */

  /*
  //Calo-Calo checks
  for(int ical = 0;ical <  fEvent->ECalRecoCl->GetNElements(); ical++) {
    double eECal =  fEvent->ECalRecoCl->Element(ical)->GetEnergy();
    double tECal =  fEvent->ECalRecoCl->Element(ical)->GetTime();
    TVector3 pos1 =  fEvent->ECalRecoCl->Element(ical)->GetPosition();
    fHS->FillHisto("ECalClEnergy",eECal,1);
  }
  */

  // MCTruth analysis
  if (fEvent->MCTruthEvent) {
    fHS->FillHistoList("MCTruth","Vertices",fEvent->MCTruthEvent->GetNVertices(),1.);
    if (fEvent->MCTruthEvent->GetNVertices()>0) {
      for(Int_t iV = 0; iV<fEvent->MCTruthEvent->GetNVertices(); iV++) {
	TMCVertex* mcVtx = fEvent->MCTruthEvent->Vertex(iV);
	if (mcVtx->GetProcess() == "eBrem") {
	  fHS->FillHistoList("MCTruth","Vertex Type",0,1.);
	  for(Int_t iO = 0; iO<mcVtx->GetNParticleOut(); iO++) {
	    TMCParticle* mcOPart = mcVtx->ParticleOut(iO);
	    if (mcOPart->GetPDGCode() == 22) {
	      fHS->FillHistoList("MCTruth","Bremstrahlung Gamma Energy",mcOPart->GetEnergy(),1.);
	    }
	  }
	} else if (mcVtx->GetProcess() == "eIoni") {
	  fHS->FillHistoList("MCTruth","Vertex Type",1,1.);
	} else if (mcVtx->GetProcess() == "annihil") {
	  fHS->FillHistoList("MCTruth","Vertex Type",2,1.);
	} else {
	  fHS->FillHistoList("MCTruth","Vertex Type",9,1.);
	}
      }
    }
  }
  
  return true;
}

Bool_t UserAnalysis::Finalize()
{
  if (fVerbose) printf("---> Finalizing UserAnalysis\n");
  if(fEvent->MCTruthEvent){
     fMCTruth->Finalize();
     fMCTruthECal->Finalize();
     fMCTruthImprovedECal->Finalize();

  }
  fNPoTAnalysis->Finalize();
  fECalSel->Finalize();
  fTagAndProbe->Finalize();
  fRunIVSelection->Finalize();
//  if (fETagHitsAvail) fETagAn->Finalize();
//  if (fETagHitsAvail) fECalETagMatching->Finalize();
  //  fIsGGAnalysis->Finalize();
  //if (fETagHitsAvail && fETagClusAvail)  fETagAnalysis->Finalize();
  //fIs22GGAnalysis->Finalize();
  if(!fEvent->MCTruthEvent)fECalCalib22->Finalize();
  fECalCalib->Finalize();
  fDataQuality->Finalize();
//  fIs3GAnalysis->Finalize();
  if(fUseMM){
    fMMTrackDevel->Finalize();
    fMMFindBestTrack->Finalize();
  }
//  // TGraph example
//  Double_t x[5] = {1.,2.,3.,4.,5.};
//  Double_t xe[5] = {.1,.1,.2,.2,.3};
//  Double_t y[5] = {2.,4.,6.,8.,10.};
//  Double_t ye[5] = {.1,.1,.2,.2,.3};
//  TGraph* g = new TGraph(5,x,y);
//  fHS->SaveTGraphList("MyHistos","TestTGraph",g);
//  TGraphErrors* ge = new TGraphErrors(5,x,y,xe,ye);
//  fHS->SaveTGraphList("MyHistos","TestTGraphErrors",ge);
  return true;
}
