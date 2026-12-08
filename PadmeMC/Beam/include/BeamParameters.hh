// BeamParameters.hh
// --------------------------------------------------------------
// History:
//
// Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it) 2016-02-10
// --------------------------------------------------------------

#ifndef BeamParameters_H
#define BeamParameters_H 1

#include "globals.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"

class BeamParameters
{

public:

  ~BeamParameters();
  static BeamParameters* GetInstance();

private:

  static BeamParameters* fInstance;

protected:

  BeamParameters();

public:

  G4int GetNPositronsPerBunch()        { return fNPositronsPerBunch; }
  void  SetNPositronsPerBunch(G4int n) { fNPositronsPerBunch = n;    }

  void NPositronsPerBunchEnableSpread()  { fNPositronsPerBunchApplySpread = true;  }
  void NPositronsPerBunchDisableSpread() { fNPositronsPerBunchApplySpread = false; }
  G4bool NPositronsPerBunchApplySpread() { return fNPositronsPerBunchApplySpread;  }

  void NPositronsPerBunchEnableHisto()  { fNPositronsPerBunchFromHisto = true;  }
  void NPositronsPerBunchDisableHisto() { fNPositronsPerBunchFromHisto = false; }
  G4bool NPositronsPerBunchFromHisto()  { return fNPositronsPerBunchFromHisto;  }

  G4String GetNPositronsHistoFilename()        { return fNPositronsHistoFilename; }
  void     SetNPositronsHistoFilename(G4String f) { fNPositronsHistoFilename = f; }

  G4String GetNPositronsHistoName()        { return fNPositronsHistoName; }
  void     SetNPositronsHistoName(G4String n) { fNPositronsHistoName = n; }


  void BeamEnableBunchStructure()  { fBeamApplyBunchStructure = true;  }
  void BeamDisableBunchStructure() { fBeamApplyBunchStructure = false; }
  G4bool BeamApplyBunchStructure() { return fBeamApplyBunchStructure;  }

  G4double GetBunchTimeLength() { return fBunchTimeLength; }
  void SetBunchTimeLength(G4double t) { fBunchTimeLength = t; }

  G4double GetMicroBunchTimeLength() { return fMicroBunchTimeLength; }
  void SetMicroBunchTimeLength(G4double t) { fMicroBunchTimeLength = t; }

  G4double GetMicroBunchTimeDelay() { return fMicroBunchTimeDelay; }
  void SetMicroBunchTimeDelay(G4double t) { fMicroBunchTimeDelay = t; }

  void BunchTimeEnableHisto()  { fBunchTimeFromHisto = true;  }
  void BunchTimeDisableHisto() { fBunchTimeFromHisto = false; }
  G4bool BunchTimeFromHisto()  { return fBunchTimeFromHisto;  }

  G4String GetBunchTimeHistoFilename()           { return fBunchTimeHistoFilename; }
  void     SetBunchTimeHistoFilename(G4String f) { fBunchTimeHistoFilename = f; }

  G4String GetBunchTimeHistoName()           { return fBunchTimeHistoName; }
  void     SetBunchTimeHistoName(G4String n) { fBunchTimeHistoName = n; }

  G4double GetBunchTimeHistoShift()           { return fBunchTimeHistoShift; }
  void     SetBunchTimeHistoShift(G4double t) { fBunchTimeHistoShift = t; }

  G4double GetBeamCenterPosX() { return fBeamCenterPosX; }
  void SetBeamCenterPosX(G4double x) { fBeamCenterPosX = x; }

  G4double GetBeamCenterPosY() { return fBeamCenterPosY; }
  void SetBeamCenterPosY(G4double y) { fBeamCenterPosY = y; }
  
  // M. Raggi 15/03/2019
  G4double GetBeamCenterPosZ() { return fBeamCenterPosZ; }
  void SetBeamCenterPosZ(G4double z) { fBeamCenterPosZ = z; }

  void BeamCenterPosEnableSpread()  { fBeamCenterPosApplySpread = true;  }
  void BeamCenterPosDisableSpread() { fBeamCenterPosApplySpread = false;  }
  G4bool BeamCenterPosApplySpread() { return fBeamCenterPosApplySpread;  }

  G4double GetBeamCenterPosXSpread() { return fBeamCenterPosXSpread; }
  void SetBeamCenterPosXSpread(G4double x) { fBeamCenterPosXSpread = x; }

  G4double GetBeamCenterPosYSpread() { return fBeamCenterPosYSpread; }
  void SetBeamCenterPosYSpread(G4double y) { fBeamCenterPosYSpread = y; }

  G4double GetBeamMomentum() { return fBeamMomentum; }
  void SetBeamMomentum(G4double p) { fBeamMomentum = p; }

  void BeamMomentumEnableSpread()  { fBeamMomentumApplySpread = true;  }
  void BeamMomentumDisableSpread() { fBeamMomentumApplySpread = false;  }
  G4bool BeamMomentumApplySpread() { return fBeamMomentumApplySpread;  }

  G4double GetBeamMomentumSpread() { return fBeamMomentumSpread; }
  void SetBeamMomentumSpread(G4double s) { fBeamMomentumSpread = s; }

  G4ThreeVector GetBeamDirection() { return fBeamDirection; }
  void SetBeamDirection(G4ThreeVector d) { fBeamDirection = d; }

  void BeamEnableEmittance()  { fBeamApplyEmittance = true;  }
  void BeamDisableEmittance() { fBeamApplyEmittance = false;  }
  G4bool BeamApplyEmittance() { return fBeamApplyEmittance; }

  G4double GetBeamEmittanceX() { return fBeamEmittanceX; }
  void SetBeamEmittanceX(G4double e) { fBeamEmittanceX = e; }

  G4double GetBeamEmittanceY() { return fBeamEmittanceY; }
  void SetBeamEmittanceY(G4double e) { fBeamEmittanceY = e; }

  G4int GetNUbosonDecaysPerBunch()        { return fNUbosonDecaysPerBunch; }
  void  SetNUbosonDecaysPerBunch(G4int n) { fNUbosonDecaysPerBunch = n;    }

  G4double GetUbosonMass() { return fUbosonMass; }
  void SetUbosonMass(G4double m) { fUbosonMass = m; }

  G4int GetNThreePhotonDecaysPerBunch()        { return fNThreePhotonDecaysPerBunch; }
  void SetNThreePhotonDecaysPerBunch(G4int n) { fNThreePhotonDecaysPerBunch = n;    }

  G4String GetThreePhotonDecaysFilename()        { return fTwoPhotonDecaysFilename; }
  void SetThreePhotonDecaysFilename(G4String f) { fTwoPhotonDecaysFilename = f; }
  
  G4int GetNTwoPhotonDecaysPerBunch()        { return fNTwoPhotonDecaysPerBunch; }
  void SetNTwoPhotonDecaysPerBunch(G4int n) { fNTwoPhotonDecaysPerBunch = n;    }

  G4String GetTwoPhotonDecaysFilename()        { return fTwoPhotonDecaysFilename; }
  void SetTwoPhotonDecaysFilename(G4String f) { fTwoPhotonDecaysFilename = f; }

  // BhaBha data cards M. Raggi 20/05/2021
  G4int GetNBhaBhaPerBunch()        { return fNBhaBhaPerBunch; }
  void SetNBhaBhaPerBunch(G4int n) { fNBhaBhaPerBunch = n;    }

  G4String GetBhaBhaFilename()        { return fBhaBhaFilename; }
  void SetBhaBhaFilename(G4String f) { fBhaBhaFilename = f; }

  G4double GetDecayLength() { return fDecayLength; }
  void SetDecayLength(G4double d) { fDecayLength = d; }

  void CalibrationRunEnable()  { fCalibrationRun = true; }
  void CalibrationRunDisable() { fCalibrationRun = false; }
  G4bool CalibrationRun() { return fCalibrationRun; }

  G4double GetCalibRunNgamma() { return fCalibRunNgamma; }
  void SetCalibRunNgamma(G4int n) { fCalibRunNgamma  = n; }
  
  G4double GetCalibRunEnergy() { return fCalibRunEnergy; }
  void SetCalibRunEnergy(G4double e) { fCalibRunEnergy  = e; }
  
  G4double GetCalibRunEnergySigma() { return fCalibRunEnergySigma; }
  void SetCalibRunEnergySigma(G4double sigmae) { fCalibRunEnergySigma  = sigmae; }

  G4double GetCalibRunCenterX() { return fCalibRunCenterX; }
  void SetCalibRunCenterX(G4double x) { fCalibRunCenterX = x; }

  G4double GetCalibRunCenterY() { return fCalibRunCenterY; }
  void SetCalibRunCenterY(G4double y) { fCalibRunCenterY = y; }

  G4double GetCalibRunRadius()  { return fCalibRunRadius; }
  void SetCalibRunRadius(G4double r)  { fCalibRunRadius  = r; }

  G4double GetCalibRunMinRadius()  { return fCalibRunMinRadius; }
  void SetCalibRunMinRadius(G4double r)  { fCalibRunMinRadius  = r; }

  G4double GetBeamTargetPosZ() { return fBeamTargetPosZ; }
  void SetBeamTargetPosZ(G4double v) { fBeamTargetPosZ = v; }

  G4double GetBeamTargetPosXSpread() { return fBeamTargetPosXSpread; }
  void SetBeamTargetPosXSpread(G4double v) { fBeamTargetPosXSpread = v; }

  G4double GetBeamTargetPosYSpread() { return fBeamTargetPosYSpread; }
  void SetBeamTargetPosYSpread(G4double v) { fBeamTargetPosYSpread = v; }

  G4double GetBeamTargetEmittanceX() { return fBeamTargetEmittanceX; }
  void SetBeamTargetEmittanceX(G4double v) { fBeamTargetEmittanceX = v; }

  G4double GetBeamTargetEmittanceY() { return fBeamTargetEmittanceY; }
  void SetBeamTargetEmittanceY(G4double v) { fBeamTargetEmittanceY = v; }

  G4double GetBeamTargetPathLength() { return fBeamTargetPathLength; }
  void SetBeamTargetPathLength(G4double v) { fBeamTargetPathLength = v; }

private:

  // Average number of positrons in each bunch
  G4int  fNPositronsPerBunch;
  G4bool fNPositronsPerBunchApplySpread; // Poisson distribution

  // Number of positrons per bunch drawn from a histogram (overrides fNPositronsPerBunch and the Poisson spread)
  G4bool   fNPositronsPerBunchFromHisto;
  G4String fNPositronsHistoFilename; // ROOT file with the histogram
  G4String fNPositronsHistoName;     // Histogram name in the file, including its directory (e.g. run30369/NPoT_sel_run30369)

  // Bunch time structure
  G4bool   fBeamApplyBunchStructure;
  G4double fBunchTimeLength;
  G4double fMicroBunchTimeLength;
  G4double fMicroBunchTimeDelay;

  G4bool   fBunchTimeFromHisto;
  G4String fBunchTimeHistoFilename;
  G4String fBunchTimeHistoName;
  G4double fBunchTimeHistoShift;

  // Position and spread of beam at Target front face
  G4double fBeamCenterPosX;
  G4double fBeamCenterPosY;
  G4double fBeamCenterPosZ;  //M Raggi 15/03/2019

  G4bool   fBeamCenterPosApplySpread;
  G4double fBeamCenterPosXSpread;
  G4double fBeamCenterPosYSpread;

  // Beam energy
  G4double fBeamMomentum;
  G4bool   fBeamMomentumApplySpread;
  G4double fBeamMomentumSpread;

  // Beam direction
  G4ThreeVector fBeamDirection;

  // Beam emittance (spread of X,Y beam direction components)
  G4bool   fBeamApplyEmittance;
  G4double fBeamEmittanceX;
  G4double fBeamEmittanceY;

  // Insert Uboson decays
  G4int fNUbosonDecaysPerBunch;
  G4double fUbosonMass;

  // Insert three gamma decays
  G4int fNThreePhotonDecaysPerBunch;
  G4String fThreePhotonDecaysFilename;
  
  // Insert two gamma decays
  G4int fNTwoPhotonDecaysPerBunch;
  G4String fTwoPhotonDecaysFilename;

  // Insert BhaBha M. Raggi 20/05/2021
  G4int fNBhaBhaPerBunch;
  G4String fBhaBhaFilename;

  // Displaced vertex decay length (only used in TwoGamma and ThreeGamma generation)
  G4double fDecayLength;

  // In calibration mode we shoot gamma of fixed energy from
  // the center of the Target to a circle on the ECal surface (flat distribution)
  G4bool   fCalibrationRun;
  G4int fCalibRunNgamma;
  G4double fCalibRunEnergy;  // Energy of the photon
  G4double fCalibRunEnergySigma;  // Sigma of the energy of the photon
  G4double fCalibRunCenterX; // X of center of cirlce 
  G4double fCalibRunCenterY; // Y of center of circle
  G4double fCalibRunRadius;  // Radius of circle
  G4double fCalibRunMinRadius; // Inner radius: no photons aimed inside it (0 = full circle)

  // Beam distribution at target
  G4double fBeamTargetPosZ; // Z position (1um in front of target)
  G4double fBeamTargetPosXSpread; // Sigma of X coordinate
  G4double fBeamTargetPosYSpread; // Sigma of Y coordinate
  G4double fBeamTargetEmittanceX; // Emittance X component
  G4double fBeamTargetEmittanceY; // Emittance Y component
  G4double fBeamTargetPathLength; // Length of path from beam origin to target

};
#endif
