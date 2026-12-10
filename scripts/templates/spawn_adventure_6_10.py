"""Template for adventure 6-10 wave composition.

Copy this file to scripts/spawn_adventure_6_10.py to take control. While the
player file is absent, scripts/answers/spawn_adventure_6_10.py is used.

Rows, columns and waves are 1-based. Zombie types use zt.*; plant types use
pt.*. Use _vx.rand / _vx.rand_range for random choices so a fixed game seed
stays reproducible.

wave_pick is called once per wave, right before the wave rises. Return the
whole wave as a list of (zombie type, row, column) tuples, where row/column
identify a ready gravestone from ctx.graves. Return None or [] to leave the
wave empty.

Arguments:
    ctx            live game snapshot (level, grid size, zombies, plants, graves)
    wave           current wave, 1-based
    wave_count     total number of waves
    points         zombie point budget for the whole wave
    pool           zombie types available on this wave (flag waves add zt.flg)
    costs          zombie type -> point cost
    is_flag_wave   whether this is a flag wave
    is_final_wave  whether this is the last wave
"""

import _vx  # type: ignore

from vx import *


def wave_pick(ctx, wave, wave_count, points, pool, costs, is_flag_wave, is_final_wave):
    """Return [(typ, row, col), ...] for the whole wave, or None."""
    graves = sorted((g for g in ctx.graves if g.ready), key=lambda g: (g.row, g.col))
    if not graves:
        return None

    plan = []
    budget = points

    if is_flag_wave and zt.flg in costs and costs[zt.flg] <= budget:
        grave = graves.pop(0)
        plan.append((zt.flg, grave.row, grave.col))
        budget -= costs[zt.flg]

    for grave in graves:
        options = [typ for typ in pool if typ != zt.flg and costs[typ] <= budget]
        if not options:
            break
        typ = options[_vx.rand_range(0, len(options) - 1)]
        plan.append((typ, grave.row, grave.col))
        budget -= costs[typ]

    return plan or None
