#ifndef EventAction_h
#define EventAction_h 1

#include "G4UserEventAction.hh"
#include "ECalHit.hh"
#include "TargetHit.hh"
#include "HEPVetoHit.hh"
#include "PVetoHit.hh"
#include "EVetoHit.hh"
#include "SACHit.hh"
#include "ETagHit.hh"
#include "TPixHit.hh"  //M. Raggi 26/03/2019
#include "BeWHit.hh"  //M. Raggi 29/04/2019
#include "MylarWHit.hh"  //M. Raggi 15/03/2021
#include "BeamFlagHit.hh"  //M. Raggi 30/08/2019
#include "LeadGlassHit.hh"
#include "MMHit.hh" //EDM from D. Quaranta
#include "TMMHit.hh" //EDM
#include "DetectorConstruction.hh"
#include "ECalGeometry.hh"
#include "ETagGeometry.hh"
#include "TargetGeometry.hh"
#include "MMGeometry.hh" //EDM from D. Quaranta
#include "TMMGeometry.hh" //EDM
#include "LeadGlassGeometry.hh"
#include "BeamParameters.hh"
#include "MMDigi.hh" //EDM from D. Quaranta
#include "TMMDigi.hh" //EDM
#include <map>    // MR 20/11/2026
#include <vector> // MR 23/11/2026
#include <set>
#include <algorithm>
#include <string>
#include <fstream>

class G4Event;
class RunAction;
class HistoManager;
class SteppingAction;

class TargetDigitizer;
class PVetoDigitizer;
class EVetoDigitizer;
class HEPVetoDigitizer;
class ECalDigitizer;
class SACDigitizer;
class TPixDigitizer;
class ETagDigitizer;
class LeadGlassDigitizer; //MR
class MMDigitizer; //EDM from D.Quaranta
class TMMDigitizer; //EDM 
//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

class EventAction : public G4UserEventAction
{
  public:
  //  EventAction(RunAction*, HistoManager*);
  EventAction(RunAction*);
   ~EventAction();

  public:
  void BeginOfEventAction(const G4Event*);
  void EndOfEventAction(const G4Event*);
  
  void  AddSACHitsStep(G4double ,G4double , G4int , G4double , G4double, G4int);
  void  AddCalHitsStep(G4double ,G4double , G4int , G4double , G4double);

  SteppingAction * myStepping;

  G4int GetPrintoutfrequency() { return fPrintoutFrequency; }
  void SetPrintoutfrequency(G4int f) { fPrintoutFrequency = f; }

  // M. Raggi 23/06/2018 datacard commands
  void EnableSaveEcal()  { fEnableSaveEcal = 1; }
  void DisableSaveEcal() { fEnableSaveEcal = 0; }

  void EnableSaveSAC()  { fEnableSaveSAC = 1; }
  void DisableSaveSAC() { fEnableSaveSAC = 0; }

  void EnableSaveVeto()  { 
    fEnableSaveVeto = 1; 
    G4cout<< "saving Veto"<<G4endl;
  }
  void DisableSaveVeto() { fEnableSaveVeto = 0; }

  // Beam flags text output (beam_output.txt), controlled from datacard
  void EnableBeamOut()  { fEnableBeamOut = true; }
  void DisableBeamOut() { fEnableBeamOut = false; if (BeamOut.is_open()) BeamOut.close(); }
  G4bool IsBeamOutEnabled() { return fEnableBeamOut; }
  // 14/12/2026 flag 11: particle entering the ECal (see SteppingAction), global position
  void AddECalEntryLine(G4int trackID, G4int pdg, G4int origin, G4double E, G4double t,
                        const G4ThreeVector& mom, const G4ThreeVector& pos);
  void SetBeamOutFileName(G4String name) { if (BeamOut.is_open()) BeamOut.close(); fBeamOutFileName = name; }
  G4String GetBeamOutFileName() { return fBeamOutFileName; }

  private:

  //M. Raggi 
  G4int fEnableSaveEcal;
  G4int fEnableSaveSAC;
  G4int fEnableSaveVeto;

  void  AddECryHits(ECalHitsCollection*);
  void  FindClusters();

  void  AddTargetHits(TargetHitsCollection*);
  void  AddHEPVetoHits(HEPVetoHitsCollection*); 
  void  AddPVetoHits(PVetoHitsCollection*);
  void  AddEVetoHits(EVetoHitsCollection*);

  void  AddSACHits(SACHitsCollection*);
  void  AddETagHits(ETagHitsCollection*);
  void  AddTPixHits(TPixHitsCollection*);         //M. Raggi 26/03/2019
  void  AddBeWHits(BeWHitsCollection*);           //M. Raggi 26/03/2019
  void  AddMylarWHits(MylarWHitsCollection*);        //M. Raggi 15/03/2021
  void  AddBeamFlagHits(BeamFlagHitsCollection*); //M. Raggi 30/08/2019

  void  AddLeadGlassHits(LeadGlassHitsCollection*); //M. Raggi 02/2025
  //void  AddMMHits(G4DCofThisEvent*); //EDM from D. Quaranta
  G4double GetCharge(G4double Energia);
  //G4double GGMass();

  private:
  //MR 01/10/2026 output file for beam characteristics
  std::fstream BeamOut;
  G4bool   fEnableBeamOut;   // write beam flags text file (default: false)
  G4String fBeamOutFileName; // name (with path) of beam flags text file

  // MR 20/11/2026 flag 8 and Mylar window (flag 0) lines are buffered per track and written
  // only if the energy difference between the two is above fFlag8MylarDEThr
  // MR 23/11/2026 all flag lines are buffered per track: at end of event each track writes its
  // flag 0/8 pair first (if it passes the cut), then the other flags, each block in crossing-time order
  // MR 27/11/2026 the 0/8 pair is now written for the primaries that emitted more than fMylarBremKThr
  // of bremsstrahlung in the Mylar foil (SteppingAction::GetMylarBremK) and reach a downstream flag;
  // every line ends with event ID, track ID and kbrem (see WriteBeamOutLines)
  // MR 27/11/2026 ... and kioni (eIoni delta electrons in the Mylar foil): pair written also if kioni > fMylarIoniKThr
  struct BeamOutLine { G4double E; G4double t; std::string line; };
  std::map<G4int,BeamOutLine> fFlag8Lines;
  std::map<G4int,BeamOutLine> fMylarLines;
  std::map<G4int,std::vector<BeamOutLine> > fOtherFlagLines;
  std::map<G4int,std::pair<G4int,G4int> > fTrackPDGOrigin; // 11/12/2026 track ID -> (PDG, origin) from BeamFlagHit
  // 14/12/2026 flag 11 lines, filled during the tracking (the buffers above are cleared at the start of
  // EndOfEventAction): cleared in BeginOfEventAction, merged just before WriteBeamOutLines
  std::map<G4int,std::vector<BeamOutLine> > fECalEntryLines;
  std::map<G4int,std::pair<G4int,G4int> > fECalEntryPDGOrigin;
  //G4double fFlag8MylarDEThr; // MR 27/11/2026 replaced by fMylarBremKThr
  G4double fMylarBremKThr;
  G4double fMylarIoniKThr; // MR 27/11/2026 same for the eIoni delta electrons (kioni column)
  std::string FormatBeamOutLine(G4int flag, const G4ThreeVector& mom, G4double x, G4double y, G4double z);
  void WriteBeamOutLines(G4int eventID);

  RunAction*    fRunAct;
  HistoManager* fHistoManager;

  G4int fPrintoutFrequency;

  ECalGeometry   * Egeom; 
  TargetGeometry * Tgeom;
  BeamParameters * Bpar;

  G4bool fFirstEvent;

  // Pointers to digitizers
  TargetDigitizer*  fTargetDigitizer;
  PVetoDigitizer*   fPVetoDigitizer;
  EVetoDigitizer*   fEvetoDigitizer;
  ETagDigitizer*    fETagDigitizer;
  HEPVetoDigitizer* fHEPVetoDigitizer;
  ECalDigitizer*    fECalDigitizer;
  SACDigitizer*     fSACDigitizer;
  TPixDigitizer*    fTPixDigitizer;
  LeadGlassDigitizer*    fLeadGlassDigitizer; //MR
  MMDigitizer*   fMMDigitizer; //EDM from D. Quaranta
  TMMDigitizer*   fTMMDigitizer; //EDM 

  //che devo fare ce debbo mettere il detector?
  G4double ETotCal;
  G4double ETotLG;
  G4double EtotEVeto;
  G4double ProcID;
  G4double ECalHitT,CalEvtT,EtotFiltEvt; 
  G4double ClPosX,ClPosY;
  G4double ClTime,EClus,QClus,Theta,ClRadius,Mmiss2,ETotTra;
  G4int NcellsCl,NClusters,NTracks,NHEPVetoTracks,NPVetoTracks,NEVetoTracks,SACTracks,ETagTracks,NTarget,NBeW,NBeamFlag,NMylarW;
  G4int CalNPart;

   G4double Etrack[300];    //For spectrometer reco
   G4int    TrackCh[300];      //For spectrometer reco
   G4double TrackerLay[300];     //For spectrometer reco
   G4double TrackTime[300];
   G4double TrackZ[300];
   G4double TrackX[300];
   G4double TrackY[300];

   G4double ETarget;
   G4double TTarget;
   G4double YTarget;
   G4double XTarget;

   G4double EBeW;
   G4double TBeW;
   G4double YBeW;
   G4double XBeW;

   G4double EMylarW;
   G4double TMylarW;
   G4double YMylarW;
   G4double XMylarW;

   G4double EBeamFlag;
   G4double TBeamFlag;
   G4double YBeamFlag;
   G4double XBeamFlag;

   G4double ETotHEPVeto[300];
   G4int    HEPVetoTrackCh[300];
   G4double HEPVetoEtrack [300];
   G4double HEPVetoTrackTime[300];
   G4double HEPVetoX[300];
   G4double HEPVetoY[300];
   G4double HEPVetoTimeCl[100][10 ];
   G4double HEPVetoECl[100][10];
   G4int    HEPVetoClIndex[300];

   G4double ETotPVeto[300];
   G4double TimePVeto[300];
   G4int    PVetoTrackCh[300];
   G4double PVetoEtrack [300];
   G4double PVetoTrackTime[300];
   G4double PVetoX[300];
   G4double PVetoY[300];
   G4double PVetoTimeCl[100][10 ];
   G4double PVetoECl[100][10];
   G4int    PVetoClIndex[300];

   G4double ETotEVeto[300];
   G4int    EVetoTrackCh[300];
   G4double EVetoEtrack [300];
   G4double EVetoTrackTime[300];
   G4double EVetoX[300];
   G4double EVetoY[300];
   G4double EVetoTimeCl[100][10];
   G4double EVetoECl[100][10];
   G4int    EVetoClIndex[300];


   G4double ETotSAC[300];
   G4double SACEtrack [300];
   G4double SACTrackTime[300];
   G4double SACPType[300];
   G4double SACX[300];   
   G4double SACY[300];
   G4double SACCh[300];

  //Particles properties entering ECAL form stepping action
   G4double CalE[300];
   G4double CalTime[300];
   G4int    CalPType[300];
   G4double CalX[300];   
   G4double CalY[300];
   G4double NCalPart;

   G4double ETotETag[300];
   G4int ETagNBar[300];
   G4double ETagPType[300];
   G4double ETagEtrack [300];
   G4double ETagTrackTime[300];
   G4double ETagX[300];   
   G4double ETagY[300];

   G4double EneCl[300];
   G4double QCl[300];
   G4double TimeCl[300];
   G4double XCl[300];      //For the Ntuple
   G4double YCl[300];      //For the Ntuple
   G4double ThCl[300];     //For the Ntuple
   G4double MM2[300];      //For the Ntuple
   G4double NCellsCl[300]; //For the Ntuple

   G4double ETotCry[1000];
   G4double QTotCry[1000];
   G4double TimeCry[1000];
   G4double ETotRing[1000];

   G4double MatEtot[30][30];   
   G4double MatQtot[30][30];   
   G4double MatTstart[30][30]; 
   G4int    MatUsed[30][30];   
  

   G4int Used[1000];
   G4int UsedRing[1000];
   G4int Empty[1000];
   G4int Neig[1000];
   G4double CalEvtPosX,CalEvtPosY;
};

#endif

    
