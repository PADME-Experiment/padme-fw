#!/usr/bin/env python3
"""Merge existing RecoTarget chunk ROOT outputs. No C++ compilation/reconstruction."""
from __future__ import annotations

import argparse
from collections import Counter
from array import array
from dataclasses import dataclass
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

SCRIPT_DIR = Path(__file__).resolve().parent
LIST_DIR = SCRIPT_DIR / 'ListDir'
OUTPUT_DIR = Path('/data9Vd1/padme/mancinima/RecoRun4_v0/TargetLG_Parallel')
SCRATCH_DIR = Path('/tmp') / os.environ.get('USER', 'mancinima') / 'targetreco_scratch'
TIMES_FILE = Path('/home/mancinima/BeamMonitorRun4/padme-fw/RunIV_Times_Evt.txt')
OUTPUT_PREFIX = 'RecoTarget_v0_run'

BLOCK_BRANCHES = (
    ('blockId', 'q', 'L', 1),
    ('nEvents', 'i', 'I', 1),
    ('firstEvent', 'i', 'I', 1),
    ('lastEvent', 'i', 'I', 1),
    ('firstTime', 'd', 'D', 1),
    ('meanTime', 'd', 'D', 1),
    ('lastTime', 'd', 'D', 1),
    ('meanTimeInBinErr', 'd', 'D', 1),
    ('targetQ', 'd', 'D', 32),
    ('targetVMax', 'd', 'D', 32),
    ('targetTMax', 'd', 'D', 32),
    ('targetQEventMean', 'd', 'D', 32),
    ('targetQEventM2', 'd', 'D', 32),
    ('lgQMean', 'd', 'D', 1),
    ('lgQStd', 'd', 'D', 1),
    ('lgQSem', 'd', 'D', 1),
    ('lgVMaxMean', 'd', 'D', 1),
    ('lgVMaxStd', 'd', 'D', 1),
    ('lgVMaxSem', 'd', 'D', 1),
    ('lgTMaxMean', 'd', 'D', 1),
    ('lgTMaxStd', 'd', 'D', 1),
    ('lgTMaxSem', 'd', 'D', 1),
)

TIME_HISTOGRAMS = frozenset(('hEventTimeFromStart', 'hLGQVsTime', 'hTriggerMaskVsTime'))

@dataclass(frozen=True)
class RunSpec:
    run_id: str
    t_start: float
    t_stop: float
    n_bins: int
    n_entries: int  # RawMergedEvents TChain.GetEntries() for the complete run.

    @property
    def duration(self):
        return self.t_stop - self.t_start

    @property
    def width(self):
        return self.duration / self.n_bins

@dataclass(frozen=True)
class FileProbe:
    entries: int
    first_time: float
    last_time: float

@dataclass(frozen=True)
class Chunk:
    index: int
    first_bin: int  # global inclusive
    stop_bin: int   # global exclusive
    start: float
    stop: float
    files: tuple[str, ...]

    @property
    def n_bins(self):
        return self.stop_bin - self.first_bin

def read_files(path):
    if not path.is_file():
        raise FileNotFoundError('Input list not found: {}'.format(path))

    names = [
        line.strip()
        for line in path.read_text().splitlines()
        if line.strip() and not line.lstrip().startswith('#')
    ]

    if not names:
        raise ValueError('Empty input list: {}'.format(path))

    if len(names) != len(set(names)):
        raise ValueError('Duplicated ROOT filenames in {}'.format(path))

    return names

def normalize_run_id(value):
    s = str(value).strip()

    if not s.isdigit() or int(s) <= 0:
        raise ValueError('Invalid RunID: {!r}'.format(value))

    return str(int(s))

def read_run_times(path, selected_ids):
    by_run = {}

    for ln, line in enumerate(path.read_text(encoding='utf-8-sig').splitlines(), 1):
        # RunID detId T_start_Unix T_stop_Unix ... Nentries (last column)
        cols = line.strip().split()

        if not cols or cols[0].startswith('#'):
            continue

        try:
            rid = normalize_run_id(cols[0])
        except ValueError:
            continue

        if rid not in selected_ids:
            continue

        if len(cols) < 5:
            raise ValueError('{}:{} missing timestamps or final Nentries for run {}'.format(path, ln, rid))

        try:
            start = float(cols[2])
            stop = float(cols[3])
            n_entries = int(cols[-1])
        except ValueError as exc:
            raise ValueError('{}:{} invalid timestamps or final Nentries for run {}'.format(path, ln, rid)) from exc

        if not (math.isfinite(start) and math.isfinite(stop) and stop > start and n_entries >= 0):
            raise ValueError('{}:{} invalid timestamps or Nentries for run {}'.format(path, ln, rid))

        if rid in by_run:
            raise ValueError('{}:{} duplicate timestamp record for run {}'.format(path, ln, rid))

        by_run[rid] = (start, stop, n_entries)

    return by_run

def load_root():
    try:
        import ROOT
    except ImportError as exc:
        raise RuntimeError('PyROOT is required for probing and merging: use a ROOT-enabled python') from exc

    ROOT.PyConfig.IgnoreCommandLineOptions = True
    ROOT.gROOT.SetBatch(True)

    library = (SCRIPT_DIR / '../PadmeRoot/lib/libPadmeRoot.so').resolve()

    if library.is_file():
        status = ROOT.gSystem.Load(str(library))
    else:
        status = ROOT.gSystem.Load('libPadmeRoot')

    if status < 0:
        raise RuntimeError('Cannot load PadmeRoot dictionary/library; ' 'check LD_LIBRARY_PATH')

    return ROOT

class TimeProber:
    """
    Never create a whole-run TChain.
    """

    def __init__(self, ROOT, files):
        # Work even if an older copy accidentally marked TimeProber frozen.
        # Prefer leaving TimeProber as a normal class (no @dataclass decorator).
        object.__setattr__(self, 'ROOT', ROOT)
        object.__setattr__(self, 'files', files)
        object.__setattr__(self, 'cache', {})

    # Apre un solo file ROOT per leggerne il primo e l’ultimo timestamp.
    def __call__(self, idx):
        if idx in self.cache:
            return self.cache[idx]

        if idx < 0 or idx >= len(self.files):
            raise IndexError(idx)

        name = self.files[idx]

        f = self.ROOT.TFile.Open(name, 'READ')

        if not f or f.IsZombie():
            raise RuntimeError('Cannot open input ROOT file {} (# {})'.format(name, idx))

        try:
            t = f.Get('RawMergedEvents')

            if not t or not t.InheritsFrom('TTree'):
                raise RuntimeError('Missing RawMergedEvents tree in {}'.format(name))

            n = int(t.GetEntries())

            if n <= 0:
                raise RuntimeError('Empty RawMergedEvents tree in {}'.format(name))

            times = []

            for entry in (0, n - 1):
                if t.GetEntry(entry) <= 0:
                    raise RuntimeError('Cannot read {} entry {} of {}'.format('RawMergedEvents', entry, name))

                merged = getattr(t, 'RawMergedEvent')
                raw = merged.GetTRawEvent()

                if not raw:
                    raise RuntimeError('Null TRawEvent in {} entry {}'.format(name, entry))

                stamp = float(raw.GetEventAbsTime().AsDouble())

                if not math.isfinite(stamp):
                    raise RuntimeError('Invalid event timestamp in {}'.format(name))

                times.append(stamp)

            info = FileProbe(n, times[0], times[1])

            if info.first_time > info.last_time:
                raise RuntimeError('Events not sorted in {}'.format(name))

            if info.entries != 1000:
                print('[WARN] {} has {} entries instead of expected 1000'.format(name, n), flush=True)

            self.cache[idx] = info

            return info
        finally:
            f.Close()

    # Ricerca binaria sul tempo dell’ultimo evento di ogni file.
    def first_last_ge(self, threshold):
        """First file whose last event time >= threshold."""

        lo, hi = 0, len(self.files)

        while lo < hi:
            mid = (lo + hi) // 2

            if self(mid).last_time < threshold:
                lo = mid + 1
            else:
                hi = mid

        return lo

    # Ricerca binaria sul tempo del primo evento di ogni file.
    def first_first_ge(self, threshold):
        """First file whose first event time >= threshold."""

        lo, hi = 0, len(self.files)

        while lo < hi:
            mid = (lo + hi) // 2

            if self(mid).first_time < threshold:
                lo = mid + 1
            else:
                hi = mid

        return lo

def get_parameter(f, name, default=None):
    obj = f.Get(name)

    if not obj:
        if default is None:
            raise RuntimeError('Missing ROOT TParameter {}'.format(name))
        return default

    return obj.GetVal()

def write_parameters(ROOT, spec, metadata):
    # The output file is current in gDirectory.

    for name, value, typename in (
        ('tStartUnix', spec.t_start, 'double'),
        ('tStopUnix', spec.t_stop, 'double'),
        ('binWidthSeconds', spec.width, 'double'),
        ('nBins', spec.n_bins, 'int'),
    ):
        ROOT.TParameter(typename)(name, value).Write()

    for name, (value, typename) in metadata.items():
        ROOT.TParameter(typename)(name, value).Write()

def merge_blocks(ROOT, out, spec, chunks, sources):
    out.cd()
    result = ROOT.TTree('Blocks', 'Fixed UNIX-time-bin cumulative Target and Lead Glass reconstruction')
    buffers = {}

    for name, typecode, rootcode, length in BLOCK_BRANCHES:
        buf = array(typecode, [0] * length)
        buffers[name] = buf
        leaf = '{}{}/{}'.format(name, '[{}]'.format(length) if length > 1 else '', rootcode)
        result.Branch(name, buf, leaf)

    n_accepted = 0
    n_empty = 0

    for ch, src in zip(chunks, sources):
        tree = src.Get('Blocks')

        if not tree or int(tree.GetEntries()) != ch.n_bins:
            raise RuntimeError('Chunk {} has invalid Blocks entry count'.format(ch.index))

        off = ch.start - spec.t_start

        for local_idx in range(ch.n_bins):
            if tree.GetEntry(local_idx) <= 0:
                raise RuntimeError('Cannot read chunk {} block {}'.format(ch.index, local_idx))

            if int(tree.blockId) != local_idx:
                raise RuntimeError('Unexpected blockId in chunk {}'.format(ch.index))

            for name, _, _, length in BLOCK_BRANCHES:
                values = getattr(tree, name)

                if length == 1:
                    buffers[name][0] = values
                else:
                    for i in range(length):
                        buffers[name][i] = values[i]

            # Riconverti gli ID locali dei blocchi in ID globali del run.
            buffers['blockId'][0] = ch.first_bin + local_idx

            for key in ('firstTime', 'meanTime', 'lastTime'):
                buffers[key][0] += off

            # Per bin privi di eventi, assegna il centro temporale nominale.
            if int(buffers['nEvents'][0]) == 0:
                b = ch.first_bin + local_idx
                lo = b * spec.width
                hi = (spec.duration if b == spec.n_bins - 1 else (b + 1) * spec.width)
                centre = lo + 0.5 * (hi - lo)

                for key in ('firstTime', 'meanTime', 'lastTime'):
                    buffers[key][0] = centre

                n_empty += 1

            n_accepted += int(buffers['nEvents'][0])
            result.Fill()

    if result.GetEntries() != spec.n_bins:
        raise RuntimeError('Merged Blocks count mismatch')

    result.Write()

    return n_accepted, n_empty

def preserve_time_histogram_stats(merged, name, spec, chunks, sources):
    is_2d = merged.InheritsFrom('TH2')
    stats = array('d', [0.] * (7 if is_2d else 4))
    n_entries = 0.

    for ch, src in zip(chunks, sources):
        local = src.Get('monitoring/' + name)

        local_stats = array('d', [0.] * len(stats))
        local.GetStats(local_stats)

        shift = ch.start - spec.t_start

        w = local_stats[0]
        x = local_stats[2]

        # Trasformazione dei momenti: x -> x + shift (origine globale).
        local_stats[2] += shift * w
        local_stats[3] += (2. * shift * x + shift * shift * w)

        if is_2d:
            local_stats[6] += shift * local_stats[4]

        for i, value in enumerate(local_stats):
            stats[i] += value

        n_entries += local.GetEntries()

    merged.PutStats(stats)
    merged.SetEntries(n_entries)

def merge_monitoring(ROOT, out, spec, chunks, sources):
    d = out.mkdir('monitoring')

    if not d:
        raise RuntimeError('Cannot create monitoring directory')

    base = sources[0].Get('monitoring')

    if not base:
        raise RuntimeError('Missing monitoring directory')

    names = [key.GetName() for key in base.GetListOfKeys()]

    d.cd()

    for name in names:
        template = base.Get(name)

        if not template or not template.InheritsFrom('TH1'):
            raise RuntimeError('Unexpected monitoring object {}'.format(name))

        merged = template.Clone(name)
        merged.SetDirectory(d)

        if name in TIME_HISTOGRAMS:
            if template.InheritsFrom('TH2'):
                ny = template.GetNbinsY()
                yaxis = template.GetYaxis()

                merged.SetBins(spec.n_bins, 0., spec.duration, ny, yaxis.GetXmin(), yaxis.GetXmax())
            else:
                merged.SetBins(spec.n_bins, 0., spec.duration)

            merged.Reset('ICES')

            for ch, src in zip(chunks, sources):
                local = src.Get('monitoring/' + name)

                if (not local or int(local.GetNbinsX()) != ch.n_bins):
                    raise RuntimeError('Bad x bins in {} chunk {}'.format(name, ch.index))

                for x in range(1, ch.n_bins + 1):
                    global_x = ch.first_bin + x

                    if template.InheritsFrom('TH2'):
                        for y in range(local.GetNbinsY() + 2):
                            value = local.GetBinContent(x, y)

                            if value:
                                merged.SetBinContent(global_x, y, value)

                            if local.GetSumw2N():
                                merged.SetBinError(global_x, y, local.GetBinError(x, y))
                    else:
                        merged.SetBinContent(global_x, local.GetBinContent(x))

                        if local.GetSumw2N():
                            merged.SetBinError(global_x, local.GetBinError(x))

                # Accepted events must not fall into time underflow/overflow bins.

                if template.InheritsFrom('TH2'):
                    if any(
                        local.GetBinContent(0, y) or local.GetBinContent(ch.n_bins + 1, y)
                        for y in range(local.GetNbinsY() + 2)
                    ):
                        raise RuntimeError('{}: unexpected event time ' 'under/overflow'.format(name))
                else:
                    if (local.GetBinContent(0) or local.GetBinContent(ch.n_bins + 1)):
                        raise RuntimeError('{}: unexpected event time ' 'under/overflow'.format(name))

            preserve_time_histogram_stats(merged, name, spec, chunks, sources)
        else:
            merged.Reset('ICES')

            for src in sources:
                local = src.Get('monitoring/' + name)

                if not local or not merged.Add(local):
                    raise RuntimeError('Cannot add histogram {}'.format(name))

        merged.Write()

    out.cd()

def merge_graphs(ROOT, out, spec, chunks, sources, stride):
    d = out.mkdir('event_trends')

    if not d:
        raise RuntimeError('Cannot create event_trends directory')

    d.cd()
    names = ('gEventNumberVsTime', 'gLGQVsTime')
    titles = []
    for name in names:
        original = sources[0].Get('event_trends/' + name)

        if not original:
            raise RuntimeError('Missing graph {}'.format(name))

        titles.append(original.GetTitle())

    # Punti accumulati in array Python: un solo TGraph per nome alla fine.
    xs = [array('d') for _ in names]
    ys = [array('d') for _ in names]
    total_processed = 0
    total_kept = 0

    for ch, src in zip(chunks, sources):
        g0, g1 = [src.Get('event_trends/' + name) for name in names]

        if (not g0 or not g1 or g0.GetN() != g1.GetN()):
            raise RuntimeError('Inconsistent event graphs in chunk {}'.format(ch.index))

        if int(g0.GetN()) != int(get_parameter(src, 'acceptedEvents')):
            raise RuntimeError('Worker graph stride must be 1')

        delta = ch.start - spec.t_start
        n = int(g0.GetN())

        # Primo indice locale da tenere, in modo che lo stride resti globale.
        offset = (-total_processed) % stride

        for k, original in enumerate((g0, g1)):
            if n:
                gx = original.GetX()
                gy = original.GetY()
                gx.reshape((n,))
                gy.reshape((n,))
                xs[k].extend(gx[j] + delta for j in range(offset, n, stride))
                ys[k].extend(gy[j] for j in range(offset, n, stride))

        total_kept += len(range(offset, n, stride))
        total_processed += n

    for k, name in enumerate(names):
        g = (ROOT.TGraph(len(xs[k]), xs[k], ys[k]) if len(xs[k]) else ROOT.TGraph())
        g.SetName(name)
        g.SetTitle(titles[k])
        g.Write()

    out.cd()

    return total_processed, total_kept

def verify_input_entry_count(spec, files, chunks, sources, prober):
    """
    Rebuild the true run TChain entry count
    without creating a full-run TChain.

    Workers' inputEntries count whole ROOT files.

    A file shared across chunk boundaries is counted
    more than once.

    Correct this using the real TTree.GetEntries()
    of the shared files.

    Files completely outside [t_start, t_stop)
    are added back because database Nentries counts
    the entire original TChain.
    """

    file_index = {name: i for i, name in enumerate(files)}

    # Lo stesso file ROOT può comparire in chunk adiacenti.
    occurrences = Counter(name for ch in chunks for name in ch.files)

    if not set(occurrences).issubset(file_index):
        raise RuntimeError('Chunk list contains a filename absent ' 'from the original input list')

    worker_entries = sum(int(get_parameter(f, 'inputEntries')) for f in sources)

    extra_read_entries = sum(
        (times - 1) * prober(file_index[name]).entries
        for name, times in occurrences.items()
        if times > 1
    )

    outside_entries = sum(prober(i).entries for i, name in enumerate(files) if name not in occurrences)
    unique_selected_entries = (worker_entries - extra_read_entries)

    if unique_selected_entries < 0:
        raise RuntimeError('Invalid worker input count: duplicate-file ' 'correction exceeds worker entries')

    # Conta una sola volta i file condivisi e include quelli fuori finestra.
    reconstructed_total = (unique_selected_entries + outside_entries)

    print(
        '[ENTRIES] run {}: database={} ; reconstructed={} '
        '(worker reads={} ; duplicate reads={} ; '
        'files outside time window={} entries)'.format(
            spec.run_id,
            spec.n_entries,
            reconstructed_total,
            worker_entries,
            extra_read_entries,
            outside_entries
        ),
        flush=True
    )

    # Nentries del file dei tempi (ExtractRunTimes) conta le entry TMM 'apv_raw',
    # non RawMergedEvents: il confronto è solo informativo e non blocca l'output.
    verified = (reconstructed_total == spec.n_entries)

    if not verified:
        print(
            '[ENTRIES WARNING] run {}: RawMergedEvents={} differs from '
            'times-file Nentries={} (TMM apv_raw count); '
            'output published with entryCountVerified=0'.format(
                spec.run_id,
                reconstructed_total,
                spec.n_entries
            ),
            flush=True
        )

    return {
        'verified': verified,
        'input_entries': reconstructed_total,
        'worker_entries': worker_entries,
        'extra_reads': extra_read_entries,
        'outside_entries': outside_entries,
        'unique_selected_entries': unique_selected_entries,
        'shared_files': sum(
            1 for n in occurrences.values()
            if n > 1
        ),
    }

def make_metadata(spec, chunks, sources, accepted, empty, npoints, file_count, entry_counts):
    run_numbers = [int(get_parameter(f, 'runNumber')) for f in sources]
    run_numbers = [x for x in run_numbers if x >= 0]

    if any(x != int(spec.run_id) for x in run_numbers):
        raise RuntimeError('Different runNumber observed in chunk outputs')

    accepted_workers = sum(int(get_parameter(f, 'acceptedEvents')) for f in sources)

    if accepted_workers != accepted:
        raise RuntimeError('Accepted-event counts differ between ' 'Blocks and chunks')

    # Indici dei chunk con eventi accettati (evita confronti tra oggetti TFile).
    with_events = [i for i, f in enumerate(sources) if int(get_parameter(f, 'acceptedEvents')) > 0]
    first_index = with_events[0] if with_events else None
    last_index = with_events[-1] if with_events else None
    first_file = sources[first_index] if with_events else None
    last_file = sources[last_index] if with_events else None

    if first_file is not None:
        first_t = (
            float(get_parameter(
                first_file, 'firstAcceptedTimeFromStart'
            ))
            + chunks[first_index].start
            - spec.t_start
        )

        first_ev = int(get_parameter(first_file, 'firstAcceptedEvent'))
        first_rt = int(get_parameter(first_file, 'firstAcceptedEventRunTime'))
    else:
        first_t, first_ev, first_rt = -999., -1, 0

    if last_file is not None:
        last_t = (
            float(get_parameter(
                last_file, 'lastAcceptedTimeFromStart'
            ))
            + chunks[last_index].start
            - spec.t_start
        )

        last_ev = int(get_parameter(last_file, 'lastAcceptedEvent'))
        last_rt = int(get_parameter(last_file, 'lastAcceptedEventRunTime'))
    else:
        last_t, last_ev, last_rt = -999., -1, 0

    # I contatori degli eventi accettati e dei detector mancanti restano sommabili.
    # I contatori di trigger dei worker non sono sommabili se leggono file comuni:
    # il valore -1 indica che il corrispondente totale non è affidabile.
    return {
        # Controlli di integrità della ricostruzione.
        'inputTruncated': (0, 'int'),
        'runNumber': (int(spec.run_id), 'int'),
        'inputEntries': (entry_counts['input_entries'], 'Long64_t'),
        'NentriesDB': (spec.n_entries, 'Long64_t'),
        'entryCountVerified': (1 if entry_counts['verified'] else 0, 'int'),
        'consumedInputEntries': (sum(int(get_parameter(f, 'consumedInputEntries')) for f in sources), 'Long64_t'),
        'acceptedEvents': (accepted, 'Long64_t'),
        
        # I seguenti contatori non sono sommabili se ci sono file condivisi.
        'rejectedTrigger': (-1, 'Long64_t'),
        'rejectedOutsideTime': (-1, 'Long64_t'),
        'rejectedMissingDetector': (sum(int(get_parameter(f, 'rejectedMissingDetector')) for f in sources), 'Long64_t'),
        'emptyBins': (empty, 'Long64_t'),
        
        # Primo e ultimo evento accettati (tempo relativo all'inizio del run).
        'firstAcceptedEvent': (first_ev, 'int'),
        'lastAcceptedEvent': (last_ev, 'int'),
        'firstAcceptedEventRunTime': (first_rt, 'Long64_t'),
        'lastAcceptedEventRunTime': (last_rt, 'Long64_t'),
        'firstAcceptedTimeFromStart': (first_t, 'double'),
        'lastAcceptedTimeFromStart': (last_t, 'double'),
        
        # Statistiche dei grafici e del parallelismo.
        'eventGraphStride': (0, 'int'),
        'eventGraphPoints': (npoints, 'Long64_t'),
        'parallelChunks': (len(chunks), 'int'),
        'inputFiles': (file_count, 'Long64_t'),
        'workerReadEntries': (entry_counts['worker_entries'], 'Long64_t'),
        'duplicateReadEntries': (entry_counts['extra_reads'], 'Long64_t'),
        'outsideWindowEntries': (entry_counts['outside_entries'], 'Long64_t'),
        'uniqueSelectedInputEntries': (entry_counts['unique_selected_entries'], 'Long64_t'),
        'sharedInputFiles': (entry_counts['shared_files'], 'int'),
    }

def merge_run(ROOT, spec, chunks, run_scratch, stride, files, prober):
    chunk_paths = [run_scratch / 'chunk_{:02d}.root'.format(ch.index) for ch in chunks]

    sources = []
    tmp = run_scratch / 'merged.root'
    out = None

    try:
        for p in chunk_paths:
            f = ROOT.TFile.Open(str(p), 'READ')

            if not f or f.IsZombie():
                raise RuntimeError('Cannot open chunk output {}'.format(p))

            if int(get_parameter(f, 'inputTruncated')):
                raise RuntimeError('Chunk incomplete: {}'.format(p))

            sources.append(f)

        # Verifica tutti gli ingressi prima di costruire il ROOT definitivo.
        entry_counts = verify_input_entry_count(spec, files, chunks, sources, prober)
        out = ROOT.TFile.Open(str(tmp), 'RECREATE')

        if not out or out.IsZombie():
            raise RuntimeError('Cannot create merged ROOT {}'.format(tmp))

        naccepted, nempty = merge_blocks(ROOT, out, spec, chunks, sources)
        merge_monitoring(ROOT, out, spec, chunks, sources)
        graph_events, graph_points = merge_graphs(ROOT, out, spec, chunks, sources, stride)

        if graph_events != naccepted:
            raise RuntimeError('Event count mismatch: graphs {} vs Blocks {}'.format(graph_events, naccepted))

        metadata = make_metadata(
            spec, chunks, sources,
            naccepted, nempty,
            graph_points,
            len(files),
            entry_counts
        )

        metadata['eventGraphStride'] = (stride, 'int')
        out.cd()
        write_parameters(ROOT, spec, metadata)

        # Tutti gli oggetti ROOT sono stati scritti: chiudi il file prima di pubblicarlo.
        out.Close()
        out = None

        print(
            '[MERGE] run {}: {} bins, '
            '{} accepted events, {} graph points'.format(
                spec.run_id,
                spec.n_bins,
                naccepted,
                graph_points
            ),
            flush=True
        )

        return tmp
    finally:
        if out:
            out.Close()

        for f in sources:
            f.Close()

def publish(src, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)

    # Scrivi prima un file .partial nella directory finale per evitare file incompleti.
    fd, temp = tempfile.mkstemp(
        prefix='.' + destination.name + '.',
        suffix='.partial',
        dir=destination.parent
    )

    tmp = Path(temp)

    try:
        with (os.fdopen(fd, 'wb') as output, src.open('rb') as input_file):
            shutil.copyfileobj(input_file, output, length=4 * 1024 * 1024)

            output.flush()
            os.fsync(output.fileno())

        if tmp.stat().st_size != src.stat().st_size:
            raise RuntimeError('Output copy size mismatch')

        # mkstemp crea il file con permessi 0600: applica i permessi standard (umask).
        umask = os.umask(0)
        os.umask(umask)
        os.chmod(tmp, 0o666 & ~umask)

        os.replace(tmp, destination)
    finally:
        tmp.unlink(missing_ok=True)


def cli():
    p = argparse.ArgumentParser(description='Merge only: uses existing chunk_XX.root + chunk_XX.list in scratch, no reco.')
    p.add_argument('run', nargs='+', type=int, help='One or more run numbers, e.g. 80561 80563 80564')
    p.add_argument('--scratch-base', type=Path, default=SCRATCH_DIR)
    p.add_argument('--scratch', type=Path, help='Exact target_run_XXXXXXX_* directory (required if multiple candidates)')
    p.add_argument('--times-file', type=Path, default=TIMES_FILE)
    p.add_argument('--list-dir', type=Path, default=LIST_DIR)
    p.add_argument('--output-dir', type=Path, default=OUTPUT_DIR)
    p.add_argument('--graph-stride', type=int, default=1)
    output_policy = p.add_mutually_exclusive_group()
    output_policy.add_argument('--force', action='store_true', help='Overwrite pre-existing final ROOT file')
    output_policy.add_argument('--skip-existing', action='store_true', help='Skip runs with an existing, non-empty final ROOT file')
    return p.parse_args()


def choose_scratch(args):
    if args.scratch:
        scratch = args.scratch.expanduser().resolve()
        if not scratch.is_dir():
            raise FileNotFoundError(f'Scratch directory does not exist: {scratch}')
        return scratch
    candidates = sorted(args.scratch_base.expanduser().glob(f'target_run_{args.run:07d}_*'))
    candidates = [p for p in candidates if p.is_dir()]
    if not candidates:
        raise FileNotFoundError(f'No scratch directory found for run {args.run} in {args.scratch_base}')
    if len(candidates) != 1:
        raise RuntimeError('More than one scratch directory found; specify --scratch:\n' + '\n'.join(str(x) for x in candidates))
    return candidates[0]


def inspect_chunks(ROOT, spec, scratch):
    paths = sorted(scratch.glob('chunk_[0-9][0-9].root'))
    if not paths:
        raise FileNotFoundError(f'No chunk_XX.root in {scratch}')
    indices = [int(p.stem.split('_')[1]) for p in paths]
    if indices != list(range(len(paths))):
        raise RuntimeError(f'Missing or nonconsecutive chunk indices: {indices}')

    chunks = []
    n_bins_seen = 0
    for index, p in enumerate(paths):
        list_path = scratch / f'chunk_{index:02d}.list'
        if not list_path.is_file():
            raise FileNotFoundError(f'Missing saved chunk file list: {list_path}')
        names = tuple(read_files(list_path))
        f = ROOT.TFile.Open(str(p), 'READ')
        if not f or f.IsZombie():
            raise RuntimeError(f'Cannot open {p}')
        try:
            if int(get_parameter(f, 'inputTruncated')):
                raise RuntimeError(f'Incomplete chunk: {p}')
            start = float(get_parameter(f, 'tStartUnix'))
            stop = float(get_parameter(f, 'tStopUnix'))
            n_bins = int(get_parameter(f, 'nBins'))
            tree = f.Get('Blocks')
            if n_bins <= 0 or stop <= start or not tree or tree.GetEntries() != n_bins:
                raise RuntimeError(f'Invalid chunk metadata: {p}')
            chunks.append(Chunk(index, n_bins_seen, n_bins_seen + n_bins, start, stop, names))
            n_bins_seen += n_bins
        finally:
            f.Close()

    if not math.isclose(chunks[0].start, spec.t_start, rel_tol=0, abs_tol=1e-6):
        raise RuntimeError('First chunk time does not match database run start')
    if not math.isclose(chunks[-1].stop, spec.t_stop, rel_tol=0, abs_tol=1e-6):
        raise RuntimeError('Last chunk time does not match database run stop')
    if n_bins_seen != spec.n_bins:
        raise RuntimeError(f'Chunk bins total={n_bins_seen}, expected={spec.n_bins}')
    for ch in chunks:
        nominal_start = spec.t_start + ch.first_bin * spec.width
        nominal_stop = spec.t_start + ch.stop_bin * spec.width if ch.stop_bin < spec.n_bins else spec.t_stop
        if not math.isclose(ch.start, nominal_start, rel_tol=0, abs_tol=1e-6) or not math.isclose(ch.stop, nominal_stop, rel_tol=0, abs_tol=1e-6):
            raise RuntimeError(f'Chunk {ch.index} time interval not aligned to global bins')
    for a,b in zip(chunks,chunks[1:]):
        if not math.isclose(a.stop,b.start,rel_tol=0,abs_tol=1e-6):
            raise RuntimeError(f'Time gap/overlap between chunk {a.index} and {b.index}')
    return chunks


def merge_multiple_runs(args):
    """Invoke the tested single-run merge in separate Python processes.

    PyROOT allocations are released between runs, and one failed run does not
    prevent the remaining merges. No reconstruction workers are launched.
    """
    if args.scratch is not None:
        raise ValueError('--scratch specifies one exact directory; with multiple runs use --scratch-base')

    successful = []
    failed = []
    skipped = []
    total = len(args.run)

    for position, run_id in enumerate(args.run, 1):
        destination = args.output_dir / f'{OUTPUT_PREFIX}{run_id:07d}.root'
        if args.skip_existing and destination.is_file() and destination.stat().st_size > 0:
            print(f'[SKIP] ({position}/{total}) run {run_id}: output already exists: {destination}', flush=True)
            skipped.append(run_id)
            continue

        cmd = [
            sys.executable, '-u', str(Path(__file__).resolve()), str(run_id),
            '--scratch-base', str(args.scratch_base),
            '--times-file', str(args.times_file),
            '--list-dir', str(args.list_dir),
            '--output-dir', str(args.output_dir),
            '--graph-stride', str(args.graph_stride),
        ]
        if args.force:
            cmd.append('--force')
        if args.skip_existing:
            cmd.append('--skip-existing')

        print(f'\n[RUN] ({position}/{total}) merging run {run_id}', flush=True)
        result = subprocess.run(cmd, check=False)
        if result.returncode == 0:
            successful.append(run_id)
        else:
            failed.append((run_id, result.returncode))
            print(f'[FAIL] run {run_id}: subprocess exit code {result.returncode}', flush=True)

    print('\n[SUMMARY] Merge-only batch finished', flush=True)
    print(f'  Successful: {len(successful)} {successful}', flush=True)
    print(f'  Skipped:    {len(skipped)} {skipped}', flush=True)
    print(f'  Failed:     {len(failed)} {failed}', flush=True)
    if failed:
        raise SystemExit(1)


def main():
    args = cli()
    if any(run_id <= 0 for run_id in args.run) or args.graph_stride < 1:
        raise ValueError('run IDs and graph-stride must be positive')
    if len(args.run) != len(set(args.run)):
        raise ValueError('Duplicate run IDs in command line')

    if len(args.run) > 1:
        return merge_multiple_runs(args)

    # Keep the existing, working one-run merging path unchanged.
    args.run = args.run[0]
    destination = args.output_dir / f'{OUTPUT_PREFIX}{args.run:07d}.root'
    if args.skip_existing and destination.is_file() and destination.stat().st_size > 0:
        print(f'[SKIP] run {args.run}: output already exists: {destination}', flush=True)
        return

    scratch = choose_scratch(args)
    db = read_run_times(args.times_file, {str(args.run)})
    if str(args.run) not in db:
        raise ValueError(f'Run {args.run} not in {args.times_file}')
    t_start, t_stop, n_entries_db = db[str(args.run)]

    ROOT = load_root()
    # Determine bin count from the chunk files; do not regenerate the scheduling plan.
    first_chunk = ROOT.TFile.Open(str(scratch / 'chunk_00.root'), 'READ')
    if not first_chunk or first_chunk.IsZombie():
        raise RuntimeError('Missing chunk_00.root')
    first_chunk.Close()
    paths = sorted(scratch.glob('chunk_[0-9][0-9].root'))
    total_bins = 0
    for path in paths:
        f = ROOT.TFile.Open(str(path), 'READ')
        if not f or f.IsZombie():
            raise RuntimeError(f'Cannot open {path}')
        try:
            total_bins += int(get_parameter(f, 'nBins'))
        finally:
            f.Close()
    spec = RunSpec(str(args.run), t_start, t_stop, total_bins, n_entries_db)
    chunks = inspect_chunks(ROOT, spec, scratch)

    original_list = args.list_dir / f'RawMerged_run_{args.run:07d}.list'
    all_files = read_files(original_list)
    # The original merger expects the original full-run file list; do not replan.
    original_set = set(all_files)
    for ch in chunks:
        if not set(ch.files).issubset(original_set):
            raise RuntimeError(f'Chunk {ch.index} includes files absent from original list')
    out = args.output_dir / f'{OUTPUT_PREFIX}{args.run:07d}.root'
    if out.exists() and not args.force:
        raise FileExistsError(f'Output exists: {out} (use --force to overwrite)')

    print(f'[MERGE ONLY] run={args.run} scratch={scratch} chunks={len(chunks)} bins={spec.n_bins}', flush=True)
    print(f'[MERGE ONLY] output={out}  graph-stride={args.graph_stride}', flush=True)
    prober = TimeProber(ROOT, all_files)
    merged = merge_run(ROOT, spec, chunks, scratch, args.graph_stride, all_files, prober)
    publish(merged, out)
    print(f'[OK] ROOT published: {out}', flush=True)
    print(f'[KEEP] Original scratch and chunk outputs retained: {scratch}', flush=True)


if __name__ == '__main__':
    try:
        main()
    except Exception as exc:
        import sys
        print(f'[ERROR] {exc}', file=sys.stderr, flush=True)
        raise SystemExit(1)
