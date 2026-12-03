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
#include <vector>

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

  void SetDetectorSetup(G4int);
  G4int GetDetectorSetup() { return fDetectorSetup; }

  void EnableBeamLine()    { fBeamLineEnabled = true; }
  void DisableBeamLine()   { fBeamLineEnabled = false; }
  G4bool BeamLineEnabled() { return fBeamLineEnabled; }
  // intensity profile mode
  void BeamEnableIntensityProfile()  { fIntensityProfileEnabled = true; }
  void BeamDisableIntensityProfile() { fIntensityProfileEnabled = false; }
  G4bool BeamApplyIntensityProfile() { return fIntensityProfileEnabled; }
  // intensity profile filename
  G4String GetIntensityProfileFilename()        { return fIntensityProfileFilename; }
  void SetIntensityProfileFilename(G4String f)  { fIntensityProfileFilename = f; }
  // intensity profile period
  G4int GetIntensityProfilePeriod()        { return fIntensityProfilePeriod; }
  void SetIntensityProfilePeriod(G4int f)  { fIntensityProfilePeriod = f; }
  // input gun mode
  void BeamEnableInputGun()  { fInputGunEnabled = true; }
  void BeamDisableInputGun() { fInputGunEnabled = false; }
  G4bool BeamApplyInputGun() { return fInputGunEnabled; }
  // input beam filename
  G4String GetInputGunFilename()        { return fInputGunFilename; }
  void SetInputGunFilename(G4String f)  { fInputGunFilename = f; }
  
  
  G4int GetNPositronsPerBunch()        { return fNPositronsPerBunch; }
  void  SetNPositronsPerBunch(G4int n) { fNPositronsPerBunch = n;    }
  
  void NPositronsPerBunchEnableSpread()  { fNPositronsPerBunchApplySpread = true;  }
  void NPositronsPerBunchDisableSpread() { fNPositronsPerBunchApplySpread = false; }
  G4bool NPositronsPerBunchApplySpread() { return fNPositronsPerBunchApplySpread;  }

  void BeamEnableBunchStructure()  { fBeamApplyBunchStructure = true;  }
  void BeamDisableBunchStructure() { fBeamApplyBunchStructure = false; }
  G4bool BeamApplyBunchStructure() { return fBeamApplyBunchStructure;  }

  G4double GetBunchTimeLength() { return fBunchTimeLength; }
  void SetBunchTimeLength(G4double t) { fBunchTimeLength = t; }

  G4double GetMicroBunchTimeLength() { return fMicroBunchTimeLength; }
  void SetMicroBunchTimeLength(G4double t) { fMicroBunchTimeLength = t; }

  G4double GetMicroBunchTimeDelay() { return fMicroBunchTimeDelay; }
  void SetMicroBunchTimeDelay(G4double t) { fMicroBunchTimeDelay = t; }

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

  void BeamEnableSpot()  { fBeamApplySpot = true;  }
  void BeamDisableSpot() { fBeamApplySpot = false;  }
  G4bool BeamApplySpot() { return fBeamApplySpot; }
  void SetBeamSpotX(G4double e) { fBeamSpotX = e; }
  G4double GetBeamSpotX() { return fBeamSpotX; }
  void SetBeamSpotY(G4double e) { fBeamSpotY = e; }
  G4double GetBeamSpotY() { return fBeamSpotY; }
  void SetBeamSpotZ(G4double e) { fBeamSpotZ = e; }
  G4double GetBeamSpotZ() { return fBeamSpotZ; }
  void SetBeamSpotSpreadX(G4double e) { fBeamSpotSpreadX = e; }
  G4double GetBeamSpotSpreadX() { return fBeamSpotSpreadX; }
  void SetBeamSpotSpreadY(G4double e) { fBeamSpotSpreadY = e; }
  G4double GetBeamSpotSpreadY() { return fBeamSpotSpreadY; }




  G4int GetNUbosonDecaysPerBunch()        { return fNUbosonDecaysPerBunch; }
  void  SetNUbosonDecaysPerBunch(G4int n) { fNUbosonDecaysPerBunch = n;    }

  G4double GetUbosonMass() { return fUbosonMass; }
  void SetUbosonMass(G4double m) { fUbosonMass = m; }

  G4int GetNThreePhotonDecaysPerBunch()        { return fNThreePhotonDecaysPerBunch; }
  void SetNThreePhotonDecaysPerBunch(G4int n) { fNThreePhotonDecaysPerBunch = n;    }

  // MR 27/11/2026 were using fTwoPhotonDecaysFilename: the 3gamma generator read the 2gamma file
  // (9 numbers per line instead of 12) and /beam/3g_file changed the 2gamma file name
  G4String GetThreePhotonDecaysFilename()        { return fThreePhotonDecaysFilename; }
  void SetThreePhotonDecaysFilename(G4String f) { fThreePhotonDecaysFilename = f; }
  
  G4int GetNTwoPhotonDecaysPerBunch()        { return fNTwoPhotonDecaysPerBunch; }
  void SetNTwoPhotonDecaysPerBunch(G4int n) { fNTwoPhotonDecaysPerBunch = n;    }

  G4String GetTwoPhotonDecaysFilename()        { return fTwoPhotonDecaysFilename; }
  void SetTwoPhotonDecaysFilename(G4String f) { fTwoPhotonDecaysFilename = f; }

  // BhaBha data cards M. Raggi 20/05/2021
  G4int GetNBhaBhaPerBunch()        { return fNBhaBhaPerBunch; }
  void SetNBhaBhaPerBunch(G4int n) { fNBhaBhaPerBunch = n;    }

  G4String GetBhaBhaFilename()        { return fBhaBhaFilename; }
  void SetBhaBhaFilename(G4String f) { fBhaBhaFilename = f; }

  G4int GetBhaBhaLinesToSkip()       { return fBhaBhaLinesToSkip; }
  void SetBhaBhaLinesToSkip(G4int n) { fBhaBhaLinesToSkip = n;    }

  G4int GetNBabayagaPerBunch()        { return fNBabayagaPerBunch; }
  void SetNBabayagaPerBunch(G4int n) { fNBabayagaPerBunch = n;    }

  G4String GetBabayagaFilename()        { return fBabayagaFilename; }
  void SetBabayagaFilename(G4String f) { fBabayagaFilename = f; }

  G4int GetBabayagaLinesToSkip()       { return fBabayagaLinesToSkip; }
  void SetBabayagaLinesToSkip(G4int n) { fBabayagaLinesToSkip = n;    }

  G4int GetNBabayagaGGPerBunch()        { return fNBabayagaGGPerBunch; }
  void SetNBabayagaGGPerBunch(G4int n) { fNBabayagaGGPerBunch = n;    }

  G4String GetBabayagaGGFilename()        { return fBabayagaGGFilename; }
  void SetBabayagaGGFilename(G4String f) { fBabayagaGGFilename = f; }

  G4int GetBabayagaGGLinesToSkip()       { return fBabayagaGGLinesToSkip; }
  void SetBabayagaGGLinesToSkip(G4int n) { fBabayagaGGLinesToSkip = n;    }

  // Primary positrons from external ROOT TTree
  void BeamInputFileEnable()  { fBeamInputFileOn = true;  }
  void BeamInputFileDisable() { fBeamInputFileOn = false; }
  G4bool BeamInputFileOn()    { return fBeamInputFileOn;  }

  G4String GetBeamInputFilename()        { return fBeamInputFilename; }
  void SetBeamInputFilename(G4String f)  { fBeamInputFilename = f; }

  G4String GetBeamInputTreeName()        { return fBeamInputTreeName; }
  void SetBeamInputTreeName(G4String t)  { fBeamInputTreeName = t; }

  G4int GetBeamInputFlag()        { return fBeamInputFlag; }
  void SetBeamInputFlag(G4int f)  { fBeamInputFlag = f; }

  G4int GetBeamInputFirstEntry()        { return fBeamInputFirstEntry; }
  void SetBeamInputFirstEntry(G4int n)  { fBeamInputFirstEntry = n; }

  // Beam background components (brem, eIoni, pulsed) from a parametrization
  // (BeamBkgSampler), used together with the external TTree:
  //   "off"     : TTree entries used as they are
  //   "replace" : TTree entries flagged as background are replaced by an event
  //               generated from the parametrization of the same component
  //   "norm"    : flagged TTree entries are dropped; each primary is a background
  //               event with probability = sum of the component fractions (from the
  //               parameter file, or set with /beam/bkg_fraction, /beam/bkg_scale),
  //               otherwise the next unflagged TTree entry
  G4String GetBeamBkgParamMode()        { return fBeamBkgParamMode; }
  void SetBeamBkgParamMode(G4String mode)  { fBeamBkgParamMode = mode; }

  G4String GetBeamBkgParamFilename()        { return fBeamBkgParamFilename; }
  void SetBeamBkgParamFilename(G4String f)  { fBeamBkgParamFilename = f; }

  // Per-component normalization set from the macro, applied in the order given
  // (components not set keep the fraction measured in the parameter file):
  // isScale false -> fraction of all beam particles, true -> factor multiplying
  // the fraction measured in the parameter file
  struct BkgNormOverride { G4String name; G4double value; G4bool isScale; };
  const std::vector<BkgNormOverride>& GetBeamBkgNormOverrides() { return fBeamBkgNormOverrides; }
  void AddBeamBkgNormOverride(G4String n, G4double v, G4bool isScale) { fBeamBkgNormOverrides.push_back({n,v,isScale}); }

  G4double GetDecayLength() { return fDecayLength; }
  void SetDecayLength(G4double d) { fDecayLength = d; }

  // Calibration run parameters

  void CalibrationRunEnable()  { fCalibrationRun = true; }
  void CalibrationRunDisable() { fCalibrationRun = false; }
  G4bool CalibrationRun() { return fCalibrationRun; }

  G4String GetCalibRunDetector() { return fCalibRunDetector; }
  void SetCalibRunDetector(G4String d) { fCalibRunDetector = d; }

  G4String GetCalibRunParticle() { return fCalibRunParticle; }
  void SetCalibRunParticle(G4String p) { fCalibRunParticle = p; }

  G4double GetCalibRunEnergy() { return fCalibRunEnergy; }
  void SetCalibRunEnergy(G4double e) { fCalibRunEnergy  = e; }

  G4double GetCalibRunCenterX() { return fCalibRunCenterX; }
  void SetCalibRunCenterX(G4double x) { fCalibRunCenterX = x; }

  G4double GetCalibRunCenterY() { return fCalibRunCenterY; }
  void SetCalibRunCenterY(G4double y) { fCalibRunCenterY = y; }

  G4double GetCalibRunRadius()  { return fCalibRunRadius; }
  void SetCalibRunRadius(G4double r)  { fCalibRunRadius  = r; }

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

  G4int fDetectorSetup;

  G4bool fBeamLineEnabled;

  // Intensity profile mode
  G4bool   fIntensityProfileEnabled;
  G4String fIntensityProfileFilename;
  G4int fIntensityProfilePeriod;
  // Input gun mode
  G4bool   fInputGunEnabled;
  G4String fInputGunFilename;
  
  // Average number of positrons in each bunch
  G4int  fNPositronsPerBunch;
  G4bool fNPositronsPerBunchApplySpread; // Poisson distribution

  // Bunch time structure
  G4bool   fBeamApplyBunchStructure;
  G4double fBunchTimeLength;
  G4double fMicroBunchTimeLength;
  G4double fMicroBunchTimeDelay;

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

  // Beam spot (spread of X at a given ZForX and Y at a given ZForY)
  G4bool   fBeamApplySpot;
  G4double fBeamSpotX;
  G4double fBeamSpotY;
  G4double fBeamSpotZ;
  G4double fBeamSpotSpreadX;
  G4double fBeamSpotSpreadY;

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
  G4int fBhaBhaLinesToSkip;

  G4int fNBabayagaPerBunch;
  G4String fBabayagaFilename;
  G4int fBabayagaLinesToSkip;

  G4int fNBabayagaGGPerBunch;
  G4String fBabayagaGGFilename;
  G4int fBabayagaGGLinesToSkip;

  // Primary positrons from external ROOT TTree
  G4bool        fBeamInputFileOn;
  G4String      fBeamInputFilename;
  G4String      fBeamInputTreeName;
  G4int         fBeamInputFlag;        // use only entries with NFlag == this
  G4int         fBeamInputFirstEntry;  // first entry used in the selected sample

  // Beam background parametrization
  G4String      fBeamBkgParamMode;      // off | replace | norm
  G4String      fBeamBkgParamFilename;
  std::vector<BkgNormOverride> fBeamBkgNormOverrides;

  // Displaced vertex decay length (only used in TwoGamma and ThreeGamma generation)
  G4double fDecayLength;

  // In calibration mode we shoot gamma of fixed energy from
  // the center of the Target to a circle on the ECal surface (flat distribution)
  G4bool   fCalibrationRun;
  G4String fCalibRunDetector; // Detector to be calibrated
  G4String fCalibRunParticle; // Particle to use for calibration
  G4double fCalibRunEnergy;  // Energy of the photon
  G4double fCalibRunCenterX; // X of center of cirlce at detector position
  G4double fCalibRunCenterY; // Y of center of circle at detector position
  G4double fCalibRunRadius;  // Radius of circle

  // Beam distribution at target
  G4double fBeamTargetPosZ; // Z position (1um in front of target)
  G4double fBeamTargetPosXSpread; // Sigma of X coordinate
  G4double fBeamTargetPosYSpread; // Sigma of Y coordinate
  G4double fBeamTargetEmittanceX; // Emittance X component
  G4double fBeamTargetEmittanceY; // Emittance Y component
  G4double fBeamTargetPathLength; // Length of path from beam origin to target

};
#endif
