#include <memory>
#include "MCTruthImprovedECal.hh"
#include "TLorentzVector.h"
#include <iostream>
#include <stdlib.h>
#include <stdio.h>
#include "TMath.h"
#include "TString.h"
#include "TObjArray.h"
#include "TObjString.h"
#include <string>
#include "MCTruthECal.hh"
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#define CHECK_BIT(var,pos) ((var) & (1<<(pos)))



//Added the Finstance to allow to use the information in all the enalyzers
MCTruthImprovedECal* MCTruthImprovedECal::fInstance = 0;
MCTruthImprovedECal* MCTruthImprovedECal::GetInstance()
{
  if ( fInstance == 0 ) { fInstance = new MCTruthImprovedECal(); }
  return fInstance;
}

MCTruthImprovedECal::MCTruthImprovedECal(TString cfgFile, Int_t verbose)
{
  //  Neve=0;
  fVerbose = verbose;
  if (fVerbose) {
    printf("---> Creating MCTruthImprovedECal\n");
    printf("     Configuration file %s\n",cfgFile.Data());
    if (fVerbose>1) printf("     Verbose level %d\n",fVerbose);
  }
  fHS = HistoSvc::GetInstance();
  fCfgParser = new utl::ConfigParser((const std::string)cfgFile.Data());
}

MCTruthImprovedECal::~MCTruthImprovedECal(){
  delete fCfgParser;
  //delete fRndm;
}

Bool_t MCTruthImprovedECal::Init(PadmeAnalysisEvent* event){
  if (fVerbose) printf("---> Initializing MCTruthImprovedECal\n");
  fEvent = event;
  fECal_clEvent = fEvent->ECalRecoCl; 
  fGeneralInfo = GeneralInfo::GetInstance();
  cellSize = 21 + 0.115 + 0.35;//mm + paint + crystal gap
  fXMin = -cellSize*(14+0.5);
  fXMax =  cellSize*(14+0.5);
  fYMin = -cellSize*(14+0.5);
  fYMax =  cellSize*(14+0.5);
  ncells = (fXMax-fXMin)/cellSize+0.5;

  TString mapname = "Analyzers/ECal_map_2.txt";
  

  std::ifstream MapFile(mapname.Data());
  std::string line;
  if(MapFile.is_open()){
    int SU,px,py,BN,CH, isdead, HVslot, HVchannel;
    while(getline(MapFile,line)){
      std::stringstream(line) >> SU >> px >> py >> BN >> CH >> isdead >> HVslot >> HVchannel;
      fCellMap[100*px+py] = isdead+1;
      if (isdead) fdeadcells.push_back(100*px+py);
      }
  }else{
    std::cout<<"file 'Analyzers/ECal_map_2.txt' not found -->check your paths"<<std::endl;
    exit(1);
  }

  fProcessIDsMap={{"eIoni",0}, {"eBrem",1}, {"annihil",2}, {"Bhabha",3}, {"Babayaga",4}, {"BabayagaGG",5}, {"NoVtx",6}, {"BeamBkgEIoni", 7}, {"BeamBkgBrem", 8}, {"BeamBkgPulsed",9}, {"BeamBkgCollim1",10}, {"BeamBkgCollimOther",11}};
  InitHistos();
  
  return true;
}

Bool_t MCTruthImprovedECal::InitHistos(){
  //MCTruthImprovedECal directory will contain all histograms related to this analysis
  //Histograms for MCTruthImprovedECal information
  //Int_t    NBinE=600.;
  //Double_t MaxE=NBinE;

  fHS->CreateList("MCTruthImprovedECal");
  for (int i=0; i<2; i++){
    fHS->BookHisto2List("MCTruthImprovedECal",Form("DrVsDTCluVtx_type%d",i),300,0.,300.,200,-10.,10.);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("DTVsECluVtx_type%d",i),300,0.,300.,200,-10.,10.);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("DrVsDTCluVtx_type%d_deadcells",i),300,0.,300.,200,-10.,10.);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("DXCluVtx_type%d",i),100,-300.,300.,100,-100.,100.);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("DYCluVtx_type%d",i),100,-300.,300.,100,-100.,100.);

    fHS->BookHisto2List("MCTruthImprovedECal",Form("YvsX_type%d",i),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("YvsX_weightdx_type%d",i),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("YvsX_weightdy_type%d",i),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
    fHS->BookHisto2List("MCTruthImprovedECal",Form("EinVsEout_type%d",i),100,0.,300.,100,0.,300.);
  }
   
  fpdgcodes[0] = -11;
  fpdgcodes[1] = 11;
  fpdgcodes[2] = 22; 
  std::map<TString, int>::iterator it;
  for (it = fProcessIDsMap.begin(); it != fProcessIDsMap.end(); it++){
    for(int i=0; i<3; i++){

      fHS->BookHisto2List("MCTruthImprovedECal",Form("cogXvsPhi_%s_hasExtrapolated_%d",it->first.Data(),i),60, -3.14159, 3.14159, 80, -150,150);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("cogYvsPhi_%s_hasExtrapolated_%d",it->first.Data(),i),60, -3.14159, 3.14159, 80, -150,150);
 
  }

    
    for (int i=0; i<3; i++){
      // efficiency to find an associated cluster Y vs X
      TString histoNameXY = Form("InAccYvsX_%s_%d",it->first.Data(),fpdgcodes[i]);
      fHS->BookHisto2List("MCTruthImprovedECal",histoNameXY.Data(),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_assMCOK",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_effMCOK",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_ass",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_eff",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_totalEMC",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_totalElossMC",histoNameXY.Data()),ncells,fXMin,fXMax,ncells,fYMin,fYMax);

      // efficiency to find an associated cluster E vs phi
      TString histoNameEQ = Form("InAccEvsPhi_%s_%d",it->first.Data(),fpdgcodes[i]);
      fHS->BookHisto2List("MCTruthImprovedECal",histoNameEQ.Data(),100,-TMath::Pi(),TMath::Pi(),40,0.,400.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_assMCOK",histoNameEQ.Data()),100,-TMath::Pi(),TMath::Pi(),40,0.,400.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_effMCOK",histoNameEQ.Data()),100,-TMath::Pi(),TMath::Pi(),40,0.,400.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_ass",histoNameEQ.Data()),100,-TMath::Pi(),TMath::Pi(),40,0.,400.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_eff",histoNameEQ.Data()),100,-TMath::Pi(),TMath::Pi(),40,0.,400.);
      // Distance true impact point vs reconstructed centroid given an associated cluster
      TString histoNamedRR = Form("InAccdRvsR_%s_%d",it->first.Data(),fpdgcodes[i]);
      TString histoNamedRDeadCell = Form("InAccdRvsdistanceToDeadCell_%s_%d",it->first.Data(),fpdgcodes[i]);
      
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_ass",histoNamedRR.Data()),ncells,0.,fXMax,100,-200.,200.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_recovery",histoNamedRR.Data()),ncells,0.,fXMax,100,-200.,200.);
      printf(Form("%s_recovery",histoNamedRR.Data()));
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_ass_siecalvtx",histoNamedRDeadCell.Data()),300,0.,fXMax,100,0.,300.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("%s_ass_noecalvtx",histoNamedRDeadCell.Data()),300,0.,fXMax,100,0.,300.);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("XY_%s_%d_not_ass_siecalvtx",it->first.Data(),fpdgcodes[i]),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
      fHS->BookHisto2List("MCTruthImprovedECal",Form("XY_%s_%d_not_ass_noecalvtx",it->first.Data(),fpdgcodes[i]),ncells,fXMin,fXMax,ncells,fYMin,fYMax);
    }
  }
  return true;
}

Bool_t MCTruthImprovedECal::Process(){
  // MCTruthImprovedECal analysis
  
  // particle codes: 22 photon 11 electrons positron -11
  if(fEvent->RecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED)){
    //std::cout<<"Event: "<<fEvent->RecoEvent->GetEventNumber()<<std::endl;
    CorrelateVtxClu();
    return true;
  }else{
    return false;
  }
}

Int_t MCTruthImprovedECal::IsInAcceptance(TMCVertex* mcVtx)
{   Int_t pcleinacc=0;
    TVector3 pclePos =mcVtx->GetPosition();
    for(Int_t iO = 0; iO<mcVtx->GetNParticleOut(); iO++) {
        TMCParticle* mcOPart = mcVtx->ParticleOut(iO);
        TVector3 pcleMom =mcOPart->GetMomentum();
        TLorentzVector pcle(pcleMom.X(),pcleMom.Y(),pcleMom.Z(),mcOPart->GetEnergy());
        TVector3 VtxPosAtCalo;
        
        VtxPosAtCalo.SetZ(fGeneralInfo->GetCOG().Z());//-72.8); //removed 6.5X0 faccia calorimetro
        VtxPosAtCalo.SetX(pclePos.X()+((pcleMom.X()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
        VtxPosAtCalo.SetY(pclePos.Y()+((pcleMom.Y()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
        
        // acceptance condition: extrapolates to an ECal crystal
        int icellX = (VtxPosAtCalo.X() - fXMin)/cellSize;//    VtxPosAtCalo.X()/cellSize + ncells/2;
        int icellY = (VtxPosAtCalo.Y() - fYMin)/cellSize;//    VtxPosAtCalo.Y()/cellSize + ncells/2;
        if(icellX>=ncells || icellX<0) continue;
        if(icellY>=ncells || icellY<0) continue;
        if(fCellMap[100*icellX+icellY]<=0) continue;
        //SET_BIT(pcleinacc,iO);
        pcleinacc |= (1<<iO);
         
      }
      return pcleinacc;
}


Bool_t MCTruthImprovedECal::CorrelateVtxClu(){
  VtxKeyMap.clear(); // vertex, MatchingStruct vector pair 
  CluKeyMap.clear(); // cluster,MatchingStruct vector pair 
  VtxPclePairKeyMap.clear(); // {vtx,pcle}, MatchingStruct vector pair
  VtxPclePairKeyMapToEcalvtx.clear(); // {vtx,pcle}, all ecal vertices pair
  

  //Loop on vertex
  for(Int_t iV = 0; iV < fEvent->MCTruthEvent->GetNVertices(); iV++) {
    TMCVertex* mcVtx = fEvent->MCTruthEvent->Vertex(iV);

    // parse format of process to match this: 	  G4String processName = "AtECal_"+oldvtxprocess+"_VtxID_"+std::to_string(oldvtxid)+"_Outposition_"+std::to_string(oldvtxparticlepos)+"_type_"+std::to_string(itype);
    // Tokenize allocates a new owning TObjArray: unique_ptr frees it on every continue
    std::unique_ptr<TObjArray> tx(mcVtx->GetProcess().Tokenize("_"));
    if (tx->GetLast() != 7) continue;
    if ( ((TObjString *)(tx->At(0)))->String() != "AtECal" ) continue;

    TString originalProcessName = ((TObjString *)(tx->At(1)))->String();
    auto it = fProcessIDsMap.find(originalProcessName.Data());
    if (it == fProcessIDsMap.end()){
      std::cout <<"MCTruthImprovedECal >> Unrecognized processname ---" << originalProcessName.Data() << "----" << std::endl;
      continue;
    }
    int originalvtxid = ((TObjString *)(tx->At(3)))->String().Atoi();
    // check if original vertex is present    
    if (originalvtxid < 0 || originalvtxid >= fEvent->MCTruthEvent->GetNVertices()) {
      std::cout <<"MCTruthImprovedECal >> Original vtx id out of bound ---" << originalvtxid << "----" << std::endl;
      continue;
    }
    TMCVertex* mcVtxOriginal = fEvent->MCTruthEvent->Vertex(originalvtxid);

    // retrieve pcleout
    int originalpcleoutid = ((TObjString *)(tx->At(5)))->String().Atoi();
    // check if original plcout index is ok
    if (originalpcleoutid < 0 || originalpcleoutid >= mcVtxOriginal->GetNParticleOut() ){
      std::cout <<"MCTruthImprovedECal >> Original vtx pcleout id out of bound ---" << originalpcleoutid << "----" << std::endl;
      continue;
    }
    
    int ecalvtxtype = ((TObjString *)(tx->At(7)))->String().Atoi();
    if (ecalvtxtype != 0 && ecalvtxtype != 1) {
      std::cout <<"MCTruthImprovedECal >> ecalvtx type out of bound ---" << ecalvtxtype << "----" << std::endl;
      continue;
    }
    // retrieve position and momentum/energy of particle out at ECal
    TVector3 ecalvtxPosition = mcVtx->GetPosition();
    TLorentzVector ecalvtxPcleMom(mcVtx->ParticleOut(0)->GetMomentum(), mcVtx->ParticleOut(0)->GetEnergy());
    int ecalvtxPclePDGCode = mcVtx->ParticleOut(0)->GetPDGCode();
    double ecalVtxTime = mcVtx->GetTime();
    // retrieve momentum/energy of particle incoming (the original)
    TLorentzVector ecalvtxPcleInMom(mcVtx->ParticleIn(0)->GetMomentum(), mcVtx->ParticleIn(0)->GetEnergy());
    insertMatchingVtxPcleToEcalvtx(iV,originalvtxid,originalpcleoutid); // fill the map with keys {vtxid,particleid} providing the ecalvtxid

    // match with ECal clusters, loop on cluster list

    for (int h1=0; h1< fECal_clEvent->GetNElements(); ++h1) {
      TRecoVCluster* clu = fECal_clEvent->Element((int)h1);
      double cluEnergy = clu->GetEnergy();
      double cluTime = clu->GetTime();
      TVector3 cluPos(clu->GetPosition().X(),clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z()); 
//      TVector3 cluDir = cluPos-fGeneralInfo->GetTargetPos(); // direction of the cluster wrt the target
      TVector3 ecalvtxPositionDir = ecalvtxPosition-mcVtxOriginal->GetPosition(); // direction of the cluster wrt original vtx pos
      ecalvtxPositionDir *= (1./ecalvtxPositionDir.Mag());
      TVector3 ecalvtxPositionCorr;
      ecalvtxPositionCorr.SetZ(fGeneralInfo->GetCOG().Z());//-72.8); //removed 6.5X0 faccia calorimetro
      ecalvtxPositionCorr.SetX(mcVtxOriginal->GetPosition().X()+((ecalvtxPositionDir.X()/ecalvtxPositionDir.Z())*(ecalvtxPositionCorr.Z()-mcVtxOriginal->GetPosition().Z())));
      ecalvtxPositionCorr.SetY(mcVtxOriginal->GetPosition().Y()+((ecalvtxPositionDir.Y()/ecalvtxPositionDir.Z())*(ecalvtxPositionCorr.Z()-mcVtxOriginal->GetPosition().Z())));     
      TVector3 cluDiff = cluPos-ecalvtxPositionCorr; // vector "difference": from the true ecal position to the cluster
//      double cluDelta = cluDiff.Dot(cluDir); // projection of the vector "difference" along the cluster direction
//      TVector3 cluDiffOrt(cluDiff.X(),cluDiff.Y(),cluDiff.Z());
//      cluDiffOrt -= cluDelta*cluDir; // CDA vector: difference component ortogonal to the cluster "direction"
      fHS->FillHisto2List("MCTruthImprovedECal",Form("DrVsDTCluVtx_type%d",ecalvtxtype),cluDiff.Perp(),cluTime-ecalVtxTime,1.);
     
      fHS->FillHisto2List("MCTruthImprovedECal",Form("DXCluVtx_type%d",ecalvtxtype),cluPos.X(),cluPos.X()-ecalvtxPosition.X(),1.);
      fHS->FillHisto2List("MCTruthImprovedECal",Form("DYCluVtx_type%d",ecalvtxtype),cluPos.Y(),cluPos.Y()-ecalvtxPosition.Y(),1.);
      if(fCellMap[100*(int)((ecalvtxPositionCorr.X()-fXMin)/cellSize)+(int)((ecalvtxPositionCorr.Y()-fYMin)/cellSize)]==2)  fHS->FillHisto2List("MCTruthImprovedECal",Form("DrVsDTCluVtx_type%d_deadcells",ecalvtxtype),cluDiff.Perp(),cluTime-ecalVtxTime,1.);

      double perplimit = 20.;
      double minTrueEnergy = 10.;
      if (fCellMap[100*(int)((ecalvtxPositionCorr.X()-fXMin)/cellSize)+(int)((ecalvtxPositionCorr.Y()-fYMin)/cellSize)]==2) perplimit = 30.;
      if(cluDiff.Perp()<perplimit) fHS->FillHisto2List("MCTruthImprovedECal",Form("DTVsECluVtx_type%d",ecalvtxtype), mcVtx->ParticleOut(0)->GetEnergy(),cluTime-ecalVtxTime,1.);
      if (TMath::Abs(cluTime-ecalVtxTime) < 5. && cluDiff.Perp() < perplimit && ((ecalvtxtype ==0 && mcVtx->ParticleOut(0)->GetEnergy() > minTrueEnergy)|| ecalvtxtype==1) ) {
	fHS->FillHisto2List("MCTruthImprovedECal",Form("YvsX_type%d",ecalvtxtype),cluPos.X(),cluPos.Y(),1.);
	fHS->FillHisto2List("MCTruthImprovedECal",Form("YvsX_weightdx_type%d",ecalvtxtype),cluPos.X(),cluPos.Y(),cluPos.X()-ecalvtxPosition.X());
	fHS->FillHisto2List("MCTruthImprovedECal",Form("YvsX_weightdy_type%d",ecalvtxtype),cluPos.X(),cluPos.Y(),cluPos.Y()-ecalvtxPosition.Y());
	fHS->FillHisto2List("MCTruthImprovedECal",Form("EinVsEout_type%d",ecalvtxtype),ecalvtxPcleMom.E(),ecalvtxPcleInMom.E(),1.);

	insertMatching(iV,h1,originalvtxid,originalpcleoutid,ecalvtxtype); // fill all the maps, with keys: vtxid, cluid, {vtxid,particleid}
      }
    } //ECal cluster loop
  } //MCTruth Vtx Loop
      
  //DumpMapWithVtxKey();

  // to check the performance, must apply acceptance criteria

  //Loop on vertex
  for(Int_t iV = 0; iV < fEvent->MCTruthEvent->GetNVertices(); iV++) {
    TMCVertex* mcVtx = fEvent->MCTruthEvent->Vertex(iV);      
    TVector3 VtxPos = mcVtx->GetPosition();
    if (VtxPos.Z() > 0) continue; // skip vertices in the ECal

    std::map<TString,int>::iterator it = fProcessIDsMap.find(mcVtx->GetProcess());
    if (it == fProcessIDsMap.end()) {
      std::cout << "Process not found name = ---" << mcVtx->GetProcess().Data() << "---" << endl;
      continue;
    }
    TString processName = it->first;
    TVector3 pclePos =mcVtx->GetPosition();

    Int_t hasExtrapolated[10] = {1,1,1,1,1,1,1,1,1,1};
    TLorentzVector pcleMomVect[10];

    for(Int_t iO = 0; iO<mcVtx->GetNParticleOut(); iO++) {
      TMCParticle* mcOPart = mcVtx->ParticleOut(iO);
      TVector3 pcleMom =mcOPart->GetMomentum();
      TLorentzVector pcle(pcleMom.X(),pcleMom.Y(),pcleMom.Z(),mcOPart->GetEnergy());
      pcleMomVect[iO] = pcle;
      TVector3 VtxPosAtCalo;
      
      VtxPosAtCalo.SetZ(fGeneralInfo->GetCOG().Z());//-72.8); //removed 6.5X0 faccia calorimetro
      VtxPosAtCalo.SetX(pclePos.X()+((pcleMom.X()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
      VtxPosAtCalo.SetY(pclePos.Y()+((pcleMom.Y()/pcleMom.Z())*(VtxPosAtCalo.Z()-pclePos.Z())));
      
      int pdgcode = mcVtx->ParticleOut(iO)->GetPDGCode();
      // acceptance condition: extrapolates to an ECal crystal
      int icellX = (VtxPosAtCalo.X() - fXMin)/cellSize;//    VtxPosAtCalo.X()/cellSize + ncells/2;
      int icellY = (VtxPosAtCalo.Y() - fYMin)/cellSize;//    VtxPosAtCalo.Y()/cellSize + ncells/2;
      if(icellX>=ncells || icellX<0) continue;
      if(icellY>=ncells || icellY<0) continue;
      if(fCellMap[100*icellX+icellY]<=0) continue; // ECal map to remove holes and external parts
      std::vector<Int_t> ecalvtxids = GetECalVtxFromVtxPclePair(iV,iO);
      hasExtrapolated[iO] += 2;
      // evaluate total energy that according to MCtruth, enters the ECal [primary, daughters]
      double totalEnergyMC = 0;
      for (std::vector<Int_t>::iterator itecalvtxids = ecalvtxids.begin(); itecalvtxids != ecalvtxids.end(); ++itecalvtxids){
	totalEnergyMC += fEvent->MCTruthEvent->Vertex(*itecalvtxids)->ParticleOut(0)->GetEnergy();
      }
      
      
      
      fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccYvsX_%s_%d",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y());      
      fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccEvsPhi_%s_%d",processName.Data(),pdgcode),TMath::ATan2(VtxPosAtCalo.Y(),VtxPosAtCalo.X()),pcle.E());      

      if (ecalvtxids.size()) {
	fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccYvsX_%s_%d_assMCOK",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y());      
	fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccEvsPhi_%s_%d_assMCOK",processName.Data(),pdgcode),TMath::ATan2(VtxPosAtCalo.Y(),VtxPosAtCalo.X()),pcle.E());
	fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccYvsX_%s_%d_totalEMC",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y(),totalEnergyMC);      
	fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccYvsX_%s_%d_totalElossMC",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y(),mcOPart->GetEnergy()-totalEnergyMC);      
     hasExtrapolated[iO] += 4;
    }   
  
      
      // retrieve list of clusters associated to vertex from mctruth
      std::vector<Int_t> cluidvec = GetClusFromVtxPclePair(iV,iO);

      if (cluidvec.size()) {
        fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccYvsX_%s_%d_ass",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y());
        fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccEvsPhi_%s_%d_ass",processName.Data(),pdgcode),TMath::ATan2(VtxPosAtCalo.Y(),VtxPosAtCalo.X()),pcle.E());

        for (int ic = 0; ic < (int) cluidvec.size(); ic++){
          // quality of the reco clu
          TRecoVCluster* clu = fECal_clEvent->Element((int)cluidvec.at(ic));
          TVector3 cluPos(clu->GetPosition().X(),clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z()); 
          TVector3 cluDir = cluPos-fGeneralInfo->GetTargetPos(); // direction of the cluster wrt the target
          cluDir *= (1./cluDir.Mag()); // normalize vector

          int ecalvtxid = GetECalVtxFromCluID(cluidvec.at(ic));
          if (ecalvtxid == -1) {
            std::cout << "MCTruthImprovedECal.cc: cannot retrieve ecalvtx id from cluster " << cluidvec.at(ic) << " " << ic << std::endl;
            continue;
          }
          TVector3 diffRecoTrue = cluPos;
          diffRecoTrue -= fEvent->MCTruthEvent->Vertex(ecalvtxid)->GetPosition();
          // component along reco distance
          double parallelComp = diffRecoTrue.Dot(cluDir);
          // ortogonal component
          TVector3 ortogonalComp = diffRecoTrue;
          ortogonalComp -= parallelComp*cluDir;
          double ortogonalDist = ortogonalComp.Mag();
          TVector3 crosso = ortogonalComp.Cross(cluDir);
          if (crosso.Z() > 0) ortogonalDist *= -1; // shift towards "closing" to the IP
          fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccdRvsR_%s_%d_ass",processName.Data(),pdgcode),cluPos.Perp(),ortogonalDist);
        }
      } 
      else { // no cluster associated
        Double_t distanceToDeadCell = 9999.0; // Initialize with a large value
        if (ecalvtxids.size() == 0) { // from MCtruth, no particle (primary, daughter) enters the ECal
	  // evaluate minimum distance from any deadcell of the extrapolated position
          for (std::vector<Int_t>::iterator itdead = fdeadcells.begin(); itdead != fdeadcells.end(); ++itdead) {
	    int deadCellX = *itdead / 100;
	    int deadCellY = *itdead % 100;
	    double deadCellCenterX = deadCellX*cellSize + fXMin;
	    double deadCellCenterY = deadCellY*cellSize + fYMin;
	    TVector3 deadCellPos(deadCellCenterX, deadCellCenterY, fGeneralInfo->GetCOG().Z());
  
	    double distanceToDeadCell_temp = (VtxPosAtCalo - deadCellPos).Perp();
	    if (distanceToDeadCell_temp < distanceToDeadCell) {
	      distanceToDeadCell = distanceToDeadCell_temp;
	    }
	  }
    if(MCTruthECal::GetInstance()->GetCluFromPcle(iV,iO)!=-1) {
        TRecoVCluster* clu = fECal_clEvent->Element((int)MCTruthECal::GetInstance()->GetCluFromPcle(iV,iO));
        TVector3 cluPos(clu->GetPosition().X(),clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z()); 
          TVector3 cluDir = cluPos-fGeneralInfo->GetTargetPos(); // direction of the cluster wrt the target
          cluDir *= (1./cluDir.Mag()); // normalize vector
          TVector3 diffRecoTrue = cluPos;
          diffRecoTrue -= VtxPosAtCalo;
          // component along reco distance
          double parallelComp = diffRecoTrue.Dot(cluDir);
          // ortogonal component
          TVector3 ortogonalComp = diffRecoTrue;
          ortogonalComp -= parallelComp*cluDir;
          double ortogonalDist = ortogonalComp.Mag();
          TVector3 crosso = ortogonalComp.Cross(cluDir);
          if (crosso.Z() > 0) ortogonalDist *= -1; // shift towards "closing" to the IP
          fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccdRvsR_%s_%d_recovery",processName.Data(),pdgcode),cluPos.Perp(),ortogonalDist);
      }
	} else { // some particle entered the ECal
	  // evaluate minimum distance from any deadcell of the particles that entered the ecal
	  for (std::vector<Int_t>::iterator itvtx = ecalvtxids.begin(); itvtx != ecalvtxids.end(); ++itvtx) {
	    for (std::vector<Int_t>::iterator itdead = fdeadcells.begin(); itdead != fdeadcells.end(); ++itdead) {
	      int deadCellX = *itdead / 100;
	      int deadCellY = *itdead % 100;
	      double deadCellCenterX = deadCellX*cellSize + fXMin;
	      double deadCellCenterY = deadCellY*cellSize + fYMin;
	      TVector3 deadCellPos(deadCellCenterX, deadCellCenterY, fGeneralInfo->GetCOG().Z());
	      double distanceToDeadCell_temp = (fEvent->MCTruthEvent->Vertex(*itvtx)->GetPosition() - deadCellPos).Perp();
	      if (distanceToDeadCell_temp < distanceToDeadCell) {
		distanceToDeadCell = distanceToDeadCell_temp;
	      }
	    }
	  }
	}  
          std::vector<Int_t> cluIds = GetClusFromVtx(iV);

         for (int h1=0; h1< fECal_clEvent->GetNElements(); ++h1) {

            if (std::find(cluIds.begin(), cluIds.end(), h1) == cluIds.end()) {
              continue; // skip clusters not associated with this vertex
            }
            TRecoVCluster* clu = fECal_clEvent->Element((int)h1);
            // double cluEnergy = clu->GetEnergy();
            // double cluTime = clu->GetTime();
            TVector3 cluPos(clu->GetPosition().X(),clu->GetPosition().Y(),fGeneralInfo->GetCOG().Z()); 
            //TVector3 cluDir = cluPos-fGeneralInfo->GetTargetPos(); // direction of the cluster wrt the target
            //cludir *= (1./cluDir.Mag());
        
            TVector3 cluDiff = cluPos-VtxPosAtCalo;
            if(ecalvtxids.size() > 0) {
              fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccdRvsdistanceToDeadCell_%s_%d_ass_siecalvtx",processName.Data(),pdgcode),distanceToDeadCell,cluDiff.Perp());
              fHS->FillHisto2List("MCTruthImprovedECal",Form("XY_%s_%d_not_ass_siecalvtx",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y());
            }else{
              fHS->FillHisto2List("MCTruthImprovedECal",Form("InAccdRvsdistanceToDeadCell_%s_%d_ass_noecalvtx",processName.Data(),pdgcode),distanceToDeadCell,cluDiff.Perp());
              fHS->FillHisto2List("MCTruthImprovedECal",Form("XY_%s_%d_not_ass_noecalvtx",processName.Data(),pdgcode),VtxPosAtCalo.X(),VtxPosAtCalo.Y());

            }
          }// no associated cluster found
        }
      
    }
    if(mcVtx->GetProcess() == "eIoni" || mcVtx->GetProcess() == "eBrem" || mcVtx->GetProcess() == "annihil") { 
      TVector2 cogPos(0.,0.);
      double cogE = 0.;
      double phi = 0.;
      if(pcleMomVect[0].E()>10 && pcleMomVect[1].E()>10){

        for(Int_t iO = 0; iO<mcVtx->GetNParticleOut(); iO++) {
          
          cogPos.SetX(cogPos.X()+(pclePos.X()+(pcleMomVect[iO].X()/pcleMomVect[iO].Z()*(fGeneralInfo->GetCOG().Z()-pclePos.Z())))*pcleMomVect[iO].E());
          cogPos.SetY(cogPos.Y()+(pclePos.Y()+(pcleMomVect[iO].Y()/pcleMomVect[iO].Z()*(fGeneralInfo->GetCOG().Z()-pclePos.Z())))*pcleMomVect[iO].E());
          cogE += pcleMomVect[iO].E();
        }
        pcleMomVect[0].E()> pcleMomVect[1].E() ? phi = pcleMomVect[0].Phi() : phi = pcleMomVect[1].Phi();
        cogPos.SetX(cogPos.X()/cogE);
        cogPos.SetY(cogPos.Y()/cogE);
        for(int i=0; i< 3; i++){
          if(CHECK_BIT(hasExtrapolated[0],i) && CHECK_BIT(hasExtrapolated[1],i)){
            fHS->FillHisto2List("MCTruthImprovedECal",Form("cogXvsPhi_%s_hasExtrapolated_%d",processName.Data(),i),phi,cogPos.X());
            fHS->FillHisto2List("MCTruthImprovedECal",Form("cogYvsPhi_%s_hasExtrapolated_%d",processName.Data(),i),phi,cogPos.Y());
          }
        }
      }
    }
  }

  MCTruthECal* oldTruth = MCTruthECal::GetInstance();
  for (int h1 = 0; h1 < fECal_clEvent->GetNElements(); ++h1) {
    if (CluKeyMap.find(h1) != CluKeyMap.end()) continue;   // already matched by Improved
    int vtx = oldTruth->GetVtxFromCluID(h1);
    if (vtx < 0) continue;                                 // also unmatched in ECalSel
    std::vector<Int_t> pcles = oldTruth->GetPcleFromCluID(h1);
    int pcle = pcles.empty() ? -1 : pcles[0];
    insertMatching(vtx, h1, vtx, pcle, 2);                 // type 2 = recovered
    // fill your "_recovery" histo here
  }
  return true;
}
Int_t MCTruthImprovedECal::AssignProcessID(TMCVertex* mcVtx){
  TString procname = mcVtx->GetProcess();

  // Beam background: the vertex is upstream of the dipole (often with a single outgoing particle),
  // so the straight-line acceptance below is meaningless. The cluster match already proves the
  // particle reached the ECal: assign the ID from the process name alone.
  if (procname=="BeamBkgEIoni")       return 7;
  if (procname=="BeamBkgBrem")        return 8;
  if (procname=="BeamBkgPulsed")      return 9;
  if (procname=="BeamBkgCollim1")     return 10;
  if (procname=="BeamBkgCollimOther") return 11;

  // Target processes: acceptance requirement on the outgoing particles (inAcc is a bitmask)
  Int_t inAcc = IsInAcceptance(mcVtx);
  if (inAcc < 3) return 0;
  if (procname=="eIoni")      return 1;
  if (procname=="annihil")    return 2;
  if (procname=="eBrem")      return 3;
  if (procname=="Bhabha")     return 4;
  if (procname=="Babayaga")   return 5;
  if (procname=="BabayagaGG") return 6;
  return 0; // unknown process
}

//Int_t MCTruthImprovedECal::GetVtxFromCluID(Int_t CluId){
//  map<Int_t, Int_t>::iterator it;
//  it = CluVtxCorr.find(CluId);
//  if(it!= CluVtxCorr.end()){
//    return it->second;
//  }else{
//    return -1;
//  }  
//}
//  
//std::vector<Int_t> MCTruthImprovedECal::GetClusFromVtx(Int_t VtxId){
//  map<Int_t, std::vector<Int_t>>::iterator it;
//  it = VtxCluCorr.find(VtxId);
//  if(it!= VtxCluCorr.end()){
//    return it->second;
//  }else{
//    return {}; //returns empty vector if no clusters are associated with the vertex
//  }  
//}
//
//std::vector<Int_t> MCTruthImprovedECal::GetPcleFromCluID(Int_t CluId){
//map<Int_t, std::vector<Int_t>>::iterator it;
//    it = CluPcleCorr.find(CluId);
//    if(it!= CluPcleCorr.end()){
//      return it->second;
//    }else{
//      return {}; //returns empty vector if no particles are associated with the cluster
//    }  
//  }
//
//Int_t MCTruthImprovedECal::GetCluFromPcle(Int_t VtxId, Int_t PcleId){
//  
//  std::map<Int_t, std::vector<Int_t>>::iterator it;
//  it = VtxCluCorr.find(VtxId);
//  if(it!= VtxCluCorr.end()){
//    std::vector<Int_t> associatedClusters = it->second;
//    for(Int_t cluId : associatedClusters){
//      std::map<Int_t, std::vector<Int_t>>::iterator pcleIt;
//      pcleIt = CluPcleCorr.find(cluId);
//      if(pcleIt != CluPcleCorr.end()){
//        std::vector<Int_t> associatedParticles = pcleIt->second;
//        if(std::find(associatedParticles.begin(), associatedParticles.end(), PcleId) != associatedParticles.end()){
//          return cluId; //returns the cluster ID associated with the given vertex and particle
//        }
//      }
//    }
//  }
//  return -1; //returns -1 if no cluster is found for the given vertex and particle
//
//} //returns the cluster associated to a vertex and a particle out from that vertex




Bool_t MCTruthImprovedECal::Finalize()
{  
  if (fVerbose) printf("---> Finalizing MCTruthImprovedECal\n");

  //  TString tagnames[2] = {"YvsX","EvsPhi"};
//  for (int itag = 0; itag<2; itag++){ 
//    std::map<TString, int>::iterator it;
//    for (it = fProcessIDsMap.begin(); it != fProcessIDsMap.end(); it++){
//      for (int i=0; i<3; i++){
//	TString histoName = Form("InAcc%s_%s_%d",tagnames[itag].Data(),it->first.Data(),fpdgcodes[i]);
//	TH2D* denoH = (TH2D*) fHS->GetHisto2List("MCTruthImprovedECal",histoName.Data());
//	//	if (denoH->GetEntries() < 10000) continue;
//	TH2D* numeH = (TH2D*) fHS->GetHisto2List("MCTruthImprovedECal",Form("%s_ass",histoName.Data()));
//	TH2D* effiH = (TH2D*) fHS->GetHisto2List("MCTruthImprovedECal",Form("%s_eff",histoName.Data()));
//      
//	for (int i=0; i<denoH->GetXaxis()->GetNbins(); i++){
//	  for (int j=0; j<denoH->GetYaxis()->GetNbins(); j++){
//	    if (denoH->GetBinContent(i+1,j+1) > 10) {
//	      double effi = numeH->GetBinContent(i+1,j+1)*100./denoH->GetBinContent(i+1,j+1)/30.;
//	      // std::cout << "effi = " << effi << " nume = " << numeH->GetBinContent(i+1,j+1) << " deno = " << denoH->GetBinContent(i+1,j+1) << endl;
//	      effiH->SetBinContent(i+1,j+1,effi);
//	    }
//	  }
//	}
//	
//      }
//    }
  return true;
}



