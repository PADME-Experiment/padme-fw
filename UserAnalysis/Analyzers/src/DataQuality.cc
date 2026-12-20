#include "DataQuality.hh"
#include "TGraph.h"
#include "TString.h"
#include "TF1.h"
#include "TMath.h"


DataQuality* DataQuality::fInstance = 0;

DataQuality* DataQuality::GetInstance(){
  if ( fInstance == 0 ) { fInstance = new DataQuality(); }
  return fInstance;
}

DataQuality::~DataQuality(){
  delete fCfgParser;
}

Bool_t DataQuality::Init(PadmeAnalysisEvent* event,  Bool_t fHistoModeVal, TString InputHistofileVal){

  if (fVerbose) printf("---> Initializing DataQuality\n");
  TString cfgFile = "config/UserAnalysis.conf";
  fHS = HistoSvc::GetInstance();
  fGeneralInfo = GeneralInfo::GetInstance();
  fNPoTAnalysis = NPoTAnalysis::GetInstance();
  fCfgParser = new utl::ConfigParser((const std::string)cfgFile.Data());
  fApplyDataQuality = 1;
  if(fCfgParser->HasConfig("GENERAL", "DataQualityLevel")){
     fDataQualityLevel =TString(fCfgParser->GetSingleArg("GENERAL", "DataQualityLevel")).Atoi();
     } //handling del DataQualityLevel non implementato

  if(fCfgParser->HasConfig("GENERAL", "ApplyDataQuality")){
     fApplyDataQuality = TString(fCfgParser->GetSingleArg("GENERAL", "ApplyDataQuality")).Atoi(); // deve poter leggere il config e sapere se e' in read mode o flag mode, se e' in flag mode deve leggere il file di testo coi periodi con problemi
    } 
     //handling del DataQualityLevel non implementato
  
  
  // e determina la flag per quell'evento in base al tempo  
  fEvent = event;
  fNRun = fGeneralInfo->GetRunNumberFromDB(); //30000 vale solo per il 2022
  cout<<" Creating DataQuality Hystograms for Run Init "<< fNRun<<endl;  
  fHistoMode = fHistoModeVal;
  InputHistofile = InputHistofileVal;
  
  // se e' readmode fa quello che c'e' sotto
  fSafety = 2000;
  fTimeBin = 5.; // sec
  fTimeBinCoarse = 120.; // sec

  fNTimeBins = fSafety +((int)(fGeneralInfo->GetRunStopTime()-fGeneralInfo->GetRunStartTime()))/fTimeBin; //check carefully this ratio because there are two long long int subtracted
  fNTimeBinsCoarse =1+fSafety*fTimeBin/fTimeBinCoarse + ((int)(fGeneralInfo->GetRunStopTime()-fGeneralInfo->GetRunStartTime()))/fTimeBinCoarse; 

  const int nObservables = 23;
  TString obsNames[nObservables] = {"POT","ECalHitOverPOT","POTBunchLength","LGPed","POTTarg", "TargXCharge", "TargYCharge", "QLED_LG1", "QLED_LG2", "EHitOverPOT_HVSlot0", "EHitOverPOT_HVSlot1", "EHitOverPOT_HVSlot2", "EHitOverPOT_HVSlot3", "EHitOverPOT_HVSlot4", "EHitOverPOT_HVSlot5", "EHitOverPOT_HVSlot6", "EHitOverPOT_HVSlot7", "EHitOverPOT_HVSlot8", "EHitOverPOT_HVSlot9", "EHitOverPOT_HVSlot10", "EHitOverPOT_HVSlot11", "EHitOverPOT_HVSlot12", "EHitOverPOT_HVSlot13"};
  double reject_below[nObservables] = {1500, 0.8, 150, 3600,   0.,    -100.,   -4000., 0.,     0.,   0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004, 0.004}; //should be taken from db
  double reject_above[nObservables] = {5000, 1.5, 300, 4096, 10000.,  4000., 4000., 4000., 4000., 1.5,    1.5,    1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5,   1.5}; ////should be taken from db
  UInt_t triggerMaskAvail[nObservables] = {1, 1, 1, 1, 1,  1,	1,	4,4,1, 1,1,1,1,1,1,1,1,1,1,1,1,1}; 
  if(OfflineServer::GetInstance()->getPeriodMeanNPoT(fNRun) >0){
    reject_below[0]= OfflineServer::GetInstance()->getPeriodMeanNPoT(fNRun)*0.5;
    reject_above[0]= OfflineServer::GetInstance()->getPeriodMeanNPoT(fNRun)/0.7;
  } 
  if(OfflineServer::GetInstance()->getPeriodMeanEHitOverPoT(fNRun)>0){
    reject_below[1]= OfflineServer::GetInstance()->getPeriodMeanEHitOverPoT(fNRun)- OfflineServer::GetInstance()->getPeriodMeanEHitOverPoT(fNRun)*0.10;
    reject_above[1]= OfflineServer::GetInstance()->getPeriodMeanEHitOverPoT(fNRun)+OfflineServer::GetInstance()->getPeriodMeanEHitOverPoT(fNRun)*0.10;
  }
  TString mapname = "Analyzers/ECal_map_2.txt";
  std::ifstream MapFile(mapname.Data());
    std::string line;
    if(MapFile.is_open()){
      int SU,px,py,BN,CH, isdead, HVslot, HVchannel;
      while(getline(MapFile,line)){
        std::stringstream(line) >> SU >> px >> py >> BN >> CH >> isdead >> HVslot >> HVchannel;
        fCellMap[100*px+py] = HVslot;
        }
    }else{
      std::cout<<"file 'Analyzers/ECal_map_2.txt' not found -->check your paths"<<std::endl;
      exit(1);
    }


  for (int i=0; i<nObservables; i++){
    observable obsn;
    obsn.name = obsNames[i].Data();
    obsn.reject_above = reject_above[i];
    obsn.reject_below = reject_below[i];
    obsn.trigmask_avail = triggerMaskAvail[i];

    obsn.valueSum = new Double_t[fNTimeBins];
    obsn.valueSquareSum = new Double_t[fNTimeBins];
    obsn.valueSumCoarse = new Double_t[fNTimeBinsCoarse];
    obsn.valueSquareSumCoarse = new Double_t[fNTimeBinsCoarse];

    obsn.nCounts = new Int_t[fNTimeBins];
    obsn.nCountsCoarse = new Int_t[fNTimeBinsCoarse];

    for(int j =0; j<fNTimeBins; j++){
      obsn.valueSum[j] = 0;
      obsn.valueSquareSum[j]=0;
      obsn.nCounts[j]=0;
    }
     for(int j =0; j<fNTimeBinsCoarse; j++){
      obsn.valueSumCoarse[j] = 0;
      obsn.valueSquareSumCoarse[j]=0;
      obsn.nCountsCoarse[j]=0;
    }

    fObservables.push_back(obsn);
    
  }




  InitHistos(fNRun);
  return true;
}

Bool_t DataQuality::InitHistos(Int_t nRun){
  // DataQuality directory will contain all histograms related to this analysis

  fHS->CreateList("DataQuality");
  cout<<" Creating Hystograms for Run "<<nRun<<" "<<endl;  
   
  return true;
}

Bool_t DataQuality::Process(){

  
  UInt_t trigMask = fEvent->RecoEvent->GetTriggerMask();
  long long int fTimeStamp =(long long int) fEvent->RecoEvent->GetEventTime().GetSec();
  bool reject = false;
  if(fApplyDataQuality){
    for (const auto &interval : fGeneralInfo->GetBadDQTimeIntervals()) {
        if (fTimeStamp >= interval.tStart && fTimeStamp < interval.tStop) {
            reject = true;
            break;
        }
    }

    if (reject)
        { //std::cout << "ECalSel: Event rejected due to bad time interval. Event time: " << t << std::endl;
          return false;
        }
  }
  int TimeBinVal =(int) (fTimeStamp - fGeneralInfo->GetRunStartTime())/ fTimeBin;
  // if(TMath::Abs(TimeBinVal-28900)<1000) std::cout<<"LOOK HERE"<<std::endl;
  int TimeBinValCoarse =(int) (fTimeStamp - fGeneralInfo->GetRunStartTime())/ fTimeBinCoarse;
  if(TimeBinVal>=fNTimeBins || TimeBinVal<0){
    std::cout<<"DataQuality WARNING * Exceeding the numer of bins available: TimeBinVal: "<<TimeBinVal<<" NTimeBins: "<<fNTimeBins<<" fTimeStamp: "<<fTimeStamp<<" Delta Start: "<<fTimeStamp-fGeneralInfo->GetRunStartTime()<< " Delta Stop: "<<fTimeStamp-fGeneralInfo->GetRunStopTime()<<std::endl;
    return false;
  }
  if(TimeBinValCoarse>=fNTimeBinsCoarse || TimeBinValCoarse<0){
    std::cout<<"DataQuality WARNING * Exceeding the numer of bins available: TimeBinValCoarse: "<<TimeBinValCoarse<<" NTimeBinsCoarse: "<<fNTimeBinsCoarse<<std::endl;
    return false;
  }
  
  
  // protection: should run on data only
  // riempire i valori delle 5 osservabili
  // prendere il tempo dell'evento e calcolare in che bin temporale cadi x 2 (normale e coarse)
  // incrementare gli array sum, sumsquare, nCounts
  // il codice sotto e' vecchio
  for(std::vector<observable>::iterator iter = fObservables.begin(); iter != fObservables.end(); ++iter){
    Double_t Value;
    if((iter->name).CompareTo("POT")==0){
      Value = fNPoTAnalysis->GetNPoTLGCorr();
    }else if((iter->name).CompareTo("ECalOverPOT")==0 ){
      Double_t ETotECal=0;
      for(int ical = 0;ical < fEvent->ECalRecoCl->GetNElements(); ical++){
        double eECal = fEvent->ECalRecoCl->Element(ical)->GetEnergy();
        ETotECal+=eECal;
      }
        if(fNPoTAnalysis->GetNPoTLGCorr()!=0) Value = ETotECal/fNPoTAnalysis->GetNPoTLGCorr();
        else Value = 0;
    }else if((iter->name).CompareTo("ECalHitOverPOT")==0){
      Double_t TotHitE=0;
      
      for(int iHit = 0;iHit <fEvent->ECalRecoEvent->GetNHits() ; iHit++) {
        double HitE = fEvent->ECalRecoEvent->Hit(iHit)->GetEnergy();
        TotHitE+=HitE;
      }
      if(fNPoTAnalysis->GetNPoTLGCorr()!=0) Value = TotHitE/fNPoTAnalysis->GetNPoTLGCorr();
      else Value = 0;
      }
      else if((iter->name).CompareTo("POTBunchLength")==0){
        Value = fEvent->LeadGlassRecoEvent->GetBunchLength();

      }else if((iter->name).CompareTo("LGPed")==0){
        Value = fEvent->LeadGlassRecoEvent->GetPedestal(0);

      }else if((iter->name).CompareTo("POTTarg")==0){
        if(fEvent->TargetRecoBeam!=0) Value = fEvent->TargetRecoBeam->getnPOT();
        else Value=0;
      }else if((iter->name).CompareTo("TargXCharge")==0){
        if(fEvent->TargetRecoBeam!=0)  Value = fEvent->TargetRecoBeam->getXCharge();
        else Value=0;
      }else if((iter->name).CompareTo("TargYCharge")==0){
        if(fEvent->TargetRecoBeam!=0) Value = fEvent->TargetRecoBeam->getYCharge();
        else Value=0;

      }else if((iter->name).CompareTo("QLED_LG1")==0){
        if(fEvent->LeadGlassRecoEvent)Value = fEvent->LeadGlassRecoEvent->GetTotalCharge(0);
        else Value=0;

      }else if((iter->name).CompareTo("QLED_LG2")==0 ){
        if(fEvent->LeadGlass2RecoEvent)Value = fEvent->LeadGlass2RecoEvent->GetTotalCharge(0);
        else Value=0;

      }else if(iter->name.BeginsWith("EHitOverPOT_HVSlot")){
        for(int HVsloti =0; HVsloti<14; HVsloti++){
          if((iter->name).CompareTo(Form("EHitOverPOT_HVSlot%d",HVsloti))==0){
            Double_t TotHitE=0;
            for(int iHit = 0;iHit <fEvent->ECalRecoEvent->GetNHits() ; iHit++) {
              double HitE = fEvent->ECalRecoEvent->Hit(iHit)->GetEnergy();
            
              if(fCellMap[fEvent->ECalRecoEvent->Hit(iHit)->GetChannelId()]==HVsloti) TotHitE+=HitE;
            }
            if(fNPoTAnalysis->GetNPoTLGCorr()!=0) Value = TotHitE/fNPoTAnalysis->GetNPoTLGCorr();
            else Value = 0;
          }
        }
      }else{
      Value = 1;
      //std::cout<<" DataQuality ** WARNING ** The "<<(iter->name).Data() << " observable is not implemented"<<std::endl;
    }
    
    // if((iter->name).CompareTo("ECalHitOverPOT")==0 && ((iter->valueSum)[TimeBinVal]+Value)<-4 && (iter->valueSum)[TimeBinVal]>=0){
    //  std::cout<<"LOOK HERE"<<std::endl;
    //  std::cout<<"TimeBinVal: "<<TimeBinVal<<" (iter->valueSum)[TimeBinVal]: "<<(iter->valueSum)[TimeBinVal]<<" Value sum: "<<(iter->valueSum)[TimeBinVal]+Value<<std::endl;
    // std::cout<<"TrigMask:"<<fEvent->RecoEvent->GetTriggerMask()<< "LGCorr: "<<fNPoTAnalysis->GetNPoTLGCorr()<<std::endl;
    // for(int iHit = 0;iHit <fEvent->ECalRecoEvent->GetNHits() ; iHit++) {
    //     double HitE = fEvent->ECalRecoEvent->Hit(iHit)->GetEnergy();
    //     std::cout<<iHit<<"HitE"<<HitE<<std::endl;
    //   }
    
    // }
    if(trigMask==iter->trigmask_avail){
    (iter->valueSum)[TimeBinVal] += Value;
    (iter->valueSquareSum)[TimeBinVal] += (Value*Value);
    (iter->valueSumCoarse)[TimeBinValCoarse] += (Value);
    (iter->valueSquareSumCoarse)[TimeBinValCoarse] += (Value*Value);
    (iter->nCounts)[TimeBinVal]++;
    (iter->nCountsCoarse)[TimeBinValCoarse]++;
    }
  }
  

  return true;
}

Bool_t DataQuality::Finalize(){

// 
// qui i Double_t* e gli Int_t* devono essere scritti in uscita in forma di TGraph* (histoService gestisce il salvare i TGraph*) 
// il nome del TGraph* deve dipendere dal run
// 
// macro esterne:
// quando tu fai hadd, lo devi fare per run
// devi ripassare sul graph e fare le medie avg=sum/counts, rms=sqrt((sumsquare/counts - avg^2) / (counts-1))
// queste medie e rms bisogna usarle per fare il data quality
// determini i criteri
// determini i periodi "meno buoni", "cattivi": start e stop time e runnumber
// dobbiamo passare i periodi a DataQuality da usare quando dataquality e' in flagmode, forse in un file di testo formattato 
if(fGeneralInfo->isMC()){
  std::cout<<"This run is MC, DataQuality checks do not apply"<<std::endl;
  return false;
} 
//return true;
fNRun = fGeneralInfo->GetRunNumberFromDB();
if(!fHistoMode){
  for(std::vector<observable>::iterator iter = fObservables.begin(); iter != fObservables.end(); ++iter){
    TH1D *hvalueSum = fHS->BookHistoList("DataQuality", Form("hvalueSum_%s_%d", iter->name.Data(), fNRun), fNTimeBins, 0, fNTimeBins*fTimeBin); //in seconds
    TH1D *hvalueSquareSum = fHS->BookHistoList("DataQuality", Form("hvalueSquareSum_%s_%d", iter->name.Data(), fNRun), fNTimeBins, 0, fNTimeBins*fTimeBin); //in seconds
    TH1D *hvalueSumCoarse = fHS->BookHistoList("DataQuality", Form("hvalueSumCoarse_%s_%d", iter->name.Data(), fNRun), fNTimeBinsCoarse, 0, fNTimeBinsCoarse*fTimeBinCoarse); //in seconds
    TH1D *hvalueSquareSumCoarse = fHS->BookHistoList("DataQuality", Form("hvalueSquareSumCoarse_%s_%d", iter->name.Data(), fNRun), fNTimeBinsCoarse, 0, fNTimeBinsCoarse*fTimeBinCoarse); //in seconds
    TH1D *hnCounts = fHS->BookHistoList("DataQuality", Form("hnCounts_%s_%d", iter->name.Data(), fNRun), fNTimeBins, 0, fNTimeBins*fTimeBin); //in seconds
    TH1D *hnCountsCoarse = fHS->BookHistoList("DataQuality", Form("hnCountsCoarse_%s_%d", iter->name.Data(), fNRun), fNTimeBinsCoarse, 0, fNTimeBinsCoarse*fTimeBinCoarse); //in seconds
    
    for(int i=0;i< fNTimeBins; i++ ){

      hvalueSum->SetBinContent(i+1,(iter->valueSum)[i]);
      hvalueSquareSum->SetBinContent(i+1,(iter->valueSquareSum)[i]);
      hnCounts->SetBinContent(i+1,(iter->nCounts)[i]);
    }
    for(int i=0;i< fNTimeBinsCoarse; i++ ){
      hvalueSumCoarse->SetBinContent(i+1,(iter->valueSumCoarse)[i]);
      hvalueSquareSumCoarse->SetBinContent(i+1,(iter->valueSquareSumCoarse)[i]);
      hnCountsCoarse->SetBinContent(i+1,(iter->nCountsCoarse)[i]);
    }
    

}
std::cout<<"Data Quality TH1D plots filled "<<std::endl;
}

if(fHistoMode && !fGeneralInfo->isMC()){
  TString DQPath = TString(fCfgParser->GetSingleArg("GENERAL", "DQPath"));
  // return false;
  TGraphErrors *gPoTratio = new TGraphErrors();
  gPoTratio->SetName("PoTRatio");
  TGraphErrors *gPoTLG = new TGraphErrors();
  gPoTLG->SetName("PoTLG");

  TGraphErrors *gPoTLGAll = new TGraphErrors();
  gPoTLGAll->SetName("PoTLGAll");

  TGraphErrors *gPoTTarget = new TGraphErrors();
  gPoTTarget->SetName("PoTTarget");
  TGraphErrors *gXCharge = new TGraphErrors();
  gPoTTarget->SetName("gTargXCharge");
  TGraphErrors *gXChargeAll = new TGraphErrors();
  gXChargeAll->SetName("gTargXChargeAll");

  TGraphErrors *gPoTratioCharge = new TGraphErrors();
  gPoTratioCharge->SetName("gPoTratioCharge");
  TGraphErrors *gPoTratioChargevsPoT = new TGraphErrors();
  gPoTratioChargevsPoT->SetName("gPoTratioChargevsPoT");
  TGraphErrors *gPoTratioChargeAll = new TGraphErrors();
  gPoTratioChargeAll->SetName("gPoTratioChargeAll");

  TGraphErrors *gLEDRatio = new TGraphErrors();
  TGraphErrors *gQLED1 = new TGraphErrors();
  TGraphErrors *gQLED2 = new TGraphErrors();
  gLEDRatio->SetName("gLEDRatio");
  gQLED1->SetName("gQLED1");
  gQLED2->SetName("gQLED2");
  
  TF1 *p0fit = new TF1("p0fit", "pol0");

  TFile *fileIn = new TFile(InputHistofile.Data());
  if(!fileIn) std::cout<<"File not existing"<<std::endl;
  std::cout<<"File to analyze for DataQuality: "<< InputHistofile.Data()<<std::endl;
  //retrive info from th1d and assign it to the obs struct
  ofstream tobecut;
  ofstream fitresults;
  std::cout<<"fApplyDataQuality: "<<fApplyDataQuality<<std::endl;
    if(!fApplyDataQuality){
      std::cout<<"DataQuality is in flag mode, writing the bad periods to file: "<<Form("%s/tobecut_%d.txt",DQPath.Data(),fNRun)<<std::endl;
      tobecut.open(Form("%s/tobecut_%d.txt",DQPath.Data(),fNRun));
      fitresults.open(Form("%s/fitresults_%d.txt", DQPath.Data(),fNRun)); //could be changed to only one file opening ad adding a new line with the new run number

    }
  for(std::vector<observable>::iterator iter = fObservables.begin(); iter != fObservables.end(); ++iter){
    TH1D *hvalueSum = (TH1D*) fileIn->Get(Form("DataQuality/hvalueSum_%s_%d", iter->name.Data(), fNRun))->Clone(); //in seconds
    TH1D *hvalueSquareSum = (TH1D*) fileIn->Get(Form("DataQuality/hvalueSquareSum_%s_%d", iter->name.Data(), fNRun))->Clone(); //in seconds
    TH1D *hvalueSumCoarse = (TH1D*) fileIn->Get(Form("DataQuality/hvalueSumCoarse_%s_%d", iter->name.Data(), fNRun))->Clone();
    TH1D *hvalueSquareSumCoarse = (TH1D*) fileIn->Get(Form("DataQuality/hvalueSquareSumCoarse_%s_%d", iter->name.Data(), fNRun))->Clone(); //in seconds
    TH1D *hnCounts = (TH1D*) fileIn->Get(Form("DataQuality/hnCounts_%s_%d", iter->name.Data(), fNRun))->Clone(); //in seconds
    TH1D *hnCountsCoarse = (TH1D*) fileIn->Get(Form("DataQuality/hnCountsCoarse_%s_%d", iter->name.Data(), fNRun))->Clone();

    for(int i=0;i< fNTimeBins; i++ ){
      (iter->valueSum)[i] = hvalueSum->GetBinContent(i+1);
      (iter->valueSquareSum)[i] = hvalueSquareSum->GetBinContent(i+1);
      (iter->nCounts)[i] = hnCounts->GetBinContent(i+1);
    }
    for(int i=0;i< fNTimeBinsCoarse; i++ ){
      (iter->valueSumCoarse)[i] = hvalueSumCoarse->GetBinContent(i+1);
      (iter->valueSquareSumCoarse)[i] = hvalueSquareSumCoarse->GetBinContent(i+1);
      (iter->nCountsCoarse)[i] = hnCountsCoarse->GetBinContent(i+1);
    }

    TGraphErrors* obsplotMean = new TGraphErrors();
    TGraph *obsplotSigma = new TGraph();
    TGraphErrors *obsplotCoarseMean = new TGraphErrors();
    TGraph *obsplotCoarseSigma = new TGraph();

    //poi SaveTGraph con 


    for(int i =0; i< fNTimeBins; i++ ){
        if(iter->nCounts[i]<2) continue;
        Double_t meanVal = (iter->valueSum)[i]/(iter->nCounts)[i];
        int NpointMean = obsplotMean->GetN();
        int NpointSigma = obsplotSigma->GetN(); 
        obsplotMean->SetPoint(NpointMean, i*fTimeBin,meanVal); //remember when used to shift by timestamp     
        Double_t sigmaVal = TMath::Sqrt((((iter->valueSquareSum)[i]/(iter->nCounts)[i])-(meanVal*meanVal))/((iter->nCounts)[i]-1.));
        obsplotSigma->SetPoint(NpointSigma, i*fTimeBin,sigmaVal);
        obsplotMean->SetPointError(NpointMean, 0.5*fTimeBin ,sigmaVal);

    }


    for(int i =0; i< fNTimeBinsCoarse; i++ ){
          if(iter->nCountsCoarse[i]<2) continue;
          int NpointMean = obsplotCoarseMean->GetN();
          int NpointSigma = obsplotCoarseSigma->GetN(); 
          Double_t meanVal = (iter->valueSumCoarse)[i]/(iter->nCountsCoarse)[i];
          obsplotCoarseMean->SetPoint(NpointMean, i*fTimeBinCoarse,meanVal); //remember when used to shift by timestamp     
          
          Double_t sigmaVal = TMath::Sqrt((((iter->valueSquareSumCoarse)[i]/(iter->nCountsCoarse)[i])-(meanVal*meanVal))/((iter->nCountsCoarse)[i]-1.));
          obsplotCoarseSigma->SetPoint(NpointSigma, i*fTimeBinCoarse,sigmaVal);
          obsplotCoarseMean->SetPointError(NpointMean, 0.5* fTimeBin,sigmaVal);
    }
        //if((iter->name).CompareTo("ECalHitOverPOT")!=0) continue;
          Int_t n3sigma = 0;
          Int_t n5sigma = 0;
          Int_t nbad = 0;
          TGraphErrors* obsplotMeanNoBeamDown = new TGraphErrors();
          std::cout<<obsplotMeanNoBeamDown->GetN()<<std::endl;
          obsplotMeanNoBeamDown->SetName("obsplotMeanNoBeamDown_"+iter->name);
          std::cout<<obsplotMean->GetN()<<std::endl;

          for(int iprm =0; iprm<obsplotMean->GetN(); iprm++){
             //std::cout<<iprm<< std::endl;
            
            Double_t yvalrm=0,xvalrm=0,errxrm=0, erryrm=0;
            obsplotMean->GetPoint(iprm,xvalrm,yvalrm);
            errxrm= obsplotMean->GetErrorX(iprm);
            erryrm= obsplotMean->GetErrorY(iprm);
            if((yvalrm < iter->reject_below || yvalrm > iter->reject_above) && iter->name!="TargetYCharge"){
              long long tStart = fGeneralInfo->GetRunStartTime() + (long long)xvalrm;
              long long tStop  = tStart + (long long)fTimeBin;
               //std::cout<<"Removing yvalrm:"<<yvalrm<<" xvalrm: "<<xvalrm<<" Point: "<<obsplotMeanNoBeamDown->GetN()<<std::endl;
              if(!fApplyDataQuality && tobecut.is_open()) tobecut<<fNRun<<"\t"<< iter->name<<"\t"<<(int) xvalrm/fTimeBin<<"\t"<<tStart<<"\t"<<tStop<<"\t"<<" -1"<<std::endl;
              continue;
            }
            int Npointnobd= obsplotMeanNoBeamDown->GetN();

            //std::cout<<iprm<<" "<<Npointnobd<<std::endl;
            //std::cout<<"N:"<<obsplotMeanNoBeamDown->GetN()<<" yvalrm: "<<yvalrm<< " xvalrm: "<<xvalrm <<" errY: "<<erryrm<<" errX: "<<errxrm<<std::endl;
            obsplotMeanNoBeamDown->SetPoint(Npointnobd,xvalrm, yvalrm);
            obsplotMeanNoBeamDown->SetPointError(Npointnobd,errxrm, erryrm);
            
          }
          obsplotMeanNoBeamDown->Fit(p0fit, "EMQ");
          

          obsplotMeanNoBeamDown->SaveAs(Form("%s/checks/check_%s_%d.root", DQPath.Data(), (iter->name).Data(), fNRun));
          Double_t p0Val = obsplotMeanNoBeamDown->GetMean(2); //was p0fit->GetParameter(0);
          Double_t p0sigma = obsplotMeanNoBeamDown->GetRMS(2); //was p0fit->GetParError(0)*TMath::Sqrt(obsplotMean->GetN()) ; // *p0fit->GetChisquare()/(p0fit->GetNDF()*1.1) questo da fare per il punto quando applico il t
          std::cout<<"Mean: "<<p0Val<<" RMS: "<<p0sigma<<"FIT MEAN: "<<p0fit->GetParameter(0)<<"FIT RMS: "<<p0fit->GetParError(0)*TMath::Sqrt(obsplotMeanNoBeamDown->GetN())<<std::endl;
          fitresults<<fNRun<<"\t"<<fGeneralInfo->GetBeamEnergy()<<"\t"<<iter->name<<"\t"<<p0Val<<"\t"<<p0sigma<<std::endl;
          for(int ip =0; ip<obsplotMean->GetN(); ip++){
            double yval,xval;
            obsplotMean->GetPoint(ip,xval,yval);
            Double_t pointSigma = obsplotMean->GetErrorY(ip);
            if(TMath::Abs(yval-p0Val)<=3*pointSigma){
              n3sigma++;
            }else if(TMath::Abs(yval-p0Val)>3*pointSigma && TMath::Abs(yval-p0Val)<=5*pointSigma){
              n5sigma++;
            }else{ 
              nbad++;
              long long tStart = fGeneralInfo->GetRunStartTime() + (long long)xval;
              long long tStop  = tStart + (long long)fTimeBin;
              //estendibile a X-Y del fascio misurata dai vari detector, il resto variano troppo
              if(fApplyDataQuality && tobecut.is_open() && iter->name.Contains("ECalHitOverPOT")) tobecut<<fNRun<<"\t"<< iter->name<<"\t"<<(int) xval/fTimeBin<<"\t"<<tStart<<"\t"<<tStop<<"\t"<<pointSigma<<std::endl;
            }
          }
          std::cout<<"N points: "<<obsplotMean->GetN()<<" N 3 sigma: "<<n3sigma<<" N 5 sigma: "<<n5sigma<<" N bad: "<<nbad<<std::endl;
      

    obsplotMean->SetName(Form("gMean_%s", (iter->name).Data()));
    obsplotCoarseMean->SetName(Form("gMeanCoarse_%s", (iter->name).Data()));
    obsplotSigma->SetName(Form("gSigma_%s", (iter->name).Data()));
    obsplotCoarseSigma->SetName(Form("gSigmaCoarse_%s", (iter->name).Data()));

    fHS->SaveTGraphList("DataQuality", obsplotMean->GetName(),  obsplotMean);
    fHS->SaveTGraphList("DataQuality", obsplotCoarseMean->GetName(),obsplotCoarseMean );
    fHS->SaveTGraphList("DataQuality", obsplotSigma->GetName(), obsplotSigma);
    fHS->SaveTGraphList("DataQuality", obsplotCoarseSigma->GetName(),obsplotCoarseSigma);
    if((iter->name).CompareTo("POT")==0){ 
      gPoTLGAll = (TGraphErrors*) obsplotMean->Clone();
      gPoTLG = (TGraphErrors*) obsplotCoarseMean->Clone();
    }
    else if((iter->name).CompareTo("POTTarg")==0){
      gPoTTarget = (TGraphErrors*) obsplotCoarseMean->Clone();
    }else if((iter->name).CompareTo("TargXCharge")==0) {
      gXChargeAll = (TGraphErrors*) obsplotMean->Clone();
      gXCharge = (TGraphErrors*) obsplotCoarseMean->Clone();
    }else if((iter->name).CompareTo("QLED_LG1")==0){
      gQLED1 = (TGraphErrors*) obsplotCoarseMean->Clone();
      
    }else if((iter->name).CompareTo("QLED_LG2")==0){
      gQLED2 = (TGraphErrors*) obsplotCoarseMean->Clone();
    }
    }
    if(gPoTLG->GetN()== gPoTTarget->GetN()){
        for(int i =0; i<gPoTLG->GetN(); i++){
          Double_t XLG,YLG, XTa, YTa, XCha, YCha;
          Double_t  XChaAll, YChaAll, XLGAll,YLGAll;
          gPoTLG->GetPoint(i, XLG, YLG);
          gPoTLGAll->GetPoint(i, XLGAll, YLGAll);
          gPoTTarget->GetPoint(i, XTa, YTa);
          if(YLG!=0) gPoTratio->SetPoint(gPoTratio->GetN(),XLG, YTa/YLG);
          gXCharge->GetPoint(i, XCha, YCha);
          gXChargeAll->GetPoint(i, XChaAll, YChaAll);
          //sistemare deno =0
          if(YLG!=0) gPoTratioCharge->SetPoint(gPoTratioCharge->GetN(),XLG, YCha/YLG);
          if(YLG!=0) gPoTratioChargevsPoT->SetPoint(gPoTratioChargevsPoT->GetN(),YLG, YCha/YLG);
          
          if(YLGAll!=0)gPoTratioChargeAll->SetPoint(gPoTratioChargeAll->GetN(),XLGAll, YChaAll/YLGAll);
        }
      if(gQLED1->GetN()==gQLED2->GetN()){
        for(int j =0; j<gQLED1->GetN();j++){
          Double_t XLG1, XLG2, YLG1, YLG2;
          gQLED1->GetPoint(j, XLG1, YLG1);
          gQLED2->GetPoint(j, XLG2, YLG2);
          if(YLG2!=0) gLEDRatio->SetPoint(gLEDRatio->GetN(),XLG1, YLG1/YLG2);
        }
      }
    }
    fHS->SaveTGraphList("DataQuality", gPoTratio->GetName(),gPoTratio);
    fHS->SaveTGraphList("DataQuality", gLEDRatio->GetName(),gLEDRatio);
    fHS->SaveTGraphList("DataQuality", gPoTratioCharge->GetName(),gPoTratioCharge);
    fHS->SaveTGraphList("DataQuality", gPoTratioChargevsPoT->GetName(),gPoTratioChargevsPoT);
    fHS->SaveTGraphList("DataQuality", gPoTratioChargeAll->GetName(),gPoTratioChargeAll);
    
    //fare delete dei tgraph
    //fare fittino, salva P0 e errP0 scala con Chi2
  //flag 0 singlolo periodo vicino al p0
  //flag 1 singlolo periodo fuori da 5 sigma

  }
  if (fVerbose) printf("---> Finalizing DataQuality\n");
  return true;
}



