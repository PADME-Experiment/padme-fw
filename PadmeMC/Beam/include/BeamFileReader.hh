// BeamFileReader.hh
// --------------------------------------------------------------
// Reads primary beam particles from an external ROOT TTree
// (branches NFlag,p,PX,PY,PZ,theta,phi,x,y,z; x,y,z in mm, p,PX,PY,PZ in MeV),
// keeps only the entries
// with the selected NFlag and serves them one by one, in the file frame
// (beam along +Z, offsets wrt the beam axis). The roto-translation to the
// PADME frame (/beam/direction, /beam/position_x,y,z) is applied in
// BeamGenerator::GeneratePrimaryPositron.
// When the end of the sample is reached it restarts from the beginning.
//
// All settings are taken from BeamParameters (set via BeamMessenger,
// /beam/input_file* commands) when the file is loaded, i.e. at the
// first generated particle.
//
// Beam background parametrization (/beam/bkg_param_mode, BeamBkgSampler.hh):
// each TTree entry is classified with its lossPulsed, lossBrem, losseIoni
// branches as
//   pulsed : lossPulsed > 0
//   brem   : lossBrem > 1  (and not pulsed; if also losseIoni > 1, the larger loss wins)
//   eIoni  : losseIoni > 1 (same rule)
//   beam   : everything else
// (the parameter files use the stricter selections, e.g. brem requires
// losseIoni==0: entries with both losses are counted and reported at load).
// If the TTree has the collimator branches (lossCollimator, flagCollimator), the
// collimator components come first, as in analyzeBkgComponents.C:
//   collim1     : lossCollimator > 1 && flagCollimator == 1
//   collimOther : lossCollimator > 1 && flagCollimator > 1
// and the classification above is applied to the other entries only.
// The parameter file must then contain the components collim1 and collimOther
// (needed only if the TTree has entries of those components).
//   replace : a background entry is replaced by an event generated from the
//             parametrization of its component, at the same place in the sequence
//   norm    : background entries are dropped from the sample; each primary is a
//             background event with probability TotalFraction() of the sampler
//             (component chosen with the active fractions), else the next beam entry
// --------------------------------------------------------------

#ifndef BeamFileReader_h
#define BeamFileReader_h 1

#include "globals.hh"
#include "G4ThreeVector.hh"
#include "TH1D.h"
#include <vector>

class BeamBkgSampler;

// Background type of a particle (BeamFileParticle::bkgType)
enum BeamBkgType { kBeamBkgNone = 0, kBeamBkgBrem = 1, kBeamBkgEIoni = 2, kBeamBkgPulsed = 3,
                   kBeamBkgCollim1 = 4, kBeamBkgCollimOther = 5, kBeamBkgNTypes = 6 };

struct BeamFileParticle
{
  G4ThreeVector pos;  // (x,y,0) offset wrt beam axis (G4 units)
  G4ThreeVector mom;  // momentum vector, beam along +Z (G4 units)
  G4int bkgType = kBeamBkgNone;   // component of the TTree entry / generated event
  G4bool fromParam = false;       // true if pos/mom were generated from the parametrization
};

class BeamFileReader
{
public:

  static BeamFileReader* GetInstance();
  ~BeamFileReader();

  // Fills 'part' with the next particle (file frame, G4 units).
  // Loads the file on first call, wraps around at end of sample.
  void GetNextParticle(BeamFileParticle& part);
  G4long GetNRecycles() const { return fNRecycles; }
  TH1D* GetPOTProfileHistogram();

  // Particles generated from the parametrization, per BeamBkgType (index 1..kBeamBkgNTypes-1)
  G4long GetNBkgGenerated(G4int type) const { return (type>0 && type<kBeamBkgNTypes) ? fNBkgGen[type] : 0; }
  void PrintBkgSummary() const;

private:

  BeamFileReader();
  void LoadFile();
  void LoadPOTFile();
  void LoadBkgParam(G4int flag);
  G4bool GenerateBkg(G4int type, BeamFileParticle& part);
  void NextTreeParticle(BeamFileParticle& part);
  static BeamFileReader* fInstance;

  G4bool fLoaded;
  G4bool fPOTLoaded;
  // File-frame values, already converted to G4 units
  std::vector<G4ThreeVector> fPos;
  std::vector<G4ThreeVector> fMom;
  std::vector<char> fBkgType;           // BeamBkgType of each kept entry
  size_t fIndex;
  G4long fNRecycles;
  TH1D* fPOTProfile;

  // Background parametrization
  enum { kBkgOff, kBkgReplace, kBkgNorm } fBkgMode;
  BeamBkgSampler* fBkgSampler;
  G4int  fBkgComp[kBeamBkgNTypes];      // sampler component index per BeamBkgType (-1: not in the file)
  G4long fNBkgGen[kBeamBkgNTypes];
  G4long fNBkgFail;
};
#endif
