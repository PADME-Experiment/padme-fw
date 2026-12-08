#ifndef DatacardManager_H
#define DatacardManager_H 1

#include "globals.hh"

#include <map>

#include "DatacardMessenger.hh"

class DatacardManager
{
public:

  virtual ~DatacardManager();
  static DatacardManager* GetInstance();

private:

  static DatacardManager* fInstance;
  DatacardMessenger* fDatacardMessenger;

protected:

  DatacardManager();

public:

  void     SetMessenger();

  G4String GetOutputFileName()             { return fOutputFileName; }
  void     SetOutputFileName(G4String val) { fOutputFileName = val;  }

  G4String GetHistoFileName()             { return fHistoFileName; }
  void     SetHistoFileName(G4String val) { fHistoFileName = val;  }

  void     SetDigiTimeSmearing(G4String det, G4double sigma, G4double stochastic);
  void     SetDigiTimeOffset(G4String det, G4double offset);
  void     LoadDigiTimeFromFile(G4String file, G4String dir);
  G4double DigiTime(G4String det, G4double t, G4double e);

private:

  G4String fOutputFileName;
  G4String fHistoFileName;

  std::map<G4String,G4double> fDigiTimeSigma;
  std::map<G4String,G4double> fDigiTimeStochastic;
  std::map<G4String,G4double> fDigiTimeOffset;

};
#endif // DatacardManager_H
