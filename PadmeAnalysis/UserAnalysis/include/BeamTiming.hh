#ifndef BeamTiming_h
#define BeamTiming_h 1

#include "PadmeVAnalyser.hh"

#include <map>
#include <set>
#include <string>
#include <vector>

class TFile;
class TDirectory;
class TH1D;
class TH2F;
class TProfile;
class TTree;
class TRecoVClusCollection;
class TRecoVObject;

namespace bt {

  enum Det { kSAC = 0, kPVeto, kEVeto, kHEPVeto, kECal, kNDet };
  extern const char* kDetName[kNDet];
  extern const char* kDetEnvName[kNDet];

  struct Cluster {
    int    det;
    int    ch;
    double t;
    double e;
    double x;
    double y;
    int    nHits;
  };

  struct GGEntry {
    int   run;
    long long event;
    float nPOT;
    int   nPair;
    float e1, e2, t1, t2, x1, y1, x2, y2;
    int   ch1, ch2;

    std::vector<float> dtSAC, eSAC;  std::vector<int> chSAC;
    std::vector<float> dtPV,  ePV;   std::vector<int> chPV;
    std::vector<float> dtEV,  eEV;   std::vector<int> chEV;
    std::vector<float> dtHEP, eHEP;  std::vector<int> chHEP;
    std::vector<float> dtEC,  eEC,  xEC, yEC;
    void ClearVectors();
  };

  struct RunHists {
    int run = 0;
    TDirectory* dir = nullptr;
    TH1D* counters = nullptr;
    TH1D* nPOT = nullptr;
    TH1D* tClus[kNDet] = {};
    TH2F* tVsChunk[kNDet] = {};
    TH2F* tVsCh[kNDet] = {};
    TH1D* tSACinner = nullptr;
    TH1D* tSACouter = nullptr;
    TH1D* hitFirst[kNDet] = {};
    TH1D* hitLast[kNDet] = {};
    TH1D* nClus[kNDet] = {};
    TH1D* eClus[kNDet] = {};
    TH1D* nHitsClus[kNDet] = {};
    TProfile* nClusVsNPoT[kNDet] = {};
    TH1D* hitDt[kNDet] = {};
    TH2F* hitDtVsCh[kNDet] = {};
    TH2F* sacHitEVsCh = nullptr;
    TH2F* sacXY = nullptr;
    TH1D* sacECentre = nullptr;
    TH1D* sacERing = nullptr;
    TH1D* sacEOuter = nullptr;
    TH1D* dtGG = nullptr;
    TH2F* dtGGvsEsum = nullptr;
    TH2F* dtECalPV = nullptr;
    TH2F* dtECalHEP = nullptr;
    TH2F* dtSACPV = nullptr;
    TH2F* dtSACEV = nullptr;
    TH2F* dtSACHEP = nullptr;
    TTree* gg = nullptr;
    long long nEvents = 0;

    bool isMC = false;
    bool haveGoodList = false;
    long long chunkSize = 3000;
    std::set<long long> goodChunks;
  };

}

class BeamTiming : public PadmeVAnalyser
{
public:
  BeamTiming(const char* s, int valid, int verb);
  BeamTiming(const char* s);
  ~BeamTiming();

  Bool_t InitHistos();
  Bool_t Process();
  Bool_t Finalize();

private:
  void ReadConfig();
  bt::RunHists& Book(int run);
  TRecoVClusCollection* Clusters(int det) const;
  TRecoVObject* RecoEvent(int det) const;
  void CollectClusters(std::vector<bt::Cluster> (&cl)[bt::kNDet]) const;
  void FillProfiles(bt::RunHists& h, const std::vector<bt::Cluster> (&cl)[bt::kNDet], long long event, double nPOT);
  void FillHitWindows(bt::RunHists& h) const;
  void FillHitGaps(bt::RunHists& h) const;
  void FillPairs(bt::RunHists& h, const std::vector<bt::Cluster> (&cl)[bt::kNDet]) const;
  void FillGG(bt::RunHists& h, const std::vector<bt::Cluster> (&cl)[bt::kNDet], long long event, double nPOT);
  bool ReadGoodChunkCsv(const std::string& file, int run, bt::RunHists& h) const;
  void LoadGoodChunks(bt::RunHists& h) const;
  void TimingMatch(bt::RunHists& h);

  std::string fOutDir, fOutFile;
  bool   fRequireBeam;
  double fMinNPoT;
  bool   fMCGapCorr;
  long long fChunk;
  std::string fGoodChunks;
  bool fGoodMissingSkip;
  std::string fTimingRef;
  int fTimingRefRun;
  std::string fTimingPrev;
  int fTimingPrevRun;
  double fFitNSig;
  double fEmin[bt::kNDet];
  double fT0[bt::kNDet];
  double fPairEminECal, fPairEminSAC;
  double fGGEmin, fGGEsumMin, fGGEsumMax, fGGdPhi, fGGRmin, fGGRmax, fAxisX, fAxisY;
  double fGGdtMax, fGGWindow;
  int    fGGMaxPairs;
  double fEBeam;
  int    fProfileDet;
  std::set<int> fSACInner;
  int    fSACCentre;

  TFile* fOut;
  std::map<int, bt::RunHists> fRuns;
  int fCurRun;
  bt::RunHists* fCur;
  bt::GGEntry fGG;
};

#endif