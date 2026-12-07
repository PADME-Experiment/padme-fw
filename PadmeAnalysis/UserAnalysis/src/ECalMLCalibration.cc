#include "ECalMLCalibration.hh"
#include "HistoSvc.hh"
#include <iostream>
#include <string>

static ECalMLCalibration ThisAnalyser("ECalMLCalibration");

ECalMLCalibration::ECalMLCalibration(const char *s,int valid, int verb)
  : PadmeVAnalyser(s,valid,verb)
{;}

ECalMLCalibration::ECalMLCalibration(const char *s):
  PadmeVAnalyser(s)
{;}

Bool_t ECalMLCalibration::InitHistos(){

  HistoSvc* hSvcVal =  HistoSvc::GetInstance();
  hSvcVal->makeFileDir(GetName());
  //hSvcVal->BookHisto(this->GetName()+"_PVeto_NHits",100,0.0,100.0);
  hSvcVal->BookHisto(this->GetName()+"_ECalML_NHits",100,0.0,100.0);
  hSvcVal->BookHisto2(this->GetName()+"_NECal_vs_NECalML",10,0.0,10.0,10,0.0,10.0);
  hSvcVal->BookHisto(this->GetName()+"_ECalML_NHits",100,0.0,100.0);
  hSvcVal->BookHisto(this->GetName()+"_ECalML_NHits",100,0.0,100.0);
  hSvcVal->BookHisto2(this->GetName()+"_ECalML_calib_all",600,0.0,300.0,2000,0.0,1000.0);

  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      hSvcVal->BookHisto2(this->GetName()+"_ECalML_calib_"+std::to_string(100*i+j),600,0.0,300.0,2000,0.0,1000.0);
    }
  }
  
  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      hSvcVal->BookHistoProf(this->GetName()+"_ECalML_calib_profile"+std::to_string(100*i+j),1000,0.0,1000.0,0.0,500.0);
    }
  }
  
  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      hSvcVal->BookHisto(this->GetName()+"_ECal_ECalML_singleHits_timediff_"+std::to_string(100*i+j),500,-250.0,250.0);
    }
  }
  
  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      hSvcVal->BookHisto2(this->GetName()+"_ECal_ECalML_singleHits_times_"+std::to_string(100*i+j),1000,0.0,1000.0,1000,0.0,1000.0);
    }
  }

  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      hSvcVal->BookHistoProf(this->GetName()+"_ECal_ECalML_singleHits_timedifftime_"+std::to_string(100*i+j),1000,0.0,1000.0,-3.0,20.0);
    }
  }
  return true;
}


Bool_t ECalMLCalibration::Process(){
  HistoSvc* hSvc =  HistoSvc::GetInstance();

  // if(evt->PVetoRecoEvent) 
  //   hSvc->FillHisto(this->GetName()+"_PVeto_NHits",evt->PVetoRecoEvent->GetNHits());
  if(evt->ECalMLRecoEvent) 
    hSvc->FillHisto(this->GetName()+"_ECalML_NHits",evt->ECalMLRecoEvent->GetNHits());
  
  TRecoVHit* ECalhit=NULL;
  TRecoVHit* ECalMLhit=NULL;
  
  Int_t NHitsECal;
  Int_t NHitsECalML;

  Int_t Channel;
  Float_t Energy;
  Int_t Time;
  
  Int_t ChannelML;
  Float_t EnergyML;
  Int_t TimeML;

  int ECal[32][32];
  int ECalML[32][32];
  if(!evt->ECalRecoEvent || !evt->ECalMLRecoEvent) return true;

  if(evt->ECalRecoEvent && evt->ECalMLRecoEvent){

    for(int i=0;i<32;i++){
      for(int j=0;j<32;j++){
	ECal[i][j]=0;
	ECalML[i][j]=0;
      }
    }
    
    NHitsECal=evt->ECalRecoEvent->GetNHits();
    NHitsECalML=evt->ECalMLRecoEvent->GetNHits();

    
    for (int i=0;i<NHitsECal;i++){
      ECalhit=evt->ECalRecoEvent->Hit(i);
      Channel=ECalhit->GetChannelId();
      //Energy=ECalhit->GetEnergy();
      int I = Channel/100;
      int J = Channel%100;
      
      if(I >= 0 && I < 32 && J >= 0 && J < 32) {
	ECal[I][J]+=1;
      }

      
      // for(int i=0;i<32;i++){
      // 	for(int j=0;j<32;j++){
      // 	  if (i == Channel%100 && j==Channel/100)
      // 	    ECal[i][j]+=1;
      // 	  else
      // 	    ECal[i][j]+=0;
      // 	}
      // }
    }
    
    for (int i=0;i<NHitsECalML;i++){
    
      ECalMLhit=evt->ECalMLRecoEvent->Hit(i);
      ChannelML=ECalMLhit->GetChannelId();
      //EnergyML=ECalMLhit->GetEnergy();
      int I = ChannelML/100;
      int J = ChannelML%100;
      
      if(I >= 0 && I < 32 && J >= 0 && J < 32) {
	ECalML[I][J]+=1;
      }
      // for(int i=0;i<32;i++){
      // 	for(int j=0;j<32;j++){
      // 	  if (i==ChannelML%100 && j==ChannelML/100) ECalML[i][j]+=1;
      // 	  else ECalML[i][j]+=0;
      // 	}
      // }
    }

   
    for(int i=0;i<32;i++){
      for(int j=0;j<32;j++){

	hSvc->FillHisto2(this->GetName()+"_NECal_vs_NECalML",ECal[i][j], ECalML[i][j]);

	if (ECal[i][j]==1 && ECalML[i][j]==1){
	  
	  
	  for (int ii=0;ii<NHitsECal;ii++){
	    ECalhit=evt->ECalRecoEvent->Hit(ii);
	    Channel=ECalhit->GetChannelId();	    
	    if(Channel /100 == i && j==Channel%100)
	      break;
	  }
	  
	  for (int ii=0;ii<NHitsECalML;ii++){    
	    ECalMLhit=evt->ECalMLRecoEvent->Hit(ii);
	    ChannelML=ECalMLhit->GetChannelId();
	    if(ChannelML /100 == i && j==ChannelML%100)
	      break;	    
	  }
	  
	  if (i==ChannelML/100 && j==ChannelML%100) {
	    Time=ECalhit->GetTime();
	    Energy=ECalhit->GetEnergy();

	    TimeML=ECalMLhit->GetTime();
	    EnergyML=ECalMLhit->GetEnergy();
	    
	    hSvc->FillHisto2(this->GetName()+"_ECal_ECalML_singleHits_times_"+std::to_string(100*i+j),Time,TimeML);
	    hSvc->FillHisto(this->GetName()+"_ECal_ECalML_singleHits_timediff_"+std::to_string(100*i+j),(Time-TimeML));
	    hSvc->FillHistoProf(this->GetName()+"_ECal_ECalML_singleHits_timedifftime_"+std::to_string(100*i+j),Time,(Time-TimeML));
	    
	    //std::cout<<"We have a match! Channel: "<<(100*i+j)<<" Time difference "<<(Time-TimeML)<<std::endl;
	    
	    if((Time-TimeML)>7 && (Time-TimeML)<12){
	      hSvc->FillHisto2(this->GetName()+"_ECalML_calib_all",Energy, EnergyML);
	      hSvc->FillHisto2(this->GetName()+"_ECalML_calib_"+std::to_string(100*i+j),Energy, EnergyML);
	      hSvc->FillHistoProf(this->GetName()+"_ECalML_calib_profile"+std::to_string(100*i+j),Energy, EnergyML);
	      }
	
	  }
   
	}
    
      }
    }
  }

  
  fResult = true;
  return fResult;
}
