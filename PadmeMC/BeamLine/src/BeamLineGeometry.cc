
// BeamLineGeometry.cc
// --------------------------------------------------------------
// History:
//
// Created by Emanuele Leonardi (emanuele.leonardi@roma1.infn.it) 2016-06-10
// --------------------------------------------------------------

#include "BeamLineGeometry.hh"
#include "G4LogicalVolume.hh"
#include <cstring>

using namespace CLHEP;

BeamLineGeometry* BeamLineGeometry::fInstance = 0;

BeamLineGeometry* BeamLineGeometry::GetInstance()
{
  if ( fInstance == 0 ) { fInstance = new BeamLineGeometry(); }
  return fInstance;
}

BeamLineGeometry::BeamLineGeometry()
{
  fDetectorSetup = 10; // Default to 2019 setup

  // 11/12/2026 skin of the collimators: by default one radiation length of tungsten
  fSLTBSkinThickness = -1.;

  // By default the Be window is positioned
  fBeWindowEnable = true;
  fMylarWindowEnable = true;

  // Define name of Be and Mylar window sensitive detectors
  fBeWSensitiveDetectorName = "BeWSD";
  fMylarWSensitiveDetectorName = "MylarWSD";
  fBeamFlagEnable = true;
  fBeamFlagSecondaries = true; // 11/12/2026 secondaries from collimator skins and pulsed magnet
  fKillInWallPipe  = true;     // 14/12/2026 as before
  fKillInLinacPipe = true;     // 14/12/2026 as before
  fECalEntryFlag   = true;     // 14/12/2026 flag 11
  fECalEntryEmin   = 1.*MeV;   // 14/12/2026
  // Set Be window sensitive detector positioned
  // Define name of Be window sensitive detector
  fBeamFlag1SensitiveDetectorName = "BDSFL";
  fBeamFlag2SensitiveDetectorName = "BUSFL";
  // Default magnetic field
  fDHSTB002MagneticFieldY = -1.055*tesla;
  fDHSTB001MagneticFieldY = -1.055*tesla;

  //  fQuadMagneticFieldGrad  =  10*tesla/m;
  fQuadrupolesEnable = true;

  fBeamLineSetup=0;  //M. Raggi 06/2020
  //printf("***************************** tesla %f m %f \n ",tesla,m);
  printf("******Beam Line Geometry *********************** %f \n",fBeamLineSetup);

  // Radius of BeamPipe center
  fDHSTB002CenterRadius = 1723.*mm;

  // Z coordinate of magnet exit side (aligned with PADME Z axis)
  //  fDHSTB002ExitPosZ = -2001.*mm+400.*mm*cos(45.*deg); // Verify from drawings
  fDHSTB002ExitPosZ = -1635.00*mm; // From CAD drawings 12/04

  // Dimensions of DHSTB002 magnet
  // Angular span of the magnet
  fDHSTB002AngularSpan = 45.*deg;

  // Transversal size of the yoke
  fDHSTB002SizeX = 728.*mm;
  fDHSTB002SizeY = 670.*mm;
  fDHSTB002MinRadius = 1329.*mm;

  // Yoke has a symmetric H-shaped hole centered on beam radius
  // Y
  // ^ |-----------------------|
  // | +------+   L1    +------+
  // | |      |         |      |
  // | |      |         |      |
  // | |      |         |      |
  // | |   -  +---------+      |
  // | |   |                   |
  // | |   |L4     o         L3|
  // | |   |                   |
  // | |   -  +---------+      |
  // | |      |   L2    |      |
  // | |      |         |      |
  // | |      |         |      |
  // | +------+         +------+
  // +--------------------------->R                   
  fDHSTB002L1 = 424.*mm;
  fDHSTB002L2 = 170.*mm;
  fDHSTB002L3 = 128.*mm;
  fDHSTB002L4 =  42.*mm;

  // Dimensions of the magnetic field volume inside the magnet
  // Field is now <>0 only in the central section of the H-shaped hole (can be refined)
  fMagVolSizeX = fDHSTB002L2;
  fMagVolSizeY = fDHSTB002L4-10.*um; // Add a small tolerance to avoid overlaps
  fMagVolMinRadius = fDHSTB002CenterRadius-0.5*fMagVolSizeX;
  fMagVolMaxRadius = fDHSTB002CenterRadius+0.5*fMagVolSizeX;

  // Dimensions of the beam pipe inside the magnets DHSTB001 and DHSTB002
  // Transverse section
  fMagPipeSizeX = 59.*mm;
  fMagPipeSizeY = 40.*mm;
  fMagPipeMinRadius = fDHSTB002CenterRadius-0.5*fMagPipeSizeX;
  fMagPipeMaxRadius = fDHSTB002CenterRadius+0.5*fMagPipeSizeX;
  fMagPipeHoleSizeX = 53.*mm;
  fMagPipeHoleSizeY = 32.*mm;
  fMagPipeHoleMinRadius = fDHSTB002CenterRadius-0.5*fMagPipeHoleSizeX;
  fMagPipeHoleMaxRadius = fDHSTB002CenterRadius+0.5*fMagPipeHoleSizeX;

  // Length of the straight section inside the magnet
  fMagPipeLineLength = 1452.1*mm;

  // Straight section with flange (outside magnet yoke)
  fMagPipeStraightLength = 207.*mm;
  fMagPipeFlangeThick = 17.5*mm; // Thickness from DN63 datasheet
  fMagPipeFlangeRadius = 0.5*113.5*mm; // Diameter from DN63 datasheet
  fMagPipeFlangePosZ = 0.5*fMagPipeStraightLength-0.5*fMagPipeFlangeThick;

  // Positions and rotations of straight sections
  fMagPipeStraightFrontPosX = 0.;
  fMagPipeStraightFrontPosZ = fDHSTB002ExitPosZ+0.5*fMagPipeStraightLength;
  fMagPipeStraightFrontRotY = 0.*deg;

  fMagPipeStraightBackPosX = fDHSTB002CenterRadius*(1.-cos(fDHSTB002AngularSpan))+0.5*fMagPipeStraightLength*sin(fDHSTB002AngularSpan);
  fMagPipeStraightBackPosZ = fDHSTB002ExitPosZ-fDHSTB002CenterRadius*sin(fDHSTB002AngularSpan)-0.5*fMagPipeStraightLength*cos(fDHSTB002AngularSpan);
  fMagPipeStraightBackRotY = -(180.*deg-fDHSTB002AngularSpan);

  fMagPipeStraightSidePosX = fDHSTB002CenterRadius*(1.-cos(fDHSTB002AngularSpan))-(fMagPipeLineLength+0.5*fMagPipeStraightLength)*sin(fDHSTB002AngularSpan);
  fMagPipeStraightSidePosZ = fDHSTB002ExitPosZ-fDHSTB002CenterRadius*sin(fDHSTB002AngularSpan)+(fMagPipeLineLength+0.5*fMagPipeStraightLength)*cos(fDHSTB002AngularSpan);
  fMagPipeStraightSideRotY = fDHSTB002AngularSpan;

  // Entrance (upstream) and exit (downstream) coordinates of center of magnet pipe

  fMagPipeEnterPosX = fDHSTB002CenterRadius*(1.-cos(fDHSTB002AngularSpan))+fMagPipeStraightLength*sin(fDHSTB002AngularSpan);
  fMagPipeEnterPosY = 0.;
  fMagPipeEnterPosZ = fDHSTB002ExitPosZ-fDHSTB002CenterRadius*sin(fDHSTB002AngularSpan)-fMagPipeStraightLength*cos(fDHSTB002AngularSpan);

  fMagPipeExitPosX = 0.;
  fMagPipeExitPosY = 0.;
  fMagPipeExitPosZ = fDHSTB002ExitPosZ+fMagPipeStraightLength;

  // Properties of junction between magnet pipe and long pipe to Be window

  fBeJunctionLength = 288.*mm;
  fBeJunctionRIn = 26.5*mm;
  fBeJunctionROut = 30.0*mm;

  fBeJunctionFlangeFrontRadius = 0.5*113.5*mm; // Diameter from DN63 datasheet;
  fBeJunctionFlangeFrontThick = 17.5*mm; // Thickness from DN63 datasheet;

  fBeJunctionFlangeBackRadius = 0.5*113.5*mm; // Diameter from DN63 datasheet;
  fBeJunctionFlangeBackThick = 17.5*mm; // Thickness from DN63 datasheet;

  // Properties of long pipe to Be window

  fBePipeLength = 1664.*mm;
  fBePipeRIn = 21.0*mm;
  fBePipeROut = 24.0*mm;
  fBePipeFlangeFrontRadius = 0.5*113.5*mm; // Diameter from DN63 datasheet;
  fBePipeFlangeFrontThick = 17.5*mm; // Thickness from DN63 datasheet;
  fBePipeFlangeBackRadius = 0.5*113.5*mm; // Diameter from DN63 datasheet;
  fBePipeFlangeBackThick = 17.5*mm; // Thickness from DN63 datasheet;

  // Properties of Be thin window and its support flange
  fBeWindowRadius = 30.5*mm;
  fBeWindowThick = 250.*um;
  fBeWindowFlangeRadius = 0.5*113.5*mm;
  fBeWindowFlangeThick = 17.5*mm;//36.*mm; // was 17.5*mm (?)
  
  // Properties of Mylar thin window and its support flange Raggi 06/2020
  //verifica con foggetta tutte le misure
  fMylarWindowRadius = 30.5*mm;
  fMylarWindowThick =  0.125*mm;  //Checked wiht BTF report M. Raggi 03.21
  fWindowThickness  =  0.125*mm;  //Checked wiht BTF report M. Raggi 03.21
  fMylarWindowFlangeRadius = 0.5*113.5*mm;
  fMylarWindowFlangeThick = 17.5*mm;//36.*mm; // was 17.5*mm (?)

//  fQuadMagSizeZ = 263.*mm; // checked on drawing M. Raggi and E. Leonardi 02/03/2021
//  fQuadMagSizeZ = 290.*mm; // checked on drawing M. Raggi 25/11/2026

  // Quadrupoles QUATB001-QUATB004 (Type A) M. Raggi 27/11/2026
  //   L(mag) = 0.2951 m   I(max) = 100 A
  //   G = (8.372e-2*I + 2.3767e-2) T/m    K = (1/E[GeV])*(2.51e-2*I + 7.13e-3) m^-2
  // The field is hard-edge (uniform gradient over the full length): use the magnetic length
  fQuadMagSizeZ   = 295.1*mm;
  fQuadGradPerAmp = 8.372e-2*tesla/(m*ampere);
  fQuadGradOffset = 2.3767e-2*tesla/m;
  fQuadMaxCurrent = 100.*ampere;

  ///********M.R. Default values for RUN II ***********
  //         PADME-- DHSTB002 -- Q4 --- Q3 --|  |-- Q2----Q1-----MyW
  ///        When BTF current I is read the gradient is obtained using
  //         Quadrupoles Gradient = 8.372E-2 * I + 2.3767E-2

  fQ1MagneticFieldGrad =  2.810*tesla/m; // M.R. from L FOggetta e-mail 31/03/2021
  fQ2MagneticFieldGrad =  2.510*tesla/m;
  fQ3MagneticFieldGrad =  3.666*tesla/m; // was 3.833*tesla/m; in July Run
  fQ4MagneticFieldGrad =  3.925*tesla/m;

  ////////////////////////////////////////////////////////////////////////
  // Collimators after mylar sltb4(LR) <-- sltb3(UPDW)  <-- Mylar 
  ///////////////////////////////////////////////////////////////////////
  // November 2020 tune L. Foggetta
  // the aperture is calculated using the sum of TBXX-TBXX_M which is the maximum 
  //TB4R   26.16 TB4L   22.30          TB3 Up 26.06      TB3 Down 23.32	
  //TB4R_M 28.44 TB4L_M 24.01 	       TB3U_M 26.024	 TB3D_M   26.39    	
  //TB4Ape  2.28         1.71 = 4mm    TB4Ape  0                   3.07 = 3.07 mm

  //Front face of the box to front face of the flange M. Raggi From L. Foggetta Drawings 11/04/2019
  fQ4DistFromDHSTB002 = 380.*mm; // Checked on drawing M. Raggi and E. Leonardi 02/03/2021
  fQ1Q2Dist = 1100.*mm; //center to center quads in LINAC Checked on drawing M. Raggi and E. Leonardi 02/03/2021
  fQ3Q4Dist =  900.*mm; //center to center quads in BTF checked on drawing M. Raggi and E. Leonardi 02/03/2021

  // BEAM line 2020 geometry parameters M. Raggi 02.2021   
  fWallThickness        =  141.5*cm;   //check
  fWallPipeLen          =  251.4*cm;   //check
  fWallHoleRadius       =   30.0*cm;   //check
  fWallMylarWinDistance =  297.0*cm;   //was wrong? 
  //  fWallMylarWinDistance =  267.0*cm;   //Check 
  fDHSTB002WallDistance =  380.5*cm;   //was wrong ?
  //fDHSTB002WallDistance =  411.5*cm;   //check seem to be 4115 08/2022

  // BEAM line 2022 geometry parameters M. Raggi 08.2022 
  // Dimensions of the beam pipe inside the pulsed Magnet
  // 

  fDHSTB002ToPulsedMagnet = 6642.*mm;   //flange to flange Raggi
  fPulsedPipeSizeX =   63.*mm; //full size
  fPulsedPipeSizeY =   24.*mm; //full size
  fPulsedPipeLength= 1044.*mm;

  fPulsedPipeHoleSizeX = 57.*mm;
  fPulsedPipeHoleSizeY = 18.*mm;

  fPulsedFlangeR     =  0.5*113.5*mm;
  fPulsedFlangeThick =  17.5*mm;        
               
  //  DN 63 pipes specs  diametro interno 66 esterno 70
  f2020PipeOuterRadius  =    3.5*cm; // Using DN specs
  f2020PipeInnerRadius  =    3.3*cm; // Using DN specs

  fBTFTargetEnable = false;
  fBTFTargetThickness = 24.4*mm;
  fBTFTargetDistance  = 2370.*mm;

}

BeamLineGeometry::~BeamLineGeometry()
{}

void BeamLineGeometry::SetDetectorSetup(G4int setup)
{

  // Data updated on Nov 30, 2023, by Emanuele Leonardi and Mauro Raggi

  fDetectorSetup = setup;
  printf("******Beam Line Geometry ******** setting Setup *********** %d \n",fDetectorSetup);

  if (fDetectorSetup == 10) {

    // Year 2019
    fDHSTB002MagneticFieldY = -1.055*tesla;
    fDHSTB001MagneticFieldY = -1.055*tesla;

    fSLTB2Aperture= 1.7*mm;
    fSLTB3Aperture= 3.1*mm;
    fSLTB4Aperture= 4.0*mm;
    fSLTB5Aperture= 0.0*mm;

    fQ1MagneticFieldGrad =  2.810*tesla/m;
    fQ2MagneticFieldGrad =  2.510*tesla/m;
    fQ3MagneticFieldGrad =  3.666*tesla/m;
    fQ4MagneticFieldGrad =  3.925*tesla/m;

  } else if (fDetectorSetup == 20) {

    // Year 2020
    fDHSTB002MagneticFieldY = -1.055*tesla;
    fDHSTB001MagneticFieldY = -1.055*tesla;

    fSLTB2Aperture= 1.7*mm;
    fSLTB3Aperture= 3.1*mm;
    fSLTB4Aperture= 4.0*mm;
    fSLTB5Aperture= 0.0*mm;

    fQ1MagneticFieldGrad =  2.810*tesla/m;
    fQ2MagneticFieldGrad =  2.510*tesla/m;
    fQ3MagneticFieldGrad =  3.666*tesla/m;
    fQ4MagneticFieldGrad =  3.925*tesla/m;

  } else if (fDetectorSetup == 30) {

    // Year 2021
    fDHSTB002MagneticFieldY = -1.055*tesla;
    fDHSTB001MagneticFieldY = -1.055*tesla;

    fSLTB2Aperture= 1.7*mm;
    fSLTB3Aperture= 3.1*mm;
    fSLTB4Aperture= 4.0*mm;
    fSLTB5Aperture= 0.0*mm;

    fQ1MagneticFieldGrad =  2.810*tesla/m;
    fQ2MagneticFieldGrad =  2.510*tesla/m;
    fQ3MagneticFieldGrad =  3.666*tesla/m;
    fQ4MagneticFieldGrad =  3.925*tesla/m;

  } else if (fDetectorSetup == 40) {
    // Year 2022
    // Assume default energy of 282.8 MeV (CM = 17 MeV)
    // Change it with datacards if using a different energy
    fDHSTB002MagneticFieldY = -0.5308*tesla;
    fDHSTB001MagneticFieldY = -0.5308*tesla;

    fSLTB2Aperture= 1.74*mm;  //Horizontal
    fSLTB3Aperture= 4.2*mm;   //Vertical
    fSLTB4Aperture= 1.9*mm;   //Horizontal
    fSLTB5Aperture= 10.0*mm;

    fQ1MagneticFieldGrad =  1.771*tesla/m;
    fQ2MagneticFieldGrad =  1.490*tesla/m;
    fQ3MagneticFieldGrad =  1.881*tesla/m;
    fQ4MagneticFieldGrad =  2.112*tesla/m;
  } else if (fDetectorSetup == 50) {
    // Year 2025
    // Assume default energy of 282.8 MeV (CM = 17 MeV)
    // Change it with datacards if using a different energy check currents for 2025
    fDHSTB002MagneticFieldY = -0.5308*tesla;
    fDHSTB001MagneticFieldY = -0.5308*tesla;

    fSLTB2Aperture= 2.0*mm;   //MR 16/06/2026
    fSLTB3Aperture= 1.35*mm;  //MR 16/06/2026
    fSLTB4Aperture= 1.0*mm;   //MR 16/06/2026
    fSLTB5Aperture= 30.0*mm;  //MR 2/09/2026 Clara logbook MR

    fQ1MagneticFieldGrad =  2.771*tesla/m;  //MR 16/06/2026  conversion formula  B=0.08372*I+0.02376
    fQ2MagneticFieldGrad =  1.690*tesla/m;  //MR 16/06/2026
    fQ3MagneticFieldGrad =  2.372*tesla/m;  //MR 16/06/2026
    fQ4MagneticFieldGrad =  2.828*tesla/m;  //MR 16/06/2026

  }

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
// 14/12/2026 origin code of a production vertex, see BeamLineGeometry.hh. Logical volume names
// as built in BeamLineStructure and in the PADME detectors (setups 40/50).
G4int BeamLineGeometry::OriginCodeFromName(const G4String& n)
{
  auto starts = [&n](const char* p) { return n.compare(0,strlen(p),p) == 0; };
  if (n == "BeamSLTB2SkinLogic") return 2;
  if (n == "BeamSLTB3SkinLogic") return 3;
  if (n == "BeamSLTB4SkinLogic") return 4;
  if (n == "BeamSLTB5SkinLogic") return 5;
  if (n == "logicalStraightPulsedPipe" || n == "logicalPulsedIron") return 6;
  if (n == "logicalInWallPipe") return 7;
  if (n == "logicalInLinacPipe") return 8;
  if (n == "logicLinacWall") return 9;
  if (n == "logicalDHSTB002toWallPipe") return 10;
  if (n == "logicalWallGapPipe") return 18; // 14/12/2026 gap pipe between DHSTB002toWallPipe and the wall
  if (n == "logicalDHSTB002" || n == "logicalBeamPipeIn" || n == "logicalBeamPipeOut") return 11;
  if (n == "logicalStraightPipe" || n == "logicalMagVol") return -1; // DHSTB001 or DHSTB002: by position
  if (n == "logicalDHSTB001" || n == "logicalBeamPipe" || n == "logicalDHSTB001_Pipe") return 12;
  if (starts("logicalMylarWin")) return 13;
  if (starts("logicQ") || n == "logicSupport" || n == "logicCollSupport") return 14;
  if (starts("logicalBeamFlag")) return 15;
  if (n == "logicalSLTB2" || n == "logicalSLTB3" || n == "logicalSLTB4" || n == "logicalSLTB5") return 16;
  if (n == "VCCP" || n == "CPZFlangeFill" || starts("DN60") || n == "JunPipe" || n == "JunFlange") return 17;
  if (starts("Target")) return 20;
  if (starts("Camera") || starts("PHCap") || starts("TPPH") || starts("ChamberECalWindow")) return 21;
  if (starts("Yoke") || starts("Coil") || n == "Slab" || n == "Neoprene") return 22;
  if (n == "MMLogic" || n == "TMMLogic" || n == "MMDrift" || n == "TMMDrift" || n == "CarbonVolume" ||
      n == "MeshVolume" || starts("Faraday") || starts("FR4") || n == "KaptonVolume" || n == "NomexVolume" ||
      n == "XReadoutVolume" || n == "YReadoutVolume" || n == "MylarClosingVolume" || n == "AluFrameVolume" ||
      n == "CuFrameVolume" || starts("solidLateral")) return 23;
  if (starts("ECal")) return 24;
  // LeadGlass at the end of the line (LeadGlassBlock: "PbGl" envelope, "PbGlBlock", "LightGuide", "SteelSlab", "MuMetal")
  if (starts("PbGl") || n == "LightGuide" || n == "SteelSlab" || n == "MuMetal") return 27;
  if (starts("PVeto") || starts("EVeto") || starts("HEPVeto") || starts("SAC") || starts("ETag") ||
      starts("LeadGlass") || starts("TPix")) return 25;
  if (n == "world_volume") return 26;
  return 1;
}

G4int BeamLineGeometry::OriginCode(const G4LogicalVolume* lv, const G4ThreeVector& vertex)
{
  if (!lv) return 1;
  G4int code;
  auto it = fOriginCache.find(lv);
  if (it != fOriginCache.end()) {
    code = it->second;
  } else {
    code = OriginCodeFromName(lv->GetName());
    fOriginCache[lv] = code;
  }
  // flanges and field volumes shared by the two dipoles: DHSTB001 is upstream of the Mylar window
  // (x > 7 m in setups 40/50), DHSTB002 next to the PADME chamber (x < 1.5 m)
  if (code == -1) code = (vertex.x() > 4.*m) ? 12 : 11;
  return code;
}
