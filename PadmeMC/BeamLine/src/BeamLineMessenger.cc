// BeamLineMessenger.cc
// --------------------------------------------------------------
// History:
//
// 2019-03-26 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#include "BeamLineMessenger.hh"

#include "G4UIdirectory.hh"
#include "G4UIcmdWithABool.hh"
#include "G4UIcmdWithAnInteger.hh"
#include "G4UIcmdWithADouble.hh"
#include "G4UIcmdWithADoubleAndUnit.hh"
#include "G4UIcmdWith3Vector.hh"
#include "G4UIcmdWithAString.hh"

#include "BeamLineGeometry.hh"

#include <cstdio>

// Range string |G| <= gMax (in T/m) for the quadrupole gradient commands
static G4String QuadGradRange(const char* par, G4double gMax)
{
  char range[128];
  snprintf(range,sizeof(range),"%s >= -%.6f && %s <= %.6f",par,gMax,par,gMax);
  return G4String(range);
}

BeamLineMessenger::BeamLineMessenger(BeamLineStructure* blstruc)
 :fBeamLineStructure(blstruc)
{

  fBeamLineGeometry = BeamLineGeometry::GetInstance();

  fBeamLineDir = new G4UIdirectory("/Detector/BeamLine/");
  fBeamLineDir->SetGuidance("UI commands to control BeamLine setup");

  fEnableBeWindowCmd = new G4UIcmdWithABool("/Detector/BeamLine/EnableBeWindow",this);
  fEnableBeWindowCmd->SetGuidance("Enable (true) or disable (false) positioning of Berillium window.");
  fEnableBeWindowCmd->SetParameterName("BW",true);
  fEnableBeWindowCmd->SetDefaultValue(true);
  fEnableBeWindowCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //New Mylar window command line 
  fEnableMylarWindowCmd = new G4UIcmdWithABool("/Detector/BeamLine/EnableMylarWindow",this);
  fEnableMylarWindowCmd->SetGuidance("Enable (true) or disable (false) positioning of Mylar window.");
  fEnableMylarWindowCmd->SetParameterName("MW",true);
  fEnableMylarWindowCmd->SetDefaultValue(true);
  fEnableMylarWindowCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  /*
  //data card for beam setup M. Raggi 06/2020
  fBeamLineSetupCmd = new G4UIcmdWithADouble("/Detector/BeamLine/Setup",this);
  fBeamLineSetupCmd->SetGuidance("Set Beam line setup 0=2019 Be  1=2020 Mylar 2=2022 X17");
  fBeamLineSetupCmd->SetParameterName("BLS",false);
  fBeamLineSetupCmd->SetRange("BLS  >=0. && BLS < 15.");
  fBeamLineSetupCmd->AvailableForStates(G4State_PreInit,G4State_Idle);
  */

  fEnableBeamFlagCmd = new G4UIcmdWithABool("/Detector/BeamLine/BeamFlag",this);
  fEnableBeamFlagCmd->SetGuidance("Enable (true) or disable (false) positioning of beam monitors flags.");
  fEnableBeamFlagCmd->SetParameterName("BF",true);
  fEnableBeamFlagCmd->SetDefaultValue(true);
  fEnableBeamFlagCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // 11/12/2026 secondaries in the beam flags
  fEnableBeamFlagSecondariesCmd = new G4UIcmdWithABool("/Detector/BeamLine/BeamFlagSecondaries",this);
  fEnableBeamFlagSecondariesCmd->SetGuidance("Enable (true, default) or disable (false) the recording in beam_output.txt");
  fEnableBeamFlagSecondariesCmd->SetGuidance("of the secondaries born in the skins of SLTB2-5 and in the pulsed magnet.");
  fEnableBeamFlagSecondariesCmd->SetParameterName("BFS",true);
  fEnableBeamFlagSecondariesCmd->SetDefaultValue(true);
  fEnableBeamFlagSecondariesCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // 14/12/2026 stop and kill in the pipes inside and before the LINAC wall
  fKillInWallPipeCmd = new G4UIcmdWithABool("/Detector/BeamLine/KillInWallPipe",this);
  fKillInWallPipeCmd->SetGuidance("Enable (true, default) or disable (false) the stop and kill of the tracks");
  fKillInWallPipeCmd->SetGuidance("entering the steel pipe inside the LINAC wall (BeamLineInWallPipe).");
  fKillInWallPipeCmd->SetParameterName("KWP",true);
  fKillInWallPipeCmd->SetDefaultValue(true);
  fKillInWallPipeCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fKillInLinacPipeCmd = new G4UIcmdWithABool("/Detector/BeamLine/KillInLinacPipe",this);
  fKillInLinacPipeCmd->SetGuidance("Enable (true, default) or disable (false) the stop and kill of the tracks");
  fKillInLinacPipeCmd->SetGuidance("entering the steel pipe from the LINAC wall to the Mylar window (BeamLineInLinacPipe).");
  fKillInLinacPipeCmd->SetParameterName("KLP",true);
  fKillInLinacPipeCmd->SetDefaultValue(true);
  fKillInLinacPipeCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // 14/12/2026 flag 11: particles entering the ECal
  fECalEntryFlagCmd = new G4UIcmdWithABool("/Detector/BeamLine/ECalEntryFlag",this);
  fECalEntryFlagCmd->SetGuidance("Enable (true, default) or disable (false) flag 11 in beam_output.txt: every particle");
  fECalEntryFlagCmd->SetGuidance("entering the ECal from outside, with the origin of its chain (column 19).");
  fECalEntryFlagCmd->SetParameterName("ECF",true);
  fECalEntryFlagCmd->SetDefaultValue(true);
  fECalEntryFlagCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fECalEntryEminCmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/ECalEntryEmin",this);
  fECalEntryEminCmd->SetGuidance("Minimum kinetic energy of the particles written with flag 11 (default 1 MeV).");
  fECalEntryEminCmd->SetParameterName("ECE",false);
  fECalEntryEminCmd->SetDefaultUnit("MeV");
  fECalEntryEminCmd->SetRange("ECE >= 0.");
  fECalEntryEminCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetDHSTB002MagneticFieldYCmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/DHSTB002_FieldY",this);
  fSetDHSTB002MagneticFieldYCmd->SetGuidance("Set vertical component of magnetic field inside DHSTB002.");
  fSetDHSTB002MagneticFieldYCmd->SetParameterName("DFY",false);
  fSetDHSTB002MagneticFieldYCmd->SetDefaultUnit("tesla");
  fSetDHSTB002MagneticFieldYCmd->SetRange("DFY > -10. && DFY < 10.");
  fSetDHSTB002MagneticFieldYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetDHSTB001MagneticFieldYCmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/DHSTB001_FieldY",this);
  fSetDHSTB001MagneticFieldYCmd->SetGuidance("Set vertical component of magnetic field inside DHSTB001.");
  fSetDHSTB001MagneticFieldYCmd->SetParameterName("DFY",false);
  fSetDHSTB001MagneticFieldYCmd->SetDefaultUnit("tesla");
  fSetDHSTB001MagneticFieldYCmd->SetRange("DFY > -10. && DFY < 10.");
  fSetDHSTB001MagneticFieldYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //Windows Thicknerss
  fSetWindowThicknessCmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/WindowThickness",this);
  fSetWindowThicknessCmd->SetGuidance("Thickness of Mylar or BeW");
  fSetWindowThicknessCmd->SetParameterName("DFY",false);
  fSetWindowThicknessCmd->SetDefaultUnit("mm");
  fSetWindowThicknessCmd->SetRange("DFY >=0. && DFY < 1.");
  fSetWindowThicknessCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //SLTB2 aperture  MR 02/03/2022
  fSetSLTB2Cmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/SLTB2Aperture",this);
  fSetSLTB2Cmd->SetGuidance("");
  fSetSLTB2Cmd->SetParameterName("DFY",false);
  fSetSLTB2Cmd->SetDefaultUnit("mm");
  fSetSLTB2Cmd->SetRange("DFY >=0. && DFY < 10.");
  fSetSLTB2Cmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //SLTB3 aperture
  fSetSLTB3Cmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/SLTB3Aperture",this);
  fSetSLTB3Cmd->SetGuidance("");
  fSetSLTB3Cmd->SetParameterName("DFY",false);
  fSetSLTB3Cmd->SetDefaultUnit("mm");
  fSetSLTB3Cmd->SetRange("DFY >=0. && DFY < 50.");
  fSetSLTB3Cmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //SLTB4 aperture
  fSetSLTB4Cmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/SLTB4Aperture",this);
  fSetSLTB4Cmd->SetGuidance("");
  fSetSLTB4Cmd->SetParameterName("DFY",false);
  fSetSLTB4Cmd->SetDefaultUnit("mm");
  fSetSLTB4Cmd->SetRange("DFY >=0. && DFY < 50.");
  fSetSLTB4Cmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //SLTB5 aperture 04/23
  fSetSLTB5Cmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/SLTB5Aperture",this);
  fSetSLTB5Cmd->SetGuidance("");
  fSetSLTB5Cmd->SetParameterName("DFY",false);
  fSetSLTB5Cmd->SetDefaultUnit("mm");
  fSetSLTB5Cmd->SetRange("DFY >=0. && DFY < 50.");
  fSetSLTB5Cmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // 11/12/2026 skin of the collimators SLTB2-5
  fSetSLTBSkinCmd = new G4UIcmdWithADoubleAndUnit("/Detector/BeamLine/SLTBSkinThickness",this);
  fSetSLTBSkinCmd->SetGuidance("Thickness of the skin of the collimators SLTB2-5 along the faces of the slit:");
  fSetSLTBSkinCmd->SetGuidance("tracks are not killed there and are flagged in beam_output.txt.");
  fSetSLTBSkinCmd->SetGuidance("Negative (default): one radiation length of G4_W. Zero: no skin.");
  fSetSLTBSkinCmd->SetParameterName("SKT",false);
  fSetSLTBSkinCmd->SetDefaultUnit("mm");
  fSetSLTBSkinCmd->SetRange("SKT < 30.");
  fSetSLTBSkinCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableQuadrupolesCmd = new G4UIcmdWithABool("/Detector/BeamLine/EnableQuadrupoles",this);
  fEnableQuadrupolesCmd->SetGuidance("Enable (true) or disable (false) positioning of Quadrupoles Q1-Q4.");
  fEnableQuadrupolesCmd->SetParameterName("QPS",false);
  fEnableQuadrupolesCmd->SetDefaultValue(false);
  fEnableQuadrupolesCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //Activate the BTFTarget Region.
  fEnableBTFTargetCmd = new G4UIcmdWithABool("/Detector/BeamLine/EnableBTFTarget",this);
  fEnableBTFTargetCmd->SetGuidance("Enable (true) or disable (false) positioning of BTFTargetRegion");
  fEnableBTFTargetCmd->SetParameterName("TPS",false);
  fEnableBTFTargetCmd->SetDefaultValue(false);
  fEnableBTFTargetCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // Quadrupole gradient limit from the QUATB maximum current (100 A)
  G4double qMaxGrad = fBeamLineGeometry->GetQuadMaxGradient()/(tesla/m);
  char qLimitGuidance[128];
  snprintf(qLimitGuidance,sizeof(qLimitGuidance),"|G| <= %.6f T/m, i.e. I <= %.0f A with G = 8.372e-2*I + 2.3767e-2 T/m",
	   qMaxGrad,fBeamLineGeometry->GetQuadMaxCurrent()/ampere);

  //data card for Q1 quadrupole magnet gradient.
  fSetQ1_FieldGradCmd = new G4UIcmdWithADouble("/Detector/BeamLine/Q1_FieldGrad",this);
  fSetQ1_FieldGradCmd->SetGuidance("Set gradient of the Q1 quadrupole in T/m");
  fSetQ1_FieldGradCmd->SetGuidance(qLimitGuidance);
  fSetQ1_FieldGradCmd->SetParameterName("Q1GF",false);
  fSetQ1_FieldGradCmd->SetRange(QuadGradRange("Q1GF",qMaxGrad));
  fSetQ1_FieldGradCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //data card for Q2 quadrupole magnet gradient.
  fSetQ2_FieldGradCmd = new G4UIcmdWithADouble("/Detector/BeamLine/Q2_FieldGrad",this);
  fSetQ2_FieldGradCmd->SetGuidance("Set gradient of the Q2 quadrupole in T/m");
  fSetQ2_FieldGradCmd->SetGuidance(qLimitGuidance);
  fSetQ2_FieldGradCmd->SetParameterName("Q2GF",false);
  fSetQ2_FieldGradCmd->SetRange(QuadGradRange("Q2GF",qMaxGrad));
  fSetQ2_FieldGradCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //data card for Q3 quadrupole magnet gradient.
  fSetQ3_FieldGradCmd = new G4UIcmdWithADouble("/Detector/BeamLine/Q3_FieldGrad",this);
  fSetQ3_FieldGradCmd->SetGuidance("Set gradient of the Q3 quadrupole in T/m");
  fSetQ3_FieldGradCmd->SetGuidance(qLimitGuidance);
  fSetQ3_FieldGradCmd->SetParameterName("Q3GF",false);
  fSetQ3_FieldGradCmd->SetRange(QuadGradRange("Q3GF",qMaxGrad));
  fSetQ3_FieldGradCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //data card for Q4 quadrupole magnet gradient.
  fSetQ4_FieldGradCmd = new G4UIcmdWithADouble("/Detector/BeamLine/Q4_FieldGrad",this);
  fSetQ4_FieldGradCmd->SetGuidance("Set gradient of the Q4 quadrupole in T/m");
  fSetQ4_FieldGradCmd->SetGuidance(qLimitGuidance);
  fSetQ4_FieldGradCmd->SetParameterName("Q4GF",false);
  fSetQ4_FieldGradCmd->SetRange(QuadGradRange("Q4GF",qMaxGrad));
  fSetQ4_FieldGradCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

}

BeamLineMessenger::~BeamLineMessenger()
{

  delete fEnableQuadrupolesCmd;
  delete fEnableBTFTargetCmd;
  delete fSetQ1_FieldGradCmd; 
  delete fSetQ2_FieldGradCmd; 
  delete fSetQ3_FieldGradCmd; 
  delete fSetQ4_FieldGradCmd; 

  delete fEnableBeWindowCmd;
  delete fEnableMylarWindowCmd;
  delete fEnableBeamFlagCmd;
  delete fSetDHSTB002MagneticFieldYCmd;
  delete fSetWindowThicknessCmd;
  delete fSetSLTBSkinCmd; // 11/12/2026
  delete fEnableBeamFlagSecondariesCmd; // 11/12/2026
  delete fKillInWallPipeCmd;   // 14/12/2026
  delete fKillInLinacPipeCmd;  // 14/12/2026
  delete fECalEntryFlagCmd;    // 14/12/2026
  delete fECalEntryEminCmd;    // 14/12/2026
  delete fBeamLineDir;
  //delete fBeamLineSetupCmd;

}

void BeamLineMessenger::SetNewValue(G4UIcommand* cmd, G4String par)
{
  
  if ( cmd == fEnableMylarWindowCmd ) {
    if (fEnableMylarWindowCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableMylarWindow();
    } else {
      fBeamLineGeometry->DisableMylarWindow();
    }
  }

  if ( cmd == fEnableBeWindowCmd ) {
    if (fEnableBeWindowCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableBeWindow();
    } else {
      fBeamLineGeometry->DisableBeWindow();
    }
  }

  else if ( cmd == fEnableBeamFlagCmd ) {
    if (fEnableBeamFlagCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableBeamFlag();
    } else {
      fBeamLineGeometry->DisableBeamFlag();
    }
  }
  else if ( cmd == fEnableBeamFlagSecondariesCmd ) { // 11/12/2026
    if (fEnableBeamFlagSecondariesCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableBeamFlagSecondaries();
    } else {
      fBeamLineGeometry->DisableBeamFlagSecondaries();
    }
  }
  else if ( cmd == fKillInWallPipeCmd )  // 14/12/2026
    fBeamLineGeometry->SetKillInWallPipe(fKillInWallPipeCmd->GetNewBoolValue(par));
  else if ( cmd == fKillInLinacPipeCmd ) // 14/12/2026
    fBeamLineGeometry->SetKillInLinacPipe(fKillInLinacPipeCmd->GetNewBoolValue(par));
  else if ( cmd == fECalEntryFlagCmd )   // 14/12/2026
    fBeamLineGeometry->SetECalEntryFlag(fECalEntryFlagCmd->GetNewBoolValue(par));
  else if ( cmd == fECalEntryEminCmd )   // 14/12/2026
    fBeamLineGeometry->SetECalEntryEmin(fECalEntryEminCmd->GetNewDoubleValue(par));
  else if ( cmd == fSetDHSTB001MagneticFieldYCmd )
    fBeamLineGeometry->SetDHSTB001MagneticFieldY(fSetDHSTB001MagneticFieldYCmd->GetNewDoubleValue(par));
  
  else if ( cmd == fSetDHSTB002MagneticFieldYCmd )
    fBeamLineGeometry->SetDHSTB002MagneticFieldY(fSetDHSTB002MagneticFieldYCmd->GetNewDoubleValue(par));
  //window Thickness MR 29/03/2021
  else if ( cmd == fSetWindowThicknessCmd )
    fBeamLineGeometry->SetWindowThickness(fSetWindowThicknessCmd->GetNewDoubleValue(par));

  //else if ( cmd == fBeamLineSetupCmd )
  //  fBeamLineGeometry->SetBeamLineSetup(fBeamLineSetupCmd->GetNewDoubleValue(par));

  else if ( cmd == fEnableQuadrupolesCmd ) {
    if (fEnableQuadrupolesCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableQuadrupoles();
    } else {
      fBeamLineGeometry->DisableQuadrupoles();
    }
  }

  else if ( cmd == fEnableBTFTargetCmd ) {
    if (fEnableBTFTargetCmd->GetNewBoolValue(par)) {
      fBeamLineGeometry->EnableBTFTarget();
    } else {
      fBeamLineGeometry->DisableBTFTarget();
    }
  }

  // Set Q1 gradient
  else if ( cmd == fSetQ1_FieldGradCmd )
    fBeamLineGeometry->SetQ1MagneticFieldGrad(fSetQ1_FieldGradCmd->GetNewDoubleValue(par));

  // Set Q2 gradient
  else if ( cmd == fSetQ2_FieldGradCmd )
    fBeamLineGeometry->SetQ2MagneticFieldGrad(fSetQ2_FieldGradCmd->GetNewDoubleValue(par));

  // Set Q3 gradient
  else if ( cmd == fSetQ3_FieldGradCmd )
    fBeamLineGeometry->SetQ3MagneticFieldGrad(fSetQ3_FieldGradCmd->GetNewDoubleValue(par));

  // Set Q4 gradient
  else if ( cmd == fSetQ4_FieldGradCmd )
    fBeamLineGeometry->SetQ4MagneticFieldGrad(fSetQ4_FieldGradCmd->GetNewDoubleValue(par));

  // Set SLTB2 Aperture
  else if ( cmd == fSetSLTB2Cmd )
    fBeamLineGeometry->SetSLTB2Aperture(fSetSLTB2Cmd->GetNewDoubleValue(par));

  // Set SLTB3 Aperture
  else if ( cmd == fSetSLTB3Cmd )
    fBeamLineGeometry->SetSLTB3Aperture(fSetSLTB3Cmd->GetNewDoubleValue(par));

  // Set SLTB4 Aperture
  else if ( cmd == fSetSLTB4Cmd )
    fBeamLineGeometry->SetSLTB4Aperture(fSetSLTB4Cmd->GetNewDoubleValue(par));

  // Set SLTB5 Aperture
  else if ( cmd == fSetSLTB5Cmd )
    fBeamLineGeometry->SetSLTB5Aperture(fSetSLTB5Cmd->GetNewDoubleValue(par));

  // Set skin thickness of the collimators (11/12/2026)
  else if ( cmd == fSetSLTBSkinCmd )
    fBeamLineGeometry->SetSLTBSkinThickness(fSetSLTBSkinCmd->GetNewDoubleValue(par));

}

G4String BeamLineMessenger::GetCurrentValue(G4UIcommand* cmd)
{

  G4String cv;

  if ( cmd == fEnableBeWindowCmd )
    cv = fEnableBeWindowCmd->ConvertToString(fBeamLineGeometry->BeWindowIsEnabled());

  else if ( cmd == fEnableMylarWindowCmd )
    cv = fEnableMylarWindowCmd->ConvertToString(fBeamLineGeometry->MylarWindowIsEnabled());

  else if ( cmd == fEnableBeamFlagCmd )
    cv = fEnableBeamFlagCmd->ConvertToString(fBeamLineGeometry->BeamFlagIsEnabled());

  else if ( cmd == fSetDHSTB002MagneticFieldYCmd )
    cv = fSetDHSTB002MagneticFieldYCmd->ConvertToString(fBeamLineGeometry->GetDHSTB002MagneticFieldY(),"tesla");

  //else if ( cmd == fBeamLineSetupCmd )
  //  cv = fBeamLineSetupCmd->ConvertToString(fBeamLineGeometry->GetBeamLineSetup());

  else if ( cmd == fEnableQuadrupolesCmd )
    cv = fEnableQuadrupolesCmd->ConvertToString(fBeamLineGeometry->QuadrupolesAreEnabled());

  else if ( cmd == fEnableBTFTargetCmd )
    cv = fEnableBTFTargetCmd->ConvertToString(fBeamLineGeometry->BTFTargetIsEnabled());

  // Gradients are given in T/m without unit: "tesla/m" is not in the G4 units table (fatal G4Exception)
  else if ( cmd == fSetQ1_FieldGradCmd )
   cv = fSetQ1_FieldGradCmd->ConvertToString(fBeamLineGeometry->GetQ1MagneticFieldGrad()/(tesla/m));

  else if ( cmd == fSetQ2_FieldGradCmd )
   cv = fSetQ2_FieldGradCmd->ConvertToString(fBeamLineGeometry->GetQ2MagneticFieldGrad()/(tesla/m));

  else if ( cmd == fSetQ3_FieldGradCmd )
   cv = fSetQ3_FieldGradCmd->ConvertToString(fBeamLineGeometry->GetQ3MagneticFieldGrad()/(tesla/m));

  else if ( cmd == fSetQ4_FieldGradCmd )
   cv = fSetQ4_FieldGradCmd->ConvertToString(fBeamLineGeometry->GetQ4MagneticFieldGrad()/(tesla/m));

  return cv;

}
