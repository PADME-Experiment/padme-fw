#include "OfflineServer.hh"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include "TMath.h"
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

OfflineServer* OfflineServer::fInstance = 0;
OfflineServer* OfflineServer::GetInstance()
{
  if ( fInstance == 0 ) { fInstance = new OfflineServer(); }
  return fInstance;
}

OfflineServer::OfflineServer()
{
  TString cfgFile = "config/UserAnalysis.conf";
  std::cout << "Opening input OfflineDB file" << std::endl;
  // open input file
  //std::ifstream inputDBFile("config/run_level_offline_db_2022_witherr_patch_RIGHT_periods_lgcorr.txt");
  //std::cout << "DB version: config/run_level_offline_db_2022_witherr_patch_RIGHT_period_lgcorr.txt" << std::endl;
  fCfgParser = new utl::ConfigParser((const std::string)cfgFile.Data());
  fcfgDatabase = TString(fCfgParser->GetSingleArg("GENERAL", "Database"));
  std::ifstream inputDBFile(Form("%s",fcfgDatabase.Data()));

  std::cout << "DB version: "<<fcfgDatabase.Data()<<std::endl;
  //std::ifstream inputDBFile("/data9Vd1/padme/dimeco/COGRun/modified_db_COGO.txt");
  if(!inputDBFile) { // file couldn't be opened
    std::cout << "Error: file could not be opened" << std::endl;
    exit(1);
  }


  runInfos.clear();
  runIndex = new int[MAXRUNNR];
  for (int i=0; i<MAXRUNNR; i++) runIndex[i] = -1;

  float tempQuadTL, tempQuadTR, tempQuadBR, tempQuadBL;
  float corrQuadTL, corrQuadTR, corrQuadBR, corrQuadBL;

  RunInfo rInfo;

  while ( !inputDBFile.eof() ) { // keep reading until end-of-file
    inputDBFile >> 
      rInfo.RunID >> rInfo.runStartTime  >> rInfo.runStopTime >> rInfo.DHSTB01Energy >> 
      rInfo.DHSTB02Energy >> rInfo.nFiles >> rInfo.runPOT >> 
      rInfo.bunchLength >> rInfo.beamStart >> rInfo.tgx >> rInfo.tgy >> rInfo.cogx >> rInfo.cogy >> 
      rInfo.calibEnergyFactor >> rInfo.calibTimeEnergyFactor >>
      tempQuadTL >> corrQuadTL >> 
      tempQuadTR >> corrQuadTR >> 
      tempQuadBR >> corrQuadBR >>
      tempQuadBL >> corrQuadBL>> 
      rInfo.errCOGX>>rInfo.errCOGY>>rInfo.newTargX>>rInfo.newTargY>>rInfo.errnewTargX>>rInfo.errnewTargY>>
      rInfo.sigmaDPhi>>rInfo.errsigmaDPhi>>rInfo.sigmaDTheta>>rInfo.errsigmaDTheta>>
      rInfo.sigmaCOGX>>rInfo.errsigmaCOGX>>rInfo.sigmaCOGY>>rInfo.errsigmaCOGY>>
      rInfo.E1E2>>rInfo.errE1E2>>rInfo.dt>>rInfo.errdt>>rInfo.sigmaE1E2>>rInfo.errsigmaE1E2>>rInfo.dsigmadt>>rInfo.errsigmadt>>
      rInfo.period>>rInfo.LGCorr;
    if(rInfo.RunID> 80000){ 
      inputDBFile>> rInfo.targetflag >> rInfo.ecalflag; //target in/out 1/0, ecal HV not ok/ok/partially ok during the run 0/1/2
      if(rInfo.RunID< 90000){
        inputDBFile>> rInfo.TMMrunStartTime >> rInfo.TMMrunStopTime ;
        // mean nPoT per bunch and mean ECal hit energy over PoT; 0 if absent
        rInfo.periodMeanNPoT = 0.;
        rInfo.periodMeanEHitOverPoT = 0.;
        std::string rest;
        std::getline(inputDBFile, rest);
        std::istringstream restStream(rest);
        float meanNPoT, meanEHitOverPoT;
        if (restStream >> meanNPoT >> meanEHitOverPoT) {
          rInfo.periodMeanNPoT = meanNPoT;
          rInfo.periodMeanEHitOverPoT = meanEHitOverPoT;
        }
      }
    }
    //std::cout<<"Printing target and ecal flags: "<<rInfo.targetflag<<" "<< rInfo.ecalflag <<std::endl;
    // sets EOF flag if no value found
  
    if(rInfo.RunID> 90000) inputDBFile>>rInfo.BField;
    rInfo.quadrantTemperature[0] = tempQuadTL;
    rInfo.quadrantTemperature[1] = tempQuadTR;
    rInfo.quadrantTemperature[2] = tempQuadBR;
    rInfo.quadrantTemperature[3] = tempQuadBL;

    rInfo.quadrantTempCorr[0] = corrQuadTL;
    rInfo.quadrantTempCorr[1] = corrQuadTR;
    rInfo.quadrantTempCorr[2] = corrQuadBR;
    rInfo.quadrantTempCorr[3] = corrQuadBL;
    // evaluate availability of input information
    rInfo.retrieveStatus = 0;
    if (rInfo.runStartTime > 0) rInfo.retrieveStatus |= (1<<kTimeBit);
    if ((rInfo.DHSTB01Energy > 0 && rInfo.DHSTB02Energy > 0) || 
	(rInfo.DHSTB01Energy == 0 && rInfo.DHSTB02Energy == 0)) rInfo.retrieveStatus |= (1<<kEnergy);
    if (rInfo.nFiles > 0) rInfo.retrieveStatus |= (1<<kNFiles);
    if (rInfo.runPOT > 0) rInfo.retrieveStatus |= (1<<kPOT);
    if (rInfo.bunchLength > 0) rInfo.retrieveStatus |= (1<<kBunchLength);
    if (TMath::Abs(rInfo.tgx) > 0 && TMath::Abs(rInfo.tgy) > 0) rInfo.retrieveStatus |= (1<<kTargetAvg);
    if (TMath::Abs(rInfo.cogx) > 0 && TMath::Abs(rInfo.cogy) > 0) rInfo.retrieveStatus |= (1<<kCOG);
    if (rInfo.calibEnergyFactor > 0) rInfo.retrieveStatus |= (1<<kCalibEnergy);
    if (rInfo.calibTimeEnergyFactor > 0) rInfo.retrieveStatus |= (1<<kCalibTimeEnergy);
    if (rInfo.quadrantTemperature[0] > 0 && rInfo.quadrantTemperature[1] > 0 && rInfo.quadrantTemperature[2] > 0 && rInfo.quadrantTemperature[3] > 0) 
      rInfo.retrieveStatus |= (1<<kTemperature); // all quadrant temperatures should be available
    if (rInfo.period >= 0) rInfo.retrieveStatus |= (1<<kPeriod);
    if (rInfo.LGCorr > 0) rInfo.retrieveStatus |= (1<<kLGCorr);
    if (rInfo.RunID> 90000 && rInfo.BField != 0) rInfo.retrieveStatus |= (1<<kBField);

  // populate structure
    runInfos.push_back(rInfo);
  // fill runIndex array
    runIndex[rInfo.RunID] = runInfos.size()-1;
  }
  
  inputDBFile.close();
  std::cout << "End-of-file OfflineDB reached.." << std::endl;
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

OfflineServer::~OfflineServer(){
  delete runIndex;
}
