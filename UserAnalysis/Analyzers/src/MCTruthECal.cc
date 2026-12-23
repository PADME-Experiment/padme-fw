#include "MCTruthECal.hh"
#include "TLorentzVector.h"
#include <iostream>
#include <stdlib.h>
#include <stdio.h>
#include "TMath.h"
#include "TString.h"
#include <string>
#include <fstream>
#include <sstream>
#include <sys/stat.h>



//Added the Finstance to allow to use the information in all the enalyzers
MCTruthECal* MCTruthECal::fInstance = 0;
MCTruthECal* MCTruthECal::GetInstance()
{
  if ( fInstance == 0 ) { fInstance = new MCTruthECal(); }
  return fInstance;
}

MCTruthECal::MCTruthECal(TString cfgFile, Int_t verbose)
{
  //  Neve=0;
  fVerbose = verbose;
  if (fVerbose) {
    printf("---> Creating MCTruthECal\n");
    printf("     Configuration file %s\n",cfgFile.Data());
    if (fVerbose>1) printf("     Verbose level %d\n",fVerbose);
  }
  fHS = HistoSvc::GetInstance();
  fCfgParser = new utl::ConfigParser((const std::string)cfgFile.Data());
}

MCTruthECal::~MCTruthECal(){
  delete fCfgParser;
  //delete fRndm;
}

Bool_t MCTruthECal::Init(PadmeAnalysisEvent* event){
  if (fVerbose) printf("---> Initializing MCTruthECal\n");
  fEvent = event;
  fECal_clEvent = fEvent->ECalRecoCl; 
  fGeneralInfo = GeneralInfo::GetInstance();
  fXMin = -21.*(14+0.5);
  fXMax = 21.*(14+0.5);
  fXW = 21; // mm
  fNXBins = (fXMax-fXMin)/fXW;
  fYMin = -21.*(14+0.5);
  fYMax = 21.*(14+0.5);
  fYW = 21; // mm
  fNYBins = (fYMax-fYMin)/fYW;

  TString mapname = "Analyzers/ECal_map_2.txt";
  

  std::ifstream MapFile(mapname.Data());
  std::string line;
  if(MapFile.is_open()){
    int SU,px,py,BN,CH, isdead, HVslot, HVchannel;
    while(getline(MapFile,line)){
      std::stringstream(line) >> SU >> px >> py >> BN >> CH >> isdead >> HVslot >> HVchannel;
      fCellMap[100*px+py] = 1;
      
      }
  }else{
    std::cout<<"file 'Analyzers/ECal_map_2.txt' not found -->check your paths"<<std::endl;
    exit(1);
  }

  InitHistos();
  hBrem->GetXaxis()->SetLimits(0,400);
  heIoni->GetXaxis()->SetLimits(0,400);
  hAnnihil->GetXaxis()->SetLimits(0,400);
  return true;
}

Bool_t MCTruthECal::InitHistos(){
  //MCTruthECal directory will contain all histograms related to this analysis
  //Histograms for MCTruthECal information
  //Int_t    NBinE=600.;
  //Double_t MaxE=NBinE;
  TString processIDs[]={"eIoni", "eBrem", "annihil", "Bhabha","Babayaga","BeamBkgEIoni", "BeamBkgBrem","BeamBkgPulsed","BeamBkgCollim1","BeamBkgCollimOther","NoVtx"};
  const int NprocessAvailable = sizeof(processIDs) / sizeof(processIDs[0]); // size set by the list above

  fHS->CreateList("MCTruthECal");
  fHS->BookHisto2List("MCTruthECal", "VtxPosXY", 400, -100, 100,400, -100, 100);
  fHS->BookHisto2List("MCTruthECal", "VtxPosXY_nobeamandbrem", 400, -100, 100,400, -100, 100);
  fHS->BookHisto2List("MCTruthECal", "PYvsPX_nobeamandbrem", 400, -100, 100,400, -100, 100);

  fHS->BookHistoList("MCTruthECal","DTCluVtx",100,-10.,10.); 
  fHS->BookHistoList("MCTruthECal","NPcleOut",10,0,10);	
  fHS->BookHistoList("MCTruthECal","ProcessID",7,-0.5,6.5);	
  fHS->BookHistoList("MCTruthECal","dRCluVtx",610,0.,305.); //TMath::Sqrt(((fXMax+fXMin)*(fXMax+fXMin))+((fYMax+fYMin)*(fYMax+fYMin))));
  fHS->BookHistoList("MCTruthECal","dXCluVtx",600,-2.*fXMax,2.*fXMax);
  fHS->BookHisto2List("MCTruthECal","dXvsXCluVtx",600, -300, 300, 600,-2.*fXMax,2.*fXMax);
  fHS->BookHistoList("MCTruthECal","dYCluVtx",600,-2.*fYMax,2.*fYMax);
  fHS->BookHisto2List("MCTruthECal","dYvsYCluVtx",600, -300, 300, 600,-2.*fYMax,2.*fYMax);
  fHS->BookHisto2List("MCTruthECal","dXvsPxovPzCluVtx",600,-3,3, 600,-2.*fYMax,2.*fYMax);
  fHS->BookHisto2List("MCTruthECal","dYvsPyovPzCluVtx",600,-3,3, 600,-2.*fYMax,2.*fYMax);
  fHS->BookHistoList("MCTruthECal","EPcle",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss",100,0,400);
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue"),100, 0,300, 100, -100,100 );
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue_Babayaga"),100, 0,300, 100, -100,100 );
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue_BabayagaGG"),100, 0,300, 100, -100,100 );
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue_eBrem"),100, 0,300, 100, -100,100 );
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue_eIoni"),100, 0,300, 100, -100,100 );
  fHS->BookHisto2List("MCTruthECal",Form("DEvsEtrue_annihil"),100, 0,300, 100, -100,100 );

  fHS->BookHistoList("MCTruthECal", "NPcles", 10, -0.5, 10.5);

  fHS->BookHistoList("MCTruthECal","EPcleTag",200,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleTagandProbe",200,0,400);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0",400,-400,400);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass",400,-400,400);
  
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_eBrem",200,-50,50);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_annihil",200,-50,50);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_eIoni",200,-50,50);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_Bhabha",200,-50,50);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_Babayaga",200,-50,50);
  fHS->BookHistoList("MCTruthECal","EbeamE1E0Ass_BabayagaGG",200,-50,50);

  fHS->BookHistoList("MCTruthECal","EPcle_eBrem",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_eBrem",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcle_annihil",100,0,400);
  fHS->BookHisto2List("MCTruthECal","EPcleVsTheta_annihil",300,-3.14, 3.14, 100,0,400);
  fHS->BookHisto2List("MCTruthECal","EPcleVsTheta_Babayaga",300,-3.14, 3.14, 100,0,400);
  fHS->BookHisto2List("MCTruthECal","EPcleVsTheta_BabayagaGG",300,-3.14, 3.14, 100,0,400);
  fHS->BookHisto2List("MCTruthECal","EPcleVsTheta_eBrem",300,-3.14, 3.14, 100,0,400);
  fHS->BookHisto2List("MCTruthECal","EPcleVsTheta_eIoni",300,-3.14, 3.14, 100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_annihil",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcle_eIoni",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_eIoni",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcle_Bhabha",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcle_Babayaga",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcle_BabayagaGG",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_Bhabha",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_Babayaga",100,0,400);
  fHS->BookHistoList("MCTruthECal","EPcleAss_BabayagaGG",100,0,400);
  fHS->BookHistoList("MCTruthECal","ETrue_Babayaga",100,14,20);
  fHS->BookHistoList("MCTruthECal","EReco_Babayaga",400,100,300);
  fHS->BookHistoList("MCTruthECal","ETrue_Babayaga_atcalo",400,100,300);
  fHS->BookHistoList("MCTruthECal","EReco_Babayaga_atcalo",400,100,300);
  fHS->BookHisto2List("MCTruthECal","ETruevsNPcle_atcalo_Babayaga",10,0,10, 400,100,300);
  fHS->BookHisto2List("MCTruthECal","ERecovsNPcle_Babayaga",10,0,10, 400,100,300);

  
  fHS->BookHisto2List("MCTruthECal","R1vsR2_eIoni",350,0,350,350,0,350);
  fHS->BookHisto2List("MCTruthECal","E1vsR1_eIoni",300,50,350,400,0,400);
  fHS->BookHisto2List("MCTruthECal","E2vsR2_eIoni",300,50,350,400,0,400);
  fHS->BookHisto2List("MCTruthECal","XYmap",30,0,29,30,0,29);
  fHS->BookHisto2List("MCTruthECal","XYmapEw",30,0,29,30,0,29);
  fHS->BookHisto2List("MCTruthECal","XYmapAss",30,0,29,30,0,29);
  fHS->BookHisto2List("MCTruthECal","XY_DE",30,0,29,30,0,29);
  fHS->BookHisto2List("MCTruthECal","XYmapEwAss",30,0,29,30,0,29);
  fHS->BookHistoList("MCTruthECal","dECluVtx",400,-400,400);
  fHS->BookHisto2List("MCTruthECal","dEvsECluVtx",500,0,1000,400,-400,400);
  hAnnihil = fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_annihil",400,0,400,400,-400,400);
  fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_Babayaga",400,0,400,400,-400,400);
  fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_BabayagaGG",400,0,400,400,-400,400);
  fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_Bhabha",1000,0,400,400,-400,400);
  hBrem    = fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_eBrem",400,0,400,400,-400,400);
  heIoni   = fHS->BookHisto2List("MCTruthECal","dEvsECluVtx_eIoni",400,0,400,400,-400,400);

  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_annihil"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_annihil"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_annihil") ,600, -300, 300 ,600, -300, 300);

  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_eBrem"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_eBrem"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_eBrem") ,600, -300, 300 ,600, -300, 300);

  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_eIoni"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_eIoni"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_eIoni") ,600, -300, 300 ,600, -300, 300);

  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_Bhabha"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_Bhabha"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_Bhabha") ,600, -300, 300 ,600, -300, 300);

  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_Babayaga"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_Babayaga"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_Babayaga") ,600, -300, 300 ,600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("COGXY_Babayaga") ,600, -300, 300 ,600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("COGXY_BabayagaGG") ,600, -300, 300 ,600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("COGXY_eBrem") ,600, -300, 300 ,600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("COGXY_annihil") ,600, -300, 300 ,600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("COGXY_eIoni") ,600, -300, 300 ,600, -300, 300);


  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGX_BabayagaGG"),600, -300, 300);
  fHS->BookHistoList("MCTruthECal",Form("DeltaCOGY_BabayagaGG"), 600, -300, 300);
  fHS->BookHisto2List("MCTruthECal",Form("DeltaCOGXvsCOGY_BabayagaGG") ,600, -300, 300 ,600, -300, 300);


  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_annihil",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_Bhabha",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_Babayaga",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_BabayagaGG",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_eIoni",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle_eBrem",200,0, 400, 100, 0, 100);
  fHS->BookHisto2List("MCTruthECal","Chi2PositionvsEPcle",200,0, 400, 100, 0, 100);

  fHS->BookHistoList("MCTruthECal","Chi2Position",100, 0, 100);
  fHS->BookHistoList("MCTruthECal","NPcleClu", 5, -2.5, 2.5);
  fHS->BookHistoList("MCTruthECal","NCluVtx", 10, 0, 10);
  fHS->BookHistoList("MCTruthECal","dXAss",300,-2.*fXMax,2.*fXMax);
  fHS->BookHistoList("MCTruthECal","dYAss",300,-2.*fYMax,2.*fYMax);
  fHS->BookHistoList("MCTruthECal","dRAss",200,-50,50);
  fHS->BookHisto2List("MCTruthECal","dRAssvsRtrue",250,100,350, 200,-50,50);

  // Per-process histograms for the beam-background processes (BeamBkg* in processIDs), filled in Process()
  // with Form("<name>_%s", mcVtx->GetProcess()). Same binning as the eBrem versions booked above.
  // The signal processes keep their hand-booked histograms above.
  for (int ip = 0; ip < NprocessAvailable; ip++) {
    const char* proc = processIDs[ip].Data();
    if (!processIDs[ip].BeginsWith("BeamBkg")) continue;
    fHS->BookHistoList ("MCTruthECal", Form("EPcle_%s", proc), 100, 0, 400);
    fHS->BookHistoList ("MCTruthECal", Form("EPcleAss_%s", proc), 100, 0, 400);
    fHS->BookHisto2List("MCTruthECal", Form("EPcleVsTheta_%s", proc), 300, -3.14, 3.14, 100, 0, 400);
    fHS->BookHisto2List("MCTruthECal", Form("DEvsEtrue_%s", proc), 100, 0, 300, 100, -100, 100);
    fHS->BookHisto2List("MCTruthECal", Form("dEvsECluVtx_%s", proc), 400, 0, 400, 400, -400, 400);
    fHS->BookHisto2List("MCTruthECal", Form("Chi2PositionvsEPcle_%s", proc), 200, 0, 400, 100, 0, 100);
    fHS->BookHistoList ("MCTruthECal", Form("EbeamE1E0Ass_%s", proc), 200, -50, 50);
    fHS->BookHisto2List("MCTruthECal", Form("COGXY_%s", proc), 600, -300, 300, 600, -300, 300);
  }

  return true;
}

Bool_t MCTruthECal::Process(){
  // MCTruthECal analysis
  
  // particle codes: 22 photon 11 electrons positron -11
  if(fEvent->RecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED)){
    //std::cout<<"Event: "<<fEvent->RecoEvent->GetEventNumber()<<std::endl;
    CorrelateVtxClu();
    return true;
  }else{
    return false;
  }
}



Bool_t MCTruthECal::CorrelateVtxClu(){
  CluVtxCorr.clear(); //cluster-vertex couple 1-1. correspondence
  VtxCluCorr.clear(); //vertex-list of clusters associated to the vertex
  CluPcleCorr.clear();  //cluster-list of particles candidates (particle out from the vertex) couple
  //REMOVE LATER
  // std::map<Int_t, Int_t> CluVtxCorr; //cluster-vertex couple
  // std::map<Int_t, std::vector<Int_t>> CluPcleCorr; //cluster-list of particles candidates (particle out from the vertex) couple
  // std::map<Int_t, std::vector<Int_t>> VtxCluCorr; 

  
  
  TVector3 cluPos, VtxPos;

  TRecoVCluster* clu;
  double cluEnergy=0;
  //double mcIPartE;
  double VtxTime;
  double cluTime =-99;
  int NCluVtx    =0;
  double cVal = 30.; //cm/ns

  double TOFoffset = 13.6; //ns --> TOF offset moving towards the calorimeter //just assigned default value, evaluated precisely later in the code
  const double DTlow     = -2.00;//4.0; //from fit on DT
  const double DTup      = 7.27;//6.0; //from fit on DT
  const double muX       =  1.442; //0.868;//1.389; //from fit on DX
  const double muY       = -0.0731;//-0.100; //from fit on DY
  const double sigmaX    = 10.57;//7.232; //from fit on DX
  const double sigmaY    = 10.5;//7.632; //from fit on DY


  //Loop on vertex
  for(Int_t iV = 0; iV < fEvent->MCTruthEvent->GetNVertices(); iV++) {
    
      Int_t CluPcleOut[NPcles]={-1,-1, -1,-1, -1,-1, -1,-1, -1,-1}; //2 is the maximum number of plces out from a vertex, initialized to -1 so that when a pcle is associated with a cluster the value becomes 1
      Int_t CluPcleOutFlag[NPcles]={-1,-1, -1,-1, -1,-1, -1,-1, -1,-1};  //2 is the maximum number of plces out from a vertex, initialized to -1 so that when a pcle is associated with a cluster the value becomes 1
      Int_t Extrapolation[NPcles]={-1,-1, -1,-1, -1,-1, -1,-1, -1,-1}; 
      Double_t EPcleOut[NPcles]={-1,-1, -1,-1, -1,-1, -1,-1, -1,-1}; 
      TVector3 cluPosOut[NPcles];
      TVector3 cluPosOutRel[NPcles];
      Double_t ECluOut[NPcles] ={-1,-1, -1,-1, -1,-1, -1,-1, -1,-1}; 
      mcVtx = fEvent->MCTruthEvent->Vertex(iV);
      
      VtxPos = mcVtx->GetPosition();
      if (VtxPos.Z() > 0) continue; // skip vertices in the ECal
      //add
      fHS->FillHistoList("MCTruthECal","NPcleOut",mcVtx->GetNParticleOut(),1.);	
       if(mcVtx->GetProcess() =="eBrem"){
          fHS->FillHistoList("MCTruthECal","ProcessID",0.,1.);
          }else if(mcVtx->GetProcess() =="eIoni"){ 
          fHS->FillHistoList("MCTruthECal","ProcessID",1.,1.);
          }else if(mcVtx->GetProcess()=="annihil"){
          fHS->FillHistoList("MCTruthECal","ProcessID",2.,1.);
          }else if (mcVtx->GetProcess()=="Bhabha"){
          fHS->FillHistoList("MCTruthECal","ProcessID",4.,1.);	
          }else if (mcVtx->GetProcess()=="Babayaga"){
          // std::cout<<mcVtx->GetNParticleOut()<<std::endl;
          fHS->FillHistoList("MCTruthECal","ProcessID",5.,1.);
          }else if (mcVtx->GetProcess()=="BabayagaGG"){
          // std::cout<<mcVtx->GetNParticleOut()<<std::endl;
          fHS->FillHistoList("MCTruthECal","ProcessID",6.,1.);
          }else{
          fHS->FillHistoList("MCTruthECal","ProcessID",7.,1.);
          }	

      
      //pcleOut, x e y all'ecal
      //loop on vtx pcle out
      //if(mcVtx->GetProcess().CompareTo("BabayagaGG")!=0) continue;
      TLorentzVector sumBabayaga;
      sumBabayaga.SetXYZT(0.,0.,0.,0.);
      Double_t enSum =0;
      //Double_t enSum_atcalo =0;
      Double_t enTrue =0;
      Double_t enTrue_atcalo =0;
      int npclesass=0;
      fHS->FillHisto2List("MCTruthECal", "VtxPosXY", VtxPos.X(), VtxPos.Y());

      fHS->FillHistoList("MCTruthECal", "NPcles", mcVtx->GetNParticleOut()-2);

      for(Int_t iO = 0; iO<mcVtx->GetNParticleOut(); iO++) {

          TMCParticle* mcOPart = mcVtx->ParticleOut(iO);
        
          Double_t pcleE=mcOPart->GetEnergy();
          TVector3 pclePos = VtxPos;
          enTrue+=pcleE;
          TVector3 pcleMom =mcOPart->GetMomentum();
          if (!(VtxPos.X() > -5. && VtxPos.X() < 37. && VtxPos.Y() > -7. && VtxPos.Y() < -3.)){
            fHS->FillHisto2List("MCTruthECal", "PYvsPX_nobeamandbrem", pcleMom.X(), pcleMom.Y());
            fHS->FillHisto2List("MCTruthECal", "VtxPosXY_nobeamandbrem", VtxPos.X(), VtxPos.Y());
          }
          TLorentzVector pcle;
          pcle.SetXYZT(pcleMom.X(), pcleMom.Y(), pcleMom.Z(), pcleE);
          sumBabayaga+=pcle;
          TVector3 VtxPosAtCalo;
          VtxPosAtCalo.SetZ(fGeneralInfo->GetCOG().Z());//-72.8); //removed 6.5X0 faccia calorimetro
          VtxPosAtCalo.SetX(pclePos.X()+((pcleMom.X()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
          VtxPosAtCalo.SetY(pclePos.Y()+((pcleMom.Y()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
       
          int icellX = VtxPosAtCalo.X()/cellSize + ncells/2;
          int icellY = VtxPosAtCalo.Y()/cellSize + ncells/2;
          //
          
          //if (mcVtx->GetProcess()=="Babayaga") std::cout<<"en prima cut"<<mcOPart->GetEnergy()<<std::endl;
          if(icellX>ncells || icellX<0) continue;
          if(icellY>ncells || icellY<0) continue;
          
          //Double_t PhiPcle0 = TMath::ATan2(VtxPosAtCalo.Y(),VtxPosAtCalo.X());

          //if(abs((abs(PhiPcle0)-TMath::Pi()/2))<TMath::Pi()/6) continue;
          //if ((TMath::Abs(TMath::Cos(PhiPcle0)) < 0.7648) ) continue;

          // if (icellY > 26) continue; //magnet shadow for the 1st clu
          // if (icellY < 4) continue; //magnet shadow for the 1st clu
          

          if(fCellMap[100*icellX+icellY]!=1) continue; //controlla mappa calorimetro
          //if (mcVtx->GetProcess()=="Babayaga") std::cout<<"en DOPO cut"<<mcOPart->GetEnergy()<<std::endl;

          // if (VtxPosAtCalo.Perp() < fGeneralInfo->GetRadiusMin()) continue; // cluster should be within the radius range of the 2gamma cluster pair //for tag and probe comparison
          // if (VtxPosAtCalo.Perp() > 300.) continue; // cluster should be within the radius range of the 2gamma cluster pair
          

          // if (pcleE < fGeneralInfo->GetEnergyMin()) continue; // cluster should be within the energy range of the 2gamma cluster pair //for tag and probe comparison
          // if (pcleE > fGeneralInfo->GetEnergyMax()) continue; // cluster should be within the energy range of the 2gamma cluster pair
          
          
          
          Extrapolation[iO]=1;
          EPcleOut[iO]=pcleE;
          

          fHS->FillHisto2List("MCTruthECal","XYmapEw",icellX,icellY, pcleE);

          //fHS->FillHisto2List("MCTruthECal","XYmapEw",icellX,icellY, pcleE);
          Bool_t notClosetoDead=true;
          // notClosetoDead = (icellX == 23 || icellX == 24 || icellX == 25 || icellX == 26 || icellX == 27);
          // notClosetoDead = !(notClosetoDead && (icellY == 7 || icellY == 8|| icellY == 9));
          if(1){//((TMath::Abs(TMath::Cos(PhiPcle0)) > 0.7648) )) {
            if(notClosetoDead)fHS->FillHistoList("MCTruthECal","EPcle",pcleE, 1.);
            if(pcleE > 110. && pcleE < 200)fHS->FillHisto2List("MCTruthECal","XYmap",icellX,icellY, 1.);

          }
          TLorentzVector labMomenta, labMomentaCM;
          labMomenta.SetVectM(pcleMom, 0.); // define a photon-like tlorentzVector
          labMomentaCM.SetVectM(labMomenta.Vect(), 0);
          labMomentaCM.Boost(-fGeneralInfo->GetBoost());
          double theta = labMomentaCM.Vect().Theta();
          fHS->FillHistoList("MCTruthECal",Form("EPcle_%s",mcVtx->GetProcess().Data()),pcleE);
          fHS->FillHisto2List("MCTruthECal",Form("EPcleVsTheta_%s",mcVtx->GetProcess().Data()), theta, pcleE);
          Double_t Rpcle = TMath::Sqrt((VtxPosAtCalo.X()*VtxPosAtCalo.X())+(VtxPosAtCalo.Y()*VtxPosAtCalo.Y()));

          TOFoffset = TMath::Sqrt(((Rpcle*Rpcle)+(fGeneralInfo->GetCOG().Z()*fGeneralInfo->GetCOG().Z())))/(10*cVal); // ns -->c is in cm/ns, R is in mm and 
          //std::cout<<"Rpcle: "<<Rpcle<<" fGeneralInfo->GetCOG().Z(): "<<fGeneralInfo->GetCOG().Z()<<" TOFoffset:"<<TOFoffset<<std::endl;
          VtxTime   = mcVtx->GetTime()+TOFoffset; 
          NCluVtx =0;
          Double_t tempChiPos = 10;
          Int_t cluIdx =-1;
          Double_t DeltaXass=-999, DeltaYass=-999;
            //Loop on clu
          for (int h1=0; h1< fECal_clEvent->GetNElements(); ++h1) {
              clu = fECal_clEvent->Element((int)h1);
              cluEnergy = clu->GetEnergy();
              cluTime = clu->GetTime();
              cluPos.SetXYZ(
                  clu->GetPosition().X(),
                  clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z()); 
              fHS->FillHistoList("MCTruthECal","DTCluVtx",cluTime-VtxTime,1.);

              // std::cout<<"muoio nel loop cluster"<<std::endl;
                  if((cluTime-VtxTime)>DTlow && (cluTime-VtxTime)<DTup){        

                    Double_t DeltaR = TMath::Sqrt(((VtxPosAtCalo.X()-cluPos.X())*(VtxPosAtCalo.X()-cluPos.X()))+((VtxPosAtCalo.Y()-cluPos.Y())*(VtxPosAtCalo.Y()-cluPos.Y())));
                    Double_t DeltaX = VtxPosAtCalo.X()-cluPos.X();
                    Double_t DeltaY = VtxPosAtCalo.Y()-cluPos.Y();

                    fHS->FillHistoList("MCTruthECal","dXCluVtx",DeltaX,1.);
                    fHS->FillHisto2List("MCTruthECal","dXvsXCluVtx",VtxPosAtCalo.X(),DeltaX,1.);
                    fHS->FillHistoList("MCTruthECal","dYCluVtx",DeltaY,1.);
                    fHS->FillHisto2List("MCTruthECal","dYvsYCluVtx",VtxPosAtCalo.Y(),DeltaY,1.);
                    fHS->FillHistoList("MCTruthECal","dRCluVtx",DeltaR,1.);
                    fHS->FillHisto2List("MCTruthECal","dXvsPxovPzCluVtx",pcleMom.X()/pcleMom.Z() ,DeltaX,1.);
                    fHS->FillHisto2List("MCTruthECal","dYvsPyovPzCluVtx", pcleMom.Y()/pcleMom.Z(),DeltaY,1.);
                    fHS->FillHistoList("MCTruthECal","dECluVtx",pcleE-cluEnergy,1.);
                    fHS->FillHisto2List("MCTruthECal","dEvsECluVtx",pcleE, pcleE-cluEnergy, 1.);
                    fHS->FillHisto2List("MCTruthECal",Form("dEvsECluVtx_%s",mcVtx->GetProcess().Data()),pcleE, pcleE-cluEnergy, 1.);
                    
                    double Chi2X= (muX-DeltaX)/sigmaX;
                    double Chi2Y= (muY-DeltaY)/sigmaY;

                    fHS->FillHistoList("MCTruthECal","Chi2Position",TMath::Sqrt((Chi2X*Chi2X)+(Chi2Y*Chi2Y)), 1.);
                    fHS->FillHisto2List("MCTruthECal","Chi2PositionvsEPcle",pcleE, TMath::Sqrt((Chi2X*Chi2X)+(Chi2Y*Chi2Y)), 1.);
                    fHS->FillHisto2List("MCTruthECal",Form("Chi2PositionvsEPcle_%s",mcVtx->GetProcess().Data()),pcleE, TMath::Sqrt((Chi2X*Chi2X)+(Chi2Y*Chi2Y)), 1.);
                    
                    Double_t ChiValue = TMath::Sqrt((Chi2X*Chi2X)+(Chi2Y*Chi2Y));
                    if(ChiValue < (pow(TMath::E(), (2.89-0.051*pcleE))+ 4.5)) //QUIIII  if(TMath::Sqrt((Chi2X*Chi2X)+(Chi2Y*Chi2Y))<4.5)
                    {
                      NCluVtx +=1;

                      if(ChiValue<tempChiPos){ //prendo il miglior Chi2 nel range
                        CluPcleOutFlag[iO]= 1; 
                        cluIdx = h1;
                        tempChiPos = ChiValue;
                        DeltaXass = DeltaX;
                        DeltaYass = DeltaY;
                      }
                      //chiude NCluVtx
                    } //chiude if Chi2
              } //chiude DT             
            } //chiude for clu
          // std::map<Int_t, Int_t> CluVtxCorr; //cluster-vertex couple
          // std::map<Int_t, std::vector<Int_t>> CluPcleCorr; //cluster-list of particles candidates (particle out from the vertex) couple
          // std::map<Int_t, std::vector<Int_t>> VtxCluCorr; 

            //VtxCluCorr[iV] = CluPcleOut;
            if(CluPcleOutFlag[iO]==1) {
               CluVtxCorr.insert({cluIdx, iV}); //correct 
               auto it = CluPcleCorr.find(cluIdx);
               if(it != CluPcleCorr.end()) {
                  it->second.push_back(iO);
               }
               else {
                  CluPcleCorr.insert({cluIdx, std::vector<Int_t>{iO}});
               }
              auto it2 = VtxCluCorr.find(iV);
               if(it2 != VtxCluCorr.end()) {
                  it2->second.push_back(cluIdx);
               }
               else {
                  VtxCluCorr.insert({iV, std::vector<Int_t>{cluIdx}});
               }
              //flagga il cluster associato
              CluPcleOut[iO]= cluIdx; //salva indice cluster degli associati
              clu = fECal_clEvent->Element((int)cluIdx);
              cluPosOutRel[iO].SetXYZ(clu->GetPosition().X()-fGeneralInfo->GetCOG().X(),clu->GetPosition().Y()-fGeneralInfo->GetCOG().Y(),fGeneralInfo->GetCOG().Z() );
              cluPosOut[iO].SetXYZ(clu->GetPosition().X(),clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z() );
              ECluOut[iO]= clu->GetEnergy();
              enSum+= cluEnergy;
              npclesass++;
              enTrue_atcalo+=pcleE;
              if(1)//(TMath::Abs(TMath::Cos(PhiPcle0)) > 0.7648))
               {if(notClosetoDead)fHS->FillHistoList("MCTruthECal","EPcleAss",pcleE);
              if(pcleE > 110. && pcleE < 200) fHS->FillHisto2List("MCTruthECal","XYmapAss",icellX,icellY, 1.);
              }
              fHS->FillHisto2List("MCTruthECal","XYmapEwAss",icellX,icellY, pcleE);
              fHS->FillHistoList("MCTruthECal",Form("EPcleAss_%s",mcVtx->GetProcess().Data()),pcleE);
              fHS->FillHisto2List("MCTruthECal",Form("DEvsEtrue"),pcleE, ECluOut[iO]-pcleE,1.);
              if(iO<2) fHS->FillHisto2List("MCTruthECal",Form("DEvsEtrue_%s",mcVtx->GetProcess().Data()),pcleE, ECluOut[iO]-pcleE,1.);
              fHS->FillHistoList("MCTruthECal","dXAss",DeltaXass,1.);
              fHS->FillHistoList("MCTruthECal","dYAss",DeltaYass,1.);
              fHS->FillHistoList("MCTruthECal","dRAss",cluPosOut[iO].Perp()-VtxPosAtCalo.Perp(),1.);
              fHS->FillHisto2List("MCTruthECal","dRAssvsRtrue", VtxPosAtCalo.Perp(), cluPosOut[iO].Perp()-VtxPosAtCalo.Perp());
              fHS->FillHisto2List("MCTruthECal","XY_DE",icellX,icellY, abs(cluEnergy - pcleE)/pcleE);
              //std::cout<<"abs(cluEnergy - pcleE)/pcleE = "<<abs(cluEnergy - pcleE)/pcleE<<std::endl;
              //fHS->FillHistoList("MCTruthECal","DCellseed",icellX, clu->GetSeed());
            
            }
            fHS->FillHistoList("MCTruthECal","NPcleClu",CluPcleOutFlag[iO]);
            fHS->FillHistoList("MCTruthECal","NCluVtx",NCluVtx);

          } //chiude Pcle

          //std::cout<<"s = "<<sumBabayaga.M()<<" en sum = "<<enSum<<" expected npcle out: "<<mcVtx->GetNParticleOut()<<" pcle at calo = "<<npclesass<<std::endl;
          fHS->FillHistoList("MCTruthECal","ETrue_Babayaga",sumBabayaga.M());
          fHS->FillHisto2List("MCTruthECal","ETruevsNPcle_atcalo_Babayaga",npclesass, enTrue_atcalo);
          fHS->FillHistoList("MCTruthECal","ETrue_Babayaga_atcalo",enTrue_atcalo);
          fHS->FillHistoList("MCTruthECal","EReco_Babayaga",enSum);
          fHS->FillHisto2List("MCTruthECal","ERecovsNPcle_Babayaga",npclesass, enSum);
          // fHS->FillHistoList("MCTruthECal","EReco_Babayaga_atcalo",enSum);
          if((Extrapolation[0]==1 && Extrapolation[1]==1) && CluPcleOutFlag[0]==1) {
            fHS->FillHistoList("MCTruthECal","EPcleTag",fGeneralInfo->GetBeamEnergy()-EPcleOut[0]);
            fHS->FillHistoList("MCTruthECal","EbeamE1E0",fGeneralInfo->GetBeamEnergy()-EPcleOut[0]-EPcleOut[1]);

            if(CluPcleOutFlag[1]==1){
                fHS->FillHistoList("MCTruthECal","EPcleTagandProbe",fGeneralInfo->GetBeamEnergy()-EPcleOut[0]);
                fHS->FillHistoList("MCTruthECal","EbeamE1E0Ass",fGeneralInfo->GetBeamEnergy()-EPcleOut[0]-EPcleOut[1]);
                fHS->FillHistoList("MCTruthECal",Form("EbeamE1E0Ass_%s",mcVtx->GetProcess().Data()),fGeneralInfo->GetBeamEnergy()-EPcleOut[0]-EPcleOut[1]);
                if(mcVtx->GetProcess().CompareTo("Bhabha")==0){
                  fHS->FillHisto2List("MCTruthECal","R1vsR2_eIoni",cluPosOutRel[0].Perp(), cluPosOutRel[1].Perp());
                  fHS->FillHisto2List("MCTruthECal","E1vsR1_eIoni",ECluOut[0], cluPosOutRel[0].Perp());
                  fHS->FillHisto2List("MCTruthECal","E2vsR2_eIoni",ECluOut[1], cluPosOutRel[1].Perp());
                }

                //cog

                TVector3 cog0= cluPosOut[0];
                cog0*= ECluOut[0];
                TVector3 cog1 =cluPosOut[1];
                cog1*= ECluOut[1];
                TVector3 cog = cog0+cog1;
                cog*= 1/(ECluOut[0]+ECluOut[1]);

                //fHS->FillHistoList("MCTruthECal",Form("DeltaCOGX_%s",mcVtx->GetProcess().Data()), cog.X(), 1.);
                // fHS->FillHistoList("MCTruthECal",Form("DeltaCOGY_%s",mcVtx->GetProcess().Data()),  cog.Y()- fGeneralInfo->GetCOG().Y(), 1.);
                fHS->FillHisto2List("MCTruthECal",Form("COGXY_%s",mcVtx->GetProcess().Data()), cog.X(), cog.Y(), 1.);

                // if(fGeneralInfo->GetBeamEnergy()-EPcleOut[0]-EPcleOut[1]> 100){
                //   std::cout<<"EPcleOut[0]: "<<EPcleOut[0]<<" EPcleOut[1]: "<<EPcleOut[1]<<" Process:"<<mcVtx->GetProcess().Data()<<" ECluOut[0]: "<<ECluOut[0]<<" ECluOut[1]: "<<ECluOut[1]<<std::endl;
                // }

              }
          }
           //VtxCluCorr.insert({iV, CluPcleOut});
          // std::vector<Int_t> CluVtxVector;
          //  for(int iO=0; iO<NPcles; iO++){
          //   if(CluPcleOutFlag[iO]==1 && std::find(CluVtxVector.begin(), CluVtxVector.end(),CluPcleOut[iO])==CluVtxVector.end()){
          //     CluVtxVector.push_back(CluPcleOut[iO]);
          //     }
          //  }
          //  std::pair<Int_t,Int_t> CluPclePair;
          //  if(CluVtxVector.size()>=2) CluPclePair= std::make_pair(CluVtxVector[0], CluVtxVector[1]);
          //  else if(CluVtxVector.size()==1) CluPclePair= std::make_pair(CluVtxVector[0], -1);
          //  else CluPclePair= std::make_pair(-1, -1);           

          // VtxCluCorr.insert({iV, CluPclePair});

          // //  VtxCluCorr.insert({iV, make_pair(CluPcleOut[0], CluPcleOut[1])});
      } //chiude Vtx
      

  return true;



}


Int_t MCTruthECal::GetVtxFromCluID(Int_t CluId){
  map<Int_t, Int_t>::iterator it;
  it = CluVtxCorr.find(CluId);
  if(it!= CluVtxCorr.end()){
    return it->second;
  }else{
    return -1;
  }  
}
  
std::vector<Int_t> MCTruthECal::GetClusFromVtx(Int_t VtxId){
  map<Int_t, std::vector<Int_t>>::iterator it;
  it = VtxCluCorr.find(VtxId);
  if(it!= VtxCluCorr.end()){
    return it->second;
  }else{
    return {}; //returns empty vector if no clusters are associated with the vertex
  }  
}

std::vector<Int_t> MCTruthECal::GetPcleFromCluID(Int_t CluId){
map<Int_t, std::vector<Int_t>>::iterator it;
    it = CluPcleCorr.find(CluId);
    if(it!= CluPcleCorr.end()){
      return it->second;
    }else{
      return {}; //returns empty vector if no particles are associated with the cluster
    }  
  }

Int_t MCTruthECal::GetCluFromPcle(Int_t VtxId, Int_t PcleId){
  
  std::map<Int_t, std::vector<Int_t>>::iterator it;
  it = VtxCluCorr.find(VtxId);
  if(it!= VtxCluCorr.end()){
    std::vector<Int_t> associatedClusters = it->second;
    for(Int_t cluId : associatedClusters){
      std::map<Int_t, std::vector<Int_t>>::iterator pcleIt;
      pcleIt = CluPcleCorr.find(cluId);
      if(pcleIt != CluPcleCorr.end()){
        std::vector<Int_t> associatedParticles = pcleIt->second;
        if(std::find(associatedParticles.begin(), associatedParticles.end(), PcleId) != associatedParticles.end()){
          return cluId; //returns the cluster ID associated with the given vertex and particle
        }
      }
    }
  }
  return -1; //returns -1 if no cluster is found for the given vertex and particle

} //returns the cluster associated to a vertex and a particle out from that vertex




Bool_t MCTruthECal::Finalize()
{
  
  if (fVerbose) printf("---> Finalizing MCTruthECal\n");
  return 1;
}



