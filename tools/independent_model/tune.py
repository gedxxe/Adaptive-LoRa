# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Choose independent calendar settings on four separate development seeds."""
import argparse
import csv
import itertools
import statistics
import sys

from simulator import CELLS, Channel, HOUR, calendar


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--size", type=int)
    parser.add_argument("--duty", type=float)
    parser.add_argument("--initial", required=True)
    args = parser.parse_args()
    development_seeds = range(50000, 50004)
    end, warm = 24 * HOUR, 4 * HOUR
    writer = csv.writer(sys.stdout)
    writer.writerow(('clients', 'duty', 'seed', 'adaptive', 'calendar', 'power', 'margin', 'repeats'))
    for n, duty in CELLS:
        if args.size and n != args.size or args.duty is not None and duty != args.duty:
            continue
        channels = [(seed, Channel(seed, n, end, 1., 1.)) for seed in development_seeds]
        settings = itertools.product((.5, .75, 1.), (0, 1, 2, 3), (0, 1, 2))
        best = min(settings, key=lambda s: statistics.mean(
            calendar(channel, duty, 1.168, seed, warm, end, *s) for seed, channel in channels
        ))
        del channels
        with open(args.initial, newline='') as initial:
            for row in csv.DictReader(initial):
                if int(row['clients']) != n or float(row['duty']) != duty:
                    continue
                seed = int(row['seed'])
                channel = Channel(seed, n, end, 1., 1.)
                age = calendar(channel, duty, 1.168, seed, warm, end, *best)
                writer.writerow((n, duty, seed, row['adaptive'], f'{age:.9f}', *best))
                sys.stdout.flush()


if __name__ == '__main__':
    main()
