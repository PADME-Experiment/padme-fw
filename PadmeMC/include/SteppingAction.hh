//
// ********************************************************************
// * License and Disclaimer                                           *
// *                                                                  *
// * The  Geant4 software  is  copyright of the Copyright Holders  of *
// * the Geant4 Collaboration.  It is provided  under  the terms  and *
// * conditions of the Geant4 Software License,  included in the file *
// * LICENSE and available at  http://cern.ch/geant4/license .  These *
// * include a list of copyright holders.                             *
// *                                                                  *
// * Neither the authors of this software system, nor their employing *
// * institutes,nor the agencies providing financial support for this *
// * work  make  any representation or  warranty, express or implied, *
// * regarding  this  software system or assume any liability for its *
// * use.  Please see the license in the file  LICENSE  and URL above *
// * for the full disclaimer and the limitation of liability.         *
// *                                                                  *
// * This  code  implementation is the result of  the  scientific and *
// * technical work of the GEANT4 collaboration.                      *
// * By using,  copying,  modifying or  distributing the software (or *
// * any work based  on the software)  you  agree  to acknowledge its *
// * use  in  resulting  scientific  publications,  and indicate your *
// * acceptance of all terms of the Geant4 Software license.          *
// ********************************************************************
//
//
// $Id: SteppingAction.hh,v 1.3 2014/04/30 08:57:38 veni Exp $
// 
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

#ifndef SteppingAction_h
#define SteppingAction_h 1

#include "G4UserSteppingAction.hh"
#include "G4ThreeVector.hh"
#include "BeamParameters.hh"

#include <unordered_map>

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
class EventAction;
class G4Track;
class G4VPhysicalVolume;
class HistoManager;
class MCTruthManager;
class SteppingAction : public G4UserSteppingAction
{
public:
  SteppingAction();
  ~SteppingAction(){};
  
  void UserSteppingAction(const G4Step*);
  double GetPhysProc()   {return ProcID;};
  void   SetPhysProc(float value);
  
  double GetPositronE()  {return BeamPartE;}; //energy of the primary after the first interaction
  double GetPrimE()      {return PrimE;};     //original energy of the primary
  double GetPositronX()  {return VertexPos[0];};
  double GetPositronY()  {return VertexPos[1];};
  double GetPositronZ()  {return VertexPos[2];};
  
  double GetGammaEnergy(){return GammaE;};
  double SetGammaAngle(G4ThreeVector GammaDir,G4ThreeVector BeamDir);
  double GetGammaAngle(){return ThetaGamma;};

  void EnableSACAnalysis()  { fEnableSACAnalysis = 1; }
  void DisableSACAnalysis() { fEnableSACAnalysis = 0; }

  void EnableECalAnalysis()  { fEnableECalAnalysis = 1; }
  void DisableECalAnalysis() { fEnableECalAnalysis = 0; }

  void EnableMMAnalysis()  { fEnableMMAnalysis = 1; } //EDM from D.Quaranta
  void DisableMMAnalysis() { fEnableMMAnalysis = 0; }

  void EnableTMMAnalysis()  { fEnableTMMAnalysis = 1; } //EDM 
  void DisableTMMAnalysis() { fEnableTMMAnalysis = 0; }


  G4ThreeVector & GetPositronMomentum(){ return PositronMomentum;  };

  // MR 26/11/2026 forget the volume classification (called at the start of each event,
  // in case the geometry is rebuilt between runs)
  void ResetVolumeCache() { fVolumeFlags.clear(); fLastVolume = 0; fLastVolumeFlags = 0; }

  // MR 27/11/2026 bremsstrahlung of the primaries in the Mylar foil of the BTF window (not in its
  // flange): sum of the energies of the eBrem photons per track ID, cleared at the start of each event
  G4double GetMylarBremK(G4int trackID) const {
    auto it = fMylarBremK.find(trackID);
    return it == fMylarBremK.end() ? 0. : it->second;
  }
  // MR 27/11/2026 same for the ionisation (eIoni): sum of the kinetic energies of the delta electrons
  // produced by the primary in the Mylar foil, i.e. the energy lost in hard (Bhabha) collisions above
  // the e- production threshold; the continuous ionisation loss below threshold is not included
  G4double GetMylarIoniK(G4int trackID) const {
    auto it = fMylarIoniK.find(trackID);
    return it == fMylarIoniK.end() ? 0. : it->second;
  }
  // 30/11/2026 kinetic energy lost by the primary in the steel of the pulsed magnet (vacuum chamber
  // "PulsedFlangeFront", 57x18 mm hole, and yoke "PulsedIron"): Ekin_pre - Ekin_post summed over its
  // steps there (continuous + discrete). It tags the vertical halo that grazes the top/bottom walls of
  // the chamber (y = +-9 mm), loses a few MeV and still reaches flag 3 at the edges of y' vs y.
  G4double GetPulsedMagLossK(G4int trackID) const {
    auto it = fPulsedMagLossK.find(trackID);
    return it == fPulsedMagLossK.end() ? 0. : it->second;
  }
  void ClearMylarBrem() { fMylarBremK.clear(); fMylarIoniK.clear(); fPulsedMagLossK.clear(); } // clears eBrem, eIoni and pulsed magnet loss


private:
  BeamParameters* bpar;
  EventAction* fEventAction;
  HistoManager *fHistoManager;
  MCTruthManager* fMCTruthManager;

  G4int fEnableSACAnalysis;
  G4int fEnableECalAnalysis;
  G4int fEnableMMAnalysis;
  G4int fEnableTMMAnalysis;

  double ProcID;
  double PositronE;
  double ElectronE;	
  double BeamPartE;
  double GammaE;
  double PrimE;
  double ThetaGamma;
  G4ThreeVector GammaDir;
  G4ThreeVector VertexPos;
  G4ThreeVector PositronMomentum;
  G4int NChild;

  G4int ClassifyTrack(G4Track* );

  // MR 26/11/2026 the volume names used in UserSteppingAction were compared as strings
  // at every step (~7% of the total CPU time in RunIV production). Each physical volume
  // is now classified once, the first time it is seen, and the flags are cached.
  enum VolumeFlag : unsigned int {
    kVolTarget        = 1u<<0, // "Target"
    kVolTargetSupport = 1u<<1, // "TargetSupport"
    kVolECal          = 1u<<2, // "ECal"
    kVolWorldPV       = 1u<<3, // "world_volume_PV"
    kVolWorld         = 1u<<4, // "World"
    kVolSACCry        = 1u<<5, // "SACCry"
    kVolKill          = 1u<<6, // BTF collimators SLTB2-5, LINAC wall and pipes: tracks killed on entry
    kVolMylarFoil     = 1u<<7, // "BeamLineMylarWindow": Mylar foil of the BTF window (MR 27/11/2026)
    kVolPulsedMag     = 1u<<8  // "PulsedFlangeFront", "PulsedIron": pulsed magnet chamber and yoke (30/11/2026)
  };
  unsigned int VolumeFlags(const G4VPhysicalVolume*);
  std::unordered_map<const G4VPhysicalVolume*,unsigned int> fVolumeFlags;
  const G4VPhysicalVolume* fLastVolume = 0;
  unsigned int fLastVolumeFlags = 0;

  std::unordered_map<G4int,G4double> fMylarBremK; // MR 27/11/2026 see GetMylarBremK
  std::unordered_map<G4int,G4double> fMylarIoniK; // MR 27/11/2026 see GetMylarIoniK
  std::unordered_map<G4int,G4double> fPulsedMagLossK; // 30/11/2026 see GetPulsedMagLossK

private:
  double fSACEnergyThr;

};

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

#endif
