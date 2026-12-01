//
// Management of Event-level information
//
#include "GeneralInfo.hh"
#include "TMath.h"
#include "OfflineServer.hh"
#include "utlConfigParser.hh"


GeneralInfo* GeneralInfo::fInstance = 0;

GeneralInfo* GeneralInfo::GetInstance(){
  if ( fInstance == 0 ) { fInstance = new GeneralInfo(); }

  return fInstance;
}


GeneralInfo::GeneralInfo(){
  fRecoEvent   = NULL;
  fDBRunNumber =0;
  fMe = 0.511;
  fMMViewLabel[0] = "Y"; // labels vs view
  fMMViewLabel[1] = "X"; // labels vs view
  TString cfgFile = "config/UserAnalysis.conf";
  fCfgParser = new utl::ConfigParser((const std::string)cfgFile.Data());
  fApplyDataQuality = false;
  TString cfgvalue = TString(fCfgParser->GetSingleArg("GENERAL", "ApplyDataQuality"));
    if (cfgvalue.CompareTo("1") == 0)
      fApplyDataQuality = true;
    else
      fApplyDataQuality = false;
}

GeneralInfo::~GeneralInfo(){}

Bool_t GeneralInfo::Init(PadmeAnalysisEvent* event, Int_t DBRunNumber){
  fRecoEvent = event->RecoEvent;
  fDBRunNumber = DBRunNumber;
  fisMC = fRecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED);

  Int_t trueRunNumber=0;
  fDBRunNumber==0 ? trueRunNumber= fRecoEvent->GetRunNumber(): trueRunNumber=fDBRunNumber;
  std::cout<<"General Info init: DBRunNumber: "<<fDBRunNumber<<" trueRunNumber:"<<trueRunNumber<<std::endl;
  fOfflineServerDB = OfflineServer::GetInstance();
  
  fRunOld = -1;
  // set global values for each run period

  if (trueRunNumber < 50151) {
    fPeriodStartTime = 1600256773;// sec, first good run of 2020 run, 30339
    fBeamMomentum = 428.48;   // MeV, DHSTB02 energy for 30339
    fZECal = 2508.31;       // mm,  = 2550.51 - 230./2. + 6.5*X0, X0=11.2 mm: should override what's in the reco
    fZTarg = -1028;
    fDisplacementXECal = 3.14; 
    fDisplacementYECal = 3.86; 

   }
  else if(trueRunNumber < 60000){
    fPeriodStartTime = 1664807042;    // sec, first good run of 2022 run, 50151 
    fBeamMomentum = 268.94;       // MeV, DHSTB01 energy for 50381
    //fZECal = 2508.31 + 175.650 ; // mm, relative offset from 2022 survey: average of 176.9 and 174.4
    fZECal = 2612.4 ; // front face of ECAL (crystal front) from MC Detector setup 40, no shower max, ok for positrons
    fZTarg = -1028; 
    fDisplacementXECal = 3.41; 
    fDisplacementYECal = 3.86; 

   }
  else if(trueRunNumber > 80000){
    fPeriodStartTime = 174000000;
    fBeamMomentum = 268.94;
    fZTarg = -732.47;
    fZECal = 2577.77+6.5*11.2; //front face of ECAL allinamento + 6.5*X0, X0=11.2 mm, from 2024 survey
    fZCogforMM = (fisMC)? fZECal: fZECal+100;
    fDisplacementXECal = 3.41; 
    fDisplacementYECal = -1.46; 
  }
  // default start and stop time of runs
  fRunStartTime = 0;
  fRunStopTime = 1;

  fXTarg = 0.;    // default
  fYTarg = 0.;    // default
  //fZTarg = -1028; // was -1030 originally but set at -1028 after the 2020 survey

  fXCOG = 0.;    // default
  fYCOG = 0.;    // default

  fGlobalESlope = 1.; // default energy fractional correction
  fGlobalTimeESlope = 0.; // default energy fractional correction as a function of the time within the burst
  fGlobalBunchTimeStart = -100.; // to be cross-checked
  fGlobalBunchTimeLength = 300.; // to be cross-checked

  fQuadrantTemperature[0] = 37.1; // degrees
  fQuadrantTemperature[1] = 37.1; // degrees
  fQuadrantTemperature[2] = 37.1; // degrees
  fQuadrantTemperature[3] = 37.1; // degrees
  fQuadrantTempCorr[0] = 0.0; // correction
  fQuadrantTempCorr[1] = 0.0; // correction
  fQuadrantTempCorr[2] = 0.0; // correction
  fQuadrantTempCorr[3] = 0.0; // correction
  
  
  fMMStripPitch      = 1.2; // mm
  fMMOffsetPlaneX[0] = 0; // mm 
  fMMOffsetPlaneY[0] = 0; // mm
  fMMPosPlaneZ[0]    = 2357.32 + 6.35; // mm accounting for the measurement sphere
  fMMOffsetPlaneX[1] = 0; // mm
  fMMOffsetPlaneY[1] = 0;  // mm
  fMMPosPlaneZ[1]    = 2458.32 - 6.35; // mm accounting for the measurement sphere
  fMMOffsetCenterX   = 12.10;  // mm fitted from report 02/16
  fMMOffsetCenterY   = 18.54;  // mm fitted from report 02/16
  fMMPosPlaneZ[2]    = 0.5*(fMMPosPlaneZ[0]+fMMPosPlaneZ[1]); //mm

  fMMXYRotationAngle = -0.27/180*TMath::Pi(); //fitted from report 02/16
  fMMXZRotationAngle = 0.5/180*TMath::Pi(); //from report 02/16
  fMMYZRotationAngle = 0.1/180*TMath::Pi(); //from report 02/16
  
  fMMDriftVelocity   = 0.105; //mm/ns --> DA RICALIBRARE
  //fMMDriftVelocity   = 0.1002; //mm/ns --> COSMICI
  //fMMDriftVelocity   = 0.095; //mm/ns

  fMMResV = 3*fMMStripPitch/TMath::Sqrt(12);
  fMMResZ = 3*10*fMMDriftVelocity; //5*fMMDriftVelocity;
  
  
  fIsEnergyAvailable = kFALSE;
  fIsTargetAvgAvailable = kFALSE;
  fIsCOGAvailable = kFALSE;
  fIsBunchLengthAvailable = kFALSE;
  fIsCalibEnergyAvailable = kFALSE;
  fIsCalibTimeEnergyAvailable = kFALSE; 
  fIsTemperatureAvailable = kFALSE;
  RetrieveDBInfo(trueRunNumber);
  
  EvalBeamProperties();
  ReadDataQuality();
  return true;
}

//
// Can potentially yield event-level beam information (should input PadmeAnalysisEvent* ).
// 
void GeneralInfo::ReadDataQuality(){

if(fApplyDataQuality){
    TString DQPath = TString(fCfgParser->GetSingleArg("GENERAL", "DQPath"));
    std::ifstream infile(Form("%s/tobecut_%d.txt", DQPath.Data(), fDBRunNumber)); //not sure is handling merged runs correctly, but for now it is ok since we are not merging runs from reco level
    
    TString name;
    int run, bin;
    long long tStart, tStop;
    double sigma;
    std::cout << "******** DATA QUALITY APPLIED: Reading bad time intervals from file: " << Form("%s/tobecut_%d.txt", DQPath.Data(), fDBRunNumber) << std::endl;
    if(infile.is_open()){
      while (infile >> run >>name >> bin >> tStart >> tStop >> sigma) {
          //std::cout<<run<<bin<<tStart<<tStop<<sigma<<std::endl;
          // If the file contains multiple runs
          if (run != fDBRunNumber){
              std::cout << "ECalSel: Warning - Run number in bad intervals file (" << run << ") does not match current run number (" << fDBRunNumber << "). Skipping this entry." << std::endl;
              continue;
          }
          fBadDQIntervals.push_back({tStart, tStop});
      }
    }
  }
}

Bool_t GeneralInfo::Process(){ 

  //int runID = fRecoEvent->GetRunNumber();

  Int_t runID=0;
  fDBRunNumber==0 ? runID= fRecoEvent->GetRunNumber(): runID=fDBRunNumber;
  //std::cout<<"DBRunNumber: "<<DBRunNumber<<" runID:"<<trueRunNumber<<std::endl;
 
  fisMC = fRecoEvent->GetEventStatusBit(TRECOEVENT_STATUSBIT_SIMULATED);
  
  if (runID != fRunOld) { // update run-level information
    // fBeamMomentum = fOfflineServerDB->getDHSTB01Energy(runID);
    // fIsEnergyAvailable = fOfflineServerDB->isEnergyAvailable(runID);
    // // might interpolate if info not available

    // fBunchLength = fOfflineServerDB->getBunchLength(runID);
    // fBeamStart =  fOfflineServerDB->getBeamStart(runID);
    // fIsBunchLengthAvailable = fOfflineServerDB->isBunchLengthAvailable(runID);
    // // might interpolate if info not available
    
    // if (runID < 50151) {
    //   fPeriodStartTime = 1600256773;// sec, first good run of 2020 run, 30339
    //   fZECal = 2508.31; // mm,  = 2550.51 - 230./2. + 6.5*X0, X0=11.2 mm: should override reco
    // }
    // else {
    //   fPeriodStartTime = 1664807042;    // sec, first good run of 2022 run, 50151 
    //   fZECal = 2508.31 + 175.650; // mm, from 2022 survey: average of 176.9 and 174.4
    // }

    // fXTarg = fOfflineServerDB->getTargetXAvg(runID);
    // fYTarg = fOfflineServerDB->getTargetYAvg(runID);
    // fIsTargetAvgAvailable = fOfflineServerDB->isTargetAvgAvailable(runID);
    // // might interpolate if info not available

    // fXCOG = fOfflineServerDB->getCOGXAvg(runID);
    // fYCOG = fOfflineServerDB->getCOGYAvg(runID);
    // fIsCOGAvailable = fOfflineServerDB->isCOGAvailable(runID);
    // // might interpolate if info not available

    // fCalibEnergyFactor = fOfflineServerDB->getCalibEnergyFactor(runID);
    // fIsCalibEnergyAvailable = fOfflineServerDB->isCalibEnergyAvailable(runID);
    // // might interpolate if info not available

    // fCalibTimeEnergyFactor = fOfflineServerDB->getCalibTimeEnergyFactor(runID);
    // fIsCalibTimeEnergyAvailable = fOfflineServerDB->isCalibTimeEnergyAvailable(runID);
    // // might interpolate if info not available

    // for (int quad = 0; quad < 4; quad++){
    //   fQuadrantTemperature[quad] = fOfflineServerDB->getQuadrantTemperature(runID, quad);
    //   fQuadrantTempCorr[quad] = fOfflineServerDB->getQuadrantTempCorr(runID, quad);
    // }
    // fIsTemperatureAvailable = fOfflineServerDB->isTemperatureAvailable(runID);

    // EvalBeamProperties();
    // PrintBeamProperties(runID);
    RetrieveDBInfo(runID);
    fRunOld = runID;
    return 1;
  }

  return 0;
}

//
// Evaluate derived beam properties
//
void GeneralInfo::EvalBeamProperties(){
  fRTarg.SetXYZ(fXTarg,fYTarg,fZTarg);
  fCOGAtECal.SetXYZ(fXCOG,fYCOG,fZECal);
  fE = sqrt(fMe*fMe + fBeamMomentum*fBeamMomentum);
  fSqrts = sqrt(2.*fMe*fMe + 2.*fBeamMomentum*fMe);
  fBG = fBeamMomentum/fSqrts; // beta gamma
  fGam = sqrt(fBG*fBG+1.);
  fBeta = fBG/fGam;

  fBoostMom.SetXYZ(fCOGAtECal.X()-fRTarg.X(),fCOGAtECal.Y()-fRTarg.Y(),fCOGAtECal.Z()-fRTarg.Z());
  fBoostMom *= (fBeta/fBoostMom.Mag());
  fRadiusMax = 270.0;
  //fRadiusMax = 270.;//304.5; // in the past, we used 300 mm

  // if K = RMax/D is the max tangent in the lab, pi/2 - t < q*/2 < t, where t = atan(gamma RMax/D) must be > pi/4
  // t = pi/4 if gam = 1/K, i.e. at ~ 150 MeV

  double tanQMax = fRadiusMax/(fCOGAtECal.Z()-fRTarg.Z());
  double tLim = TMath::ATan(fGam*tanQMax);
  if (tLim < TMath::Pi()*0.25) {
    std::cout << "No solution? " << tLim << " " << fGam << std::endl;
  }
  
  //  double tanQMin = 1./(fGam*fGam*tanQMax);
  
  fRadiusMin = (fCOGAtECal.Z()-fRTarg.Z())*TMath::Tan(0.5*TMath::Pi()-tLim)/fGam ;// (fCOGAtECal.Z()-fRTarg.Z())*tanQMin; 
  fEnergyMax = fSqrts*fGam*0.5*(1.-TMath::Cos(2*tLim)); 
  fEnergyMin = fSqrts*fGam*0.5*(1.+TMath::Cos(2*tLim)); 
  std::cout<<"General Info: fEnergyMax : "<<fEnergyMax<<" fEnergyMin "<<fEnergyMin<<std::endl;
}

Double_t GeneralInfo::EvaluateRMinfromRMax(Double_t RMax){
  double tanQMax = RMax/(fCOGAtECal.Z()-fRTarg.Z());
  double tLim = TMath::ATan(fGam*tanQMax);
  if (tLim < TMath::Pi()*0.25) {
    std::cout << "No solution? " << tLim << " " << fGam << std::endl;
  }
  
  return (fCOGAtECal.Z()-fRTarg.Z())*TMath::Tan(0.5*TMath::Pi()-tLim)/fGam ;// (fCOGAtECal.Z()-fRTarg.Z())*tanQMin; 
}

void GeneralInfo::PrintBeamProperties(int runID){
  std::cout << "GeneralInfo: run-level info for run " << runID ;
  std::cout << " Pbeam = " << fBeamMomentum << " StartT = " << static_cast<long long int>(fRunStartTime) <<  " StopT = " << static_cast<long long int>(fRunStopTime) <<
    " target = { "<< fRTarg.X()<< " , "<< fRTarg.Y() << " , " << fRTarg.Z() << " }; COG = { " << fCOGAtECal.X() << " , " << fCOGAtECal.Y() << " , "<< fCOGAtECal.Z() << " }" << 
    " sqrt(s) = " << fSqrts << " bg = " << fBG << " beta = " << fBeta <<
    " energyRange = { " << fEnergyMin << " , " << fEnergyMax << " }; radiusRange = { " << fRadiusMin << " , " << fRadiusMax << " }" << 
    " Temp per quad[deg]: " << fQuadrantTemperature[0] << " , " << fQuadrantTemperature[1] << " , " << fQuadrantTemperature[2] << " , " << fQuadrantTemperature[3] <<
    " Period:"<<fPeriod<<std::endl;
}

void GeneralInfo::RetrieveDBInfo(int runID){
  fRunNumberFormDB = runID;
  fRunStartTime = fOfflineServerDB->getRunStartTime(runID);
  fRunStopTime =  fOfflineServerDB->getRunStopTime(runID);

    fBeamMomentum = fOfflineServerDB->getDHSTB01Energy(runID);
    fIsEnergyAvailable = fOfflineServerDB->isEnergyAvailable(runID);
    // might interpolate if info not available

    fBunchLength = fOfflineServerDB->getBunchLength(runID);
    fBeamStart =  fOfflineServerDB->getBeamStart(runID);
    fIsBunchLengthAvailable = fOfflineServerDB->isBunchLengthAvailable(runID);
    // might interpolate if info not available
    
    // if (runID < 50151) {
    //   fPeriodStartTime = 1600256773;// sec, first good run of 2020 run, 30339
    //   fZECal = 2508.31; // mm,  = 2550.51 - 230./2. + 6.5*X0, X0=11.2 mm: should override reco
    // }
    // else {
    //   fPeriodStartTime = 1664807042;    // sec, first good run of 2022 run, 50151 
    //   fZECal = 2508.31 + 175.650; // mm, from 2022 survey: average of 176.9 and 174.4
    // }
    if(runID > 80000){
        fECalFlag = fOfflineServerDB->getecalflag(runID);
        fIsecalflagAvailable = fOfflineServerDB->isECalFlagAvailable(runID);
        fTargetFlag = fOfflineServerDB->gettargetflag(runID);
        fIstargetflagAvailable = fOfflineServerDB->isTargetFlagAvailable(runID);
        if(runID > 90000){
          fBField = fOfflineServerDB->getBField(runID);
          fIsBFieldAvailable = fOfflineServerDB->isBFieldAvailable(runID);
        }
    }
    fXTarg = fOfflineServerDB->getTargetXAvg(runID);
    fYTarg = fOfflineServerDB->getTargetYAvg(runID);
    fIsTargetAvgAvailable = fOfflineServerDB->isTargetAvgAvailable(runID);
    // might interpolate if info not available

    fXCOG = fOfflineServerDB->getCOGXAvg(runID);
    fYCOG = fOfflineServerDB->getCOGYAvg(runID);
    fIsCOGAvailable = fOfflineServerDB->isCOGAvailable(runID);
    // might interpolate if info not available

    fCalibEnergyFactor = fOfflineServerDB->getCalibEnergyFactor(runID);
    std::cout<<"Value EScale: "<<fCalibEnergyFactor<<std::endl;
    fIsCalibEnergyAvailable = fOfflineServerDB->isCalibEnergyAvailable(runID);
    // might interpolate if info not available

    fCalibTimeEnergyFactor = fOfflineServerDB->getCalibTimeEnergyFactor(runID);
    fIsCalibTimeEnergyAvailable = fOfflineServerDB->isCalibTimeEnergyAvailable(runID);
    // might interpolate if info not available

    fPeriod = fOfflineServerDB->getPeriod(runID);
    fIsPeriodAvailable = fOfflineServerDB->isPeriodAvailable(runID);

    fLGCorr = fOfflineServerDB->getLGCorr(runID);
    fIsLGCorrAvailable = fOfflineServerDB->isLGCorrAvailable(runID);

    for (int quad = 0; quad < 4; quad++){
      fQuadrantTemperature[quad] = fOfflineServerDB->getQuadrantTemperature(runID, quad);
      fQuadrantTempCorr[quad] = fOfflineServerDB->getQuadrantTempCorr(runID, quad);
    }
    fIsTemperatureAvailable = fOfflineServerDB->isTemperatureAvailable(runID);

    EvalBeamProperties();
    PrintBeamProperties(runID);
    return;
}

// boardSN plane Layer side  view otherview hole offset stripid_orig quad
// 0       0     0     0     0    0         6    0      1-256        0
// 1       0     0     1     0    0         6    256    257-512      1
// 2       0     1     0     0    1         6    0      0-255        3
// 3       0     1     1     0    1         6    256    256-511      2
// 4       0     2     0     1    1         1    0      0-255        1
// 5       0     2     1     1    1         1    256    256-511      2
// 6       0     3     0     1    0         1    0      0-255        0
// 7       0     3     1     1    0         1    256    256-511      3
// 8       1     4     0     0    0         1    0      0-255        0
// 9       1     4     1     0    0         1    256    256-511      1
// 10      1     5     0     0    1         1    0      0-255        3
// 11      1     5     1     0    1         1    256    256-511      2
// 12      1     6     0     1    1         6    0      0-255        1
// 13      1     6     1     1    1         6    256    256-511      2
// 14      1     7     0     1    0         6    0      0-255        0
// 15      1     7     1     1    0         6    256    256-511      3

MMchInfo GeneralInfo::DecodeMMChannel(int chId){
  int otherview[8] = {0,1,1,0,0,1,1,0}; // 0 means the half-strip left (bottom) depending on the view
  
  MMchInfo mmi;
  mmi.bdid = (chId & 0xF00 ) >> 8; // board SN 0-15
  mmi.layer = (mmi.bdid)/2;  // layer 0-7
  if      (mmi.bdid == 0 || mmi.bdid == 6 || mmi.bdid == 8 || mmi.bdid == 14) mmi.quad = 0;
  else if (mmi.bdid == 1 || mmi.bdid == 4 || mmi.bdid == 9 || mmi.bdid == 12) mmi.quad = 1;
  else if (mmi.bdid == 3 || mmi.bdid == 5 || mmi.bdid == 11 || mmi.bdid == 13) mmi.quad = 2;
  else if (mmi.bdid == 2 || mmi.bdid == 7 || mmi.bdid == 10 || mmi.bdid == 15) mmi.quad = 3;
  else mmi.quad = -999;
  mmi.plane = (mmi.layer)/4;  // plane 0-1
  mmi.verse = ((mmi.plane )== 0)? 1 : -1;
  mmi.side = mmi.bdid%2; // left/right (X view), bottom/top (Y view)
  mmi.strip = (chId & 0x0FF); // strip 0-255
  mmi.view = (mmi.layer/2)%2; // 0 means Y view, 1 means X view    
  mmi.otherview = otherview[mmi.layer]; // 0 means the half-strip left (bottom) depending on the view
  int packed = (mmi.side << 2);
  packed |= (mmi.view<<1);
  packed |= (mmi.otherview);
  mmi.packed = packed;
  return mmi;
}

double GeneralInfo::GetMMECALdz(int view, double xECal, double yECal, double tECal) {

  //---------------------- OLD ------------------------------------------------------------
  // double offsetdDZvsXY[2][4] = {           //DAL FIT DI TOM
  //  -8.8, 3., 14.3, 1.6,  //Ddz vs Y offset
  //  10., 9., 10., 10.};   //Ddz vs X offset

  
  /*double offsetdDZvsXY[2][4] = {           //DALLA PECIONATA
    -14.2, 37.0, 22.5, -7.1,  //Ddz vs Y offset
    10.0, -10.7, 16.7, -3.3};   //Ddz vs X offset
  
  double slopedDZvsXY[2][4] = {            //DALLA PECIONATA
    -3.8, 0.0, 2.0, -5.5,  //Ddz vs Y offset
    -5.0, -9.8, 1.9, 6.7};   //Ddz vs X offset
  */

  double offsetdDZvsXY[2][4] = {           //DALLA PECIONATA
    0.,20.,20.,0.,  //Ddz vs Y offset
    10.,5.,15.,7.};   //Ddz vs X offset
  
  double slopedDZvsXY[2][4] = {            //DALLA PECIONATA
    0.,0.,0.,0.,  //Ddz vs Y offset
    0.,0.,0.,0.};   //Ddz vs X offset
  
  
  
  /*
    double offsetdDZvsXY[2][4] = {           //DALLA PECIONATA
    0.,0.,0.,0.,  //Ddz vs Y offset
    0.,0.,0.,0.};   //Ddz vs X offset
  
  double slopedDZvsXY[2][4] = {            //DALLA PECIONATA
    0.,0.,0.,0.,  //Ddz vs Y offset
    0.,0.,0.,0.};   //Ddz vs X offset
  */
  
  double timeOffset = 440;
  
  int quad = 0;
  if(xECal<0 && yECal>0) quad = 1;
  if(xECal>0 && yECal>0) quad = 2;
  if(xECal>0 && yECal<0) quad = 3;


  double Zoffset;
  if(view == 1) Zoffset = offsetdDZvsXY[view][quad] + slopedDZvsXY[view][quad]/100*xECal;
  else          Zoffset = offsetdDZvsXY[view][quad] + slopedDZvsXY[view][quad]/100*yECal;
  
  double dz;
  dz = (tECal+timeOffset)*fMMDriftVelocity + Zoffset;
  if(fisMC) dz =0;
  return dz;
}
