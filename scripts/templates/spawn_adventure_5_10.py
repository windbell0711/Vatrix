"""Template for adventure 5-10 boss decisions.

Copy this file to scripts/spawn_adventure_5_10.py to take control. While the
player file is absent, scripts/answers/spawn_adventure_5_10.py is used.

Rows, columns and waves are 1-based. Zombie types use zt.*; plant and
seed-bank types use pt.*. Use _vx.rand / _vx.rand_range for random choices so
a fixed game seed stays reproducible.

Arguments:
    ctx         current game snapshot (level, grid size, zombies, plants)
    age         boss animation age in game ticks
    points      current summon points
    pool        zombie types available on this level
    costs       zombie type -> summon cost
    row_allowed row_allowed[r - 1] lists the types allowed on row r
    seed_bank   seed types in the conveyor/seed bank
"""

import _vx  # type: ignore

from vx import *


def boss_summon(ctx, age, points, pool, costs, row_allowed):
    """Return (zombie type, row); row None lets C++ choose a legal row."""
    return zt.zom, None


def boss_fireball(ctx, seed_bank):
    """Return (row, is_fireball)."""
    return 1, True


def boss_rv_target(ctx):
    """Return the top-left (row, col) of the 2x3 RV target."""
    return 1, 1


def boss_bungee_col(ctx):
    """Return the first column (1..3) of the three-column bungee block."""
    return 1


def boss_bungee_target(ctx, column, allow_sunflower, blocked_cells, targeted_cells):
    """Return (row, column) or None when there is no bungee target."""
    return None
