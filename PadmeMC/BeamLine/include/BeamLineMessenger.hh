// BeamLineMessenger.hh
// --------------------------------------------------------------
// History:
//
// 2019-03-26 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#ifndef BeamLineMessenger_h
#define BeamLineMessenger_h 1

#include "globals.hh"
#include "G4UImessenger.hh"

class G4UIdirectory;

class G4UIcmdWithABool;
class G4UIcmdWithAnInteger;
class G4UIcmdWithADouble;
class G4UIcmdWithADoubleAndUnit;
class G4UIcmdWith3Vector;
class G4UIcmdWithAString;

class BeamLineGeometry;
class BeamLineStructure;

class BeamLineMessenger: public G4UImessenger
{
public:

  BeamLineMessenger(BeamLineStructure*);
  ~BeamLineMessenger();

  void SetNewValue(G4UIcommand*, G4String);

  G4String GetCurrentValue(G4UIcommand*);

private:

  BeamLineGeometry*  fBeamLineGeometry;
  BeamLineStructure*  fBeamLineStructure;

  G4UIdirectory* fBeamLineDir;

  G4UIcmdWithABool* fEnableBeWindowCmd;
  G4UIcmdWithABool* fEnableMylarWindowCmd;
  G4UIcmdWithABool* fEnableBeamFlagCmd;

  G4UIcmdWithADoubleAndUnit* fSetDHSTB002MagneticFieldYCmd;
  G4UIcmdWithADoubleAndUnit* fSetDHSTB001MagneticFieldYCmd;  //MR 01/03/2022

  G4UIcmdWithADoubleAndUnit* fSetWindowThicknessCmd;  //MR 29/03/2021
  
  G4UIcmdWithABool* fEnableQuadrupolesCmd;
  G4UIcmdWithABool* fEnableBTFTargetCmd;

  G4UIcmdWithADouble* fSetQ1_FieldGradCmd;
  G4UIcmdWithADouble* fSetQ2_FieldGradCmd;
  G4UIcmdWithADouble* fSetQ3_FieldGradCmd;
  G4UIcmdWithADouble* fSetQ4_FieldGradCmd;

  G4UIcmdWithADoubleAndUnit* fSetSLTB2Cmd;
  G4UIcmdWithADoubleAndUnit* fSetSLTB3Cmd;
  G4UIcmdWithADoubleAndUnit* fSetSLTB4Cmd;
  G4UIcmdWithADoubleAndUnit* fSetSLTB5Cmd;   //MR 20/03/23
  G4UIcmdWithADoubleAndUnit* fSetSLTBSkinCmd; // 11/12/2026
  G4UIcmdWithABool* fEnableBeamFlagSecondariesCmd; // 11/12/2026
  G4UIcmdWithABool* fKillInWallPipeCmd;            // 14/12/2026
  G4UIcmdWithABool* fKillInLinacPipeCmd;           // 14/12/2026
  G4UIcmdWithABool* fECalEntryFlagCmd;             // 14/12/2026
  G4UIcmdWithADoubleAndUnit* fECalEntryEminCmd;    // 14/12/2026

  G4UIcmdWithADouble* fBeamLineSetupCmd;

};
#endif
