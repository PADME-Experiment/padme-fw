// BeamFileReader.cc
// --------------------------------------------------------------
// See BeamFileReader.hh for description.
// --------------------------------------------------------------

#include "BeamFileReader.hh"
#include "BeamParameters.hh"
#include "BeamBkgSampler.hh"

#include "G4SystemOfUnits.hh"
#include "G4ios.hh"
#include "Randomize.hh"

#include "TFile.h"
#include "TTree.h"
#include "TLeaf.h"
#include "TBranch.h"

#include <cstdlib>

BeamFileReader* BeamFileReader::fInstance = 0;

BeamFileReader* BeamFileReader::GetInstance()
{
  if (fInstance == 0) fInstance = new BeamFileReader();
  return fInstance;
}

// Names of the BeamBkgType components, as in the parameter files of analyzeBkgComponents.C
static const char* kBkgName[kBeamBkgNTypes] = {"beam","brem","eIoni","pulsed","collim1","collimOther"};

BeamFileReader::BeamFileReader()
 : fLoaded(false), fPOTLoaded(false), fIndex(0), fNRecycles(0),
   fBkgMode(kBkgOff), fBkgSampler(0), fNBkgFail(0)
{
  for (G4int i=0; i<kBeamBkgNTypes; i++) { fBkgComp[i] = -1; fNBkgGen[i] = 0; }
}

BeamFileReader::~BeamFileReader()
{
  if (fPOTLoaded) delete fPOTProfile;
  if (fBkgSampler) { PrintBkgSummary(); delete fBkgSampler; }
}

// Load the parameter file of the beam background components and set the active
// normalization (per-component /beam/bkg_fraction, /beam/bkg_scale from the macro)
void BeamFileReader::LoadBkgParam(G4int flag)
{
  BeamParameters* bpar = BeamParameters::GetInstance();
  G4String parFile  = bpar->GetBeamBkgParamFilename();
  const auto& overrides = bpar->GetBeamBkgNormOverrides();

  if (parFile == "") {
    G4cerr << "BeamFileReader - ERROR - /beam/bkg_param_mode is " << bpar->GetBeamBkgParamMode()
           << " but no parameter file given with /beam/bkg_param_file" << G4endl;
    exit(1);
  }
  fBkgSampler = new BeamBkgSampler();
  if (!fBkgSampler->Load(parFile)) {
    G4cerr << "BeamFileReader - ERROR - cannot load beam background parametrization " << parFile << G4endl;
    exit(1);
  }
  if (fBkgSampler->Flag() != flag) {
    G4cerr << "BeamFileReader - ERROR - parametrization " << parFile << " is for flag " << fBkgSampler->Flag()
           << " but /beam/input_file_flag is " << flag << G4endl;
    exit(1);
  }
  // brem, eIoni and pulsed are always required; collim1 and collimOther only if the
  // TTree has entries of those components (checked in LoadFile)
  G4int nMapped = 0;
  for (G4int t=1; t<kBeamBkgNTypes; t++) {
    fBkgComp[t] = fBkgSampler->Index(kBkgName[t]);
    if (fBkgComp[t] >= 0) nMapped++;
    else if (t <= kBeamBkgPulsed) {
      G4cerr << "BeamFileReader - ERROR - no component '" << kBkgName[t] << "' in " << parFile << G4endl;
      exit(1);
    }
  }
  if (nMapped != fBkgSampler->NComponents())
    G4cout << "BeamFileReader - WARNING - " << fBkgSampler->NComponents()-nMapped << " component(s) of "
           << parFile << " are not known: they are never generated" << G4endl;

  if (fBkgMode == kBkgNorm) {
    for (const auto& o : overrides) {
      if (fBkgSampler->Index(o.name) < 0) {
        G4cerr << "BeamFileReader - ERROR - unknown background component '" << o.name
               << "' in /beam/bkg_" << (o.isScale ? "scale" : "fraction") << G4endl;
        exit(1);
      }
      if (o.isScale) fBkgSampler->ScaleFraction(o.name,o.value);
      else           fBkgSampler->SetFraction(o.name,o.value);
    }
    if (fBkgSampler->TotalFraction() > 1.) {
      G4cerr << "BeamFileReader - ERROR - total background fraction " << fBkgSampler->TotalFraction()
             << " > 1" << G4endl;
      exit(1);
    }
  } else if (!overrides.empty()) {
    G4cout << "BeamFileReader - WARNING - /beam/bkg_param_mode replace: background normalization"
           << " (/beam/bkg_fraction, /beam/bkg_scale) ignored,"
           << " the component rates are those of the input TTree" << G4endl;
  }

  G4cout << "BeamFileReader - Beam background parametrization " << parFile << " loaded, mode "
         << bpar->GetBeamBkgParamMode() << G4endl;
  fBkgSampler->PrintNormalization(G4cout);
}

// Generate pos/mom of 'part' from the parametrization of component 'type'
G4bool BeamFileReader::GenerateBkg(G4int type, BeamFileParticle& part)
{
  G4double x,y,px,py,pz;
  if (!fBkgSampler->Generate(fBkgComp[type],[]{ return G4UniformRand(); },x,y,px,py,pz)) {
    if (fNBkgFail++ < 10)
      G4cout << "BeamFileReader - WARNING - generation of a " << kBkgName[type]
             << " event from the parametrization failed" << G4endl;
    return false;
  }
  part.pos = G4ThreeVector(x*mm,y*mm,0.);
  part.mom = G4ThreeVector(px*MeV,py*MeV,pz*MeV);
  part.bkgType = type;
  part.fromParam = true;
  fNBkgGen[type]++;
  return true;
}

void BeamFileReader::PrintBkgSummary() const
{
  if (!fBkgSampler) return;
  G4cout << "BeamFileReader - Events generated from the background parametrization:";
  for (G4int t=1; t<kBeamBkgNTypes; t++)
    if (fBkgComp[t] >= 0) G4cout << " " << kBkgName[t] << " " << fNBkgGen[t];
  G4cout << " (failed " << fNBkgFail << ")" << G4endl;
}

void BeamFileReader::LoadFile()
{
  BeamParameters* bpar = BeamParameters::GetInstance();

  G4String fileName = bpar->GetBeamInputFilename();
  G4String treeName = bpar->GetBeamInputTreeName();
  G4int    flag     = bpar->GetBeamInputFlag();

  G4String bkgMode = bpar->GetBeamBkgParamMode();
  if      (bkgMode == "off")     fBkgMode = kBkgOff;
  else if (bkgMode == "replace") fBkgMode = kBkgReplace;
  else if (bkgMode == "norm")    fBkgMode = kBkgNorm;
  else {
    G4cerr << "BeamFileReader - ERROR - unknown /beam/bkg_param_mode " << bkgMode << G4endl;
    exit(1);
  }
  if (fBkgMode != kBkgOff) LoadBkgParam(flag);

  if (fileName == "") {
    G4cerr << "BeamFileReader - ERROR - /beam/input_file_on is true but no file given with /beam/input_file" << G4endl;
    exit(1);
  }

  TFile* f = TFile::Open(fileName.c_str(),"READ");
  if (!f || f->IsZombie()) {
    G4cerr << "BeamFileReader - ERROR - cannot open file " << fileName << G4endl;
    exit(1);
  }
  TTree* t = (TTree*)f->Get(treeName.c_str());
  if (!t) {
    G4cerr << "BeamFileReader - ERROR - no TTree " << treeName << " in " << fileName << G4endl;
    exit(1);
  }

  Int_t    nFlag, flagColl = 0;
  Double_t p,px,py,pz,x,y,z, lossBrem, losseIoni, lossPulsed, lossColl = 0.;
  t->SetBranchStatus("*",0);
  // Variables are bound through their leaf names: in the older collimator files the
  // flagCollimator leaf sits in a branch also called "lossPulsed"
  auto bind = [t](const char* leaf, void* addr) {
    TLeaf* lf = t->GetLeaf(leaf);
    if (!lf) return false;
    lf->GetBranch()->SetStatus(1);
    lf->GetBranch()->SetAddress(addr);
    return true;
  };
  const char* req[] = {"NFlag","p","PX","PY","PZ","x","y","z","lossBrem","losseIoni","lossPulsed"};
  void* reqAddr[] = {&nFlag,&p,&px,&py,&pz,&x,&y,&z,&lossBrem,&losseIoni,&lossPulsed};
  for (G4int k=0; k<11; k++) {
    if (!bind(req[k],reqAddr[k])) {
      G4cerr << "BeamFileReader - ERROR - no branch " << req[k] << " in " << fileName << ":" << treeName << G4endl;
      exit(1);
    }
  }
  // Collimator components only if both branches are there
  const G4bool hasColl = t->GetLeaf("lossCollimator") && t->GetLeaf("flagCollimator");
  if (hasColl) { bind("lossCollimator",&lossColl); bind("flagCollimator",&flagColl); }

  Long64_t nEnt = t->GetEntries();
  fPos.clear(); fMom.clear(); fBkgType.clear();
  Long64_t nBad = 0, nSel = 0, nMixed = 0, nCollNoFlag = 0;
  Long64_t nType[kBeamBkgNTypes] = {0};
  G4double sumPBeam = 0.;
  for (Long64_t i=0; i<nEnt; i++) {
    t->GetEntry(i);
    if (nFlag != flag) continue;
    nSel++;
    // Consistency check between p and |(PX,PY,PZ)| (1e-3 relative)
    G4double pmag = sqrt(px*px+py*py+pz*pz);
    if (p > 0. && fabs(pmag-p)/p > 1.e-3) nBad++;
    // Background component of the entry
    // (collimator components first, then the others, as in analyzeBkgComponents.C)
    G4int type = kBeamBkgNone;
    if (hasColl && lossColl > 1. && flagColl == 1) type = kBeamBkgCollim1;
    else if (hasColl && lossColl > 1. && flagColl > 1) type = kBeamBkgCollimOther;
    else if (lossPulsed > 0.) type = kBeamBkgPulsed;
    else if (lossBrem > 1. && losseIoni > 1.) { type = (lossBrem >= losseIoni) ? kBeamBkgBrem : kBeamBkgEIoni; nMixed++; }
    else if (lossBrem > 1.)  type = kBeamBkgBrem;
    else if (losseIoni > 1.) type = kBeamBkgEIoni;
    if (hasColl && lossColl > 1. && flagColl < 1) nCollNoFlag++;
    nType[type]++;
    if (type == kBeamBkgNone) sumPBeam += p;
    // In norm mode background entries are generated from the parametrization only
    if (fBkgMode == kBkgNorm && type != kBeamBkgNone) continue;
    // z is the (constant) position of the scoring plane in the file frame:
    // the particle is placed on the plane through /beam/position_z
    fPos.push_back(G4ThreeVector(x*mm,y*mm,0.));
    fMom.push_back(G4ThreeVector(px*MeV,py*MeV,pz*MeV));
    fBkgType.push_back((char)type);
  }
  f->Close();
  delete f;

  if (fPos.empty()) {
    G4cerr << "BeamFileReader - ERROR - no " << (fBkgMode == kBkgNorm ? "beam (unflagged) " : "")
           << "entries with NFlag==" << flag << " in " << fileName << G4endl;
    exit(1);
  }

  G4cout << "BeamFileReader - Entries with NFlag==" << flag << ": " << nSel;
  for (G4int k=0; k<kBeamBkgNTypes; k++)
    if (hasColl || k < kBeamBkgCollim1) G4cout << " " << kBkgName[k] << " " << nType[k];
  G4cout << " (with both lossBrem>1 and losseIoni>1: " << nMixed << ")"
         << (hasColl ? "" : " - no collimator branches in the TTree") << G4endl;
  if (nCollNoFlag > 0)
    G4cout << "BeamFileReader - WARNING - " << nCollNoFlag << " entries with lossCollimator>1 but"
           << " flagCollimator<1: not counted as collimator background" << G4endl;

  // Every background component present in the TTree must be in the parameter file
  // (replace: to regenerate its entries; norm: its entries are dropped from the sample)
  if (fBkgSampler) {
    for (G4int k=kBeamBkgCollim1; k<kBeamBkgNTypes; k++) {
      if (nType[k] > 0 && fBkgComp[k] < 0) {
        G4cerr << "BeamFileReader - ERROR - the TTree has " << nType[k] << " " << kBkgName[k]
               << " entries but the parameter file " << bpar->GetBeamBkgParamFilename()
               << " has no component '" << kBkgName[k] << "'" << G4endl;
        exit(1);
      }
    }
  }

  if (fBkgSampler && nType[kBeamBkgNone] > 0) {
    G4double pMean = sumPBeam/nType[kBeamBkgNone];
    if (fabs(pMean-fBkgSampler->Energy())/fBkgSampler->Energy() > 0.01)
      G4cout << "BeamFileReader - WARNING - mean beam momentum in the TTree " << pMean
             << " MeV differs by more than 1% from the energy of the background parametrization "
             << fBkgSampler->Energy() << " MeV" << G4endl;
  }

  fIndex = (size_t)bpar->GetBeamInputFirstEntry() % fPos.size();
  fLoaded = true;

  G4cout << "BeamFileReader - Loaded " << fPos.size() << " particles with NFlag==" << flag
         << " from " << fileName << ":" << treeName
         << " (|P| vs p mismatches: " << nBad << "), start index " << fIndex << G4endl;
}

void BeamFileReader::LoadPOTFile()
{
  BeamParameters* bpar = BeamParameters::GetInstance();

  G4String fileName = bpar->GetIntensityProfileFilename();
  G4int period = bpar->GetIntensityProfilePeriod();
  G4String histoName = Form("period_%d_nPoT",period);

  if (fileName == "") {
    G4cerr << "BeamFileReader - ERROR - /beam/intensity_profile_on is true but no file given with /beam/intensity_profile_file" << G4endl;
    exit(1);
  }

  if (period < 1 || period > 36) {
    G4cerr << "BeamFileReader - ERROR - /beam/intensity_profile_on is true but no/wrong period given with /beam/intensity_profile_period : " << period << G4endl;
    exit(1);
  }
  
  TFile* f = TFile::Open(fileName.c_str(),"READ");
  if (!f || f->IsZombie()) {
    G4cerr << "BeamFileReader - ERROR - cannot open intensity profile file " << fileName << G4endl;
    exit(1);
  }

  TH1D* h = (TH1D*)f->Get(histoName.c_str());
  if (!h) {
    G4cerr << "BeamFileReader - ERROR - no TH1D in intensity profile file " << histoName << " in " << fileName << G4endl;
    exit(1);
  }
  
  if (h->GetSum() == 0) {
    G4cerr << "BeamFileReader - ERROR - no entries in intensity profile histogram " << histoName << " in " << fileName << G4endl;
    exit(1);
  }
  h->SetDirectory(nullptr);
  f->Close();
  delete f;

  fPOTProfile = h;
  fPOTLoaded = true;

  G4cout << "BeamFileReader - POT Loaded " << fPOTProfile->GetMean() << " average POTs from " << fileName << ":" << histoName << " period " << period << G4endl;
}

TH1D* BeamFileReader::GetPOTProfileHistogram(){
  if (!fPOTLoaded) {
    G4cout << "BeamFileReader Loading POT file " << G4endl;
    LoadPOTFile();
  }
  return fPOTProfile;
}


void BeamFileReader::NextTreeParticle(BeamFileParticle& part)
{
  if (fIndex >= fPos.size()) {
    fIndex = 0;
    fNRecycles++;
    G4cout << "BeamFileReader - End of sample reached, restarting from first particle (recycle #"
           << fNRecycles << ")" << G4endl;
    PrintBkgSummary();
  }

  part.pos = fPos[fIndex];
  part.mom = fMom[fIndex];
  part.bkgType = fBkgType[fIndex];
  part.fromParam = false;
  fIndex++;
}

void BeamFileReader::GetNextParticle(BeamFileParticle& part)
{
  if (!fLoaded) LoadFile();

  if (fBkgMode == kBkgNorm) {
    // Background event with probability = sum of the active fractions
    // (component chosen in proportion to its fraction), else next beam entry
    G4double tot = fBkgSampler->TotalFraction();
    G4double u = G4UniformRand();
    if (u < tot) {
      G4double s = 0.;
      for (G4int type=1; type<kBeamBkgNTypes; type++) {
        if (fBkgComp[type] < 0) continue;
        s += fBkgSampler->Fraction(fBkgComp[type]);
        if (u < s) { if (GenerateBkg(type,part)) return; break; }
      }
    }
    NextTreeParticle(part);
    return;
  }

  NextTreeParticle(part);

  // Background entry: replace it with an event of the same component from the
  // parametrization (on failure the TTree entry is kept)
  if (fBkgMode == kBkgReplace && part.bkgType != kBeamBkgNone) GenerateBkg(part.bkgType,part);
}

