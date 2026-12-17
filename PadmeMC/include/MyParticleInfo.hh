#ifndef MyParticleInfo_h
#define MyParticleInfo_h 1

#include "G4VUserPrimaryParticleInformation.hh"
#include "G4ThreeVector.hh"
#include "G4ios.hh"

class MyParticleInfo : public G4VUserPrimaryParticleInformation {
public:
  // isBackground = true for beam-background primaries (BeamBkgType != None): their MCTruth vertex
  // is written only if the primary, or one of its daughters, reaches the ECal (AtECal vertex)
  MyParticleInfo(G4String processID, G4ThreeVector parentMomentum, G4double parentEnergy, G4bool isBackground = false)
    : fProcessID(processID), fParentMomentum(parentMomentum), fParentEnergy(parentEnergy), fIsBackground(isBackground) {}
  virtual ~MyParticleInfo() {}
  
  // Required pure virtual method to print your data
  virtual void Print() const override {
    G4cout << "Process ID: " << fProcessID <<
      " parent P = " << fParentMomentum.x() << " " << fParentMomentum.y() << " " << fParentMomentum.z() << " E = " << fParentEnergy << G4endl;
  }

  G4String GetProcessID() const { return fProcessID; }
  G4ThreeVector GetParentMomentum() const { return fParentMomentum; }
  G4double GetParentEnergy() const { return fParentEnergy; }
  G4bool IsBackground() const { return fIsBackground; }

private:
  G4String fProcessID;
  G4ThreeVector fParentMomentum;
  G4double fParentEnergy;
  G4bool fIsBackground;
};

#endif // MyParticleInfo_h
