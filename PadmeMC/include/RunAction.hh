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
// $Id: RunAction.hh,v 1.1.1.1 2014/01/22 15:35:03 veni Exp $
// 
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

#ifndef RunAction_h
#define RunAction_h 1

#include "G4UserRunAction.hh"
#include "globals.hh"
#include <fstream>

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

class G4Run;
class HistoManager;

class RunAction : public G4UserRunAction
{
public:
  //    RunAction(HistoManager*);
  RunAction();
  ~RunAction();

public:

  //G4Run* GenerateRun();
  void BeginOfRunAction(const G4Run*);
  void EndOfRunAction(const G4Run*);

  void EnableAutomaticRandomSeed()  { fAutomaticRandomSeed = true;  }
  void DisableAutomaticRandomSeed() { fAutomaticRandomSeed = false; }

  std::ofstream *GetOutputTextFileECalML(){return &fOutTextFileECalML;};
  std::ofstream *GetOutputTextFileHits(){return &fOutTextFileHits;};
  std::ofstream *GetOutputTextFileTruth(){return &fOutTextFileTruth;};
  std::ofstream *GetOutputTextFileECalML3D(){return &fOutTextFileECalML3D;};
  std::ofstream *GetOutputTextFileTruth3D(){return &fOutTextFileTruth3D;};

  // ML training output, set from the macro (/output/ML/...). Off by default.
  void SetML2D(G4bool b) { fML2D = b; }
  void SetML3D(G4bool b) { fML3D = b; }
  void SetML2DFileName(const G4String& n)     { fML2DFileName = n; }
  void SetML3DFileName(const G4String& n)     { fML3DFileName = n; }
  void SetML2DLabelsFileName(const G4String& n) { fML2DLabelsFileName = n; }
  void SetML3DLabelsFileName(const G4String& n) { fML3DLabelsFileName = n; }
  void SetML3DFormat(const G4String& f)       { fML3DFormat = f; }
  G4bool ML2D() { return fML2D; }
  G4bool ML3D() { return fML3D; }
  G4bool ML3DSparse() { return fML3DFormat != "dense"; }

private:

  HistoManager* fHistoManager;
  
  G4bool fAutomaticRandomSeed;

  G4double fSumEAbs, fSum2EAbs; //variable for the hystograms
  G4double fSumEGap, fSum2EGap;
  
  G4double fSumLAbs, fSum2LAbs;
  G4double fSumLGap, fSum2LGap;   
  std::ofstream fOutTextFileECalML;
  std::ofstream fOutTextFileHits;
  std::ofstream fOutTextFileTruth;
  std::ofstream fOutTextFileECalML3D;
  std::ofstream fOutTextFileTruth3D;

  G4bool   fML2D;
  G4bool   fML3D;
  G4String fML2DFileName;
  G4String fML3DFileName;
  G4String fML2DLabelsFileName;
  G4String fML3DLabelsFileName;
  G4String fML3DFormat;

};

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

#endif





