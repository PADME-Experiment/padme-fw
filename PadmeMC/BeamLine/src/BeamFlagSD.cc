#include "BeamFlagSD.hh"
#include "BeamLineGeometry.hh" // 11/12/2026
#include "G4LogicalVolume.hh"   // 11/12/2026

#include "G4UnitsTable.hh"
#include "G4HCofThisEvent.hh"
#include "G4Step.hh"
#include "G4ThreeVector.hh"
#include "G4SDManager.hh"
#include "G4ios.hh"

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

BeamFlagSD::BeamFlagSD(G4String name)
:G4VSensitiveDetector(name)
{
  G4String HCname;
  collectionName.insert(HCname="BeamFlagCollection");
}

//....Ooooo0ooooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

BeamFlagSD::~BeamFlagSD(){ }

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void BeamFlagSD::Initialize(G4HCofThisEvent* HCE)
{
  fBeamFlagCollection = new BeamFlagHitsCollection(SensitiveDetectorName,collectionName[0]); 
  static G4int HCID = -1;
  if (HCID<0) HCID = G4SDManager::GetSDMpointer()->GetCollectionID(collectionName[0]);
  HCE->AddHitsCollection(HCID,fBeamFlagCollection); 
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

G4bool BeamFlagSD::ProcessHits(G4Step* aStep, G4TouchableHistory*)
{

  G4double edep = aStep->GetTotalEnergyDeposit();
  //  if (edep==0.) return false;

  G4ThreeVector worldPosPre = aStep->GetPreStepPoint()->GetPosition();
  G4TouchableHandle touchHPre = aStep->GetPreStepPoint()->GetTouchableHandle();
  G4ThreeVector localPosPre = touchHPre->GetHistory()->GetTopTransform().TransformPoint(worldPosPre);

//  << " global " << G4BestUnit(worldPosPre,"Length")<< G4endl;
//  << " local " << G4BestUnit(localPosPre,"Length") << G4endl;
//  G4cout<<"NAME "<<touchHPre->GetVolume()->GetName()<<G4endl;

  // this way you only see primary particle there is a component coming form background that is killed here.
  // 11/12/2026 besides the primaries, optionally the secondaries born in the skins of the collimators
  // SLTB2-5, in the pulsed magnet or (14/12/2026) in the pipes of the LINAC wall (direct daughters only: their own descendants are not recorded).
  // They are written in beam_output.txt only, not in the histograms (see EventAction::AddBeamFlagHits)
  if (aStep->GetPreStepPoint()->GetStepStatus()!=fGeomBoundary) return true;
  const G4Track* track = aStep->GetTrack();
  G4int origin = -1;
  if (track->GetParentID()==0) {
    origin = 0;
  } else if (BeamLineGeometry::GetInstance()->BeamFlagSecondariesAreEnabled() && track->GetLogicalVolumeAtVertex()) {
    // 14/12/2026 codes of BeamLineGeometry::OriginCode: 2-5 skins of SLTB2-5, 6 pulsed magnet,
    // 7 BeamLineInWallPipe, 8 BeamLineInLinacPipe (7 and 8 only when their kill is disabled),
    // 18 BeamLineWallGapPipe
    G4int code = BeamLineGeometry::GetInstance()->OriginCode(track->GetLogicalVolumeAtVertex(),track->GetVertexPosition());
    if ((code >= 2 && code <= 8) || code == 18) origin = code;
  }
  if (origin >= 0) {
  //  if(aStep->GetPreStepPoint()->GetStepStatus()==fGeomBoundary){
    BeamFlagHit* newHit = new BeamFlagHit(); // MR 26/11/2026 allocate only if stored: was leaking every skipped step
    newHit->SetEnergy(edep);
    newHit->SetTrackId(aStep->GetTrack()->GetTrackID()); // MR 20/11/2026
    newHit->SetPDG(track->GetDefinition()->GetPDGEncoding()); // 11/12/2026
    newHit->SetOrigin(origin);                                // 11/12/2026
    newHit->SetTime(aStep->GetPreStepPoint()->GetGlobalTime());
    newHit->SetTrackEnergy(aStep->GetPreStepPoint()->GetTotalEnergy()); //M. Raggi 2/04/2019
    newHit->SetPDir(aStep->GetTrack()->GetMomentumDirection());  //this is post step we want the exit direction
    newHit->SetPosition(worldPosPre);
    newHit->SetLocalPosition(localPosPre);
   // std::cout<<"NAME "<<touchHPre->GetVolume()->GetName()<<std::endl;
    
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag1")  newHit->SetChannelId(1); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag2")  newHit->SetChannelId(2); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag3")  newHit->SetChannelId(3); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag4")  newHit->SetChannelId(4); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag5")  newHit->SetChannelId(5); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag6")  newHit->SetChannelId(6); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag7")  newHit->SetChannelId(7); 
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag8")  newHit->SetChannelId(8);
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag9")  newHit->SetChannelId(9);
    if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag10") newHit->SetChannelId(10); //Scoring into target support to check if the beam is hitting the target or not
    // G4cout << ">>> BeamFlagSD: Hit registered in BeamLineBeamFlag10!" << G4endl;
    
   // if(touchHPre->GetVolume()->GetName()=="BeamLineBeamFlag10")      std::cout<<"NAME "<<touchHPre->GetVolume()->GetName()<<std::endl;

    fBeamFlagCollection->insert(newHit);
  }
  return true;

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void BeamFlagSD::EndOfEvent(G4HCofThisEvent*)
{
  if (verboseLevel>0) { 
    G4int NbHits = fBeamFlagCollection->entries();
    G4cout << "\n-- BeamFlag Hits Collection: " << NbHits << " hits --" << G4endl;
    for (G4int i=0;i<NbHits;i++) (*fBeamFlagCollection)[i]->Print();
  } 
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
