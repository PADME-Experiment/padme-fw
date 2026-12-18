// BeamMessenger.cc
// --------------------------------------------------------------
// History:
//
// 2016-02-11 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#include "BeamMessenger.hh"

#include "G4UIdirectory.hh"
#include "G4UIcmdWithABool.hh"
#include "G4UIcmdWithAnInteger.hh"
#include "G4UIcmdWithADouble.hh"
#include "G4UIcmdWithADoubleAndUnit.hh"
#include "G4UIcmdWith3Vector.hh"
#include "G4UIcmdWithAString.hh"

#include "BeamGenerator.hh"
#include "BeamParameters.hh"
#include <sstream>

BeamMessenger::BeamMessenger(BeamGenerator* bgen)
 :fBeamGenerator(bgen)
{

  fBeamParameters = BeamParameters::GetInstance();

  fBeamGeneratorDir = new G4UIdirectory("/beam/");
  fBeamGeneratorDir->SetGuidance("UI commands to control Beam generation");

  fEnableIntensityProfileCmd = new G4UIcmdWithABool("/beam/intensity_profile_on",this);
  fEnableIntensityProfileCmd->SetGuidance("Enable (true) or disable (false) poissonian spread for the number of positrons in each bunch.");
  fEnableIntensityProfileCmd->SetParameterName("IP",true);
  fEnableIntensityProfileCmd->SetDefaultValue(false);
  fEnableIntensityProfileCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetIntensityProfileFilenameCmd = new G4UIcmdWithAString("/beam/intensity_profile_file",this);
  fSetIntensityProfileFilenameCmd->SetParameterName("TPF",false);
  fSetIntensityProfileFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);
  
  fSetIntensityProfilePeriodCmd = new G4UIcmdWithAnInteger("/beam/intensity_profile_period",this);
  fSetIntensityProfilePeriodCmd->SetGuidance("Set number of positrons from intensity profile of the input period");
  fSetIntensityProfilePeriodCmd->SetParameterName("IPP",false);
  fSetIntensityProfilePeriodCmd->SetRange("IPP > 0 && IPP <= 36");
  fSetIntensityProfilePeriodCmd->AvailableForStates(G4State_PreInit,G4State_Idle);
    
  fEnableInputGunCmd = new G4UIcmdWithABool("/beam/input_gun_on",this);
  fEnableInputGunCmd->SetGuidance("Enable (true) or disable (false) using input gun for MC beam generation.");
  fEnableInputGunCmd->SetParameterName("IG",true);
  fEnableInputGunCmd->SetDefaultValue(false);
  fEnableInputGunCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetInputGunFilenameCmd = new G4UIcmdWithAString("/beam/input_gun_file",this);
  fSetInputGunFilenameCmd->SetParameterName("IGF",false);
  fSetInputGunFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  
  fSetNPositronsPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_e+_per_bunch",this);
  fSetNPositronsPerBunchCmd->SetGuidance("Set number of positrons in each bunch.");
  fSetNPositronsPerBunchCmd->SetParameterName("NP",false);
  fSetNPositronsPerBunchCmd->SetRange("NP > 0 && NP <= 500000");
  fSetNPositronsPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableNPositronsPerBunchSpreadCmd = new G4UIcmdWithABool("/beam/n_e+_poisson_on",this);
  fEnableNPositronsPerBunchSpreadCmd->SetGuidance("Enable (true) or disable (false) poissonian spread for the number of positrons in each bunch.");
  fEnableNPositronsPerBunchSpreadCmd->SetParameterName("ES",true);
  fEnableNPositronsPerBunchSpreadCmd->SetDefaultValue(true);
  fEnableNPositronsPerBunchSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableBunchStructureCmd = new G4UIcmdWithABool("/beam/bunch_structure_on",this);
  fEnableBunchStructureCmd->SetGuidance("Enable (true) or disable (false) application of bunch time structure to generation time of the primary positrons.");
  fEnableBunchStructureCmd->SetParameterName("EBS",true);
  fEnableBunchStructureCmd->SetDefaultValue(true);
  fEnableBunchStructureCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBunchTimeLengthCmd = new G4UIcmdWithADoubleAndUnit("/beam/bunch_time_length",this);
  fSetBunchTimeLengthCmd->SetGuidance("Set time length of a particle bunch.");
  fSetBunchTimeLengthCmd->SetParameterName("BTL",false);
  fSetBunchTimeLengthCmd->SetDefaultUnit("ns");
  fSetBunchTimeLengthCmd->SetRange("BTL > 0. && BTL <= 500.");
  fSetBunchTimeLengthCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetMicroBunchTimeLengthCmd = new G4UIcmdWithADoubleAndUnit("/beam/ubunch_time_length",this);
  fSetMicroBunchTimeLengthCmd->SetGuidance("Set time length of the micro bunch.");
  fSetMicroBunchTimeLengthCmd->SetParameterName("MTL",false);
  fSetMicroBunchTimeLengthCmd->SetDefaultUnit("ns");
  fSetMicroBunchTimeLengthCmd->SetRange("MTL > 0. && MTL <= 1.");
  fSetMicroBunchTimeLengthCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetMicroBunchTimeDelayCmd = new G4UIcmdWithADoubleAndUnit("/beam/ubunch_time_delay",this);
  fSetMicroBunchTimeDelayCmd->SetGuidance("Set time delay between end of a micro bunch and start of next micro bunch.");
  fSetMicroBunchTimeDelayCmd->SetParameterName("MTD",false);
  fSetMicroBunchTimeDelayCmd->SetDefaultUnit("ns");
  fSetMicroBunchTimeDelayCmd->SetRange("MTD > 0. && MTD <= 1.");
  fSetMicroBunchTimeDelayCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamCenterPosXCmd = new G4UIcmdWithADoubleAndUnit("/beam/position_x",this);
  fSetBeamCenterPosXCmd->SetGuidance("Set center of beam X coordinate at t=0.");
  fSetBeamCenterPosXCmd->SetParameterName("X",false);
  fSetBeamCenterPosXCmd->SetDefaultUnit("mm");
  fSetBeamCenterPosXCmd->SetRange("X >= -20000. && X <= 20000.");
  fSetBeamCenterPosXCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamCenterPosYCmd = new G4UIcmdWithADoubleAndUnit("/beam/position_y",this);
  fSetBeamCenterPosYCmd->SetGuidance("Set center of beam Y coordinate at t=0.");
  fSetBeamCenterPosYCmd->SetParameterName("Y",false);
  fSetBeamCenterPosYCmd->SetDefaultUnit("mm");
  fSetBeamCenterPosYCmd->SetRange("Y >= -90. && Y <= 90."); //EDM--> changed for LG Y scan
  fSetBeamCenterPosYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamCenterPosZCmd = new G4UIcmdWithADoubleAndUnit("/beam/position_z",this);
  fSetBeamCenterPosZCmd->SetGuidance("Set center of beam Z coordinate at t=0.");
  fSetBeamCenterPosZCmd->SetParameterName("Z",false);
  fSetBeamCenterPosZCmd->SetDefaultUnit("mm");
  fSetBeamCenterPosZCmd->SetRange("Z >= -20000. && Z <= 20000.");
  fSetBeamCenterPosZCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableBeamCenterPosSpreadCmd = new G4UIcmdWithABool("/beam/position_spread_on",this);
  fEnableBeamCenterPosSpreadCmd->SetGuidance("Enable (true) or disable (false) gaussian spread of beam center X/Y coordinates.");
  fEnableBeamCenterPosSpreadCmd->SetGuidance("N.B. X/Y coordinates are on plane perpendicular to beam direction.");
  fEnableBeamCenterPosSpreadCmd->SetParameterName("ECS",true);
  fEnableBeamCenterPosSpreadCmd->SetDefaultValue(true);
  fEnableBeamCenterPosSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamCenterPosXSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/position_x_spread",this);
  fSetBeamCenterPosXSpreadCmd->SetGuidance("Set sigma of gaussian spread for center of beam X coordinate at t=0.");
  fSetBeamCenterPosXSpreadCmd->SetGuidance("N.B. spread is on plane perpendicular to beam direction.");
  fSetBeamCenterPosXSpreadCmd->SetParameterName("XS",false);
  fSetBeamCenterPosXSpreadCmd->SetDefaultUnit("mm");
  fSetBeamCenterPosXSpreadCmd->SetRange("XS >= 0. && XS <= 20.");
  fSetBeamCenterPosXSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamCenterPosYSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/position_y_spread",this);
  fSetBeamCenterPosYSpreadCmd->SetGuidance("Set sigma of gaussian spread for center of beam Y coordinate at t=0.");
  fSetBeamCenterPosYSpreadCmd->SetGuidance("N.B. spread is on plane perpendicular to beam direction.");
  fSetBeamCenterPosYSpreadCmd->SetParameterName("YS",false);
  fSetBeamCenterPosYSpreadCmd->SetDefaultUnit("mm");
  fSetBeamCenterPosYSpreadCmd->SetRange("YS >= 0. && YS <= 20.");
  fSetBeamCenterPosYSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamMomentumCmd = new G4UIcmdWithADoubleAndUnit("/beam/momentum",this);
  fSetBeamMomentumCmd->SetGuidance("Set momentum of beam.");
  fSetBeamMomentumCmd->SetParameterName("P",false);
  fSetBeamMomentumCmd->SetDefaultUnit("MeV");
  fSetBeamMomentumCmd->SetRange("P > 0. && P <= 1000.");
  fSetBeamMomentumCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableBeamMomentumSpreadCmd = new G4UIcmdWithABool("/beam/momentum_spread_on",this);
  fEnableBeamMomentumSpreadCmd->SetGuidance("Enable (true) or disable (false) gaussian spread of beam momentum.");
  fEnableBeamMomentumSpreadCmd->SetParameterName("EPS",true);
  fEnableBeamMomentumSpreadCmd->SetDefaultValue(true);
  fEnableBeamMomentumSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamMomentumSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/momentum_spread",this);
  fSetBeamMomentumSpreadCmd->SetGuidance("Set sigma of gaussian spread on momentum of beam.");
  fSetBeamMomentumSpreadCmd->SetParameterName("PS",false);
  fSetBeamMomentumSpreadCmd->SetDefaultUnit("MeV");
  fSetBeamMomentumSpreadCmd->SetRange("PS >= 0. && PS <= 100.");
  fSetBeamMomentumSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamDirectionCmd = new G4UIcmdWith3Vector("/beam/direction",this);
  fSetBeamDirectionCmd->SetGuidance("Set 3vector direction of beam at Target entrance.");
  fSetBeamDirectionCmd->SetParameterName("VX","VY","VZ",false);
  fSetBeamDirectionCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableBeamEmittanceCmd = new G4UIcmdWithABool("/beam/emittance_on",this);
  fEnableBeamEmittanceCmd->SetGuidance("Enable (true) or disable (false) gaussian spread of beam direction.");
  fEnableBeamEmittanceCmd->SetParameterName("EEM",true);
  fEnableBeamEmittanceCmd->SetDefaultValue(true);
  fEnableBeamEmittanceCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamEmittanceXCmd = new G4UIcmdWithADoubleAndUnit("/beam/emittance_x",this);
  fSetBeamEmittanceXCmd->SetGuidance("Set sigma of gaussian spread on beam X direction.");
  fSetBeamEmittanceXCmd->SetParameterName("EX",false);
  fSetBeamEmittanceXCmd->SetDefaultUnit("mrad");
  fSetBeamEmittanceXCmd->SetRange("EX >= 0. && EX <= 1000.");
  fSetBeamEmittanceXCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamEmittanceYCmd = new G4UIcmdWithADoubleAndUnit("/beam/emittance_y",this);
  fSetBeamEmittanceYCmd->SetGuidance("Set sigma of gaussian spread on beam Y direction.");
  fSetBeamEmittanceYCmd->SetParameterName("EY",false);
  fSetBeamEmittanceYCmd->SetDefaultUnit("mrad");
  fSetBeamEmittanceYCmd->SetRange("EY >= 0. && EY <= 1000.");
  fSetBeamEmittanceYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // beam spot treatment

  fEnableBeamSpotCmd = new G4UIcmdWithABool("/beam/beamspot_on",this);
  fEnableBeamSpotCmd->SetGuidance("Enable (true) or disable (false) spread of beam direction using input spot-spread values at given Z values. Overrides emittance treatment if both are set.");
  fEnableBeamSpotCmd->SetParameterName("EBS",true);
  fEnableBeamSpotCmd->SetDefaultValue(false);
  fEnableBeamSpotCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamSpotXCmd = new G4UIcmdWithADoubleAndUnit("/beam/beamspot_x",this);
  fSetBeamSpotXCmd->SetGuidance("Set mean of gaussian of beam spot in X.");
  fSetBeamSpotXCmd->SetParameterName("BSX",false);
  fSetBeamSpotXCmd->SetDefaultUnit("mm");
  fSetBeamSpotXCmd->SetRange("BSX >= 0. && BSX <= 200.");
  fSetBeamSpotXCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamSpotYCmd = new G4UIcmdWithADoubleAndUnit("/beam/beamspot_y",this);
  fSetBeamSpotYCmd->SetGuidance("Set mean of gaussian of beam spot in Y.");
  fSetBeamSpotYCmd->SetParameterName("BSY",false);
  fSetBeamSpotYCmd->SetDefaultUnit("mm");
  fSetBeamSpotYCmd->SetRange("BSY >= 0. && BSY <= 200.");
  fSetBeamSpotYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamSpotZCmd = new G4UIcmdWithADoubleAndUnit("/beam/beamspot_z",this);
  fSetBeamSpotZCmd->SetGuidance("Set Z position used for the gaussian beam spots in X,Y.");
  fSetBeamSpotZCmd->SetParameterName("BSZ",false);
  fSetBeamSpotZCmd->SetDefaultUnit("mm");
  fSetBeamSpotZCmd->SetRange("BSZ >= -1000. && BSZ <= 5000.");
  fSetBeamSpotZCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamSpotXSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/beamspot_xsigma",this);
  fSetBeamSpotXSpreadCmd->SetGuidance("Set X sigma of position of the gaussian beam spot in X");
  fSetBeamSpotXSpreadCmd->SetParameterName("BSXS",false);
  fSetBeamSpotXSpreadCmd->SetDefaultUnit("mm");
  fSetBeamSpotXSpreadCmd->SetRange("BSXS >= 0. && BSXS <= 100.");
  fSetBeamSpotXSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamSpotYSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/beamspot_ysigma",this);
  fSetBeamSpotYSpreadCmd->SetGuidance("Set Y sigma of position of the gaussian beam spot in Y");
  fSetBeamSpotYSpreadCmd->SetParameterName("BSYS",false);
  fSetBeamSpotYSpreadCmd->SetDefaultUnit("mm");
  fSetBeamSpotYSpreadCmd->SetRange("BSYS >= 0. && BSYS <= 100.");
  fSetBeamSpotYSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  //

  fSetNUbosonDecaysPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_uboson_per_bunch",this);
  fSetNUbosonDecaysPerBunchCmd->SetGuidance("Set number of Uboson decays in each bunch.");
  fSetNUbosonDecaysPerBunchCmd->SetParameterName("NU",false);
  fSetNUbosonDecaysPerBunchCmd->SetRange("NU == 0 || NU == 1");
  fSetNUbosonDecaysPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetUbosonMassCmd = new G4UIcmdWithADoubleAndUnit("/beam/uboson_mass",this);
  fSetUbosonMassCmd->SetGuidance("Set mass of Uboson (in energy units, e.g. MeV).");
  fSetUbosonMassCmd->SetParameterName("UM",false);
  fSetUbosonMassCmd->SetDefaultUnit("MeV");
  fSetUbosonMassCmd->SetRange("UM > 0. && UM <= 100.");
  fSetUbosonMassCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetNThreePhotonDecaysPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_3g_per_bunch",this);
  fSetNThreePhotonDecaysPerBunchCmd->SetGuidance("Set number of three photon decays in each bunch.");
  fSetNThreePhotonDecaysPerBunchCmd->SetParameterName("NTP",false);
  fSetNThreePhotonDecaysPerBunchCmd->SetRange("NTP == 0 || NTP == 1");
  fSetNThreePhotonDecaysPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetThreePhotonDecaysFilenameCmd = new G4UIcmdWithAString("/beam/3g_file",this);
  fSetThreePhotonDecaysFilenameCmd->SetParameterName("TPF",false);
  fSetThreePhotonDecaysFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);
  
  fSetNTwoPhotonDecaysPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_2g_per_bunch",this);
  fSetNTwoPhotonDecaysPerBunchCmd->SetGuidance("Set number of two photon decays in each bunch.");
  fSetNTwoPhotonDecaysPerBunchCmd->SetParameterName("NTwP",false);
  fSetNTwoPhotonDecaysPerBunchCmd->SetRange("NTwP == 0 || NTwP == 1");
  fSetNTwoPhotonDecaysPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetTwoPhotonDecaysFilenameCmd = new G4UIcmdWithAString("/beam/2g_file",this);
  fSetTwoPhotonDecaysFilenameCmd->SetParameterName("TwPF",false);
  fSetTwoPhotonDecaysFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  // Settings for BhaBha M. Raggi 20/05/2021
  fSetNBhaBhaPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_BhaBha_per_bunch",this);
  fSetNBhaBhaPerBunchCmd->SetGuidance("Set number of BhaBha per bunch.");
  fSetNBhaBhaPerBunchCmd->SetParameterName("NTwP",false); // IS IT A PROBLEM THAT THE PARAMETER NAME IS EQUAL TO THAT USED FOR OTHER COMMANDS???
  fSetNBhaBhaPerBunchCmd->SetRange("NTwP == 0 || NTwP == 1");
  fSetNBhaBhaPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBhaBhaFilenameCmd = new G4UIcmdWithAString("/beam/BhaBha_file",this);
  fSetBhaBhaFilenameCmd->SetParameterName("TwPF",false); // IS IT A PROBLEM THAT THE PARAMETER NAME IS EQUAL TO THAT USED FOR OTHER COMMANDS???
  fSetBhaBhaFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBhaBhaLinesToSkipCmd = new G4UIcmdWithAnInteger("/beam/BhaBha_lines_to_skip",this);
  fSetBhaBhaLinesToSkipCmd->SetGuidance("Set number of lines of BhaBha file to skip.");
  fSetBhaBhaLinesToSkipCmd->SetParameterName("BBLTS",false);
  fSetBhaBhaLinesToSkipCmd->SetRange("BBLTS >= 0");
  fSetBhaBhaLinesToSkipCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetNBabayagaPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_Babayaga_per_bunch",this);
  fSetNBabayagaPerBunchCmd->SetGuidance("Set number of Babayaga per bunch.");
  fSetNBabayagaPerBunchCmd->SetParameterName("NTwPBBY",false);
  fSetNBabayagaPerBunchCmd->SetRange("NTwPBBY == 0 || NTwPBBY == 1");
  fSetNBabayagaPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBabayagaFilenameCmd = new G4UIcmdWithAString("/beam/Babayaga_file",this);
  fSetBabayagaFilenameCmd->SetParameterName("TwPFBBY",false);
  fSetBabayagaFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBabayagaLinesToSkipCmd = new G4UIcmdWithAnInteger("/beam/Babayaga_lines_to_skip",this);
  fSetBabayagaLinesToSkipCmd->SetGuidance("Set number of lines of Babayaga file to skip.");
  fSetBabayagaLinesToSkipCmd->SetParameterName("BBYLTS",false);
  fSetBabayagaLinesToSkipCmd->SetRange("BBYLTS >= 0");
  fSetBabayagaLinesToSkipCmd->AvailableForStates(G4State_PreInit,G4State_Idle);


  fSetNBabayagaGGPerBunchCmd = new G4UIcmdWithAnInteger("/beam/n_BabayagaGG_per_bunch",this);
  fSetNBabayagaGGPerBunchCmd->SetGuidance("Set number of BabayagaGG per bunch.");
  fSetNBabayagaGGPerBunchCmd->SetParameterName("NTwPBBY",false);
  fSetNBabayagaGGPerBunchCmd->SetRange("NTwPBBY == 0 || NTwPBBY == 1");
  fSetNBabayagaGGPerBunchCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBabayagaGGFilenameCmd = new G4UIcmdWithAString("/beam/BabayagaGG_file",this);
  fSetBabayagaGGFilenameCmd->SetParameterName("TwPFBBY",false);
  fSetBabayagaGGFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBabayagaGGLinesToSkipCmd = new G4UIcmdWithAnInteger("/beam/BabayagaGG_lines_to_skip",this);
  fSetBabayagaGGLinesToSkipCmd->SetGuidance("Set number of lines of BabayagaGG file to skip.");
  fSetBabayagaGGLinesToSkipCmd->SetParameterName("BBYLTS",false);
  fSetBabayagaGGLinesToSkipCmd->SetRange("BBYLTS >= 0");
  fSetBabayagaGGLinesToSkipCmd->AvailableForStates(G4State_PreInit,G4State_Idle);


  fSetDecayLengthCmd = new G4UIcmdWithADoubleAndUnit("/beam/decay_length",this);
  fSetDecayLengthCmd->SetGuidance("Set decay length for displaced vertex (used in Two/ThreeGamma events).");
  fSetDecayLengthCmd->SetParameterName("DL",false);
  fSetDecayLengthCmd->SetDefaultUnit("mm");
  fSetDecayLengthCmd->SetRange("DL >= 0.");
  fSetDecayLengthCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableCalibRunCmd = new G4UIcmdWithABool("/beam/calibration",this);
  fEnableCalibRunCmd->SetGuidance("Enable (true) or disable (false) calibration beam, i.e. photon of given energy pointing to ECal.");
  fEnableCalibRunCmd->SetParameterName("CR",false);
  fEnableCalibRunCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunDetectorCmd = new G4UIcmdWithAString("/beam/calib_detector",this);
  fSetCalibRunDetectorCmd->SetParameterName("CDet",false);
  fSetCalibRunDetectorCmd->SetCandidates("ECal LeadGlass");
  fSetCalibRunDetectorCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunParticleCmd = new G4UIcmdWithAString("/beam/calib_particle",this);
  fSetCalibRunParticleCmd->SetParameterName("CPar",false);
  fSetCalibRunParticleCmd->SetCandidates("gamma e+ e-");
  fSetCalibRunParticleCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunEnergyCmd = new G4UIcmdWithADoubleAndUnit("/beam/calib_energy",this);
  fSetCalibRunEnergyCmd->SetGuidance("Set energy of calibration gamma.");
  fSetCalibRunEnergyCmd->SetParameterName("GE",false);
  fSetCalibRunEnergyCmd->SetDefaultUnit("MeV");
  fSetCalibRunEnergyCmd->SetRange("GE > 0. && GE <= 1000.");
  fSetCalibRunEnergyCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunCenterXCmd = new G4UIcmdWithADoubleAndUnit("/beam/calib_x",this);
  fSetCalibRunCenterXCmd->SetGuidance("Set x coordinate for the impact point of the calibration gamma on ECal front face.");
  fSetCalibRunCenterXCmd->SetParameterName("X",false);
  fSetCalibRunCenterXCmd->SetDefaultUnit("cm");
  fSetCalibRunCenterXCmd->SetRange("X >= -30. && X <= 30.");
  fSetCalibRunCenterXCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunCenterYCmd = new G4UIcmdWithADoubleAndUnit("/beam/calib_y",this);
  fSetCalibRunCenterYCmd->SetGuidance("Set y coordinate for the impact point of the calibration gamma on ECal front face.");
  fSetCalibRunCenterYCmd->SetParameterName("Y",false);
  fSetCalibRunCenterYCmd->SetDefaultUnit("cm");
  fSetCalibRunCenterYCmd->SetRange("Y >= -30. && Y <= 30.");
  fSetCalibRunCenterYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetCalibRunRadiusCmd = new G4UIcmdWithADoubleAndUnit("/beam/calib_radius",this);
  fSetCalibRunRadiusCmd->SetGuidance("Set radius of circle for the impact point of the calibration gamma on ECal front face.");
  fSetCalibRunRadiusCmd->SetParameterName("R",false);
  fSetCalibRunRadiusCmd->SetDefaultUnit("cm");
  fSetCalibRunRadiusCmd->SetRange("R >= 0. && R <= 30.");
  fSetCalibRunRadiusCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetPosZCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_z",this);
  fSetBeamTargetPosZCmd->SetGuidance("Set Z coordinate of point in front of Target front face.");
  fSetBeamTargetPosZCmd->SetParameterName("TZ",false);
  fSetBeamTargetPosZCmd->SetDefaultUnit("mm");
  fSetBeamTargetPosZCmd->SetRange("TZ >= 500. && TZ <= 2000.");
  fSetBeamTargetPosZCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetPosXSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_x_spread",this);
  fSetBeamTargetPosXSpreadCmd->SetGuidance("Set X position spread at Target.");
  fSetBeamTargetPosXSpreadCmd->SetParameterName("TSX",false);
  fSetBeamTargetPosXSpreadCmd->SetDefaultUnit("mm");
  fSetBeamTargetPosXSpreadCmd->SetRange("TSX >= 0. && TSX <= 100.");
  fSetBeamTargetPosXSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetPosYSpreadCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_y_spread",this);
  fSetBeamTargetPosYSpreadCmd->SetGuidance("Set Y position spread at Target.");
  fSetBeamTargetPosYSpreadCmd->SetParameterName("TSY",false);
  fSetBeamTargetPosYSpreadCmd->SetDefaultUnit("mm");
  fSetBeamTargetPosYSpreadCmd->SetRange("TSY >= 0. && TSY <= 100.");
  fSetBeamTargetPosYSpreadCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetPathLengthCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_path_length",this);
  fSetBeamTargetPathLengthCmd->SetGuidance("Set length of path from beam origin to Target.");
  fSetBeamTargetPathLengthCmd->SetParameterName("TPL",false);
  fSetBeamTargetPathLengthCmd->SetDefaultUnit("cm");
  fSetBeamTargetPathLengthCmd->SetRange("TPL >= 0.");
  fSetBeamTargetPathLengthCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetEmittanceXCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_emittance_x",this);
  fSetBeamTargetEmittanceXCmd->SetGuidance("Set sigma of gaussian spread on beam X direction at Target.");
  fSetBeamTargetEmittanceXCmd->SetParameterName("TEX",false);
  fSetBeamTargetEmittanceXCmd->SetDefaultUnit("mrad");
  fSetBeamTargetEmittanceXCmd->SetRange("TEX >= 0. && TEX <= 1000.");
  fSetBeamTargetEmittanceXCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamTargetEmittanceYCmd = new G4UIcmdWithADoubleAndUnit("/beam/at_target_emittance_y",this);
  fSetBeamTargetEmittanceYCmd->SetGuidance("Set sigma of gaussian spread on beam Y direction at Target.");
  fSetBeamTargetEmittanceYCmd->SetParameterName("TEY",false);
  fSetBeamTargetEmittanceYCmd->SetDefaultUnit("mrad");
  fSetBeamTargetEmittanceYCmd->SetRange("TEY >= 0. && TEY <= 1000.");
  fSetBeamTargetEmittanceYCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fEnableBeamInputFileCmd = new G4UIcmdWithABool("/beam/input_file_on",this);
  fEnableBeamInputFileCmd->SetGuidance("Enable (true) or disable (false) reading primary e+ position and momentum from an external ROOT TTree.");
  fEnableBeamInputFileCmd->SetParameterName("BIFO",true);
  fEnableBeamInputFileCmd->SetDefaultValue(false);
  fEnableBeamInputFileCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamInputFilenameCmd = new G4UIcmdWithAString("/beam/input_file",this);
  fSetBeamInputFilenameCmd->SetGuidance("Set name of ROOT file with primary e+.");
  fSetBeamInputFilenameCmd->SetParameterName("BIF",false);
  fSetBeamInputFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamInputTreeNameCmd = new G4UIcmdWithAString("/beam/input_file_tree",this);
  fSetBeamInputTreeNameCmd->SetGuidance("Set name of TTree with primary e+ inside the input file.");
  fSetBeamInputTreeNameCmd->SetParameterName("BIT",false);
  fSetBeamInputTreeNameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamInputFlagCmd = new G4UIcmdWithAnInteger("/beam/input_file_flag",this);
  fSetBeamInputFlagCmd->SetGuidance("Use only TTree entries with NFlag equal to this value.");
  fSetBeamInputFlagCmd->SetParameterName("BIFL",false);
  fSetBeamInputFlagCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamInputFirstEntryCmd = new G4UIcmdWithAnInteger("/beam/input_file_first_entry",this);
  fSetBeamInputFirstEntryCmd->SetGuidance("Set first entry (inside the NFlag-selected sample) to use.");
  fSetBeamInputFirstEntryCmd->SetParameterName("BIFE",false);
  fSetBeamInputFirstEntryCmd->SetRange("BIFE >= 0");
  fSetBeamInputFirstEntryCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamBkgParamModeCmd = new G4UIcmdWithAString("/beam/bkg_param_mode",this);
  fSetBeamBkgParamModeCmd->SetGuidance("Use of the beam background parametrization with /beam/input_file_on:");
  fSetBeamBkgParamModeCmd->SetGuidance("  off     : TTree entries used as they are (default)");
  fSetBeamBkgParamModeCmd->SetGuidance("  replace : entries with lossPulsed>0, lossBrem>1, losseIoni>1 or (if in the TTree)");
  fSetBeamBkgParamModeCmd->SetGuidance("            lossCollimator>1 (collim1: flagCollimator==1, collimOther: >1) are replaced by an event");
  fSetBeamBkgParamModeCmd->SetGuidance("            generated from the parametrization of the same component");
  fSetBeamBkgParamModeCmd->SetGuidance("  norm    : flagged entries are dropped, background events are generated with the");
  fSetBeamBkgParamModeCmd->SetGuidance("            fractions of the parameter file, or of /beam/bkg_fraction, /beam/bkg_scale");
  fSetBeamBkgParamModeCmd->SetParameterName("BBPM",false);
  fSetBeamBkgParamModeCmd->SetCandidates("off replace norm");
  fSetBeamBkgParamModeCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamBkgParamFilenameCmd = new G4UIcmdWithAString("/beam/bkg_param_file",this);
  fSetBeamBkgParamFilenameCmd->SetGuidance("Set the beam background parameter file (bkgParam_E<energy>MeV_flag<flag>.txt).");
  fSetBeamBkgParamFilenameCmd->SetParameterName("BBPF",false);
  fSetBeamBkgParamFilenameCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamBkgFractionCmd = new G4UIcmdWithAString("/beam/bkg_fraction",this);
  fSetBeamBkgFractionCmd->SetGuidance("Set the fraction of all beam particles of one background component (mode norm),");
  fSetBeamBkgFractionCmd->SetGuidance("e.g. '/beam/bkg_fraction brem 1.5e-3'; 0 switches the component off.");
  fSetBeamBkgFractionCmd->SetGuidance("Components: brem, eIoni, pulsed, collim1, collimOther.");
  fSetBeamBkgFractionCmd->SetGuidance("Components not set keep the fraction of the parameter file. Can be repeated.");
  fSetBeamBkgFractionCmd->SetParameterName("BBFR",false);
  fSetBeamBkgFractionCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

  fSetBeamBkgScaleCmd = new G4UIcmdWithAString("/beam/bkg_scale",this);
  fSetBeamBkgScaleCmd->SetGuidance("Scale the measured fraction of one background component (mode norm),");
  fSetBeamBkgScaleCmd->SetGuidance("e.g. '/beam/bkg_scale eIoni 2'; 0 switches the component off. Can be repeated.");
  fSetBeamBkgScaleCmd->SetParameterName("BBSC",false);
  fSetBeamBkgScaleCmd->AvailableForStates(G4State_PreInit,G4State_Idle);

}

BeamMessenger::~BeamMessenger()
{
  delete fEnableIntensityProfileCmd;
  delete fSetIntensityProfileFilenameCmd;
  delete fSetIntensityProfilePeriodCmd;
  delete fEnableInputGunCmd;
  delete fSetInputGunFilenameCmd;

  delete fSetNPositronsPerBunchCmd;
  delete fEnableNPositronsPerBunchSpreadCmd;

  delete fEnableBunchStructureCmd;
  delete fSetBunchTimeLengthCmd;
  delete fSetMicroBunchTimeLengthCmd;
  delete fSetMicroBunchTimeDelayCmd;

  delete fSetBeamCenterPosXCmd;
  delete fSetBeamCenterPosYCmd;
  delete fSetBeamCenterPosZCmd; //M Raggi 18/03/2019
  delete fEnableBeamCenterPosSpreadCmd;
  delete fSetBeamCenterPosXSpreadCmd;
  delete fSetBeamCenterPosYSpreadCmd;

  delete fSetBeamMomentumCmd;
  delete fEnableBeamMomentumSpreadCmd;
  delete fSetBeamMomentumSpreadCmd;

  delete fSetBeamDirectionCmd;
  delete fEnableBeamEmittanceCmd;
  delete fSetBeamEmittanceXCmd;
  delete fSetBeamEmittanceYCmd;

  delete fEnableBeamSpotCmd;
  delete fSetBeamSpotXCmd;
  delete fSetBeamSpotYCmd;
  delete fSetBeamSpotZCmd;
  delete fSetBeamSpotXSpreadCmd;
  delete fSetBeamSpotYSpreadCmd;


  delete fSetNUbosonDecaysPerBunchCmd;
  delete fSetUbosonMassCmd;

  delete fSetNThreePhotonDecaysPerBunchCmd;
  delete fSetThreePhotonDecaysFilenameCmd;
  
  delete fSetNTwoPhotonDecaysPerBunchCmd;
  delete fSetTwoPhotonDecaysFilenameCmd;

  delete fSetDecayLengthCmd;

  delete fEnableCalibRunCmd;
  delete fSetCalibRunDetectorCmd;
  delete fSetCalibRunParticleCmd;
  delete fSetCalibRunEnergyCmd;
  delete fSetCalibRunCenterXCmd;
  delete fSetCalibRunCenterYCmd;
  delete fSetCalibRunRadiusCmd;

  delete fSetBeamTargetPosZCmd;
  delete fSetBeamTargetPosXSpreadCmd;
  delete fSetBeamTargetPosYSpreadCmd;
  delete fSetBeamTargetEmittanceXCmd;
  delete fSetBeamTargetEmittanceYCmd;
  delete fSetBeamTargetPathLengthCmd;

  delete fEnableBeamInputFileCmd;
  delete fSetBeamInputFilenameCmd;
  delete fSetBeamInputTreeNameCmd;
  delete fSetBeamInputFlagCmd;
  delete fSetBeamInputFirstEntryCmd;
  delete fSetBeamBkgParamModeCmd;
  delete fSetBeamBkgParamFilenameCmd;
  delete fSetBeamBkgFractionCmd;
  delete fSetBeamBkgScaleCmd;

  delete fBeamGeneratorDir;

}

void BeamMessenger::SetNewValue(G4UIcommand* cmd, G4String par)
{
  // profile template for the POTs
  if ( cmd == fEnableIntensityProfileCmd ) {
    if (fEnableIntensityProfileCmd->GetNewBoolValue(par)) fBeamParameters->BeamEnableIntensityProfile();
    else                                                  fBeamParameters->BeamDisableIntensityProfile();
  }
  else if ( cmd == fSetIntensityProfileFilenameCmd ) {
    fBeamParameters->SetIntensityProfileFilename(par);
  }
  else if ( cmd == fSetIntensityProfilePeriodCmd ) {
    fBeamParameters->SetIntensityProfilePeriod(fSetIntensityProfilePeriodCmd->GetNewIntValue(par));
  }
  // gun from external file
  else if ( cmd == fEnableInputGunCmd ) {
    if (fEnableInputGunCmd->GetNewBoolValue(par)) fBeamParameters->BeamEnableInputGun();
    else                                          fBeamParameters->BeamDisableInputGun();
  }
  else if ( cmd == fSetInputGunFilenameCmd ) {
    fBeamParameters->SetInputGunFilename(par);
  }
  // value of positron per bunch
  else if ( cmd == fSetNPositronsPerBunchCmd )
    fBeamParameters->SetNPositronsPerBunch(fSetNPositronsPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fEnableNPositronsPerBunchSpreadCmd ) {
    if (fEnableNPositronsPerBunchSpreadCmd->GetNewBoolValue(par)) {
      fBeamParameters->NPositronsPerBunchEnableSpread();
    } else {
      fBeamParameters->NPositronsPerBunchDisableSpread();
    }
  }

  else if ( cmd == fEnableBunchStructureCmd ) {
    if (fEnableBunchStructureCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamEnableBunchStructure();
    } else {
      fBeamParameters->BeamDisableBunchStructure();
    }
  }

  else if ( cmd == fSetBunchTimeLengthCmd )
    fBeamParameters->SetBunchTimeLength(fSetBunchTimeLengthCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetMicroBunchTimeLengthCmd )
    fBeamParameters->SetMicroBunchTimeLength(fSetMicroBunchTimeLengthCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetMicroBunchTimeDelayCmd )
    fBeamParameters->SetMicroBunchTimeDelay(fSetMicroBunchTimeDelayCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamCenterPosXCmd )
    fBeamParameters->SetBeamCenterPosX(fSetBeamCenterPosXCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamCenterPosYCmd )
    fBeamParameters->SetBeamCenterPosY(fSetBeamCenterPosYCmd->GetNewDoubleValue(par));
  //M. Raggi 18/03/2019
  else if ( cmd == fSetBeamCenterPosZCmd )
    fBeamParameters->SetBeamCenterPosZ(fSetBeamCenterPosZCmd->GetNewDoubleValue(par));


  else if ( cmd == fEnableBeamCenterPosSpreadCmd ) {
    if (fEnableBeamCenterPosSpreadCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamCenterPosEnableSpread();
    } else {
      fBeamParameters->BeamCenterPosDisableSpread();
    }
  }

  else if ( cmd == fSetBeamCenterPosXSpreadCmd )
    fBeamParameters->SetBeamCenterPosXSpread(fSetBeamCenterPosXSpreadCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamCenterPosYSpreadCmd )
    fBeamParameters->SetBeamCenterPosYSpread(fSetBeamCenterPosYSpreadCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamMomentumCmd )
    fBeamParameters->SetBeamMomentum(fSetBeamMomentumCmd->GetNewDoubleValue(par));

  else if ( cmd == fEnableBeamMomentumSpreadCmd ) {
    if (fEnableBeamMomentumSpreadCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamMomentumEnableSpread();
    } else {
      fBeamParameters->BeamMomentumDisableSpread();
    }
  }

  else if ( cmd == fSetBeamMomentumSpreadCmd )
    fBeamParameters->SetBeamMomentumSpread(fSetBeamMomentumSpreadCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamDirectionCmd )
    fBeamParameters->SetBeamDirection(fSetBeamDirectionCmd->GetNew3VectorValue(par));

  else if ( cmd == fEnableBeamEmittanceCmd ) {
    if (fEnableBeamEmittanceCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamEnableEmittance();
    } else {
      fBeamParameters->BeamDisableEmittance();
    }
  }

  else if ( cmd == fSetBeamEmittanceXCmd )
    fBeamParameters->SetBeamEmittanceX(fSetBeamEmittanceXCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamEmittanceYCmd )
    fBeamParameters->SetBeamEmittanceY(fSetBeamEmittanceYCmd->GetNewDoubleValue(par));

  else if ( cmd == fEnableBeamSpotCmd ) {
    if (fEnableBeamSpotCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamEnableSpot();
    } else {
      fBeamParameters->BeamDisableSpot();
    }
  }
  else if ( cmd == fSetBeamSpotXCmd )
    fBeamParameters->SetBeamSpotX(fSetBeamSpotXCmd->GetNewDoubleValue(par));
  else if ( cmd == fSetBeamSpotYCmd )
    fBeamParameters->SetBeamSpotY(fSetBeamSpotYCmd->GetNewDoubleValue(par));
  else if ( cmd == fSetBeamSpotZCmd )
    fBeamParameters->SetBeamSpotZ(fSetBeamSpotZCmd->GetNewDoubleValue(par));
  else if ( cmd == fSetBeamSpotXSpreadCmd )
    fBeamParameters->SetBeamSpotSpreadX(fSetBeamSpotXSpreadCmd->GetNewDoubleValue(par));
  else if ( cmd == fSetBeamSpotYSpreadCmd )
    fBeamParameters->SetBeamSpotSpreadY(fSetBeamSpotYSpreadCmd->GetNewDoubleValue(par));


  else if ( cmd == fSetNUbosonDecaysPerBunchCmd )
    fBeamParameters->SetNUbosonDecaysPerBunch(fSetNUbosonDecaysPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetUbosonMassCmd )
    fBeamParameters->SetUbosonMass(fSetUbosonMassCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetNThreePhotonDecaysPerBunchCmd )
    fBeamParameters->SetNThreePhotonDecaysPerBunch(fSetNThreePhotonDecaysPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetThreePhotonDecaysFilenameCmd )
    fBeamParameters->SetThreePhotonDecaysFilename(par);
    
  else if ( cmd == fSetNTwoPhotonDecaysPerBunchCmd )
    fBeamParameters->SetNTwoPhotonDecaysPerBunch(fSetNTwoPhotonDecaysPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetTwoPhotonDecaysFilenameCmd )
    fBeamParameters->SetTwoPhotonDecaysFilename(par);

  else if ( cmd == fSetNBhaBhaPerBunchCmd )
    fBeamParameters->SetNBhaBhaPerBunch(fSetNBhaBhaPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetBhaBhaFilenameCmd )
    fBeamParameters->SetBhaBhaFilename(par);

  else if ( cmd == fSetBhaBhaLinesToSkipCmd )
    fBeamParameters->SetBhaBhaLinesToSkip(fSetBhaBhaLinesToSkipCmd->GetNewIntValue(par));

  else if ( cmd == fSetNBabayagaPerBunchCmd )
    fBeamParameters->SetNBabayagaPerBunch(fSetNBabayagaPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetBabayagaFilenameCmd )
    fBeamParameters->SetBabayagaFilename(par);

  else if ( cmd == fSetBabayagaLinesToSkipCmd )
    fBeamParameters->SetBabayagaLinesToSkip(fSetBabayagaLinesToSkipCmd->GetNewIntValue(par));
  
  else if ( cmd == fSetNBabayagaGGPerBunchCmd )
    fBeamParameters->SetNBabayagaGGPerBunch(fSetNBabayagaGGPerBunchCmd->GetNewIntValue(par));

  else if ( cmd == fSetBabayagaGGFilenameCmd )
    fBeamParameters->SetBabayagaGGFilename(par);

  // MR 27/11/2026 was comparing with fSetBabayagaLinesToSkipCmd (already handled above):
  // /beam/BabayagaGG_lines_to_skip was silently ignored
  else if ( cmd == fSetBabayagaGGLinesToSkipCmd )
    fBeamParameters->SetBabayagaGGLinesToSkip(fSetBabayagaGGLinesToSkipCmd->GetNewIntValue(par));


  else if ( cmd == fSetDecayLengthCmd )
    fBeamParameters->SetDecayLength(fSetDecayLengthCmd->GetNewDoubleValue(par));

  else if ( cmd == fEnableCalibRunCmd ) {
    if (fEnableCalibRunCmd->GetNewBoolValue(par)) {
      fBeamParameters->CalibrationRunEnable();
    } else {
      fBeamParameters->CalibrationRunDisable();
    }
  }

  else if ( cmd == fSetCalibRunDetectorCmd )
    fBeamParameters->SetCalibRunDetector(par);

  else if ( cmd == fSetCalibRunParticleCmd )
    fBeamParameters->SetCalibRunParticle(par);

  else if ( cmd == fSetCalibRunEnergyCmd )
    fBeamParameters->SetCalibRunEnergy(fSetCalibRunEnergyCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetCalibRunCenterXCmd )
    fBeamParameters->SetCalibRunCenterX(fSetCalibRunCenterXCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetCalibRunCenterYCmd )
    fBeamParameters->SetCalibRunCenterY(fSetCalibRunCenterYCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetCalibRunRadiusCmd )
    fBeamParameters->SetCalibRunRadius(fSetCalibRunRadiusCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetPosZCmd )
    fBeamParameters->SetBeamTargetPosZ(fSetBeamTargetPosZCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetPosXSpreadCmd )
    fBeamParameters->SetBeamTargetPosXSpread(fSetBeamTargetPosXSpreadCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetPosYSpreadCmd )
    fBeamParameters->SetBeamTargetPosYSpread(fSetBeamTargetPosYSpreadCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetEmittanceXCmd )
    fBeamParameters->SetBeamTargetEmittanceX(fSetBeamTargetEmittanceXCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetEmittanceYCmd )
    fBeamParameters->SetBeamTargetEmittanceY(fSetBeamTargetEmittanceYCmd->GetNewDoubleValue(par));

  else if ( cmd == fSetBeamTargetPathLengthCmd )
    fBeamParameters->SetBeamTargetPathLength(fSetBeamTargetPathLengthCmd->GetNewDoubleValue(par));

  else if ( cmd == fEnableBeamInputFileCmd ) {
    if (fEnableBeamInputFileCmd->GetNewBoolValue(par)) {
      fBeamParameters->BeamInputFileEnable();
    } else {
      fBeamParameters->BeamInputFileDisable();
    }
  }

  else if ( cmd == fSetBeamInputFilenameCmd )
    fBeamParameters->SetBeamInputFilename(par);

  else if ( cmd == fSetBeamInputTreeNameCmd )
    fBeamParameters->SetBeamInputTreeName(par);

  else if ( cmd == fSetBeamInputFlagCmd )
    fBeamParameters->SetBeamInputFlag(fSetBeamInputFlagCmd->GetNewIntValue(par));

  else if ( cmd == fSetBeamInputFirstEntryCmd )
    fBeamParameters->SetBeamInputFirstEntry(fSetBeamInputFirstEntryCmd->GetNewIntValue(par));

  else if ( cmd == fSetBeamBkgParamModeCmd )
    fBeamParameters->SetBeamBkgParamMode(par);

  else if ( cmd == fSetBeamBkgParamFilenameCmd )
    fBeamParameters->SetBeamBkgParamFilename(par);

  else if ( cmd == fSetBeamBkgFractionCmd || cmd == fSetBeamBkgScaleCmd ) {
    std::istringstream is(par);
    G4String name; G4double v; std::string extra;
    if (!(is >> name >> v) || (is >> extra) || v < 0.) {
      G4cerr << "BeamMessenger - ERROR - " << cmd->GetCommandPath()
             << " needs '<component> <value>' with value >= 0, got '" << par << "'" << G4endl;
      return;
    }
    fBeamParameters->AddBeamBkgNormOverride(name,v,cmd == fSetBeamBkgScaleCmd);
  }

}

G4String BeamMessenger::GetCurrentValue(G4UIcommand* cmd)
{

  G4String cv;

  if ( cmd == fEnableIntensityProfileCmd) {
    cv = fEnableIntensityProfileCmd->ConvertToString(fBeamParameters->BeamApplyIntensityProfile());
  }
  else if ( cmd == fSetIntensityProfileFilenameCmd) {
    cv = fBeamParameters->GetIntensityProfileFilename();  
  }
  if ( cmd == fEnableInputGunCmd) {
    cv = fEnableInputGunCmd->ConvertToString(fBeamParameters->BeamApplyInputGun());
  }
  else if ( cmd == fSetInputGunFilenameCmd) {
    cv = fBeamParameters->GetInputGunFilename();  
  }
  else if ( cmd == fSetNPositronsPerBunchCmd )
    cv = fSetNPositronsPerBunchCmd->ConvertToString(fBeamParameters->GetNPositronsPerBunch());

  else if ( cmd == fEnableNPositronsPerBunchSpreadCmd )
    cv = fEnableNPositronsPerBunchSpreadCmd->ConvertToString(fBeamParameters->NPositronsPerBunchApplySpread());

  else if ( cmd == fEnableBunchStructureCmd )
    cv = fEnableBunchStructureCmd->ConvertToString(fBeamParameters->BeamApplyBunchStructure());

  else if ( cmd == fSetBunchTimeLengthCmd )
    cv = fSetBunchTimeLengthCmd->ConvertToString(fBeamParameters->GetBunchTimeLength(),"ns");

  else if ( cmd == fSetMicroBunchTimeLengthCmd )
    cv = fSetMicroBunchTimeLengthCmd->ConvertToString(fBeamParameters->GetMicroBunchTimeLength(),"ns");

  else if ( cmd == fSetMicroBunchTimeDelayCmd )
    cv = fSetMicroBunchTimeDelayCmd->ConvertToString(fBeamParameters->GetMicroBunchTimeDelay(),"ns");

  else if ( cmd == fSetBeamCenterPosXCmd )
    cv = fSetBeamCenterPosXCmd->ConvertToString(fBeamParameters->GetBeamCenterPosX(),"mm");

  else if ( cmd == fSetBeamCenterPosYCmd )
    cv = fSetBeamCenterPosYCmd->ConvertToString(fBeamParameters->GetBeamCenterPosY(),"mm");
  // M. Raggi
  else if ( cmd == fSetBeamCenterPosZCmd )
    cv = fSetBeamCenterPosZCmd->ConvertToString(fBeamParameters->GetBeamCenterPosZ(),"mm");

  else if ( cmd == fEnableBeamCenterPosSpreadCmd )
    cv = fEnableBeamCenterPosSpreadCmd->ConvertToString(fBeamParameters->BeamCenterPosApplySpread());

  else if ( cmd == fSetBeamCenterPosXSpreadCmd )
    cv = fSetBeamCenterPosXSpreadCmd->ConvertToString(fBeamParameters->GetBeamCenterPosXSpread(),"mm");

  else if ( cmd == fSetBeamCenterPosYSpreadCmd )
    cv = fSetBeamCenterPosYSpreadCmd->ConvertToString(fBeamParameters->GetBeamCenterPosYSpread(),"mm");

  else if ( cmd == fSetBeamMomentumCmd )
    cv = fSetBeamMomentumCmd->ConvertToString(fBeamParameters->GetBeamMomentum(),"MeV");

  else if ( cmd == fEnableBeamMomentumSpreadCmd )
    cv = fEnableBeamMomentumSpreadCmd->ConvertToString(fBeamParameters->BeamMomentumApplySpread());

  else if ( cmd == fSetBeamMomentumSpreadCmd )
    cv = fSetBeamMomentumSpreadCmd->ConvertToString(fBeamParameters->GetBeamMomentumSpread(),"MeV");

  else if ( cmd == fSetBeamDirectionCmd )
    cv = fSetBeamDirectionCmd->ConvertToString(fBeamParameters->GetBeamDirection());

  else if ( cmd == fEnableBeamEmittanceCmd )
    cv = fEnableBeamEmittanceCmd->ConvertToString(fBeamParameters->BeamApplyEmittance());

  else if ( cmd == fSetBeamEmittanceXCmd )
    cv = fSetBeamEmittanceXCmd->ConvertToString(fBeamParameters->GetBeamEmittanceX());

  else if ( cmd == fSetBeamEmittanceYCmd )
    cv = fSetBeamEmittanceYCmd->ConvertToString(fBeamParameters->GetBeamEmittanceY());

  else if ( cmd == fSetNUbosonDecaysPerBunchCmd )
    cv = fSetNUbosonDecaysPerBunchCmd->ConvertToString(fBeamParameters->GetNUbosonDecaysPerBunch());

  else if ( cmd == fSetUbosonMassCmd )
    cv = fSetUbosonMassCmd->ConvertToString(fBeamParameters->GetUbosonMass(),"MeV");

  else if ( cmd == fSetNThreePhotonDecaysPerBunchCmd )
    cv = fSetNThreePhotonDecaysPerBunchCmd->ConvertToString(fBeamParameters->GetNThreePhotonDecaysPerBunch());

  else if ( cmd == fSetThreePhotonDecaysFilenameCmd )
    cv = fBeamParameters->GetThreePhotonDecaysFilename();
    
  else if ( cmd == fSetNTwoPhotonDecaysPerBunchCmd )
    cv = fSetNTwoPhotonDecaysPerBunchCmd->ConvertToString(fBeamParameters->GetNTwoPhotonDecaysPerBunch());

  else if ( cmd == fSetTwoPhotonDecaysFilenameCmd )
    cv = fBeamParameters->GetTwoPhotonDecaysFilename();  

  else if ( cmd == fSetDecayLengthCmd )
    cv = fSetDecayLengthCmd->ConvertToString(fBeamParameters->GetDecayLength(),"mm");

  else if ( cmd == fEnableCalibRunCmd )
    cv = fEnableCalibRunCmd->ConvertToString(fBeamParameters->CalibrationRun());

  else if ( cmd == fSetCalibRunDetectorCmd )
    cv = fBeamParameters->GetCalibRunDetector();  

  else if ( cmd == fSetCalibRunParticleCmd )
    cv = fBeamParameters->GetCalibRunParticle();  

  else if ( cmd == fSetCalibRunEnergyCmd )
    cv = fSetCalibRunEnergyCmd->ConvertToString(fBeamParameters->GetCalibRunEnergy());

  else if ( cmd == fSetCalibRunCenterXCmd )
    cv = fSetCalibRunCenterXCmd->ConvertToString(fBeamParameters->GetCalibRunCenterX());

  else if ( cmd == fSetCalibRunCenterYCmd )
    cv = fSetCalibRunCenterYCmd->ConvertToString(fBeamParameters->GetCalibRunCenterY());

  else if ( cmd == fSetCalibRunRadiusCmd )
    cv = fSetCalibRunRadiusCmd->ConvertToString(fBeamParameters->GetCalibRunRadius());

  else if ( cmd == fSetBeamTargetPosZCmd )
    cv = fSetBeamTargetPosZCmd->ConvertToString(fBeamParameters->GetBeamTargetPosZ());

  else if ( cmd == fSetBeamTargetPosXSpreadCmd )
    cv = fSetBeamTargetPosXSpreadCmd->ConvertToString(fBeamParameters->GetBeamTargetPosXSpread());

  else if ( cmd == fSetBeamTargetPosYSpreadCmd )
    cv = fSetBeamTargetPosYSpreadCmd->ConvertToString(fBeamParameters->GetBeamTargetPosYSpread());

  else if ( cmd == fSetBeamTargetEmittanceXCmd )
    cv = fSetBeamTargetEmittanceXCmd->ConvertToString(fBeamParameters->GetBeamTargetEmittanceX());

  else if ( cmd == fSetBeamTargetEmittanceYCmd )
    cv = fSetBeamTargetEmittanceYCmd->ConvertToString(fBeamParameters->GetBeamTargetEmittanceY());

  else if ( cmd == fSetBeamTargetPathLengthCmd )
    cv = fSetBeamTargetPathLengthCmd->ConvertToString(fBeamParameters->GetBeamTargetPathLength());

  else if ( cmd == fEnableBeamInputFileCmd )
    cv = fEnableBeamInputFileCmd->ConvertToString(fBeamParameters->BeamInputFileOn());

  else if ( cmd == fSetBeamInputFilenameCmd )
    cv = fBeamParameters->GetBeamInputFilename();

  else if ( cmd == fSetBeamInputTreeNameCmd )
    cv = fBeamParameters->GetBeamInputTreeName();

  else if ( cmd == fSetBeamInputFlagCmd )
    cv = fSetBeamInputFlagCmd->ConvertToString(fBeamParameters->GetBeamInputFlag());

  else if ( cmd == fSetBeamInputFirstEntryCmd )
    cv = fSetBeamInputFirstEntryCmd->ConvertToString(fBeamParameters->GetBeamInputFirstEntry());

  else if ( cmd == fSetBeamBkgParamModeCmd )
    cv = fBeamParameters->GetBeamBkgParamMode();

  else if ( cmd == fSetBeamBkgParamFilenameCmd )
    cv = fBeamParameters->GetBeamBkgParamFilename();
  return cv;

}
