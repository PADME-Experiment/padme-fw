// BeamMessenger.hh
// --------------------------------------------------------------
// History:
//
// 2016-02-11 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#ifndef BeamMessenger_h
#define BeamMessenger_h 1

#include "globals.hh"
#include "G4UImessenger.hh"

class G4UIdirectory;

class G4UIcmdWithABool;
class G4UIcmdWithAnInteger;
class G4UIcmdWithADouble;
class G4UIcmdWithADoubleAndUnit;
class G4UIcmdWith3Vector;
class G4UIcmdWithAString;

class BeamGenerator;
class BeamParameters;

class BeamMessenger: public G4UImessenger
{
public:
  BeamMessenger(BeamGenerator*);
  ~BeamMessenger();

  void SetNewValue(G4UIcommand*, G4String);

  G4String GetCurrentValue(G4UIcommand*);

private:

  BeamGenerator*  fBeamGenerator;
  BeamParameters* fBeamParameters;

  G4UIdirectory* fBeamGeneratorDir;

  G4UIcmdWithABool* fEnableIntensityProfileCmd;
  G4UIcmdWithAString* fSetIntensityProfileFilenameCmd;
  G4UIcmdWithAnInteger* fSetIntensityProfilePeriodCmd;
  G4UIcmdWithABool* fEnableInputGunCmd;
  G4UIcmdWithAString* fSetInputGunFilenameCmd;

  G4UIcmdWithAnInteger* fSetNPositronsPerBunchCmd;
  G4UIcmdWithABool* fEnableNPositronsPerBunchSpreadCmd;

  G4UIcmdWithABool* fEnableBunchStructureCmd;
  G4UIcmdWithADoubleAndUnit* fSetBunchTimeLengthCmd;
  G4UIcmdWithADoubleAndUnit* fSetMicroBunchTimeLengthCmd;
  G4UIcmdWithADoubleAndUnit* fSetMicroBunchTimeDelayCmd;

  G4UIcmdWithADoubleAndUnit* fSetBeamCenterPosXCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamCenterPosYCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamCenterPosZCmd; // M. Raggi 15/03/2019
  G4UIcmdWithABool* fEnableBeamCenterPosSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamCenterPosXSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamCenterPosYSpreadCmd;

  G4UIcmdWithADoubleAndUnit* fSetBeamMomentumCmd;
  G4UIcmdWithABool* fEnableBeamMomentumSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamMomentumSpreadCmd;

  G4UIcmdWith3Vector* fSetBeamDirectionCmd;
  G4UIcmdWithABool* fEnableBeamEmittanceCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamEmittanceXCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamEmittanceYCmd;

  G4UIcmdWithABool* fEnableBeamSpotCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamSpotXCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamSpotYCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamSpotZCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamSpotXSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamSpotYSpreadCmd;

  
  G4UIcmdWithAnInteger* fSetNUbosonDecaysPerBunchCmd;
  G4UIcmdWithADoubleAndUnit* fSetUbosonMassCmd;
    
  G4UIcmdWithAnInteger* fSetNThreePhotonDecaysPerBunchCmd;
  G4UIcmdWithAString* fSetThreePhotonDecaysFilenameCmd;

  G4UIcmdWithAnInteger* fSetNTwoPhotonDecaysPerBunchCmd;
  G4UIcmdWithAString* fSetTwoPhotonDecaysFilenameCmd;

  G4UIcmdWithAnInteger* fSetNBhaBhaPerBunchCmd;
  G4UIcmdWithAString* fSetBhaBhaFilenameCmd;
  G4UIcmdWithAnInteger* fSetBhaBhaLinesToSkipCmd;

  G4UIcmdWithAnInteger* fSetNBabayagaPerBunchCmd;
  G4UIcmdWithAString* fSetBabayagaFilenameCmd;
  G4UIcmdWithAnInteger* fSetBabayagaLinesToSkipCmd;


  G4UIcmdWithAnInteger* fSetNBabayagaGGPerBunchCmd;
  G4UIcmdWithAString* fSetBabayagaGGFilenameCmd;
  G4UIcmdWithAnInteger* fSetBabayagaGGLinesToSkipCmd;


  G4UIcmdWithABool* fEnableBeamInputFileCmd;
  G4UIcmdWithAString* fSetBeamInputFilenameCmd;
  G4UIcmdWithAString* fSetBeamInputTreeNameCmd;
  G4UIcmdWithAnInteger* fSetBeamInputFlagCmd;
  G4UIcmdWithAnInteger* fSetBeamInputFirstEntryCmd;

  G4UIcmdWithAString* fSetBeamBkgParamModeCmd;
  G4UIcmdWithAString* fSetBeamBkgParamFilenameCmd;
  G4UIcmdWithAString* fSetBeamBkgFractionCmd;
  G4UIcmdWithAString* fSetBeamBkgScaleCmd;

  G4UIcmdWithADoubleAndUnit* fSetDecayLengthCmd;

  G4UIcmdWithABool* fEnableCalibRunCmd;
  G4UIcmdWithAString* fSetCalibRunDetectorCmd;
  G4UIcmdWithAString* fSetCalibRunParticleCmd;
  G4UIcmdWithADoubleAndUnit* fSetCalibRunEnergyCmd;
  G4UIcmdWithADoubleAndUnit* fSetCalibRunCenterXCmd;
  G4UIcmdWithADoubleAndUnit* fSetCalibRunCenterYCmd;
  G4UIcmdWithADoubleAndUnit* fSetCalibRunRadiusCmd;

  G4UIcmdWithADoubleAndUnit* fSetBeamTargetPosZCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamTargetPosXSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamTargetPosYSpreadCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamTargetEmittanceXCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamTargetEmittanceYCmd;
  G4UIcmdWithADoubleAndUnit* fSetBeamTargetPathLengthCmd;  

};
#endif
