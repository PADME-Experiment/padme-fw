//
// Event-level information
//
#ifndef GeneralInfo_h
#define GeneralInfo_h 1

#include "PadmeAnalysisEvent.hh"
#include "OfflineServer.hh"
#include "TVector3.h"

#define DEBUG true
#define LOW_MULTIPLICITY false

using namespace std;

class TRecoEvent;
class OfflineServer;

struct MMchInfo{
  int bdid;
  int layer;
  int quad;
  int plane;
  int verse;
  int side;
  int strip;
  int view;
  int otherview;
  int packed;
};
struct BadDQTimeInterval {
    long long tStart;
    long long tStop;
};
class GeneralInfo : public TObject
{

protected:
  GeneralInfo();

public:
  ~GeneralInfo();
  static GeneralInfo* GetInstance();

private:
  static GeneralInfo* fInstance;

public:
  virtual Bool_t Init(PadmeAnalysisEvent* event, Int_t DBRunNumber);
  virtual Bool_t Process();
  int GetRunNumberFromDB(){return fRunNumberFormDB;}

  long long int GetRunStartTime(){return fRunStartTime;}
  long long int GetRunStopTime(){return fRunStopTime;}

  long long int GetPeriodStartTime(){return fPeriodStartTime;} // tim of start of the period (2020, 2022, etc.)
  double GetBeamMomentum(){return fBeamMomentum;}
  double GetBunchLength(){return fBunchLength;}
  double GetBeamStart(){return fBeamStart;}
  inline TVector3 GetTargetPos() const {return fRTarg;}
  inline TVector3 GetCOG() const {return fCOGAtECal;}
  inline TVector3 GetCOGForMM() const {return TVector3(fCOGAtECal.X(), fCOGAtECal.Y(), fZCogforMM);}
  inline double GetCalibEnergyFactor(){return fCalibEnergyFactor;}
  inline double GetCalibTimeEnergyFactor(){return fCalibTimeEnergyFactor;}
  inline int GetPeriod(){return fPeriod;}
  inline double GetLGCorr(){return fLGCorr;}
  inline double GetQuadrantTemperature(int quad){if (quad < 0 || quad > 3) {return 0;} return fQuadrantTemperature[quad];} // TL, TR, BR, BL [seen from ECAL FRONT!]
  inline double GetQuadrantTempCorr(int quad){if (quad < 0 || quad > 3) {return 0;} return fQuadrantTempCorr[quad];} // TL, TR, BR, BL [seen from ECAL FRONT!]
  inline Int_t GetECalFlag(){return fECalFlag;}
  inline Int_t GetTargetFlag(){return fTargetFlag;}
  inline double GetBField(){return fBField;}
  // methods giving availability of original information
  Double_t EvaluateRMinfromRMax(Double_t RMax);
  bool IsEnergyAvailable(){return fIsEnergyAvailable;}
  bool IsTargetAvgAvailable(){return fIsTargetAvgAvailable;} 
  bool IsCOGAvailable(){return fIsCOGAvailable;} 
  bool IsBunchLengthAvailable(){return fIsBunchLengthAvailable;} 
  bool IsCalibEnergyAvailable(){return fIsCalibEnergyAvailable;} 
  bool IsCalibTimeEnergyAvailable(){return fIsCalibTimeEnergyAvailable;} 
  bool IsTemperatureAvailable(){return fIsTemperatureAvailable;}

  // derived beam kinematics
  inline double GetBeamEnergy() const {return fE;}
  inline double GetSqrts() const {return fSqrts;}
  inline double GetGam() const {return fGam;}
  inline double GetBG() const {return fBG;}
  inline double GetBeta() const {return fBeta;}
  inline TVector3 GetBoost() const {return fBoostMom;}
  inline double GetRadiusMax() const { return fRadiusMax;}
  inline double GetRadiusMin() const { return fRadiusMin;}
  inline double GetEnergyMin() const { return fEnergyMin;}
  inline double GetEnergyMax() const { return fEnergyMax;}

  // global quantities
  inline double GetGlobalESlope() const { return fGlobalESlope;}
  inline double GetGlobalTimeESlope() const { return fGlobalTimeESlope;} //default time-energy slope
  inline double GetGlobalBunchTimeStart() const { return fGlobalBunchTimeStart;} // default bunch time start
  inline double GetGlobalBunchTimeLength() const { return fGlobalBunchTimeLength;} // default bunch time length
  inline double GetDisplacementXECal() const {return fDisplacementXECal;}
  inline double GetDisplacementYECal() const {return fDisplacementYECal;}
  inline Bool_t isMC() const { return fisMC;} // default bunch time length

  inline double GetMMStripPitch() const {return fMMStripPitch;} // mm
  inline double GetMMOffsetPlaneX(int val){return fMMOffsetPlaneX[val];} // mm 
  inline double GetMMOffsetPlaneY(int val){return fMMOffsetPlaneY[val];} // mm
  inline double GetMMPosPlaneZ(int val){return fMMPosPlaneZ[val];} // mm
  inline double GetMMOffsetCenterX() const {return fMMOffsetCenterX;}  // mm
  inline double GetMMOffsetCenterY() const {return fMMOffsetCenterY;}  // mm
  inline double GetMMXYRotationAngle() const {return fMMXYRotationAngle;}
  inline double GetMMXZRotationAngle() const {return fMMXZRotationAngle;}
  inline double GetMMYZRotationAngle() const {return fMMYZRotationAngle;}
  inline double GetMMDriftVelocity() const {return fMMDriftVelocity;}
  inline double GetMMResV() const {return fMMResV;} //mm
  inline double GetMMResZ() const {return fMMResZ;} //mm
  
  double GetMMECALdz(int view, double xECal, double yECal, double tECal);
  
  MMchInfo DecodeMMChannel(int);
  TString GetMMViewLabel(int view){TString retstr(Form("%s",fMMViewLabel[view].Data())); return retstr;} // for view = 0, return "Y"; for view = 1 returns "X"

  std::vector<BadDQTimeInterval> GetBadDQTimeIntervals(){if (fBadDQIntervals.size()) return fBadDQIntervals; else return {};}
  
protected:
  TRecoEvent* fRecoEvent;

private:
  double fMe;
  OfflineServer* fOfflineServerDB;
  void EvalBeamProperties();
  void PrintBeamProperties(int);
  void RetrieveDBInfo(int);
  void ReadDataQuality();

  // event-by-event quantities

  Int_t fRunOld;
  Int_t fRunNumberFormDB;
  long long int fPeriodStartTime; // time of start of the period (2020, 2022, etc.)
  long long int fRunStartTime; // time of start of the run
  long long int fRunStopTime; // time of stop of the run
  double fBeamMomentum;
  double fBunchLength;
  double fBeamStart; 
  
  double fXTarg;
  double fYTarg;

  double fXCOG;
  double fYCOG;
  Int_t fDBRunNumber;
  double fCalibEnergyFactor;
  double fCalibTimeEnergyFactor;
  Int_t fPeriod;
  double fLGCorr;
  double fQuadrantTemperature[4];
  double fQuadrantTempCorr[4];
  Int_t fECalFlag;
  Int_t fTargetFlag;
  double fBField;

  // availability of original information

  bool fIsEnergyAvailable;
  bool fIsTargetAvgAvailable;
  bool fIsCOGAvailable;
  bool fIsBunchLengthAvailable;
  bool fIsCalibEnergyAvailable;
  bool fIsCalibTimeEnergyAvailable; 
  bool fIsTemperatureAvailable;
  bool fIsPeriodAvailable;
  bool fIsLGCorrAvailable;
  bool fIsecalflagAvailable;
  bool fIstargetflagAvailable;
  bool fIsBFieldAvailable;
  // global quantities

  double fZTarg;
  double fZECal;
  double fZCogforMM;
  double fDisplacementXECal;
  double fDisplacementYECal;

  TVector3 fRTarg;
  TVector3 fCOGAtECal;
  double fGlobalESlope;
  double fGlobalTimeESlope;
  double fGlobalBunchTimeStart;
  double fGlobalBunchTimeLength;

  // derived quantities
  double fE;
  double fSqrts;
  double fBG;
  double fGam;
  double fBeta;

  TVector3 fBoostMom;
  double fRadiusMax;
  double fRadiusMin;
  double fEnergyMin;
  double fEnergyMax;
  Bool_t fisMC;


  double fMMStripPitch  ; // mm
  double fMMOffsetPlaneX[2]; // mm 
  double fMMOffsetPlaneY[2]; // mm
  double fMMPosPlaneZ[3];// mm
  double fMMOffsetCenterX;  // mm
  double fMMOffsetCenterY;  // mm

  double fMMXYRotationAngle;
  double fMMXZRotationAngle;
  double fMMYZRotationAngle;
  
  double fMMDriftVelocity; //mm/ns

  double fMMResV;
  double fMMResZ;
  
  TString fMMViewLabel[2]; // labels vs view

  std::vector<BadDQTimeInterval> fBadDQIntervals; //data quality
  utl::ConfigParser* fCfgParser;
  Bool_t fApplyDataQuality;


};
#endif
