"""Default wave composition for adventure 6-10.

This is the shipped reference implementation. To customize it, copy
scripts/templates/spawn_adventure_6_10.py to scripts/spawn_adventure_6_10.py
and edit that file; C++ prefers the player file when present.

wave_pick is called once per wave, right before the wave rises. It returns the
whole wave as a list of (zombie type, row, column) tuples, where row/column
identify a ready gravestone. Returning None or an empty list leaves the wave
empty.
"""

import _vx  # type: ignore

from vx.basic import Ctx
from vx.name import zt


def wave_pick(
    ctx: Ctx,
    wave: int,
    wave_count: int,
    points: int,
    pool: list[int],
    costs: dict[int, int],
    is_flag_wave: bool,
    is_final_wave: bool,
) -> list[tuple[int, int, int]] | None:
    if ctx.level != 60 or points <= 0:
        return None

    graves = sorted((g for g in ctx.graves if g.ready), key=lambda g: (g.row, g.col))
    if not graves:
        return None

    plan: list[tuple[int, int, int]] = []
    budget = points

    if is_flag_wave and zt.flg in costs and costs[zt.flg] <= budget:
        grave = graves.pop(0)
        plan.append((zt.flg, grave.row, grave.col))
        budget -= costs[zt.flg]

    for grave in graves:
        options = [typ for typ in pool if typ != zt.flg and costs[typ] <= budget]
        if not options:
            break
        best_cost = max(costs[typ] for typ in options)
        best = [typ for typ in options if costs[typ] == best_cost]
        typ = best[_vx.rand_range(0, len(best) - 1)] if len(best) > 1 else best[0]
        plan.append((typ, grave.row, grave.col))
        budget -= costs[typ]

    return plan or None
