# SPDX-License-Identifier: GPL-3.0-only
"""Standard-library statistics for paired seed replications."""

from contextlib import contextmanager
import csv
from functools import lru_cache
import json
import math
from pathlib import Path
import random
import statistics
import tempfile
import time

CONFIDENCE = 0.95


def _beta_fraction(a, b, x):
    """Evaluate the incomplete beta continued fraction with modified Lentz."""
    floor = 1e-300

    def nonzero(value):
        return math.copysign(max(abs(value), floor), value)

    c = 1.0
    d = 1.0 / nonzero(1.0 - (a + b) * x / (a + 1.0))
    result = d
    for m in range(1, 501):
        twice = 2 * m
        even = m * (b - m) * x / ((a + twice - 1) * (a + twice))
        d = 1.0 / nonzero(1.0 + even * d)
        c = nonzero(1.0 + even / c)
        result *= d * c
        odd = -(a + m) * (a + b + m) * x / ((a + twice) * (a + twice + 1))
        d = 1.0 / nonzero(1.0 + odd * d)
        c = nonzero(1.0 + odd / c)
        update = d * c
        result *= update
        if abs(update - 1.0) < 3e-15:
            return result
    raise ArithmeticError("incomplete beta continued fraction did not converge")


def _regularized_beta(x, a, b):
    if x <= 0 or x >= 1:
        return x
    coefficient = math.exp(math.lgamma(a + b) - math.lgamma(a) - math.lgamma(b)
                           + a * math.log(x) + b * math.log1p(-x))
    if x < (a + 1) / (a + b + 2):
        return coefficient * _beta_fraction(a, b, x) / a
    return 1.0 - coefficient * _beta_fraction(b, a, 1.0 - x) / b


@lru_cache(maxsize=256)
def t_quantile(probability, df):
    """Invert the Student t distribution for an interior CDF probability."""
    if not 0 < probability < 1 or type(df) is not int or df < 1:
        raise ValueError("t_quantile requires 0 < probability < 1 and positive integer df")
    if probability == 0.5:
        return 0.0
    negative = probability < 0.5
    tail = probability if negative else 1.0 - probability

    def below(t):
        square = t * t
        if tail >= 0.25:
            central = _regularized_beta(square / (df + square), 0.5, df / 2.0)
            return central < 1 - 2 * tail
        survival = 0.5 * _regularized_beta(df / (df + square), df / 2.0, 0.5)
        return survival > tail

    low, high = 0.0, 1.0
    while below(high):
        low, high = high, 2.0 * high
    for _ in range(64):
        mid = (low + high) / 2.0
        if below(mid):
            low = mid
        else:
            high = mid
    answer = (low + high) / 2.0
    return -answer if negative else answer


def mean_interval(values):
    """Return the mean and two-sided 95 % t half-width, with None for unavailable terms."""
    if not values:
        return None, None
    mean = statistics.fmean(values)
    if len(values) < 2:
        return mean, None
    critical = t_quantile((1 + CONFIDENCE) / 2, len(values) - 1)
    return mean, critical * statistics.stdev(values) / math.sqrt(len(values))


def _percentile(sorted_values, proportion):
    index = proportion * (len(sorted_values) - 1)
    lower = int(index)
    fraction = index - lower
    return sorted_values[lower] + fraction * (sorted_values[math.ceil(index)] - sorted_values[lower])


@lru_cache(maxsize=8)
def _bootstrap_indices(size, resamples, seed):
    rng = random.Random(seed)
    population = range(size)
    return [rng.choices(population, k=size) for _ in range(resamples)]


def bootstrap_interval(differences, resamples, seed):
    """Percentile interval for the mean, resampling paired differences as units."""
    if not differences:
        return None, None
    if min(differences) == max(differences):
        return differences[0], differences[0]
    size = len(differences)
    means = sorted(math.fsum(differences[i] for i in sample) / size
                   for sample in _bootstrap_indices(size, resamples, seed))
    tail = (1 - CONFIDENCE) / 2
    return _percentile(means, tail), _percentile(means, 1 - tail)


def hodges_lehmann(differences):
    """Paired location estimate using the median of all Walsh averages."""
    if not differences:
        return None
    averages = [(left + differences[j]) / 2
                for i, left in enumerate(differences) for j in range(i, len(differences))]
    return statistics.median(averages)


def wilcoxon_signed_rank(differences):
    """Return a two-sided signed-rank p-value and its method."""
    if not differences:
        return None, None
    ordered = sorted((abs(value), value > 0) for value in differences if value != 0)
    if not ordered:
        return 1.0, "all_zero"

    # Use twice each midrank, keeping tied ranks integral for the exact distribution.
    ranks = []
    positive = 0
    start = 0
    while start < len(ordered):
        end = start + 1
        while end < len(ordered) and ordered[end][0] == ordered[start][0]:
            end += 1
        rank = start + 1 + end
        ranks.extend([rank] * (end - start))
        positive += rank * sum(sign for _, sign in ordered[start:end])
        start = end

    total = sum(ranks)
    if len(ranks) <= 25:
        counts = [1] + [0] * total
        highest = 0
        for rank in ranks:
            for value in range(highest, -1, -1):
                counts[value + rank] += counts[value]
            highest += rank
        smaller = min(positive, total - positive)
        return min(1.0, 2 * sum(counts[:smaller + 1]) / (1 << len(ranks))), "exact"

    # The variance of the random positive-rank sum uses the actual midranks,
    # including ties. Convert twice the ranks back to ordinary rank units.
    deviation = abs(positive - total / 2) / 2
    deviation = max(0.0, deviation - 0.5)
    sigma = math.sqrt(sum(rank * rank for rank in ranks)) / 4
    return math.erfc(deviation / (math.sqrt(2) * sigma)), "normal"


def holm_bonferroni(p_values):
    """Return step-down adjusted p-values in input order, leaving absent tests empty."""
    tested = sorted((p, i) for i, p in enumerate(p_values) if p is not None)
    adjusted = [None] * len(p_values)
    previous = 0.0
    for rank, (p, index) in enumerate(tested):
        previous = min(1.0, max(previous, (len(tested) - rank) * p))
        adjusted[index] = previous
    return adjusted


def paired_summary(candidate, reference, direction, resamples, seed):
    """Describe paired observations in their supplied seed order."""
    if len(candidate) != len(reference):
        raise ValueError("paired samples must have equal length")
    differences = [left - right for left, right in zip(candidate, reference)]
    mean, width = mean_interval(differences)
    low, high = (mean - width, mean + width) if width is not None else (None, None)
    boot_low, boot_high = bootstrap_interval(differences, resamples, seed)
    deviation = statistics.stdev(differences) if len(differences) >= 2 else 0.0
    p_value, method = wilcoxon_signed_rank(differences)
    increases = sum(value > 0 for value in differences)
    decreases = sum(value < 0 for value in differences)
    favor_candidate, favor_reference = ((decreases, increases) if direction == "lower"
                                           else (increases, decreases))
    regression = ((low > 0 if direction == "lower" else high < 0)
                  if width is not None else None)
    return {
        "candidate_mean": statistics.fmean(candidate) if candidate else None,
        "reference_mean": statistics.fmean(reference) if reference else None,
        "mean_difference": mean, "t_low": low, "t_high": high, "t_half_width": width,
        "bootstrap_low": boot_low, "bootstrap_high": boot_high,
        "d_z": mean / deviation if deviation else None,
        "hodges_lehmann": hodges_lehmann(differences),
        "wilcoxon_p": p_value, "wilcoxon_method": method,
        "favor_policy": favor_candidate, "favor_reference": favor_reference,
        "ties": len(differences) - increases - decreases, "regression": regression,
    }


@contextmanager
def atomic_text(path):
    """Publish a complete output file with a same-directory replacement."""
    path = Path(path)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", newline="\n",
                                     dir=path.parent, prefix=f".{path.name}.", delete=False) as stream:
        temporary = Path(stream.name)
        try:
            yield stream
            stream.close()
            publish_path(temporary.replace, path)
        finally:
            stream.close()
            temporary.unlink(missing_ok=True)


def publish_path(move, destination):
    """Retry a short Windows sharing denial while publishing an output."""
    for delay in (0.01, 0.025, 0.05, 0.1, 0.2, 0.5):
        try:
            move(destination)
            return
        except PermissionError as error:
            if getattr(error, "winerror", None) not in {5, 32, 33}:
                raise
        time.sleep(delay)
    move(destination)


def write_json(path, item, *, pretty=False):
    with atomic_text(path) as stream:
        json.dump(item, stream, ensure_ascii=False, allow_nan=False,
                  indent=2 if pretty else None, separators=None if pretty else (",", ":"))
        stream.write("\n")


def write_tables(directory, stem, columns, rows):
    """Write the same table with CSV empty cells and JSON nulls for unavailable values."""
    def cell(value):
        return json.dumps(value, separators=(",", ":")) if isinstance(value, (dict, list)) else value

    with atomic_text(directory / f"{stem}.csv") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(columns)
        writer.writerows([cell(row[key]) for key in columns] for row in rows)
    write_json(directory / f"{stem}.json", rows)


STAT_FIELDS = (
    "candidate_mean", "reference_mean", "mean_difference", "t_low", "t_high", "t_half_width",
    "bootstrap_low", "bootstrap_high", "d_z", "hodges_lehmann", "wilcoxon_p", "wilcoxon_method",
    "holm_p", "favor_policy", "favor_reference", "ties", "regression",
)


def write_statistics(directory, context_columns, rows):
    """Adjust all nonempty tests within each declared family and publish the table."""
    families = {}
    for row in rows:
        families.setdefault(row["family"], []).append(row)
    for family in families.values():
        for row, adjusted in zip(family, holm_bonferroni([row["wilcoxon_p"] for row in family])):
            row["holm_p"] = adjusted
    write_tables(directory, "stats", (*context_columns, *STAT_FIELDS), rows)
