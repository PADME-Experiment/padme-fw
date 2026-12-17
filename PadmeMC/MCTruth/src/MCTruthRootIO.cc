// --------------------------------------------------------------
// History:
//
// Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it) 2021-03-12
//
// --------------------------------------------------------------

#include "MCTruthRootIO.hh"

#include <sstream>
#include <vector>

#include "G4Event.hh"
#include "G4UnitsTable.hh"
#include "G4SystemOfUnits.hh"

#include "RootIOManager.hh"

#include "TMCTruthEvent.hh"
#include "TMCVertex.hh"
#include "TMCParticle.hh"

#include "TDetectorInfo.hh"

#include "TString.h"
#include "TVector3.h"
#include "TProcessID.h"

#include "MCTruthManager.hh"
#include "MCTruthVertex.hh"
#include "MCTruthParticle.hh"

MCTruthRootIO::MCTruthRootIO() : MCVRootIO(G4String("MCTruth"))
{

  // Connect to MCTruth manager class
  fManager = MCTruthManager::GetInstance();

  // Create event object
  fEvent = new TMCTruthEvent();

  TTree::SetBranchStyle(fBranchStyle);

  fEnabled = true;

  fVerbose = 1;

  if (fVerbose) G4cout << "MCTruthRootIO: Initialized" << G4endl;

}

MCTruthRootIO::~MCTruthRootIO()
{;}

void MCTruthRootIO::Close()
{;}

void MCTruthRootIO::NewRun(G4int nRun, TFile*, TDetectorInfo*)
{

  fRunNumber = nRun;

  if (fVerbose) {
    G4cout << "MCTruthRootIO: Initializing I/O for run " << fRunNumber << G4endl;
  }

  // Create branch to hold MCTruth particles for this run
  fEventTree = RootIOManager::GetInstance()->GetEventTree();
  fMCTruthBranch = fEventTree->Branch("MCTruth", fEvent->IsA()->GetName(), &fEvent);
  fMCTruthBranch->SetAutoDelete(kFALSE);

}

void MCTruthRootIO::EndRun()
{
  if (fVerbose) G4cout << "MCTruthRootIO: Executing End-of-Run procedure" << G4endl;
}

void MCTruthRootIO::SaveEvent(const G4Event* eventG4)
{

  if (fVerbose>=2) G4cout << "MCTruthRootIO: Preparing event structure" << G4endl;

  //Save current Object count
  Int_t savedObjNumber = TProcessID::GetObjectCount();

  // Reset and fill MCTruth event structure
  fEvent->Clear();
  fEvent->SetRunNumber(fRunNumber);
  fEvent->SetEventNumber(eventG4->GetEventID());
  //printf("MCTruthRootIO - Run %d Event %d\n",fEvent->GetRunNumber(),fEvent->GetEventNumber());
  if (fManager->IsEnabled()) {
    //printf("MCTruthRootIO - Checking MCTruthManager\n");
    fEvent->SetEventWeight(fManager->GetEventWeight());

    // Vertices of beam-background primaries are written only if at least one AtECal vertex
    // points to them. Vertices are then renumbered: newIndex[v] = position in the output (-1 = dropped)
    G4int nVtx = fManager->GetNVertices();
    std::vector<G4bool> hasAtECal(nVtx,false);
    for(G4int v=0; v<nVtx; v++) {
      G4int parent = fManager->Vertex(v)->GetParentVertex();
      if (parent>=0 && parent<nVtx) hasAtECal[parent] = true;
    }
    std::vector<G4int> newIndex(nVtx,-1);
    G4int nKept = 0;
    for(G4int v=0; v<nVtx; v++) {
      if (fManager->Vertex(v)->IsBackground() && !hasAtECal[v]) continue;
      newIndex[v] = nKept++;
    }

    for(G4int v=0; v<nVtx; v++) {
      if (newIndex[v]<0) continue;
      MCTruthVertex* vtx = fManager->Vertex(v);
      TMCVertex* tvtx = fEvent->AddVertex();
      // AtECal vertex names carry the index of the parent vertex ("_VtxID_<n>_"): update it to the output numbering
      G4String process = vtx->GetProcess();
      G4int parent = vtx->GetParentVertex();
      if (parent>=0 && parent<nVtx && newIndex[parent]!=parent) {
	G4String oldTag = "_VtxID_"+std::to_string(parent)+"_";
	size_t pos = process.find(oldTag);
	if (pos != std::string::npos) process.replace(pos,oldTag.size(),"_VtxID_"+std::to_string(newIndex[parent])+"_");
      }
      tvtx->SetProcess(process);
      tvtx->SetPosition(TVector3(vtx->GetPosX(),vtx->GetPosY(),vtx->GetPosZ()));
      tvtx->SetTime(vtx->GetTime());
      //G4cout << "MCTruthRootIO - Vertex " << tvtx->GetProcess() << " Time " << tvtx->GetTime() << " Position " << vtx->GetPosition() << G4endl;
      for(G4int p=0; p<vtx->GetNParticlesIn(); p++) {
	MCTruthParticle* part = vtx->ParticleIn(p);
	TMCParticle* tpart = tvtx->AddParticleIn();
	tpart->SetPDGCode(part->GetPDGCode());
	tpart->SetEnergy(part->GetEnergy());
	tpart->SetMomentum(TVector3(part->GetMomX(),part->GetMomY(),part->GetMomZ()));
	//G4cout << "MCTruthRootIO - Particle In " << tpart->GetPDGCode() << " Energy " << tpart->GetEnergy() << " Momentum " << part->GetMomentum() << G4endl;
      }
      for(G4int p=0; p<vtx->GetNParticlesOut(); p++) {
	MCTruthParticle* part = vtx->ParticleOut(p);
	TMCParticle* tpart = tvtx->AddParticleOut();
	tpart->SetPDGCode(part->GetPDGCode());
	tpart->SetEnergy(part->GetEnergy());
	tpart->SetMomentum(TVector3(part->GetMomX(),part->GetMomY(),part->GetMomZ()));
	//G4cout << "MCTruthRootIO - Particle Out " << tpart->GetPDGCode() << " Energy " << tpart->GetEnergy() << " Momentum " << part->GetMomentum() << G4endl;
      }
    }
  }

  TProcessID::SetObjectCount(savedObjNumber);

}
