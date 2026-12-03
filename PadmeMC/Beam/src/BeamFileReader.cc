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

#include <cstdlib>

BeamFileReader* BeamFileReader::fInstance = 0;

BeamFileReader* BeamFileReader::GetInstance()
{
  if (fInstance == 0) fInstance = new BeamFileReader();
  return fInstance;
}

static const char* kBkgName[4] = {"beam","brem","eIoni","pulsed"};

BeamFileReader::BeamFileReader()
 : fLoaded(false), fPOTLoaded(false), fIndex(0), fNRecycles(0),
   fBkgMode(kBkgOff), fBkgSampler(0), fNBkgFail(0)
{
  for (G4int i=0; i<4; i++) { fBkgComp[i] = -1; fNBkgGen[i] = 0; }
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
  for (G4int t=1; t<4; t++) {
    fBkgComp[t] = fBkgSampler->Index(kBkgName[t]);
    if (fBkgComp[t] < 0) {
      G4cerr << "BeamFileReader - ERROR - no component '" << kBkgName[t] << "' in " << parFile << G4endl;
      exit(1);
    }
  }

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
    if (fBkgSampler->TotalFraction() >= 1.) {
      G4cerr << "BeamFileReader - ERROR - total background fraction " << fBkgSampler->TotalFraction()
             << " >= 1" << G4endl;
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
  for (G4int t=1; t<4; t++) G4cout << " " << kBkgName[t] << " " << fNBkgGen[t];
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

  Int_t    nFlag;
  Double_t p,px,py,pz,x,y,z, lossBrem, losseIoni, lossPulsed;
  t->SetBranchStatus("*",0);
  const char* br[] = {"NFlag","p","PX","PY","PZ","x","y","z","lossBrem","losseIoni","lossPulsed"};
  for (auto b : br) t->SetBranchStatus(b,1);
  t->SetBranchAddress("NFlag",&nFlag);
  t->SetBranchAddress("p",&p);
  t->SetBranchAddress("PX",&px);
  t->SetBranchAddress("PY",&py);
  t->SetBranchAddress("PZ",&pz);
  t->SetBranchAddress("x",&x);
  t->SetBranchAddress("y",&y);
  t->SetBranchAddress("z",&z);
  t->SetBranchAddress("lossBrem",&lossBrem);
  t->SetBranchAddress("losseIoni",&losseIoni);
  t->SetBranchAddress("lossPulsed",&lossPulsed);

  Long64_t nEnt = t->GetEntries();
  fPos.clear(); fMom.clear(); fBkgType.clear();
  Long64_t nBad = 0, nSel = 0, nMixed = 0;
  Long64_t nType[4] = {0,0,0,0};
  G4double sumPBeam = 0.;
  for (Long64_t i=0; i<nEnt; i++) {
    t->GetEntry(i);
    if (nFlag != flag) continue;
    nSel++;
    // Consistency check between p and |(PX,PY,PZ)| (1e-3 relative)
    G4double pmag = sqrt(px*px+py*py+pz*pz);
    if (p > 0. && fabs(pmag-p)/p > 1.e-3) nBad++;
    // Background component of the entry
    G4int type = kBeamBkgNone;
    if (lossPulsed > 0.) type = kBeamBkgPulsed;
    else if (lossBrem > 1. && losseIoni > 1.) { type = (lossBrem >= losseIoni) ? kBeamBkgBrem : kBeamBkgEIoni; nMixed++; }
    else if (lossBrem > 1.)  type = kBeamBkgBrem;
    else if (losseIoni > 1.) type = kBeamBkgEIoni;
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
  for (G4int k=0; k<4; k++) G4cout << " " << kBkgName[k] << " " << nType[k];
  G4cout << " (with both lossBrem>1 and losseIoni>1: " << nMixed << ")" << G4endl;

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
      for (G4int type=1; type<4; type++) {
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

