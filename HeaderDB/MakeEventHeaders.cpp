// MakeEventHeaders: one pass over the PADME merged raw files (tree RawMergedEvents)
// that stores ONLY the per-event header information of every detector, with no selection.
// Output tree "EventHeaders": exactly one entry per raw entry, in the same order as the input
// list, so it can be used as a database (or AddFriend) by any future reconstruction that reads
// only the detector branch it needs (e.g. SetBranchStatus("fTMMRawEvent*",1) for the MM).
//
// Usage:
//   MakeEventHeaders -l RawMerged_run_XXXXXXX.list -o EventHeaders_run_XXXXXXX.root [-n N]
#include "TRawMergedEvent.hh"
#include "TRawEvent.hh"
#include "TTriggerInfo.hh"
#include "TADCBoard.hh"
#include "TMMRawEvent.hh"
#include "TMMInfo.hh"
#include "TMMBoard.hh"

#include "TFile.h"
#include "TTree.h"
#include "TNamed.h"
#include "TObjString.h"
#include "TParameter.h"
#include "TString.h"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

static const int kMaxADCBoards = 64;
static const int kMaxMMBoards = 64;

struct HeaderRecord {
  // position in the input
  Int_t fileIndex = -1;          // index in the input list (only readable files with entries)
  Long64_t entryInFile = -1;     // entry inside that file
  // TRawEvent header
  Int_t run = -1;
  UInt_t event = 0;
  UInt_t trigMask = 0;
  UInt_t eventStatus = 0;
  UInt_t missingADCBoards = 0;
  Double_t absTime = 0.;         // GetEventAbsTime().AsDouble() [UNIX s]
  ULong64_t eventRunTime = 0;
  // TTriggerInfo
  UInt_t triggerCounter = 0;
  ULong64_t triggerTime = 0;
  UInt_t triggerPattern = 0;
  // ADC boards (Target, LG, ... : one entry per board present in the event)
  Int_t nADCBoards = 0;
  UChar_t adcBoardId[kMaxADCBoards];
  UInt_t adcBoardStatus[kMaxADCBoards];
  UInt_t adcAcceptedChannelMask[kMaxADCBoards];
  UChar_t adcNChannels[kMaxADCBoards];
  UInt_t adcEventCounter[kMaxADCBoards];
  UInt_t adcEventTimeTag[kMaxADCBoards];
  // MM (SRS) header
  Bool_t hasMMInfo = kFALSE;
  Int_t nMMBoards = 0;
  Double_t mmDaqTime = 0.;       // DaqTimeSec + 1e-6*DaqTimeMicroSec [UNIX s]
  Int_t mmSrsTimeStamp = 0;
  UInt_t mmSrsTrigger = 0;
  ULong64_t mmSrsRunTime = 0;
  Double_t mmRunTimeDiff = 0.;
  UChar_t mmBoardId[kMaxMMBoards];
  UChar_t mmNChannels[kMaxMMBoards];
  UInt_t mmNProblematicChannels[kMaxMMBoards];
};

void PrintUsage(const char *progname){
  cout << endl;
  cout << "Usage: " << progname << " -l <list> -o <output.root> [-n <maxEntries>]" << endl;
  cout << "  -l <list>  Text file with one merged raw ROOT file per line (RawMerged_run_XXXXXXX.list)" << endl;
  cout << "  -o <file>  Output ROOT file (tree EventHeaders)" << endl;
  cout << "  -n <N>     Maximum number of raw entries (TEST ONLY). Default: 0 = all" << endl;
  cout << "  -h         Show this help" << endl;
  cout << endl;
}

int main(int argc, char *argv[]){
  TString listName = "";
  TString outputFileName = "";
  Long64_t maxEntries = 0;

  int opt = 0;
  while ((opt = getopt(argc, argv, "l:o:n:h")) != -1) {
    switch (opt) {
      case 'l':
        listName = optarg;
        break;
      case 'o':
        outputFileName = optarg;
        break;
      case 'n':
        maxEntries = atoll(optarg);
        break;
      case 'h':
        PrintUsage(argv[0]);
        return 0;
      default:
        PrintUsage(argv[0]);
        return 1;
    }
  }
  if (listName == "" || outputFileName == "" || maxEntries < 0) {
    PrintUsage(argv[0]);
    return 1;
  }

  vector<string> fileNames;
  ifstream inputList(listName.Data());
  if (!inputList.is_open()) {
    cerr << "ERROR: cannot open input list: " << listName << endl;
    return 1;
  }
  string line;
  while (getline(inputList, line)) {
    TString fname = TString(line.c_str()).Strip(TString::kBoth);
    if (fname == "" || fname.BeginsWith("#")) continue;
    fileNames.push_back(fname.Data());
  }
  inputList.close();
  if (fileNames.empty()) {
    cerr << "ERROR: empty input list: " << listName << endl;
    return 1;
  }

  // write to a temporary name, rename only at the end (never publish an incomplete file)
  TString tmpName = outputFileName + ".part";
  TFile *outFile = TFile::Open(tmpName.Data(), "RECREATE");
  if (!outFile || outFile->IsZombie()) {
    cerr << "ERROR: cannot create output file: " << tmpName << endl;
    return 1;
  }

  HeaderRecord h;
  TTree *tree = new TTree("EventHeaders", "Per-event headers of the PADME merged raw files (one entry per raw entry, no selection)");
  tree->Branch("fileIndex", &h.fileIndex, "fileIndex/I");
  tree->Branch("entryInFile", &h.entryInFile, "entryInFile/L");
  tree->Branch("run", &h.run, "run/I");
  tree->Branch("event", &h.event, "event/i");
  tree->Branch("trigMask", &h.trigMask, "trigMask/i");
  tree->Branch("eventStatus", &h.eventStatus, "eventStatus/i");
  tree->Branch("missingADCBoards", &h.missingADCBoards, "missingADCBoards/i");
  tree->Branch("absTime", &h.absTime, "absTime/D");
  tree->Branch("eventRunTime", &h.eventRunTime, "eventRunTime/l");
  tree->Branch("triggerCounter", &h.triggerCounter, "triggerCounter/i");
  tree->Branch("triggerTime", &h.triggerTime, "triggerTime/l");
  tree->Branch("triggerPattern", &h.triggerPattern, "triggerPattern/i");
  tree->Branch("nADCBoards", &h.nADCBoards, "nADCBoards/I");
  tree->Branch("adcBoardId", h.adcBoardId, "adcBoardId[nADCBoards]/b");
  tree->Branch("adcBoardStatus", h.adcBoardStatus, "adcBoardStatus[nADCBoards]/i");
  tree->Branch("adcAcceptedChannelMask", h.adcAcceptedChannelMask, "adcAcceptedChannelMask[nADCBoards]/i");
  tree->Branch("adcNChannels", h.adcNChannels, "adcNChannels[nADCBoards]/b");
  tree->Branch("adcEventCounter", h.adcEventCounter, "adcEventCounter[nADCBoards]/i");
  tree->Branch("adcEventTimeTag", h.adcEventTimeTag, "adcEventTimeTag[nADCBoards]/i");
  tree->Branch("hasMMInfo", &h.hasMMInfo, "hasMMInfo/O");
  tree->Branch("nMMBoards", &h.nMMBoards, "nMMBoards/I");
  tree->Branch("mmDaqTime", &h.mmDaqTime, "mmDaqTime/D");
  tree->Branch("mmSrsTimeStamp", &h.mmSrsTimeStamp, "mmSrsTimeStamp/I");
  tree->Branch("mmSrsTrigger", &h.mmSrsTrigger, "mmSrsTrigger/i");
  tree->Branch("mmSrsRunTime", &h.mmSrsRunTime, "mmSrsRunTime/l");
  tree->Branch("mmRunTimeDiff", &h.mmRunTimeDiff, "mmRunTimeDiff/D");
  tree->Branch("mmBoardId", h.mmBoardId, "mmBoardId[nMMBoards]/b");
  tree->Branch("mmNChannels", h.mmNChannels, "mmNChannels[nMMBoards]/b");
  tree->Branch("mmNProblematicChannels", h.mmNProblematicChannels, "mmNProblematicChannels[nMMBoards]/i");

  // the list of the files actually read: fileIndex points into it
  TObjArray usedFiles;
  usedFiles.SetOwner(kTRUE);
  vector<Long64_t> entriesPerFile;

  TRawMergedEvent *rawMergedEvent = new TRawMergedEvent();
  Long64_t nWritten = 0;
  Long64_t nTruncatedADC = 0;
  Long64_t nTruncatedMM = 0;
  Long64_t nNullEvents = 0;
  int runNumber = -1;
  bool done = false;

  for (size_t iFile = 0; iFile < fileNames.size() && !done; ++iFile) {
    TFile *inFile = TFile::Open(fileNames[iFile].c_str(), "READ");
    if (!inFile || inFile->IsZombie()) {
      cerr << "WARNING: cannot open input file: " << fileNames[iFile] << endl;
      delete inFile;
      continue;
    }
    TTree *inTree = dynamic_cast<TTree*>(inFile->Get("RawMergedEvents"));
    if (!inTree || inTree->GetEntries() <= 0) {
      cerr << "WARNING: missing or empty RawMergedEvents in: " << fileNames[iFile] << endl;
      inFile->Close();
      delete inFile;
      continue;
    }
    const int fileIndex = usedFiles.GetEntries();
    usedFiles.Add(new TObjString(fileNames[iFile].c_str()));
    entriesPerFile.push_back(inTree->GetEntries());
    inTree->SetBranchAddress("RawMergedEvent", &rawMergedEvent);
    cout << "File " << fileIndex << " " << fileNames[iFile] << " entries " << inTree->GetEntries() << endl;

    for (Long64_t ie = 0; ie < inTree->GetEntries(); ++ie) {
      if (maxEntries > 0 && nWritten >= maxEntries) {
        done = true;
        break;
      }
      // reset the record: every raw entry gives exactly one output entry
      h = HeaderRecord();
      h.fileIndex = fileIndex;
      h.entryInFile = ie;

      inTree->GetEntry(ie);
      TRawEvent *rawEvent = rawMergedEvent ? rawMergedEvent->GetTRawEvent() : nullptr;
      TMMRawEvent *mmRawEvent = rawMergedEvent ? rawMergedEvent->GetTMMRawEvent() : nullptr;
      if (!rawEvent) ++nNullEvents;

      if (rawEvent) {
        h.run = rawEvent->GetRunNumber();
        h.event = rawEvent->GetEventNumber();
        h.trigMask = rawEvent->GetEventTrigMask();
        h.eventStatus = rawEvent->GetEventStatus();
        h.missingADCBoards = rawEvent->GetMissingADCBoards();
        h.absTime = rawEvent->GetEventAbsTime().AsDouble();
        h.eventRunTime = rawEvent->GetEventRunTime();
        if (runNumber < 0) runNumber = h.run;
        TTriggerInfo *trig = rawEvent->TriggerInfo();
        if (trig) {
          h.triggerCounter = trig->GetTriggerCounter();
          h.triggerTime = trig->GetTriggerTime();
          h.triggerPattern = trig->GetTriggerPattern();
        }
        int nADC = (int)rawEvent->GetNADCBoards();
        if (nADC > kMaxADCBoards) {
          ++nTruncatedADC;
          nADC = kMaxADCBoards;
        }
        h.nADCBoards = 0;
        for (int b = 0; b < nADC; ++b) {
          TADCBoard *board = rawEvent->ADCBoard(b);
          if (!board) continue;
          const int k = h.nADCBoards;
          h.adcBoardId[k] = board->GetBoardId();
          h.adcBoardStatus[k] = board->GetBoardStatus();
          h.adcAcceptedChannelMask[k] = board->GetAcceptedChannelMask();
          h.adcNChannels[k] = board->GetNADCChannels();
          h.adcEventCounter[k] = board->GetEventCounter();
          h.adcEventTimeTag[k] = board->GetEventTimeTag();
          ++h.nADCBoards;
        }
      }

      if (mmRawEvent) {
        TMMInfo *mmInfo = mmRawEvent->MMInfo();
        if (mmInfo) {
          h.hasMMInfo = kTRUE;
          h.mmDaqTime = (double)mmInfo->GetDaqTimeSec() + 1.e-6 * (double)mmInfo->GetDaqTimeMicroSec();
          h.mmSrsTimeStamp = mmInfo->GetSrsTimeStamp();
          h.mmSrsTrigger = mmInfo->GetSrsTrigger();
          h.mmSrsRunTime = mmInfo->GetSrsRunTime();
          h.mmRunTimeDiff = mmInfo->GetRunTimeDiff();
        }
        int nMM = (int)mmRawEvent->GetNMMBoards();
        if (nMM > kMaxMMBoards) {
          ++nTruncatedMM;
          nMM = kMaxMMBoards;
        }
        h.nMMBoards = 0;
        for (int b = 0; b < nMM; ++b) {
          TMMBoard *board = mmRawEvent->MMBoard(b);
          if (!board) continue;
          const int k = h.nMMBoards;
          h.mmBoardId[k] = board->GetBoardId();
          h.mmNChannels[k] = board->GetNMMChannels();
          h.mmNProblematicChannels[k] = board->GetNumberOfProblematicChannels();
          ++h.nMMBoards;
        }
      }

      tree->Fill();
      ++nWritten;
      if (nWritten % 100000 == 0) cout << "Written " << nWritten << " headers" << endl;
    }
    inTree->ResetBranchAddresses();
    inFile->Close();
    delete inFile;
  }

  outFile->cd();
  tree->Write();
  usedFiles.Write("InputFiles", TObject::kSingleKey);
  TTree *files = new TTree("Files", "Input files: fileIndex = entry number");
  TString fileName = "";
  Long64_t nEntriesFile = 0;
  files->Branch("fileName", &fileName);
  files->Branch("nEntries", &nEntriesFile, "nEntries/L");
  for (int i = 0; i < usedFiles.GetEntries(); ++i) {
    fileName = ((TObjString*)usedFiles.At(i))->GetString();
    nEntriesFile = entriesPerFile[i];
    files->Fill();
  }
  files->Write();
  TParameter<int>("runNumber", runNumber).Write();
  TParameter<Long64_t>("nEntries", nWritten).Write();
  TParameter<int>("inputTruncated", maxEntries > 0 ? 1 : 0).Write();
  TNamed("inputList", listName.Data()).Write();
  outFile->Close();
  delete outFile;
  delete rawMergedEvent;

  cout << "Run " << runNumber << ": written " << nWritten << " headers from " << entriesPerFile.size() << " files" << endl;
  if (nNullEvents > 0) cout << "WARNING: entries without TRawEvent: " << nNullEvents << endl;
  if (nTruncatedADC > 0) cout << "WARNING: entries with more than " << kMaxADCBoards << " ADC boards: " << nTruncatedADC << endl;
  if (nTruncatedMM > 0) cout << "WARNING: entries with more than " << kMaxMMBoards << " MM boards: " << nTruncatedMM << endl;

  if (rename(tmpName.Data(), outputFileName.Data()) != 0) {
    cerr << "ERROR: cannot rename " << tmpName << " to " << outputFileName << endl;
    return 1;
  }
  cout << "Output: " << outputFileName << endl;
  return 0;
}
