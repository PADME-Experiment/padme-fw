#!/usr/bin/env python3
"""Compare original one-process reconstruction against parallel merged output.

Usage: python3 ValidateReco_v2.py SERIAL.root PARALLEL.root
Use a limited single run to benchmark exact event/bin ownership.
"""
import argparse
import math
import sys

FIELDS = (
    'blockId', 'nEvents', 'firstEvent', 'lastEvent',
    'firstTime', 'meanTime', 'lastTime', 'meanTimeInBinErr',
    'targetQ', 'targetVMax', 'targetTMax',
    'targetQEventMean', 'targetQEventM2',
    'lgQMean', 'lgQStd', 'lgQSem', 'lgVMaxMean', 'lgVMaxStd', 'lgVMaxSem',
    'lgTMaxMean', 'lgTMaxStd', 'lgTMaxSem',
)
INT_FIELDS = {'blockId','nEvents','firstEvent','lastEvent'}
ARRAY_FIELDS = {'targetQ','targetVMax','targetTMax','targetQEventMean','targetQEventM2'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('serial')
    p.add_argument('parallel')
    p.add_argument('--rtol', type=float, default=1e-8)
    p.add_argument('--atol', type=float, default=1e-6)
    p.add_argument('--max-messages', type=int, default=15)
    args = p.parse_args()
    import ROOT
    ROOT.gROOT.SetBatch(True)
    a = ROOT.TFile.Open(args.serial)
    b = ROOT.TFile.Open(args.parallel)
    if not a or a.IsZombie() or not b or b.IsZombie():
        raise RuntimeError('Cannot open one of the ROOT files')
    errors = 0
    checked = 0

    def report(category, message):
        nonlocal errors
        errors += 1
        if errors <= args.max_messages:
            print('[MISMATCH] {}: {}'.format(category, message))

    def compare(x, y, ctx, exact=False):
        nonlocal checked
        checked += 1
        if exact:
            same = (x == y)
        else:
            same = math.isclose(float(x), float(y), rel_tol=args.rtol, abs_tol=args.atol)
        if not same:
            report(ctx, '{} != {}'.format(x,y))

    ta, tb = a.Get('Blocks'), b.Get('Blocks')
    if not ta or not tb:
        raise RuntimeError('Missing Blocks tree')
    compare(int(ta.GetEntries()), int(tb.GetEntries()), 'Blocks count', exact=True)
    for i in range(min(ta.GetEntries(), tb.GetEntries())):
        ta.GetEntry(i)
        tb.GetEntry(i)
        for name in FIELDS:
            xa, xb = getattr(ta, name), getattr(tb, name)
            if name in ARRAY_FIELDS:
                for j in range(32):
                    compare(xa[j], xb[j], 'Blocks[{}].{}[{}]'.format(i,name,j))
            else:
                compare(xa, xb, 'Blocks[{}].{}'.format(i,name), exact=(name in INT_FIELDS))

    da, db = a.Get('monitoring'), b.Get('monitoring')
    if not da or not db:
        raise RuntimeError('Missing monitoring directory')
    for k in da.GetListOfKeys():
        name = k.GetName()
        ha, hb = da.Get(name), db.Get(name)
        if not hb:
            report('monitoring', 'Missing histogram ' + name)
            continue
        compare(ha.GetNcells(), hb.GetNcells(), name + ' cell count', exact=True)
        for idx in range(min(ha.GetNcells(), hb.GetNcells())):
            compare(ha.GetBinContent(idx), hb.GetBinContent(idx), name + ' global bin {}'.format(idx), exact=True)
        compare(ha.GetEntries(), hb.GetEntries(), name + ' entries', exact=True)

    for name in ('gEventNumberVsTime','gLGQVsTime'):
        ga, gb = a.Get('event_trends/' + name), b.Get('event_trends/' + name)
        if not ga or not gb:
            report(name, 'Missing graph')
            continue
        compare(ga.GetN(), gb.GetN(), name+' point count', exact=True)
        for j in range(min(ga.GetN(), gb.GetN())):
            compare(ga.GetX()[j], gb.GetX()[j], name+' x[{}]'.format(j))
            compare(ga.GetY()[j], gb.GetY()[j], name+' y[{}]'.format(j))

    for name in ('nBins','runNumber','acceptedEvents','rejectedMissingDetector','emptyBins',
                 'firstAcceptedEvent','lastAcceptedEvent','eventGraphStride','eventGraphPoints'):
        pa, pb = a.Get(name), b.Get(name)
        if not pa or not pb:
            report('metadata', 'Missing {}'.format(name))
            continue
        compare(pa.GetVal(), pb.GetVal(), name, exact=True)
    print('Compared {} quantities, {} mismatches'.format(checked, errors))
    if errors:
        print('NOTE: Differences near floating-point bin edges require investigation; do not use results as validated.')
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
