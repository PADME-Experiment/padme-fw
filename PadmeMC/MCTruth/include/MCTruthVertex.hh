// --------------------------------------------------------------
// History:
//
// Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it) 2021-03-24
//
// --------------------------------------------------------------

#ifndef MCTruthVertex_h
#define MCTruthVertex_h 1

#include <vector>

#include "globals.hh"
#include "G4ThreeVector.hh"

#include "MCTruthParticle.hh"

class MCTruthVertex
{
public:

  MCTruthVertex();
  MCTruthVertex(G4String,G4ThreeVector,G4double);
  ~MCTruthVertex();

public:

  void SetProcess(G4String t) { fProcess = t; }
  G4String GetProcess() { return fProcess; }

  void SetPosition(G4ThreeVector p) { fPosition = p; }
  G4ThreeVector GetPosition() { return fPosition; }
  G4double GetPosX() { return fPosition.x(); };
  G4double GetPosY() { return fPosition.y(); };
  G4double GetPosZ() { return fPosition.z(); };

  void SetTime(G4double t) { fTime = t; };
  G4double GetTime() { return fTime; };

  // true for the vertex of a beam-background primary (filtered at output if no AtECal vertex points to it)
  void SetBackground(G4bool b) { fIsBackground = b; }
  G4bool IsBackground() { return fIsBackground; }

  // for AtECal vertices: index of the vertex the incoming particle comes from (-1 if none)
  void SetParentVertex(G4int i) { fParentVertex = i; }
  G4int GetParentVertex() { return fParentVertex; }

  G4int GetNParticlesIn() { return fParticleIn.size(); }
  MCTruthParticle* AddParticleIn(G4int,G4double,G4ThreeVector);
  MCTruthParticle* ParticleIn(G4int);

  G4int GetNParticlesOut() { return fParticleOut.size(); }
  MCTruthParticle* AddParticleOut(G4int,G4double,G4ThreeVector);
  MCTruthParticle* ParticleOut(G4int);

private:

  void Clear();
  
  G4String      fProcess;
  G4ThreeVector fPosition;
  G4double      fTime;
  G4bool        fIsBackground;
  G4int         fParentVertex;
  std::vector<MCTruthParticle*> fParticleIn;
  std::vector<MCTruthParticle*> fParticleOut;

};

#endif
