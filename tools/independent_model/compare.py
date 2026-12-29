# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Summarize paired age ratios and marginal ages from recorded runs."""
import argparse
import csv
import glob
import gzip
import math
import statistics

CELLS = dict(zip(('64-1', '64-2', '64-none', '128-05', '128-1', '128-2', '128-none'),
                 ((64, .01), (64, .02), (64, 0), (128, .005), (128, .01),
                  (128, .02), (128, 0))))


def interval(values, log=False):
    center = statistics.mean(values)
    half = {10: 2.262157, 40: 2.022691}[len(values)] * statistics.stdev(values) / math.sqrt(len(values))
    convert = math.exp if log else float
    return f'{convert(center):.4f} [{convert(center-half):.4f}, {convert(center+half):.4f}]'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('published')
    parser.add_argument('local')
    args = parser.parse_args()
    archive = {}
    with gzip.open(args.published, 'rt') as data:
        for row in csv.DictReader(data):
            cell, arm, seed = (row[k] for k in ('cell', 'arm', 'seed'))
            if cell in CELLS and arm in ('v9', 'calendar'):
                archive.setdefault(cell, {}).setdefault(seed, {})[arm] = float(row['age'])
    independent = {}
    for path in sorted(glob.glob(args.local)):
        with open(path, newline='') as data:
            for row in csv.DictReader(data):
                key = (int(row['clients']), float(row['duty']))
                independent.setdefault(key, {})[row['seed']] = (float(row['adaptive']), float(row['calendar']))
    print('| Cell | Independent adaptive | Independent calendar | Independent A/C | Published adaptive | Published calendar | Published A/C |')
    print('|---|---:|---:|---:|---:|---:|---:|')
    for cell, key in CELLS.items():
        matched = sorted(independent.get(key, {}).values())
        published = [(x['v9'], x['calendar']) for x in archive[cell].values()]
        columns = []
        for pairs in (matched, published):
            if len(pairs) not in (10, 40):
                columns.extend(['pending'] * 3)
            else:
                a, c = zip(*pairs)
                columns.extend((interval(a), interval(c), interval([math.log(x/y) for x, y in pairs], True)))
        print('| ' + ' | '.join((cell, *columns)) + ' |')


if __name__ == '__main__':
    main()
