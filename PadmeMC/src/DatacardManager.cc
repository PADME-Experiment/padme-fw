#include "DatacardManager.hh"

#include "Randomize.hh"
#include "G4SystemOfUnits.hh"

#include <cmath>

#include "TFile.h"
#include "TH1.h"
#include "TDirectory.h"

DatacardManager* DatacardManager::fInstance = 0;

DatacardManager::DatacardManager():fOutputFileName("MCData.root"),fHistoFileName("UBTF.root")
{}

DatacardManager::~DatacardManager()
{
  delete fDatacardMessenger;
}

DatacardManager* DatacardManager::GetInstance()
{
  if ( fInstance == 0 ) { fInstance = new DatacardManager(); }
  return fInstance;
}

void DatacardManager::SetMessenger()
{
  fDatacardMessenger = new DatacardMessenger(this);
}

void DatacardManager::SetDigiTimeSmearing(G4String det, G4double sigma, G4double stochastic)
{
  fDigiTimeSigma[det] = sigma;
  fDigiTimeStochastic[det] = stochastic;
  G4cout << "DatacardManager - " << det << " digi time smearing: " << sigma << " ns (+) "
	 << stochastic << " ns/sqrt(E/MeV)" << G4endl;
}

void DatacardManager::SetDigiTimeOffset(G4String det, G4double offset)
{
  fDigiTimeOffset[det] = offset;
  G4cout << "DatacardManager - " << det << " digi time offset: " << offset << " ns" << G4endl;
}

G4double DatacardManager::DigiTime(G4String det, G4double t, G4double e)
{
  std::map<G4String,G4double>::const_iterator io = fDigiTimeOffset.find(det);
  if (io != fDigiTimeOffset.end()) t += io->second;
  G4double var = 0.;
  std::map<G4String,G4double>::const_iterator is = fDigiTimeSigma.find(det);
  if (is != fDigiTimeSigma.end()) var += is->second*is->second;
  std::map<G4String,G4double>::const_iterator ic = fDigiTimeStochastic.find(det);
  if (ic != fDigiTimeStochastic.end() && e > 0.) var += ic->second*ic->second/(e/MeV);
  if (var > 0.) t = G4RandGauss::shoot(t,std::sqrt(var));
  return t;
}

void DatacardManager::LoadDigiTimeFromFile(G4String file, G4String dir)
{
  TDirectory* savedDir = gDirectory;
  TFile* f = TFile::Open(file.data(),"READ");
  if (!f || f->IsZombie()) {
    G4cerr << "DatacardManager - ERROR - cannot open file " << file << G4endl;
    exit(1);
  }
  TH1* hs = dynamic_cast<TH1*>(f->Get((dir+"/DigiTimeSmearing").data()));
  TH1* ho = dynamic_cast<TH1*>(f->Get((dir+"/DigiTimeOffset").data()));
  if (!hs || !ho) {
    G4cerr << "DatacardManager - ERROR - no DigiTimeSmearing/DigiTimeOffset in " << file << ":" << dir << G4endl;
    f->Close();
    exit(1);
  }
  G4cout << "DatacardManager - digi time settings from " << file << ":" << dir << G4endl;
  for (G4int ib = 1; ib <= hs->GetNbinsX(); ib++) {
    G4String det = hs->GetXaxis()->GetBinLabel(ib);
    if (det == "") continue;
    SetDigiTimeSmearing(det,hs->GetBinContent(ib)*ns,0.);
  }
  for (G4int ib = 1; ib <= ho->GetNbinsX(); ib++) {
    G4String det = ho->GetXaxis()->GetBinLabel(ib);
    if (det == "") continue;
    SetDigiTimeOffset(det,ho->GetBinContent(ib)*ns);
  }
  f->Close();
  delete f;
  if (savedDir) savedDir->cd();
}
