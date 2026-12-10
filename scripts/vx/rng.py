import _vx  # type: ignore

from bisect import bisect_right as _bisect_right
from collections.abc import Sequence
from itertools import accumulate as _accumulate
from math import isfinite as _isfinite
from operator import index as _index
from typing import Optional


__all__ = [
    "getrandbits",
    "random",
    "uniform",
    "randrange",
    "randint",
    "choice",
    "choices",
    "shuffle",
    "sample",
]


def getrandbits(k: int) -> int:
    """Return a non-negative integer with k random bits."""
    k = _index(k)
    if k < 0:
        raise ValueError("number of bits must be non-negative")
    result = 0
    while k >= 30:
        result = (result << 30) | _vx.rand(1 << 30)
        k -= 30
    if k:
        result = (result << k) | _vx.rand(1 << k)
    return result

def _randbelow(n: int) -> int:
    if n <= 0:
        raise ValueError("n must be > 0")
    k = n.bit_length()
    while True:
        r = getrandbits(k)
        if r < n:
            return r

def random() -> float:
    """Return a game-seeded float in [0.0, 1.0)."""
    return getrandbits(30) / float(1 << 30)

def uniform(a: float, b: float) -> float:
    """Return a random float N such that a <= N <= b (or b <= N <= a)."""
    return a + (b - a) * random()

def randrange(start: int, stop: Optional[int] = None, step: int = 1) -> int:
    """Return a random element from range(start, stop, step)."""
    start = _index(start)
    if stop is None:
        start, stop = 0, start
    else:
        stop = _index(stop)
    step = _index(step)
    values = range(start, stop, step)
    if len(values) == 0:
        raise ValueError("empty range for randrange()")
    return start + step * _randbelow(len(values))

def randint(a: int, b: int) -> int:
    """Return a random integer N such that a <= N <= b."""
    return randrange(_index(a), _index(b) + 1)

def choice(seq: Sequence):
    """Return a random element from the non-empty sequence seq."""
    n = len(seq)
    if n == 0:
        raise IndexError("Cannot choose from an empty sequence")
    return seq[_randbelow(n)]

def choices(population: Sequence, weights=None, *, cum_weights=None, k: int = 1) -> list:
    """Return a k sized list of elements chosen with replacement."""
    n = len(population)
    if cum_weights is None:
        if weights is None:
            if n == 0:
                if k == 0:
                    return []
                raise IndexError("list index out of range")
            return [population[_randbelow(n)] for _ in range(k)]
        cum_weights = list(_accumulate(weights))
    elif weights is not None:
        raise TypeError("Cannot specify both weights and cumulative weights")

    if len(cum_weights) != n:
        raise ValueError("The number of weights does not match the population")
    if n == 0:
        raise IndexError("list index out of range")
    total = cum_weights[-1] + 0.0
    if total <= 0.0:
        raise ValueError("Total of weights must be greater than zero")
    if not _isfinite(total):
        raise ValueError("Total of weights must be finite")
    hi = n - 1
    return [population[_bisect_right(cum_weights, random() * total, 0, hi)] for _ in range(k)]

def shuffle(x: list) -> None:
    """Shuffle the sequence x in place."""
    for i in range(len(x) - 1, 0, -1):
        j = _randbelow(i + 1)
        x[i], x[j] = x[j], x[i]

def sample(population: Sequence, k: int, *, counts=None) -> list:
    """Return a k length list of unique elements chosen from population."""
    if not isinstance(population, Sequence):
        raise TypeError("Population must be a sequence.  For dicts or sets, use sorted(d).")
    n = len(population)
    if counts is not None:
        cum_counts = list(_accumulate(counts))
        if len(cum_counts) != n:
            raise ValueError("The number of counts does not match the population")
        total = cum_counts.pop()
        if not isinstance(total, int):
            raise TypeError("Counts must be integers")
        if total <= 0:
            raise ValueError("Total of counts must be greater than zero")
        selections = sample(range(total), k)
        return [population[_bisect_right(cum_counts, s)] for s in selections]

    if not 0 <= k <= n:
        raise ValueError("Sample larger than population or is negative")
    result = [None] * k
    pool = list(population)
    for i in range(k):
        j = _randbelow(n - i)
        result[i] = pool[j]
        pool[j] = pool[n - i - 1]
    return result
