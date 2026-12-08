// BeamGenerator.hh
// --------------------------------------------------------------
// History:
//
// 2016-02-11 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#ifndef BeamGenerator_h
#define BeamGenerator_h 1

#include "G4VUserPrimaryGeneratorAction.hh"
#include "globals.hh"
#include "G4ThreeVector.hh"

#include <vector>

#include "BeamParameters.hh"

class G4Event;

class BeamMessenger;
class HistoManager;
class DetectorConstruction;
class MCTruthManager;

struct BeamPrimaryPositron
{
  G4double      t;   // Vertex time
  G4ThreeVector pos; // Vertex position
  G4double      E;   // Positron total energy
  G4double      m;   // Positron mass (from PDG)
  G4double      P;   // Positron momentum magnitude
  G4ThreeVector p;   // Positron momentum vector
  G4ThreeVector dir; // Positron direction (unit of momentum vector)
};

class BeamGenerator
{
public:

  BeamGenerator(DetectorConstruction*);
  ~BeamGenerator();
  
public:

  void GenerateBeam(G4Event*);

  G4double GetUbosonMass() { return BeamParameters::GetInstance()->GetUbosonMass(); }

private:

  void GeneratePrimaryPositron();
  void GenerateTargetPositron();
  void CreateFinalStateUboson();
  void CreateFinalStateThreeGamma(G4double);
  void CreateFinalStateTwoGamma(G4double);
  void CreateFinalStateBhaBha(G4double);
  void GenerateCalibrationGamma();

  void  LoadNPositronsHisto();
  G4int SampleNPositrons();

  void     LoadBunchTimeHisto();
  G4double SampleBunchTime();

  G4double GetGammaAngle(G4ThreeVector ,G4ThreeVector );

  G4double CS(G4double,G4double,G4double,G4double);
  G4double CS2(G4double,G4double,G4double,G4double);

  G4Event* fEvent;
  
  DetectorConstruction* fDetector;

  MCTruthManager* fMCTruthMgr;

  BeamMessenger* fBeamMessenger;
  HistoManager* fHistoManager;

  BeamPrimaryPositron fPositron;

  G4bool                fNPosHistoLoaded;
  std::vector<G4double> fNPosLowEdge; // lower edge of each used bin
  std::vector<G4double> fNPosWidth;   // width of each used bin
  std::vector<G4double> fNPosCDF;     // cumulative fraction up to and including each used bin

  G4bool                fBTimeHistoLoaded;
  std::vector<G4double> fBTimeLowEdge;
  std::vector<G4double> fBTimeWidth;
  std::vector<G4double> fBTimeCDF;


};
#endif
