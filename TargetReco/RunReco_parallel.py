#!/usr/bin/env python3

from __future__ import annotations

import argparse
from collections import Counter
from array import array
from bisect import bisect_right
import csv
from dataclasses import dataclass
from datetime import datetime
import math
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

# Percorsi di input, output e configurazione.
SCRIPT_DIR = Path(__file__).resolve().parent
SOURCE = SCRIPT_DIR / 'RecoTarget.cpp' #dal 2 nov recotarget di base è quello con un solo tree mentre la reco vecchia è stata chiamata RecoTarget_2tree.cpp
EXECUTABLE = SCRIPT_DIR / 'RecoTarget_parallel2.exe'
LIST_DIR = SCRIPT_DIR / 'ListDir'
OUTPUT_DIR = Path('/data9Vd1/padme/mancinima/RecoRun4_v0/TargetLG_Parallel')
LOG_DIR = OUTPUT_DIR / 'logs'
SCRATCH_DIR = Path('/tmp') / os.environ.get('USER', 'mancinima') / 'targetreco_scratch'
TIMES_FILE = Path('/home/mancinima/BeamMonitorRun4/padme-fw/RunIV_Times_Evt.txt')
RUN_LIST_FILE = Path('/home/mancinima/BeamMonitorRun4/padme-fw/UserAnalysis/config/run_level_offline_db_2025_full_withTMM.txt')
MAX_CORES = 12
DEFAULT_NBINS = None
OUTPUT_PREFIX = 'RecoTarget_v0_run'
DEFAULT_GRAPH_STRIDE = 1


# Strutture dati: configurazione di run, caratteristiche dei file e chunk.
@dataclass(frozen=True)
class RunSpec:
    run_id: str
    t_start: float
    t_stop: float
    n_bins: int
    n_entries: int  # TMM apv_raw Nentries (last column of RunIV_Times_Evt_1.txt).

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


# Schema dei branch del TTree 'Blocks': nome, tipo Python, tipo ROOT, dimensione.
# Deve corrispondere a CreateBlockTree() in RecoTarget_v1.cpp.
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

# Solo questi istogrammi hanno l'asse X dipendente dal tempo del chunk.
TIME_HISTOGRAMS = frozenset(('hEventTimeFromStart', 'hLGQVsTime', 'hTriggerMaskVsTime'))


# Restituisce il file con i percorsi ROOT associati a un run.
def get_list_file(run_id):
    return LIST_DIR / 'RawMerged_run_{:07d}.list'.format(int(run_id))


# Costruisce il percorso del ROOT finale per il run.
def get_output_file(run_id):
    return OUTPUT_DIR / '{}{:07d}.root'.format(OUTPUT_PREFIX, int(run_id))


# Legge i percorsi ROOT, ignorando righe vuote e respingendo i duplicati.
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


# Normalizza e valida il RunID, eliminando gli zeri iniziali.
def normalize_run_id(value):
    s = str(value).strip()

    if not s.isdigit() or int(s) <= 0:
        raise ValueError('Invalid RunID: {!r}'.format(value))

    return str(int(s))


# Legge i RunID ammessi, conservando l’ordine della lista.
def read_approved_runs(path):
    seen = set()
    runs = []

    for line in path.read_text(encoding='utf-8-sig').splitlines():
        tokens = line.strip().split()

        if (
            not tokens
            or tokens[0].startswith('#')
            or tokens[0].lower() in (
                'run', 'runid', 'run_id',
                'run_number', 'runnumber', 'runnum'
            )
        ):
            continue

        rid = normalize_run_id(tokens[0])

        if rid not in seen:
            runs.append(rid)
            seen.add(rid)

    return runs


# Recupera tempi UNIX e numero di eventi attesi per ciascun run.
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


# Prepara i run richiesti e decide quali escludere prima del lancio.
def collect_specs(args):
    approved = read_approved_runs(args.run_list)

    requested = ([normalize_run_id(x) for x in args.runs] if args.runs else approved)

    if len(set(requested)) != len(requested):
        raise ValueError('Duplicate requested run IDs')

    if not set(requested).issubset(approved):
        raise ValueError('Run(s) not in approved list: {}'.format(sorted(set(requested) - set(approved))))

    nbins = args.nbins

    if nbins is None and sys.stdin.isatty() and not args.background:
        nbins = int(input('Number of time bins per run: '))

    if nbins is None or nbins <= 0:
        raise ValueError('Number of bins required: -b/--nbins >= 1')

    times = read_run_times(args.times_file, set(requested))

    result = []
    skipped = []

    for rid in requested:
        if rid not in times or not get_list_file(rid).is_file():
            skipped.append((rid, 'missing time record or input file list'))
            continue

        if (args.skip_existing and get_output_file(rid).is_file() and get_output_file(rid).stat().st_size > 0):
            skipped.append((rid, 'already exists (not validated)'))
            continue

        start, stop, n_entries = times[rid]
        result.append(RunSpec(rid, start, stop, nbins, n_entries))

    for rid, why in skipped:
        print('[SKIP] run {:07d}: {}'.format(int(rid), why), flush=True)

    if args.strict and any('already exists' not in why for _, why in skipped):
        raise ValueError('Missing data for one or more runs')

    return result


# Definisce le opzioni CLI, comprese le opzioni interne dei worker.
def parse_args():
    p = argparse.ArgumentParser(description=('Parallel, time-bin aligned Target+LG reconstruction; unchanged C++ reco'))
    p.add_argument('runs', nargs='*', help='Subset of the approved run list')
    p.add_argument('-j', '--jobs', type=int, default=MAX_CORES, help='Processes per run (max 20)')
    p.add_argument('-b', '--nbins', type=int, default=DEFAULT_NBINS)
    p.add_argument('--times-file', type=Path, default=TIMES_FILE)
    p.add_argument('--run-list', type=Path, default=RUN_LIST_FILE)
    p.add_argument('--scratch-dir', type=Path, default=SCRATCH_DIR)
    p.add_argument('--dry-run', action='store_true', help='Probe files and print the chunk plan, no reconstruction')
    p.add_argument('--skip-existing', action='store_true')
    p.add_argument('--strict', action='store_true')
    p.add_argument('--background', action='store_true')
    p.add_argument('--foreground', action='store_true')
    p.add_argument('--no-taskset', action='store_true')
    p.add_argument('--graph-stride', type=int, default=DEFAULT_GRAPH_STRIDE, help=('Global stride (workers use -g 1; apply stride after concatenation)'))
    p.add_argument('--poll-interval', type=float, default=30.0, help=('Seconds between Python process-status checks (default: 30; C++ keeps running)'))
    p.add_argument('-v', '--verbose', action='count', default=0)
    p.add_argument('--worker', action='store_true', help=argparse.SUPPRESS)
    p.add_argument('--job', nargs=5, action='append', metavar=('RUN', 'START', 'STOP', 'NBINS', 'NENTRIES'), help=argparse.SUPPRESS)

    return p.parse_args()


# Compila la ricostruzione C++ usando i flag di ROOT e PadmeRoot.
def compile_reco():
    if not SOURCE.is_file():
        raise FileNotFoundError(SOURCE)

    cflags = shlex.split(subprocess.check_output(['root-config', '--cflags'], text=True))

    libs = shlex.split(subprocess.check_output(['root-config', '--libs'], text=True))

    cmd = ['g++', '-std=c++17', '-O2'] + cflags + [
        '-I',
        str((SCRIPT_DIR / '../PadmeRoot/include').resolve()),
        str(SOURCE),
        '-L',
        str((SCRIPT_DIR / '../PadmeRoot/lib').resolve()),
        '-lPadmeRoot',
    ] + libs + ['-o', str(EXECUTABLE)]

    print('[BUILD] {}'.format(shlex.join(cmd)), flush=True)
    subprocess.run(cmd, cwd=SCRIPT_DIR, check=True)


# Inizializza PyROOT e carica la libreria con i dizionari di PadmeRoot.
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
        self.ROOT = ROOT
        self.files = files
        self.cache = {}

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


# Divide il run in chunk temporali contigui, con confini sui bin globali.
def make_chunks(spec, files, n_workers, prober):
    count = min(n_workers, spec.n_bins, len(files))

    first = prober.first_last_ge(spec.t_start)
    past = prober.first_first_ge(spec.t_stop)

    if first >= past:
        # Entire run interval could be empty.
        count = 1
    else:
        count = min(count, max(1, past - first))

    # I limiti dei chunk sono espressi in bin globali, non in numeri di eventi.
    boundaries = [0]

    for k in range(1, count):
        idx = min(past - 1, first + (k * (past - first)) // count)
        timestamp = prober(idx).first_time
        boundary = int(round((timestamp - spec.t_start) / spec.width))
        boundary = max(boundaries[-1] + 1, min(boundary, spec.n_bins - (count - k)))
        boundaries.append(boundary)

    boundaries.append(spec.n_bins)
    chunks = []

    for k, (first_bin, stop_bin) in enumerate(zip(boundaries, boundaries[1:])):
        start = (spec.t_start + first_bin * spec.width if first_bin else spec.t_start)
        stop = (spec.t_start + stop_bin * spec.width if stop_bin < spec.n_bins else spec.t_stop)
        if not stop > start:
            raise ValueError('Timestamp precision too small for chunk {}: [{}, {})'.format(k, start, stop))

        i_first = prober.first_last_ge(start)
        i_past = prober.first_first_ge(stop)

        # Un chunk vuoto riceve un file di supporto: il C++ non accetta TChain vuoti.
        if i_first >= i_past:
            # C++ cannot accept an empty input chain.
            dummy = min(i_first, len(files) - 1)
            file_slice = (files[dummy],)
        else:
            file_slice = tuple(files[i_first:i_past])

        chunks.append(Chunk(k, first_bin, stop_bin, start, stop, file_slice))

    # Check chronological ordering at subdivision points.

    for ch in chunks[1:]:
        ix = prober.first_last_ge(ch.start)

        if 0 < ix < len(files):
            left = prober(ix - 1)
            right = prober(ix)

            if left.last_time > right.first_time:
                raise RuntimeError('Global file order violated between {} and {}'.format(files[ix - 1], files[ix]))

    return chunks


# Confronta i bin ai confini, segnalando rischi di arrotondamento floating-point.
def time_alignment_warnings(spec, chunks):
    """Warn about possible IEEE-754 differences at time-bin edges."""

    edges = [j * spec.width for j in range(1, spec.n_bins)]

    # Si testano gli ULP intorno ai bordi perché i chunk hanno origini locali.
    n_discrepancies = 0
    for ch in chunks:
        local_width = (ch.stop - ch.start) / ch.n_bins
        local_edges = [j * local_width for j in range(1, ch.n_bins)]

        for ibin in range(ch.first_bin, ch.stop_bin + 1):
            if ibin == 0 or ibin == spec.n_bins:
                continue

            absolute_edge = (spec.t_start + ibin * spec.width)

            for point in (math.nextafter(absolute_edge, -math.inf), absolute_edge, math.nextafter(absolute_edge, math.inf) ):
                global_bin = bisect_right(edges, point - spec.t_start)

                in_chunk = ch.start <= point < ch.stop
                if in_chunk:
                    local_bin = (ch.first_bin + bisect_right(local_edges, point - ch.start))

                    if global_bin != local_bin:
                        n_discrepancies += 1
                        break

    if n_discrepancies:
        print(
            '[FP WARNING] {} near-edge double-precision bin '
            'assignments can differ between global and '
            'chunk-local origins. Check a serial/parallel '
            'comparison if event times fall within one '
            'timestamp ULP of bin boundaries.'.format(
                n_discrepancies
            ),
            flush=True
        )


# Legge un ROOT TParameter, con default facoltativo.
def get_parameter(f, name, default=None):
    obj = f.Get(name)

    if not obj:
        if default is None:
            raise RuntimeError('Missing ROOT TParameter {}'.format(name))
        return default

    return obj.GetVal()


# Salva i metadati globali e i parametri della ricostruzione.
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


# Unisce i TTree Blocks e converte gli indici/tempi in coordinate globali.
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


# Trasla e somma i momenti statistici degli istogrammi temporali.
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


# Combina gli istogrammi ROOT, trattando separatamente quelli temporali.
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


# Concatena i grafici evento per evento, applicando lo stride globale.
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


# Ricostruisce le entry Target e le confronta (solo informativamente) con TMM.
def verify_input_entry_count(spec, files, chunks, sources, prober):
    """Reconstruct Target RawMergedEvents input entry count from worker lists.

    Each worker reports the full GetEntries() count of its own input TChain.
    Shared boundary files must be subtracted once for each extra appearance;
    original input files absent from all chunk lists must be added back.

    spec.n_entries is the TMM apv_raw count from the times file: it is a
    different tree and its mismatch must NOT prevent merging or publishing.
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

    # Il confronto TMM / Target e' informativo: riguardano due alberi diversi.
    same_entries = (reconstructed_total == spec.n_entries)
    difference = reconstructed_total - spec.n_entries
    print(
        '[ENTRIES] run {}: TMM(apv_raw)={} ; Target(RawMergedEvents)={} ; '
        'Target-TMM={:+d} ; match={} '
        '(worker reads={} ; duplicate reads={} ; '
        'files outside time window={} entries)'.format(
            spec.run_id, spec.n_entries, reconstructed_total,
            difference, int(same_entries), worker_entries,
            extra_read_entries, outside_entries
        ),
        flush=True
    )

    if not same_entries:
        print(
            '[ENTRIES WARNING] run {}: TMM apv_raw ({}) differs from '
            'Target RawMergedEvents ({}). The two trees may have different '
            'entry counts: continuing reconstruction, merge and NFS publication. '
            'entryCountVerified=0; TMMTargetEntriesMatch=0'.format(
                spec.run_id, spec.n_entries, reconstructed_total
            ),
            flush=True
        )

    return {
        'verified': same_entries,
        'difference': difference,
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


# Raccoglie i contatori e i parametri da scrivere nel ROOT finale.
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
        'inputEntries': (entry_counts['input_entries'], 'Long64_t'),  # Target
        'NentriesDB': (spec.n_entries, 'Long64_t'),  # Legacy name: actually TMM
        'TMMNentries': (spec.n_entries, 'Long64_t'),
        'TargetNentries': (entry_counts['input_entries'], 'Long64_t'),
        'TMMTargetEntriesDifference': (entry_counts['difference'], 'Long64_t'),
        'TMMTargetEntriesMatch': (1 if entry_counts['verified'] else 0, 'int'),
        'entryCountVerified': (1 if entry_counts['verified'] else 0, 'int'),  # Compatibility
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


# Apre i ROOT dei chunk, verifica gli input ed esegue tutti i merge.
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


# Controlla che la directory scratch risieda su disco locale.
def prepare_scratch(base):
    base = base.expanduser().resolve()
    base.mkdir(parents=True, exist_ok=True)

    if shutil.which('findmnt'):
        fs = subprocess.check_output(['findmnt', '-n', '-o', 'FSTYPE','-T', str(base)],text=True).strip().lower()

        if fs in ('tmpfs', 'ramfs') or fs.startswith('nfs'):
            raise RuntimeError('Scratch {} is {}. ' 'Use a disk-backed local path'.format(base, fs))

    return base


# Copia su file provvisorio e pubblica con rinomina atomica.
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


# Organizza chunk, CPU, processi C++, log, merge e pulizia dei file temporanei.
def process_run(ROOT, spec, args, cpu_affinity, scratch):
    all_files = read_files(get_list_file(spec.run_id))
    prober = TimeProber(ROOT, all_files)
    chunks = make_chunks(spec, all_files, args.jobs, prober)
    print(
        '[PLAN] run {}: {} files, {} bins, '
        '{} chunks; Nentries(DB)={}'.format(
            spec.run_id,
            len(all_files),
            spec.n_bins,
            len(chunks),
            spec.n_entries
        ),
        flush=True
    )

    for ch in chunks:
        print(
            '  chunk {:02d}: bins [{:d},{:d}) '
            ' {:.9f}..{:.9f}  {} files'.format(
                ch.index,
                ch.first_bin,
                ch.stop_bin,
                ch.start,
                ch.stop,
                len(ch.files)
            ),
            flush=True
        )

    time_alignment_warnings(spec, chunks)
    # Solo indicativo: 1000 * Nfiles riguarda Target, il times-file riguarda TMM.
    rough_entries = 1000 * len(all_files)
    print(
        '[ENTRIES INFO] run {}: Target estimate (1000 x {} files)={} ; '
        'TMM apv_raw from times-file={}. Not a validation; '
        'actual Target inputEntries will be checked after the C++ workers.'.format(
            spec.run_id, len(all_files), rough_entries, spec.n_entries
        ),
        flush=True
    )

    if args.dry_run:
        return

    run_scratch = Path(tempfile.mkdtemp(prefix='target_run_{:07d}_'.format(int(spec.run_id)), dir=scratch))
    LOG_DIR.mkdir(parents=True, exist_ok=True)

    pending = list(chunks)
    active = {}
    failures = []

    # Se disponibile, usa taskset per associare ciascun processo a un core.
    taskset = (shutil.which('taskset') if not args.no_taskset else None)
    cores = list(cpu_affinity)
    env = os.environ.copy()

    # Evita che librerie BLAS/OpenMP moltiplichino i thread per worker.
    env.update({
        name: '1'
        for name in (
            'OMP_NUM_THREADS',
            'MKL_NUM_THREADS',
            'OPENBLAS_NUM_THREADS',
            'VECLIB_MAXIMUM_THREADS'
        )
    })

    try:
        while pending or active:
            while (pending and len(active) < args.jobs and cores):
                ch = pending.pop(0)
                core = cores.pop(0)

                list_path = (run_scratch / 'chunk_{:02d}.list'.format(ch.index))
                list_path.write_text(''.join(f + '\n' for f in ch.files))
                out = (run_scratch / 'chunk_{:02d}.root'.format(ch.index))
                log_path = (LOG_DIR / 'run_{:07d}_chunk_{:02d}.log'.format(int(spec.run_id), ch.index))
                cmd = [
                    str(EXECUTABLE),
                    '-l', str(list_path),
                    '-o', str(out),
                    '-s', repr(ch.start),
                    '-t', repr(ch.stop),
                    '-b', str(ch.n_bins),
                    '-g', '1'
                ]

                cmd += ['-v'] * args.verbose
                
                if taskset:
                    cmd = [taskset, '-c', str(core)] + cmd

                log = log_path.open('w')

                try:
                    p = subprocess.Popen(cmd, cwd=SCRIPT_DIR, stdout=log, stderr=subprocess.STDOUT, env=env)
                except Exception:
                    log.close()
                    raise

                active[ch.index] = (p, log, core, log_path)

                print(
                    '[START] run {} chunk {:02d}, '
                    'PID={}, core={}'.format(
                        spec.run_id,
                        ch.index,
                        p.pid,
                        core
                    ),
                    flush=True
                )

            if not active:
                continue

            # Sospende solo lo scheduler Python: i worker C++ proseguono.
            time.sleep(args.poll_interval)

            for idx, (p, log, core, log_path) in list(active.items()):
                rc = p.poll()

                if rc is None:
                    continue

                log.close()

                cores.append(core)
                cores.sort()

                del active[idx]

                if rc:
                    failures.append((idx, rc, log_path))
                    print('[FAIL] chunk {:02d} exit {} ' '(log {})'.format(idx, rc, log_path), flush=True)
                else:
                    print('[DONE] chunk {:02d}'.format(idx), flush=True)

            # Alla prima anomalia si fermano i worker ancora in esecuzione.
            if failures:
                for p, log, _, _ in active.values():
                    p.terminate()
                    p.wait()
                    log.close()

                active.clear()
                break

        if failures:
            raise RuntimeError('Chunk(s) failed: {}'.format(failures))

        merged = merge_run(ROOT, spec, chunks, run_scratch, args.graph_stride, all_files, prober)
        destination = get_output_file(spec.run_id)
        publish(merged, destination)
        print('[OK] run {} -> {} (Nentries TMM/Target comparison is informational)'.format(spec.run_id, destination), flush=True)
    except BaseException:
        print('[RECOVERY] Keeping scratch at {}'.format(run_scratch), flush=True)

        raise
    else:
        shutil.rmtree(run_scratch)


# Avvia una sessione indipendente per continuare la ricostruzione in background.
def detached_worker(specs, args):
    LOG_DIR.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime('%Y%m%d_%H%M%S_%f')
    logfile = (LOG_DIR / ('RunReco_parallel_' + stamp + '.log'))
    cmd = [
        sys.executable,
        '-u',
        str(Path(__file__).resolve()),
        '--worker',
        '--foreground',
        '-j', str(args.jobs),
        '--scratch-dir', str(args.scratch_dir),
        '--graph-stride', str(args.graph_stride),
        '--poll-interval', str(args.poll_interval)
    ]

    if args.no_taskset:
        cmd += ['--no-taskset']

    cmd += ['-v'] * args.verbose

    for spec in specs:
        cmd += [
            '--job',
            spec.run_id,
            repr(spec.t_start),
            repr(spec.t_stop),
            str(spec.n_bins),
            str(spec.n_entries)
        ]

    with logfile.open('w') as log:
        p = subprocess.Popen(
            cmd,
            cwd=SCRIPT_DIR,
            stdin=subprocess.DEVNULL,
            stdout=log,
            stderr=subprocess.STDOUT,
            start_new_session=True,
            close_fds=True
        )

    print('Background worker PID {} ; log {}'.format(p.pid, logfile))


# Valida le opzioni e coordina compilazione, avvio e gestione degli errori.
def main():
    args = parse_args()

    try:
        if args.jobs < 1 or args.jobs > MAX_CORES:
            raise ValueError('--jobs must be in [1, {}]'.format(MAX_CORES))

        if args.graph_stride < 1:
            raise ValueError('--graph-stride must be >= 1')

        if (not math.isfinite(args.poll_interval) or args.poll_interval <= 0):
            raise ValueError('--poll-interval must be a finite number > 0')

        if args.background and args.foreground:
            raise ValueError('Choose background OR foreground')

        if args.worker:
            if not args.job:
                raise ValueError('Internal worker has no job specifications')

            specs = [RunSpec(r, float(s), float(t), int(b), int(n)) for r, s, t, b, n in args.job]
        else:
            specs = collect_specs(args)

        if not specs:
            print('[DONE] No runs selected')
            return 0

        if not args.dry_run and not args.worker:
            compile_reco()

        if (
            not args.dry_run
            and (
                args.background
                or (
                    not args.foreground
                    and not args.worker
                    and sys.stdin.isatty()
                    and input(
                        'Launch in background? (yes/no): '
                    ).strip().lower() in ('y', 'yes')
                )
            )
        ):
            detached_worker(specs, args)
            return 0

        ROOT = load_root()

        scratch = (prepare_scratch(args.scratch_dir) if not args.dry_run else args.scratch_dir)

        affinity = (
            sorted(os.sched_getaffinity(0))
            if hasattr(os, 'sched_getaffinity')
            else list(range(os.cpu_count() or 1))
        )

        # Rispetta i core realmente assegnati al processo dal sistema operativo.
        if args.jobs > len(affinity):
            print('[WARN] {} allowed cores; ' 'limiting from {}'.format(len(affinity), args.jobs), flush=True)

            args.jobs = len(affinity)

        status = 0

        if not args.dry_run:
            LOG_DIR.mkdir(parents=True, exist_ok=True)

        for spec in specs:
            try:
                process_run(ROOT, spec, args, affinity, scratch)
            except Exception as exc:
                status = 1

                print('[ERROR] run {}: {}'.format(spec.run_id, exc), file=sys.stderr, flush=True)

        return status
    except (ValueError, FileNotFoundError, RuntimeError, subprocess.CalledProcessError, OSError) as exc:
        print('[ERROR] {}'.format(exc), file=sys.stderr)
        return 1

if __name__ == '__main__':
    raise SystemExit(main())
