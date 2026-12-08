// BeamGenerator.cc
// --------------------------------------------------------------
// History:
//
// 2016-02-11 Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it)
//
// --------------------------------------------------------------

#include "BeamGenerator.hh"

#include "G4Event.hh"
#include "G4ParticleTable.hh"
#include "G4ParticleDefinition.hh"
#include "globals.hh"
#include "G4ios.hh"
#include "G4SystemOfUnits.hh"
#include "G4RandomDirection.hh"
#include "G4Poisson.hh"
#include "Randomize.hh"
#include "CalibTruth.hh"
//#include "TRandom3.h"

#include <algorithm>
#include <cmath>

#include "TFile.h"
#include "TH1.h"
#include "TDirectory.h"
#include "BeamMessenger.hh"
#include "HistoManager.hh"
#include "DetectorConstruction.hh"
#include "MCTruthManager.hh"


BeamGenerator::BeamGenerator(DetectorConstruction* myDC)
 :fDetector(myDC)
{

  fEvent = 0;

  // Histogram of positrons per bunch is read at the first bunch that needs it
  fNPosHistoLoaded = false;
  fBTimeHistoLoaded = false;

  // Initialize calibration run to some sensible values
  //fCalibrationRun  = false;
  //fCalibRunEnergy  = 50.*MeV;
  //fCalibRunCenterX = 14.*cm;
  //fCalibRunCenterY = 14.*cm;
  //fCalibRunRadius  =  1.*cm;

  // Default Z position of beam is 1 um before the target.
  // Can be changed with /beam/position_z datacard
  BeamParameters* bpar = BeamParameters::GetInstance();
  bpar->SetBeamCenterPosZ(fDetector->GetTargetFrontFaceZ()-1.*um);

  // Connect to BeamMessenger
  fBeamMessenger = new BeamMessenger(this);

  // Connect to Histogram manager
  fHistoManager = HistoManager::GetInstance();

  // Connect to MCTruth manager
  fMCTruthMgr = MCTruthManager::GetInstance();

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

BeamGenerator::~BeamGenerator()
{
  delete fBeamMessenger;
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void BeamGenerator::GenerateBeam(G4Event* anEvent)
{ 

  // Reset MCTruth event
  if (MCTruthManager::GetInstance()->IsEnabled()) MCTruthManager::GetInstance()->Clear();

  fEvent = anEvent;
  

  BeamParameters* bpar = BeamParameters::GetInstance();

  static int nev;
  nev++;
  if(nev%10000 == 0) std::cout << "Generating event number " << nev << std::endl;

  // Special calibration run
  CalibTruth::GetInstance()->Clear();
  if ( bpar->CalibrationRun() ) {
   // Origin of calibration beam is on back face of Target
    //bpar->SetBeamOriginPosZ(fDetector->GetTargetFrontFaceZ()+fDetector->GetTargetThickness());
    bpar->SetBeamCenterPosZ(fDetector->GetTargetFrontFaceZ()+fDetector->GetTargetThickness());
    // Uniform in 1..N (G4UniformRand is in the open interval (0,1))
    G4int npart = (G4int)(G4UniformRand()*bpar->GetCalibRunNgamma()) + 1;
    //G4cout << "---------------------------------------------------------------------------------------------------------BeamGenerator - Number of particles in event: " << npart<< G4endl;
    for(G4int ngamma=0; ngamma<npart;ngamma++){
      //G4cout << "BeamGenerator - Generating calib gamma #" << ngamma+1 << G4endl;
      GenerateCalibrationGamma();
     
    }
    return;
  }

  // Main positron beam origin is set to 1 um before the front face of the Target
  //bpar->SetBeamOriginPosZ(fDetector->GetTargetFrontFaceZ()-1.*um);

  G4int nTotPositrons = 0;
  if (bpar->NPositronsPerBunchFromHisto()) {
    // Draw the number of positrons from the input histogram (e.g. N_POT per bunch measured in one data run).
    // No Poisson spread on top: the measured distribution already contains the bunch-to-bunch fluctuations.
    nTotPositrons = SampleNPositrons();
  } else {
    nTotPositrons = bpar->GetNPositronsPerBunch();
    if (bpar->NPositronsPerBunchApplySpread()) {
      nTotPositrons = G4Poisson(nTotPositrons);
    }
  }

  G4int nUbosonDecays = bpar->GetNUbosonDecaysPerBunch();
  G4int nThreePhotonDecays = bpar->GetNThreePhotonDecaysPerBunch();
  G4int nTwoPhotonDecays = bpar->GetNTwoPhotonDecaysPerBunch();
  G4int nBhaBha          = bpar->GetNBhaBhaPerBunch(); //MR 20/05/2021
  G4int nPositrons = nTotPositrons-nUbosonDecays-nTwoPhotonDecays -nThreePhotonDecays - nBhaBha;
  if (nPositrons<0) {
    G4cout << "BeamGenerator - WARNING - Negative number of primary positrons in event. Please check your settings" << G4endl;
    // G4cout << "- Ntot " << nTotPositrons << " Npos " << nPositrons << " nUboson " << nUbosonDecays << " n3gamma " << nThreePhotonDecays<< " n2gamma " << nTwoPhotonDecays <<" NBhaBha "<<nBhaBha<<G4endl;
    nPositrons = 0;
    exit(1);
  }
  G4double decayLength = bpar->GetDecayLength();

  //********************
  //U Boson generator MC
  //********************

  for(int ib = 0; ib < nUbosonDecays; ib++) {
    // Generate primary e+ in front of Target which will decay to Uboson+gamma
    //GeneratePrimaryPositron();
    GenerateTargetPositron();

    // Generate Uboson+gamma final state
    CreateFinalStateUboson();
  }
  
  //*********************
  //Three photon events
  //*********************
  for(int iggg = 0; iggg < nThreePhotonDecays; iggg++) {
    // Generate primary e+ in front of Target which will decay to three gamma
    //GeneratePrimaryPositron();
    GenerateTargetPositron();
    // Generate gamma+gamma+gamma final state
    CreateFinalStateThreeGamma(decayLength);
  }
    
  //*********************
  //Two photon events
  //*********************
  for(int iggg = 0; iggg < nTwoPhotonDecays; iggg++) {
    // Generate primary e+ in front of Target which will decay to two gamma
    //GeneratePrimaryPositron();
    GenerateTargetPositron();
    // Generate gamma+gamma final state
    CreateFinalStateTwoGamma(decayLength);
  }

  //***********************************************
  // Generate BhaBha scattering  M. Raggi 20/05/2021
  //************************************************
  //  std::cout<<" calling BhaBha generator" <<nBhaBha<<std::endl;
  for(int iee = 0; iee<nBhaBha; iee++) {
    // std::cout<<" calling BhaBha generator" <<std::endl;
    // Generate primary e+ which will generate ee pairs
    GenerateTargetPositron();
    // Generate e+ e- final state
    CreateFinalStateBhaBha(decayLength);
  }

  //******************************************************
  //General BG generator particles on the target per event 
  //******************************************************
  fHistoManager->FillHisto(6,nPositrons);
  for(int ip = 0; ip < nPositrons; ip++) { 

    // Generate primary e+
    GeneratePrimaryPositron();
    
    // G4cout << "Positron " << fPositron.t << " " << fPositron.pos << " " << fPositron.P << " " << fPositron.dir << G4endl;

    // Create e+ primary particle with generated four-momentum
    G4PrimaryParticle* positron = new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("e+"),
							fPositron.p.x(),fPositron.p.y(),fPositron.p.z(),fPositron.E);
    // Create primary vertex at generated position/time
    G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(fPositron.pos.x(),fPositron.pos.y(),fPositron.pos.z()),fPositron.t);
    vtx->SetPrimary(positron);

    fHistoManager->FillHisto2(36,fPositron.pos.x(),fPositron.pos.y(),1.);
    fHistoManager->FillHisto(2,fPositron.E);
    fHistoManager->FillHisto(3,fPositron.t);
    fHistoManager->FillHisto(4,fPositron.t);
    fHistoManager->FillHisto(5,GetGammaAngle(G4ThreeVector(fPositron.p.x(),fPositron.p.y(),fPositron.p.z()),G4ThreeVector(0.,0.,1.)));
    // G4cout<<"ddd "<<GetGammaAngle(G4ThreeVector(fPositron.p.x(),fPositron.p.y(),fPositron.p.z()),G4ThreeVector(0.,0.,1.))<<G4endl;
    //    G4cout<<"Beam position "<<G4ThreeVector(fPositron.pos.x(),fPositron.pos.y(),fPositron.pos.z())<<G4endl;
    // Add primary vertex to event
    fEvent->AddPrimaryVertex(vtx);
  }

}

void BeamGenerator::GeneratePrimaryPositron()
{

  BeamParameters* bpar = BeamParameters::GetInstance();
  //G4cout << "Generating primary positron." << G4endl;
  // Generate a primary e+ with right time/energy/position/direction

  // Get mass of positron
  fPositron.m = G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGMass(); // Mass
  //  G4cout << "BeamGenerator - Positron mass " << fPositron.m << G4endl;

  // Assign a time using bunch time structure (if required)
  G4double parTime = 0.;
  if ( bpar->BunchTimeFromHisto() ) {
    parTime = SampleBunchTime()+bpar->GetBunchTimeHistoShift();
  } else if ( bpar->BeamApplyBunchStructure() ) {
    G4double bunchLen = bpar->GetBunchTimeLength();
    G4double ubunchLen = bpar->GetMicroBunchTimeLength();
    G4double ubunchDly = bpar->GetMicroBunchTimeDelay();
    G4double nubunch = bunchLen/(ubunchDly+ubunchLen);
    G4int ubunchNow = int(G4UniformRand()*nubunch);
    parTime = ubunchNow*(ubunchDly+ubunchLen)+G4UniformRand()*ubunchLen;
  }
  fPositron.t = parTime;
  //  G4cout << "BeamGenerator - Positron time " << fPositron.t << G4endl;

  // Set positron momentum
  fPositron.P = bpar->GetBeamMomentum();
  if ( bpar->BeamMomentumApplySpread() ) fPositron.P = G4RandGauss::shoot(fPositron.P,bpar->GetBeamMomentumSpread());
  //  G4cout << "BeamGenerator - Positron momentum " << fPositron.P << G4endl;

  // Define position and direction for center of beam
  //G4ThreeVector beam_pos = G4ThreeVector(bpar->GetBeamCenterPosX(),bpar->GetBeamCenterPosY(),bpar->GetBeamOriginPosZ());
  G4ThreeVector beam_pos = G4ThreeVector(bpar->GetBeamCenterPosX(),bpar->GetBeamCenterPosY(),bpar->GetBeamCenterPosZ());
  G4ThreeVector beam_dir = bpar->GetBeamDirection();
  beam_dir = beam_dir.unit();

  // Generate starting position of the positrons taking into account beam position and direction
  G4ThreeVector part_pos;
  if ( bpar->BeamCenterPosApplySpread() ) {
    // Generate initial particle position assuming beam generates at origin and is directed along Z
    G4double xPos = G4RandGauss::shoot(0.,bpar->GetBeamCenterPosXSpread());
    G4double yPos = G4RandGauss::shoot(0.,bpar->GetBeamCenterPosYSpread());
    G4double zPos = 0.;
    part_pos = G4ThreeVector(xPos,yPos,zPos);
    // Rotate initial position to the correct beam direction
    part_pos.rotateUz(beam_dir);
    // Finally displace to the real beam origin
    part_pos += beam_pos;    
  } else {
    // All particles originate at center of beam (no spread)
    part_pos = beam_pos;
  }
  fPositron.pos = part_pos;
  //  G4cout << "BeamGenerator - Beam postion " << beam_pos << " Positron position " << fPositron.pos << G4endl;
  
  // Add emittance around direction of beam axis
  G4ThreeVector part_dir;
  if ( bpar->BeamApplyEmittance() ) {

    // Extract theta and phi according to emittance
    // Here we could introduce a correlation with the particle position wrt the beam axis

    // Phi is uniform around the beam direction
    G4double phi   = twopi*G4UniformRand();

    // Theta is gaussian with sigma from a phi-based combination of emittance along X and Y
    G4double sigma_theta = bpar->GetBeamEmittanceX()*cos(phi)+bpar->GetBeamEmittanceX()*sin(phi);
    G4double theta = G4RandGauss::shoot(0.,sigma_theta);
    
  
    //G4cout << "BeamGenerator - positron theta: " << theta << G4endl;

    // Compute particle direction assuming beam is directed along Z (default direction)
    G4double pX = sin(theta)*cos(phi);
    G4double pY = sin(theta)*sin(phi);
    G4double pZ = cos(theta);
    part_dir = G4ThreeVector(pX,pY,pZ);

    // G4cout << "BeamGenerator - positron position: " << pX << " " << pY << G4endl;
    
    // Now rotate to the real beam direction
    part_dir.rotateUz(beam_dir);

  } else {

    // Beam direction is along the beam axis
    part_dir = beam_dir;

  }
  fPositron.dir = part_dir.unit();
  //G4cout << "BeamGenerator - Beam direction " << beam_dir
  //	 << " Positron direction " << fPositron.dir << G4endl;


  // Set positron total energy
  fPositron.E = sqrt(fPositron.P*fPositron.P+fPositron.m*fPositron.m);
  //  G4cout << "BeamGenerator - Positron energy " << fPositron.E << " " << fPositron.E-fPositron.P << G4endl;

  // Set positron momentum vector
  fPositron.p = G4ThreeVector(fPositron.P*fPositron.dir.x(),
			      fPositron.P*fPositron.dir.y(),
			      fPositron.P*fPositron.dir.z());
  //G4cout << "BeamGenerator - Positron momentum vector " << fPositron.p << G4endl;

}

void BeamGenerator::GenerateTargetPositron()
{
  // Generate a standard positron so that timing and energy are correct
  GeneratePrimaryPositron();

  BeamParameters* bpar = BeamParameters::GetInstance();

  //G4cout << "Generating target positron. bpar->GetBeamTargetPathLength() == " << bpar->GetBeamTargetPathLength() << G4endl;
  // If the beam is generated at Target front face, do nothing
  if (bpar->GetBeamTargetPathLength() == 0.) return;

  // Correct energy for mylar window crossing (to be implemented)

  // Position positron in front of Target (need distribution)
  G4double x = G4RandGauss::shoot(0.,bpar->GetBeamTargetPosXSpread());
  G4double y = G4RandGauss::shoot(0.,bpar->GetBeamTargetPosYSpread());
  G4double z = bpar->GetBeamTargetPosZ();  
  fPositron.pos = G4ThreeVector(x,y,z);

  // Define direction (need emittance distribution)
  G4double emitX = bpar->GetBeamTargetEmittanceX();
  G4double emitY = bpar->GetBeamTargetEmittanceY();
  G4double phi = twopi*G4UniformRand();
  G4double sigmaTheta = emitX*cos(phi)+emitY*sin(phi);
  G4double theta = G4RandGauss::shoot(0.,sigmaTheta);
  
  //G4cout << "BeamGenerator - target positron theta: " << theta << G4endl;
  
  // Compute direction vector
  G4double pX = sin(theta)*cos(phi);
  G4double pY = sin(theta)*sin(phi);
  G4double pZ = cos(theta);
  fPositron.dir = G4ThreeVector(pX,pY,pZ).unit();

  // Define momentum vector
  fPositron.P = sqrt(fPositron.E*fPositron.E-fPositron.m*fPositron.m);
  fPositron.p = G4ThreeVector(fPositron.P*pX,fPositron.P*pY,fPositron.P*pZ);

  // Correct positron time for path length from beam origin to Target
  fPositron.t = fPositron.t+bpar->GetBeamTargetPathLength()/(c_light*fPositron.P/fPositron.E);

}

//void BeamGenerator::CreateFinalStateUboson(G4ParticleGun* pGun)
void BeamGenerator::CreateFinalStateUboson()
{

  // Get mass of the Uboson
  G4double ubosonM = BeamParameters::GetInstance()->GetUbosonMass();
  //G4cout << "BeamGenerator - Uboson mass " << ubosonM/MeV << " MeV" << G4endl;

  //Define the process: X->Uboson+gamma

  /*
  // Choose random decay point along e+ path within Target
  // N.B. as the target is very thin, we assume that the decay point x,y coordinates and time
  // do not vary along the e+ path (can be fixed if needed)
  G4double Dx = fPositron.pos.x();
  G4double Dy = fPositron.pos.y();
  G4double Dz = fDetector->GetTargetFrontFaceZ()+G4UniformRand()*fDetector->GetTargetThickness();
  G4double Dt = fPositron.t; // Should take into account time travelled inside Target
  //  G4cout << "BeamGenerator - Vtx " << Dx << " " << Dy << " " << Dz << " T " << Dt << G4endl;
  */

  // Get theta and phi from positron direction (assume beam axis directed along Z)
  G4double theta_p = atan2(sqrt(fPositron.dir.x()*fPositron.dir.x()+fPositron.dir.y()*fPositron.dir.y()),fPositron.dir.z())*rad;
  G4double phi_p = atan2(fPositron.dir.y(),fPositron.dir.x())*rad;

  // Choose random decay point along e+ path within Target
  G4double z_decay = (fDetector->GetTargetFrontFaceZ()-fPositron.pos.z())+G4UniformRand()*fDetector->GetTargetThickness();
  G4double s_decay = z_decay/cos(theta_p);
  G4double Dx = fPositron.pos.x()+s_decay*sin(theta_p)*cos(phi_p);
  G4double Dy = fPositron.pos.y()+s_decay*sin(theta_p)*sin(phi_p);
  G4double Dz = fPositron.pos.z()+z_decay;
  G4double Dt = fPositron.t+s_decay/(c_light*fPositron.P/fPositron.E);
  //G4cout << "BeamGenerator - Decay point x and y" << Dx << " " << Dy << G4endl;
  
  // Get e+ four-momentum
  G4double pp[4];
  pp[0] = fPositron.E;     // Total energy
  pp[1] = fPositron.p.x(); // Momentum x
  pp[2] = fPositron.p.y(); // Momentum y
  pp[3] = fPositron.p.z(); // Momentum z
  //G4cout << "BeamGenerator - P(e+) " << pp[0] << " " << pp[1] << " " << pp[2] << " " << pp[3] << G4endl;

  // e- is at rest
  G4double ep[4];
  ep[0] = G4ParticleTable::GetParticleTable()->FindParticle("e-")->GetPDGMass();
  ep[1]=ep[2]=ep[3]=0.*MeV;
  //G4cout << "BeamGenerator - P(e-) " << ep[0] << " " << ep[1] << " " << ep[2] << " " << ep[3] << G4endl;

  // Compute four-momentum and mass of the virtual state e+e-
  G4double vsp[4];
  for(G4int i=0; i<4; i++) { vsp[i] = pp[i]+ep[i]; }
  G4double vsM = sqrt( vsp[0]*vsp[0]-vsp[1]*vsp[1]-vsp[2]*vsp[2]-vsp[3]*vsp[3] );
  //G4cout << "BeamGenerator - P(VS) " << vsp[0] << " " << vsp[1] << " " << vsp[2] << " " << vsp[3]
  //	 << " M(VS) " << vsM << G4endl;

  // === Compute Uboson+gamma final state in the CM ===

  //Generate a random unit vector for the Uboson decay direction
  //G4ThreeVector dir = G4RandomDirection();

  // Generate unit vector for the Uboson direction using cross section formula depending on costheta
  G4double xmin = -1;
  G4double xmax = 1;
  G4double max = CS2(xmax,G4ParticleTable::GetParticleTable()->FindParticle("e-")->GetPDGMass(),ubosonM,pp[0]);
  G4double val,xval,yval;
  
  //TRandom3 rand(0);
  G4int flag=1;
  while (flag) {
    //xval=rand.Uniform(xmin,xmax);
    xval = xmin+G4UniformRand()*(xmax-xmin);
    val = CS2(xval,G4ParticleTable::GetParticleTable()->FindParticle("e-")->GetPDGMass(),ubosonM,pp[0]);
    //yval=rand.Uniform(0,max);
    yval = G4UniformRand()*max;
    if (yval<val) flag=0;
  }
  G4double costheta = xval;
  G4double sintheta = sqrt(1-costheta*costheta);
  //double phi=rand.Uniform(0,2*M_PI);
  G4double phi = G4UniformRand()*2.*M_PI;
  G4ThreeVector dir = G4ThreeVector(sintheta*cos(phi),sintheta*sin(phi),costheta);
  //G4cout << "Cos(theta): " << costheta << G4endl;

  //G4cout << "UthetaCM: " << acos(dir.z()/sqrt(dir.x()*dir.x()+dir.y()*dir.y()+dir.z()*dir.z())) << G4endl;

  // Compute Uboson four-momentum
  G4double UpCM[4];
  UpCM[0] = (ubosonM*ubosonM+vsM*vsM)/(2.*vsM); // Uboson total energy
  G4double UP = sqrt(UpCM[0]*UpCM[0]-ubosonM*ubosonM); // Uboson momentum
  UpCM[1] = UP*dir.x();
  UpCM[2] = UP*dir.y();
  UpCM[3] = UP*dir.z();
  //G4cout << "BeamGenerator - PCM(Uboson) " << UpCM[0] << " " << UpCM[1] << " " << UpCM[2] << " " << UpCM[3] << G4endl;

  // Compute gamma four-momentum
  G4double gpCM[4];
  gpCM[0] = (-ubosonM*ubosonM+vsM*vsM)/(2.*vsM); // Gamma total energy
  gpCM[1] = -gpCM[0]*dir.x();
  gpCM[2] = -gpCM[0]*dir.y();
  gpCM[3] = -gpCM[0]*dir.z();
  //G4cout << "BeamGenerator - PCM(gamma) " << gpCM[0] << " " << gpCM[1] << " " << gpCM[2] << " " << gpCM[3] << G4endl;

  // === Boost UBoson+gamma final state to the lab ===

  G4double Up[4];
  Up[0] = ( UpCM[0]*vsp[0]+UpCM[1]*vsp[1]+UpCM[2]*vsp[2]+UpCM[3]*vsp[3] )/vsM;
  G4double UC = (UpCM[0]+Up[0])/(vsM+vsp[0]);
  Up[1] = UpCM[1]+UC*vsp[1];
  Up[2] = UpCM[2]+UC*vsp[2];
  Up[3] = UpCM[3]+UC*vsp[3];
  //G4cout << "BeamGenerator - P(Uboson) " << Up[0] << " " << Up[1] << " " << Up[2] << " " << Up[3] << G4endl;

  G4double gp[4];
  gp[0] = ( gpCM[0]*vsp[0]+gpCM[1]*vsp[1]+gpCM[2]*vsp[2]+gpCM[3]*vsp[3] )/vsM;
  G4double gC = (gpCM[0]+gp[0])/(vsM+vsp[0]);
  gp[1] = gpCM[1]+gC*vsp[1];
  gp[2] = gpCM[2]+gC*vsp[2];
  gp[3] = gpCM[3]+gC*vsp[3];
  //G4cout << "BeamGenerator - P(gamma) " << gp[0] << " " << gp[1] << " " << gp[2] << " " << gp[3] << G4endl;

  // Create UBoson primary particle with generated four-momentum (use geantino)
  G4PrimaryParticle* uboson = new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("geantino"),
						   Up[1],Up[2],Up[3],Up[0]);

  // Create gamma primary particle with generated four-momentum
  G4PrimaryParticle* gamma = new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("gamma"),
						   gp[1],gp[2],gp[3],gp[0]);

  // Compute gamma emission angle
  G4double Genergy = sqrt(gp[1]*gp[1]+gp[2]*gp[2]+gp[3]*gp[3]);
  //std::cout<<"Gamma energy: "<<Genergy<<std::endl;
  G4double Gtheta = acos(gp[3]/Genergy);
  fHistoManager->FillHisto(17,Gtheta);
  fHistoManager->FillHisto2(37,Gtheta,Genergy,1.);

  // Create primary vertex at generated position/time
  G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(Dx,Dy,Dz),Dt);
  vtx->SetPrimary(uboson);
  vtx->SetPrimary(gamma);

  // Add primary vertex to event
  fEvent->AddPrimaryVertex(vtx);

  // Store Uboson event in MCTruth
  if (fMCTruthMgr->IsEnabled()) {
    MCTruthVertex* tvtx = fMCTruthMgr->AddVertex("UBosonGamma",G4ThreeVector(Dx,Dy,Dz),Dt);
    tvtx->AddParticleIn(G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGEncoding(),fPositron.E,fPositron.p);
    tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("geantino")->GetPDGEncoding(),Up[0],G4ThreeVector(Up[1],Up[2],Up[3]));
    tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("gamma")->GetPDGEncoding(),gp[0],G4ThreeVector(gp[1],gp[2],gp[3]));
  }
  //std::cout<<"Uboson generated."<<std::endl;
}

void BeamGenerator::CreateFinalStateThreeGamma(G4double decayLength)
{

  static G4int iline = 0;

  // Get file with list of three-gamma events kinematics
  G4String file3g = BeamParameters::GetInstance()->GetThreePhotonDecaysFilename();

  std::ifstream infile;
  std::string Line = "";
  infile.open(file3g.data());
  if(!infile) {
    std::cout << "BeamGenerator::CreateFinalStateThreeGamma - ERROR - ThreeGamma file " <<  file3g << " not found" << std::endl;
    exit(1);
  }
  G4int il=0;
  while (!infile.eof() && il <= iline) {
     getline(infile,Line);
     il++;
  }
  infile.close();

  // If we did not reach EOF, generate 3 photons
  if (il == iline + 1) {

    // Get theta and phi from positron direction (assume beam axis directed along Z)
    G4double theta = atan2(sqrt(fPositron.dir.x()*fPositron.dir.x()+fPositron.dir.y()*fPositron.dir.y()),fPositron.dir.z())*rad;
    G4double phi = atan2(fPositron.dir.y(),fPositron.dir.x())*rad;

    // Choose random decay point along e+ path within Target
    G4double z_decay = (fDetector->GetTargetFrontFaceZ()-fPositron.pos.z())+G4UniformRand()*fDetector->GetTargetThickness();
    G4double s_decay = z_decay/cos(theta);
    G4double Dx = fPositron.pos.x()+s_decay*sin(theta)*cos(phi);
    G4double Dy = fPositron.pos.y()+s_decay*sin(theta)*sin(phi);
    G4double Dz = fPositron.pos.z()+z_decay;
    G4double Dt = fPositron.t+s_decay/(c_light*fPositron.P/fPositron.E);

    // Create annihilation vertex in MCTruth
    MCTruthVertex* tvtx;
    if (fMCTruthMgr->IsEnabled()) {
      if (decayLength == 0.) {
	tvtx = fMCTruthMgr->AddVertex("ThreeGamma",G4ThreeVector(Dx,Dy,Dz),Dt);
      } else {
	tvtx = fMCTruthMgr->AddVertex("ThreeGammaAnnihil",G4ThreeVector(Dx,Dy,Dz),Dt);
      }
      tvtx->AddParticleIn(G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGEncoding(),fPositron.E,fPositron.p);
    }

    if (decayLength > 0.) {
      // Displace vertex according to decay length defined by user
      G4double dispS = G4RandExponential::shoot(decayLength);
      Dx += dispS*sin(theta)*cos(phi);
      Dy += dispS*sin(theta)*sin(phi);
      Dz += dispS*cos(theta);
      Dt += dispS/c_light; // Apporoximation: need to be corrected for particle mass and beam energy
    }

    // Create primary vertex at decay point
    G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(Dx,Dy,Dz),Dt);
    
    // If decay vertex is displaced, store it in MCTruth
    if ( fMCTruthMgr->IsEnabled() & (decayLength > 0.) )
      tvtx = fMCTruthMgr->AddVertex("ThreeGammaDecay",G4ThreeVector(Dx,Dy,Dz),Dt);

    // Decode input line
    std::istringstream iss(Line);

    // Skip first three fields in the line
    G4int it;
    G4double dt1,dt2;
    iss >> it >> dt1 >> dt2;

    // Loop over the three photons
    G4double p[4]; // Vector to store four-momentum of the gamma
    for(G4int j=0; j<3; j++) {

      iss >> p[1] >> p[2] >> p[3]; // Get gamma momentum
      for(G4int k=1; k<=3; k++) { p[k] *= GeV; } // Values are given in GeV
      p[0] = sqrt(p[1]*p[1]+p[2]*p[2]+p[3]*p[3]); // Compute total energy of the gamma
     
      // Rotate gamma momentum along the direction of the primary positron
      G4ThreeVector gamma_p = G4ThreeVector(p[1],p[2],p[3]);
      gamma_p.rotateUz(fPositron.dir);

      // Create gamma primary particle with generated four-momentum
      G4PrimaryParticle* gamma =
	new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("gamma"),
			      gamma_p.x(),gamma_p.y(),gamma_p.z(),p[0]);
      vtx->SetPrimary(gamma);

      // Store gamma in MCTruth
      if (fMCTruthMgr->IsEnabled())
	tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("gamma")->GetPDGEncoding(),p[0],gamma_p);

    }

    // Add primary vertex to event
    fEvent->AddPrimaryVertex(vtx);

    // Skip to next line
    iline++;

  } else {
    G4cout << "BeamGenerator::CreateFinalStateThreeGamma - WARNING - Reached end of three-gamma decays input file" << G4endl;
  }

}

void BeamGenerator::CreateFinalStateTwoGamma(G4double decayLength)
{

  static G4int iline = 0;

  // Get file with list of two-gamma events kinematics
  G4String file2g = BeamParameters::GetInstance()->GetTwoPhotonDecaysFilename();

  std::ifstream infile;
  std::string Line = "";
  infile.open(file2g.data());
  if(!infile) {
    std::cout << "BeamGenerator::CreateFinalStateTwoGamma - ERROR - TwoGamma file " <<  file2g << " not found" << std::endl;
    exit(1);
  }
  G4int il=0;
  while (!infile.eof() && il <= iline) {
     getline(infile,Line);
     il++;
  }
  infile.close();

  // If we did not reach EOF, generate 2 photons
  if (il == iline + 1) {
 
    // Get theta and phi from positron direction (assume beam axis directed along Z)
    G4double theta = atan2(sqrt(fPositron.dir.x()*fPositron.dir.x()+fPositron.dir.y()*fPositron.dir.y()),fPositron.dir.z())*rad;
    G4double phi = atan2(fPositron.dir.y(),fPositron.dir.x())*rad;

    // Choose random decay point along e+ path within Target
    G4double z_decay = (fDetector->GetTargetFrontFaceZ()-fPositron.pos.z())+G4UniformRand()*fDetector->GetTargetThickness();
    G4double s_decay = z_decay/cos(theta);
    G4double Dx = fPositron.pos.x()+s_decay*sin(theta)*cos(phi);
    G4double Dy = fPositron.pos.y()+s_decay*sin(theta)*sin(phi);
    G4double Dz = fPositron.pos.z()+z_decay;
    G4double Dt = fPositron.t+s_decay/(c_light*fPositron.P/fPositron.E);

    // Create annihilation vertex in MCTruth
    MCTruthVertex* tvtx;
    if (fMCTruthMgr->IsEnabled()) {
      if (decayLength == 0.) {
	tvtx = fMCTruthMgr->AddVertex("TwoGamma",G4ThreeVector(Dx,Dy,Dz),Dt);
      } else {
	tvtx = fMCTruthMgr->AddVertex("TwoGammaAnnihil",G4ThreeVector(Dx,Dy,Dz),Dt);
      }
      tvtx->AddParticleIn(G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGEncoding(),fPositron.E,fPositron.p);
    }

    if (decayLength > 0.) {
      // Displace vertex according to decay length defined by user
      G4double dispS = G4RandExponential::shoot(decayLength);
      Dx += dispS*sin(theta)*cos(phi);
      Dy += dispS*sin(theta)*sin(phi);
      Dz += dispS*cos(theta);
      Dt += dispS/c_light; // Apporoximation: need to be corrected for particle mass and beam energy
    }

    // Create primary vertex at decay point
    G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(Dx,Dy,Dz),Dt);
    
    // If decay vertex is displaced, store it in MCTruth
    if ( fMCTruthMgr->IsEnabled() & (decayLength > 0.) )
      tvtx = fMCTruthMgr->AddVertex("TwoGammaDecay",G4ThreeVector(Dx,Dy,Dz),Dt);

    // Decode input line
    std::istringstream iss(Line);

    // Skip first three fields in the line
    G4int it;
    G4double dt1,dt2;
    iss >> it >> dt1 >> dt2;

    // Loop over the two photons
    G4double p[4]; // Vector to store four-momentum of the gamma
    for(G4int j=0; j<2; j++) {

      iss >> p[1] >> p[2] >> p[3]; // Get gamma momentum
      for(G4int k=1; k<=3; k++) { p[k] *= GeV; } // Values are given in GeV
      p[0] = sqrt(p[1]*p[1]+p[2]*p[2]+p[3]*p[3]); // Compute total energy of the gamma
     
      // Rotate gamma momentum along the direction of the primary positron
      G4ThreeVector gamma_p = G4ThreeVector(p[1],p[2],p[3]);
      gamma_p.rotateUz(fPositron.dir);
     
      // Create gamma primary particle with generated four-momentum
      G4PrimaryParticle* gamma =
	new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("gamma"),
			      gamma_p.x(),gamma_p.y(),gamma_p.z(),p[0]);
      vtx->SetPrimary(gamma);

      // Store gamma in MCTruth
      if (fMCTruthMgr->IsEnabled())
	tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("gamma")->GetPDGEncoding(),p[0],gamma_p);

    }

    // Add primary vertex to event
    fEvent->AddPrimaryVertex(vtx);

    // Skip to next line
    iline++;

  } else {
    G4cout << "BeamGenerator::CreateFinalStateTwoGamma - WARNING - Reached end of two-gamma decays input file" << G4endl;
  }

}

//****************************************************
// Generate BhaBha events M. Raggi 20/05/2021
//****************************************************
void BeamGenerator::CreateFinalStateBhaBha(G4double decayLength)
{

  static G4int iline = 0;

  // Get electron/positron mass
  static const G4double me = G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGMass();

  // Get file with list of two-gamma events kinematics
  G4String fileBhaBha = BeamParameters::GetInstance()->GetBhaBhaFilename();

  std::ifstream infile;
  std::string Line = "";
  infile.open(fileBhaBha.data());
  if(!infile) {
    std::cout << "BeamGenerator::CreateFinalStateBhabha - ERROR - BhaBha file " <<  fileBhaBha << " not found" << std::endl;
    exit(1);
  }
  G4int il=0;
  while (!infile.eof() && il <= iline) {
     getline(infile,Line);
     il++;
  }
  infile.close();

  // If we did not reach EOF, generate 2 photons
  if (il == iline + 1) {
 
    // Get theta and phi from positron direction (assume beam axis directed along Z)
    G4double theta = atan2(sqrt(fPositron.dir.x()*fPositron.dir.x()+fPositron.dir.y()*fPositron.dir.y()),fPositron.dir.z())*rad;
    G4double phi = atan2(fPositron.dir.y(),fPositron.dir.x())*rad;

    // Choose random decay point along e+ path within Target
    G4double z_decay = (fDetector->GetTargetFrontFaceZ()-fPositron.pos.z())+G4UniformRand()*fDetector->GetTargetThickness();
    G4double s_decay = z_decay/cos(theta);
    G4double Dx = fPositron.pos.x()+s_decay*sin(theta)*cos(phi);
    G4double Dy = fPositron.pos.y()+s_decay*sin(theta)*sin(phi);
    G4double Dz = fPositron.pos.z()+z_decay;
    G4double Dt = fPositron.t+s_decay/(c_light*fPositron.P/fPositron.E);

    // Create annihilation vertex in MCTruth
    MCTruthVertex* tvtx;
    if (fMCTruthMgr->IsEnabled()) {
      if (decayLength == 0.) {
	tvtx = fMCTruthMgr->AddVertex("Bhabha",G4ThreeVector(Dx,Dy,Dz),Dt);
      } else {
	tvtx = fMCTruthMgr->AddVertex("BhabhaAnnihil",G4ThreeVector(Dx,Dy,Dz),Dt);
      }
      tvtx->AddParticleIn(G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGEncoding(),fPositron.E,fPositron.p);
    }

    if (decayLength > 0.) {
      // Displace vertex according to decay length defined by user
      G4double dispS = G4RandExponential::shoot(decayLength);
      Dx += dispS*sin(theta)*cos(phi);
      Dy += dispS*sin(theta)*sin(phi);
      Dz += dispS*cos(theta);
      Dt += dispS/c_light; // Apporoximation: need to be corrected for particle mass and beam energy
    }

    // Create primary vertex at decay point
    G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(Dx,Dy,Dz),Dt);
       
    // If decay vertex is displaced, store it in MCTruth
    if ( fMCTruthMgr->IsEnabled() & (decayLength > 0.) )
      tvtx = fMCTruthMgr->AddVertex("BhabhaDecay",G4ThreeVector(Dx,Dy,Dz),Dt);

    // Decode input line
    std::istringstream iss(Line);

    // Skip first three fields in the line
    G4int it;
    G4double dt1,dt2;
    iss >> it >> dt1 >> dt2;

    // Loop over electron and positron
    G4double p[4]; // Vector to store four-momentum of the lepton
    for(G4int j=0; j<2; j++) {
      iss >> p[1] >> p[2] >> p[3]; // Get lepton momentum
      for(G4int k=1; k<=3; k++) { p[k] *= GeV; } // Values are given in GeV
      if(j==0){
        fHistoManager->FillHisto(78,p[1]);
        fHistoManager->FillHisto(79,p[2]);
        fHistoManager->FillHisto(80,p[3]);
        fHistoManager->FillHisto(84,(p[2]/p[3])*300);
        //std::cout<<"Positron radius " << (p[2]/p[3])*300 << std::endl;
      }
      else{
        fHistoManager->FillHisto(81,p[1]);
        fHistoManager->FillHisto(82,p[2]);
        fHistoManager->FillHisto(83,p[3]);
        fHistoManager->FillHisto(85,(p[2]/p[3])*300);
        //std::cout<<"Electron radius " << (p[2]/p[3])*300 << std::endl;
      }
      p[0] = sqrt(p[1]*p[1]+p[2]*p[2]+p[3]*p[3]+me*me); // Compute total energy of the lepton
     
      // Rotate lepton momentum along the direction of the primary positron
      G4ThreeVector lepton_p = G4ThreeVector(p[1],p[2],p[3]);
      lepton_p.rotateUz(fPositron.dir);
     
      // Create e+/- primary particles with generated four-momentum (1: positron; 0: electron)
      G4PrimaryParticle* lepton; 
      if (j==1) lepton =
		  new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("e+"),
					lepton_p.x(),lepton_p.y(),lepton_p.z(),p[0]);
      if (j==0) lepton = 
		  new G4PrimaryParticle(G4ParticleTable::GetParticleTable()->FindParticle("e-"),
					lepton_p.x(),lepton_p.y(),lepton_p.z(),p[0]);
      vtx->SetPrimary(lepton);

       // Store lepton in MCTruth
     if (fMCTruthMgr->IsEnabled()) {
        if (j==1) tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("e+")->GetPDGEncoding(),p[0],lepton_p);
        if (j==0) tvtx->AddParticleOut(G4ParticleTable::GetParticleTable()->FindParticle("e-")->GetPDGEncoding(),p[0],lepton_p);
      }

    }

    // Add primary vertex to event
    fEvent->AddPrimaryVertex(vtx);

    // Skip to next line
    iline++;

  } else {
    G4cout << "BeamGenerator::CreateFinalStateBhabha - WARNING - Reached end of Bhabha decays input file" << G4endl;
  }
}

void BeamGenerator::GenerateCalibrationGamma()
{

  BeamParameters* bpar = BeamParameters::GetInstance();

  // Create primary vertex at center of back face of target with t=0.
  // Uniform in 16-1000 ns
  G4double vT = (16. + (1000.-16.)*G4UniformRand())*ns;
  //G4cout << "Gamma time " << vT << G4endl;
  G4double vX = 0.*cm;
  G4double vY = 0.*cm;
  G4double vZ = bpar->GetBeamCenterPosZ();
  G4PrimaryVertex* vtx = new G4PrimaryVertex(G4ThreeVector(vX,vY,vZ),vT);

  // Choose a point within circle on the surface of ECal
  G4double pX = bpar->GetCalibRunCenterX();
  G4double pY = bpar->GetCalibRunCenterY();
  G4double pZ = fDetector->GetECalFrontFaceZ();
  if (bpar->GetCalibRunRadius() != 0.) {
    // Flat distribution over the ring between calib_min_radius and calib_radius
    // (calib_min_radius = 0, the default, gives the full circle)
    G4double rMin = bpar->GetCalibRunMinRadius();
    G4double rMax = bpar->GetCalibRunRadius();
    if (rMin >= rMax) {
      G4cout << "BeamGenerator - ERROR - calib_min_radius (" << rMin/cm << " cm) must be smaller than calib_radius (" << rMax/cm << " cm)" << G4endl;
      exit(1);
    }
    G4double rd = sqrt(rMin*rMin + (rMax*rMax - rMin*rMin)*G4UniformRand());
    G4double th = 2.*pi*G4UniformRand();
    pX += rd*cos(th);
    pY += rd*sin(th);
  }

  // Compute unit vector from vertex to generated point
  G4ThreeVector vp = G4ThreeVector(pX-vX,pY-vY,pZ-vZ).unit();

  // Create gamma pointing from vertex to generated point
  // Will be improved to use different particles (e.g. e+)
  G4ParticleDefinition* part = G4ParticleTable::GetParticleTable()->FindParticle("gamma");
  //G4double part_E = bpar->GetCalibRunEnergy();
  G4double part_E = 0.0;
  // Gaussian, truncated below 10 MeV (redrawn, not shifted)
  do {part_E = G4RandGauss::shoot(bpar->GetCalibRunEnergy(),bpar->GetCalibRunEnergySigma());} while(part_E < 10.*MeV);

  G4double flight = G4ThreeVector(pX-vX, pY-vY, pZ-vZ).mag();
  CalibGammaTruth t = {1, part_E, pX, pY, vT + flight/c_light};
  CalibTruth::GetInstance()->Add(t);
  
  G4PrimaryParticle* particle = new G4PrimaryParticle(part,part_E*vp.x(),part_E*vp.y(),part_E*vp.z(),part_E);
  vtx->SetPrimary(particle);
  //G4cout << "Gamma energy " << part_E << G4endl;
  //G4cout << "Gamma coordinates " << pX << " " << pY << G4endl;
  // Add primary vertex to event
  fEvent->AddPrimaryVertex(vtx);

}

G4double BeamGenerator::GetGammaAngle(G4ThreeVector gammaDir,G4ThreeVector beamDir)
{
  //G4double product=0;
  //for (int i=0; i<3; i++) product += gammaDir[i]*beamDir[i];
  //G4double theta = acos (product);// * 180.0 / 3.14159265;  //in degreees
  //  G4cout<<"product"<< product <<"Theta " <<theta<<G4endl;
  G4double angle = gammaDir.angle(beamDir)/rad;
  //  G4cout << "Mauro dice " << theta << " io dico " << angle << G4endl;
  return angle;
}

G4double BeamGenerator::CS(G4double x,G4double m_e,G4double m_U,G4double E_beam){

  G4double s=2*m_e*m_e+2*m_e*E_beam;
  G4double ret;

  ret = (s*s+m_U*m_U*m_U*m_U)/(1-x*x);
  ret = ret-(s-m_U*m_U)*(s-m_U*m_U)/2;

  return ret;

}

G4double BeamGenerator::CS2(G4double x,G4double m_e,G4double m_U,G4double E_beam){

  G4double s=2*m_e*m_e+2*m_e*E_beam;
  G4double p=(s-m_U*m_U)/2/sqrt(s);
  G4double ret;

  ret = p*p*(s*s+m_U*m_U*m_U*m_U)/(m_e*m_e+p*p*(1-x*x));
  ret = ret-(s-m_U*m_U)*(s-m_U*m_U)/2;

  return ret;

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void BeamGenerator::LoadNPositronsHisto()
{

  // Read the histogram of the number of positrons per bunch and keep its cumulative distribution.
  // Only bins with lower edge >= 0 and positive content are used. Under/overflow bins are ignored.

  BeamParameters* bpar = BeamParameters::GetInstance();
  G4String fileName  = bpar->GetNPositronsHistoFilename();
  G4String histoName = bpar->GetNPositronsHistoName();

  if (fileName == "" || histoName == "") {
    G4cerr << "BeamGenerator - ERROR - /beam/n_e+_from_histo is true but /beam/n_e+_histo_file or /beam/n_e+_histo_name is not set" << G4endl;
    exit(1);
  }

  // Opening a TFile changes gDirectory: save it (the MC output file) and restore it after reading
  TDirectory* savedDir = gDirectory;

  TFile* f = TFile::Open(fileName.data(),"READ");
  if (!f || f->IsZombie()) {
    G4cerr << "BeamGenerator - ERROR - cannot open file " << fileName << G4endl;
    exit(1);
  }
  TH1* h = dynamic_cast<TH1*>(f->Get(histoName.data()));
  if (!h) {
    G4cerr << "BeamGenerator - ERROR - no TH1 named " << histoName << " in " << fileName << G4endl;
    f->Close();
    exit(1);
  }

  fNPosLowEdge.clear();
  fNPosWidth.clear();
  fNPosCDF.clear();
  G4double sum = 0.;
  G4double sumN = 0.;
  G4double sumN2 = 0.;
  G4double skipped = 0.;
  for (G4int ib = 1; ib <= h->GetNbinsX(); ib++) {
    G4double lo = h->GetXaxis()->GetBinLowEdge(ib);
    G4double w  = h->GetXaxis()->GetBinWidth(ib);
    G4double c  = h->GetBinContent(ib);
    if (c <= 0.) continue;
    if (lo < 0.) { skipped += c; continue; }
    G4double xc = lo+0.5*w;
    sum   += c;
    sumN  += c*xc;
    sumN2 += c*xc*xc;
    fNPosLowEdge.push_back(lo);
    fNPosWidth.push_back(w);
    fNPosCDF.push_back(sum);
  }
  f->Close();
  delete f;
  if (savedDir) savedDir->cd();

  if (sum <= 0.) {
    G4cerr << "BeamGenerator - ERROR - histogram " << histoName << " in " << fileName << " has no entries at N >= 0" << G4endl;
    exit(1);
  }
  for (size_t i = 0; i < fNPosCDF.size(); i++) fNPosCDF[i] /= sum;
  fNPosCDF.back() = 1.;

  G4double mean = sumN/sum;
  G4double rms  = std::sqrt(std::max(0.,sumN2/sum-mean*mean));
  G4cout << "BeamGenerator - Number of positrons per bunch drawn from " << fileName << ":" << histoName << G4endl;
  G4cout << "BeamGenerator - " << sum << " entries in " << fNPosCDF.size() << " bins, mean " << mean << " rms " << rms
	 << " (bin centres); entries skipped at N < 0: " << skipped << G4endl;
  if (bpar->NPositronsPerBunchApplySpread())
    G4cout << "BeamGenerator - Poisson spread (/beam/n_e+_poisson_on) is not applied on top of the histogram" << G4endl;

  fNPosHistoLoaded = true;

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

G4int BeamGenerator::SampleNPositrons()
{

  // Draw a bin from the cumulative distribution, then a value uniformly inside the bin.
  // Uses the Geant4 random engine, so results follow the PADME_SEED1/PADME_SEED2 seeds.

  if (!fNPosHistoLoaded) LoadNPositronsHisto();

  G4double u = G4UniformRand();
  size_t i = std::upper_bound(fNPosCDF.begin(),fNPosCDF.end(),u)-fNPosCDF.begin();
  if (i >= fNPosCDF.size()) i = fNPosCDF.size()-1;
  G4double n = fNPosLowEdge[i]+G4UniformRand()*fNPosWidth[i];
  return (G4int)std::lround(n);

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void BeamGenerator::LoadBunchTimeHisto()
{

  BeamParameters* bpar = BeamParameters::GetInstance();
  G4String fileName  = bpar->GetBunchTimeHistoFilename();
  G4String histoName = bpar->GetBunchTimeHistoName();

  if (fileName == "" || histoName == "") {
    G4cerr << "BeamGenerator - ERROR - /beam/bunch_time_from_histo is true but /beam/bunch_time_histo_file or /beam/bunch_time_histo_name is not set" << G4endl;
    exit(1);
  }

  TDirectory* savedDir = gDirectory;

  TFile* f = TFile::Open(fileName.data(),"READ");
  if (!f || f->IsZombie()) {
    G4cerr << "BeamGenerator - ERROR - cannot open file " << fileName << G4endl;
    exit(1);
  }
  TH1* h = dynamic_cast<TH1*>(f->Get(histoName.data()));
  if (!h) {
    G4cerr << "BeamGenerator - ERROR - no TH1 named " << histoName << " in " << fileName << G4endl;
    f->Close();
    exit(1);
  }

  fBTimeLowEdge.clear();
  fBTimeWidth.clear();
  fBTimeCDF.clear();
  G4double sum = 0.;
  G4double sumT = 0.;
  G4double sumT2 = 0.;
  for (G4int ib = 1; ib <= h->GetNbinsX(); ib++) {
    G4double c = h->GetBinContent(ib);
    if (c <= 0.) continue;
    G4double lo = h->GetXaxis()->GetBinLowEdge(ib);
    G4double w  = h->GetXaxis()->GetBinWidth(ib);
    G4double tc = lo+0.5*w;
    sum   += c;
    sumT  += c*tc;
    sumT2 += c*tc*tc;
    fBTimeLowEdge.push_back(lo);
    fBTimeWidth.push_back(w);
    fBTimeCDF.push_back(sum);
  }
  f->Close();
  delete f;
  if (savedDir) savedDir->cd();

  if (sum <= 0.) {
    G4cerr << "BeamGenerator - ERROR - histogram " << histoName << " in " << fileName << " is empty" << G4endl;
    exit(1);
  }
  for (size_t i = 0; i < fBTimeCDF.size(); i++) fBTimeCDF[i] /= sum;
  fBTimeCDF.back() = 1.;

  G4double mean = sumT/sum;
  G4double rms  = std::sqrt(std::max(0.,sumT2/sum-mean*mean));
  G4cout << "BeamGenerator - Positron times drawn from " << fileName << ":" << histoName
	 << ", shifted by " << bpar->GetBunchTimeHistoShift()/ns << " ns" << G4endl;
  G4cout << "BeamGenerator - " << sum << " entries in " << fBTimeCDF.size() << " bins, range "
	 << fBTimeLowEdge.front() << " to " << fBTimeLowEdge.back()+fBTimeWidth.back()
	 << ", mean " << mean << " rms " << rms << " (histogram units, taken as ns)" << G4endl;

  fBTimeHistoLoaded = true;

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

G4double BeamGenerator::SampleBunchTime()
{

  if (!fBTimeHistoLoaded) LoadBunchTimeHisto();

  G4double u = G4UniformRand();
  size_t i = std::upper_bound(fBTimeCDF.begin(),fBTimeCDF.end(),u)-fBTimeCDF.begin();
  if (i >= fBTimeCDF.size()) i = fBTimeCDF.size()-1;
  return (fBTimeLowEdge[i]+G4UniformRand()*fBTimeWidth[i])*ns;

}
