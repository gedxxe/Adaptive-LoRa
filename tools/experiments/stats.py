# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Standard-library statistics for paired seed replications."""

from contextlib import contextmanager
from functools import lru_cache
import math
from pathlib import Path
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


def holm_bonferroni(p_values):
    """Return step-down adjusted p-values in input order, leaving absent tests empty."""
    tested = sorted((p, i) for i, p in enumerate(p_values) if p is not None)
    adjusted = [None] * len(p_values)
    previous = 0.0
    for rank, (p, index) in enumerate(tested):
        previous = min(1.0, max(previous, (len(tested) - rank) * p))
        adjusted[index] = previous
    return adjusted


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
