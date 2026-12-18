"""Default wave composition for adventure 6-10.

This is the shipped reference implementation. To customize it, copy
scripts/templates/spawn_adventure_6_10.py to scripts/spawn_adventure_6_10.py
and edit that file; C++ prefers the player file when present.

wave_pick is called once per wave, right before the wave rises. It returns the
whole wave as a list of (zombie type, row, column) tuples, where row/column
identify a ready gravestone. Returning None or an empty list leaves the wave
empty.
"""

from vx.basic import *
from vx.name import pt, zt, plants_bullet
import vx.rng as rng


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

    by_row: dict[int, list[Grave]] = {}
    for g in graves:
        by_row.setdefault(g.row, []).append(g)
    left_graves = {r: gs[0] for r, gs in by_row.items()}

    plan: list[tuple[int, int, int]] = []
    used: set[tuple[int, int]] = set()
    budget = points

    def rise(zom_typ: int | list[int], grave: Grave | None) -> bool:
        if not grave:
            return False

        def _rise(t: int) -> bool:
            nonlocal budget
            cell = (grave.row, grave.col)
            if t not in costs or costs[t] > budget or cell in used:
                return False
            plan.append((t, grave.row, grave.col))
            used.add(cell)
            budget -= costs[t]
            return True

        if isinstance(zom_typ, int):
            return _rise(zom_typ)
        for t in rng.sample(zom_typ, len(zom_typ)):
            if _rise(t):
                return True
        return False

    # Flag waves: place the flag first on a grave the row strategy will not use.
    if is_flag_wave and zt.flg in costs and costs[zt.flg] <= budget:
        flag_grave = next(
            (g for g in reversed(graves) if left_graves.get(g.row) is not g),
            graves[-1],
        )
        rise(zt.flg, flag_grave)

    row_scores = [rng.uniform(-0.1, 0.1) for _ in range(ctx.row_count)]

    def add_score(row: int, value: float) -> None:
        if 1 <= row <= ctx.row_count:
            row_scores[row - 1] += value

    for z in ctx.zombies:
        add_score(z.row, -z.hp / 100)
    for g in left_graves.values():
        add_score(g.row, g.col)
    for p in ctx.plants:
        if p.typ in (pt.sta, pt.thr, pt.cat, pt.glo, pt.pao):
            add_score(p.row-1, 5)
            add_score(p.row,  -2)
            add_score(p.row+1, 5)
        elif p.typ in (pt.puf, pt.sca):
            add_score(p.row, 1.5)
        elif p.typ in plants_bullet:
            add_score(p.row, 3)
        else:
            add_score(p.row, 1)

    # Lowest-threat row first; every row is visited exactly once.
    row_order = sorted(range(ctx.row_count), key=lambda i: row_scores[i])
    for r in (i + 1 for i in row_order):
        left_grave = left_graves.get(r)
        if left_grave is None:
            continue

        snd_left_grave = None
        for g in graves:
            if g.col > left_grave.col and g.row == r:
                if not snd_left_grave or snd_left_grave.col > snd_left_grave.col:
                    snd_left_grave = g

        ps1 = [p for p in ctx.plants if p.row == r and p.col == left_grave.col - 1]
        ps2 = [p for p in ctx.plants if p.row == r and p.col == left_grave.col - 2]
        ps12 = ps1 + ps2
        ps = [p for p in ctx.plants if p.row == r]
        zs = [z for z in ctx.zombies if z.row == r]

        # Special handling for garlic 1
        for pl in ps:
            if pl.typ == pt.gar:
                if any(p.typ in (pt.nut, pt.tll) and p.col > pl.col for p in ps):
                    if rise(zt.lad, left_grave) or rise(zt.jac, snd_left_grave):
                        continue
                else:
                    rise(zt.jac, snd_left_grave)

        # tactics
        if any(p.typ in (pt.nut, pt.tll) for p in ps12):
            if rise(zt.lad, left_grave):
                continue
        if any(p.typ in (pt.min, pt.cho, pt.squ) for p in ps12):
            if rise(zt.con, left_grave):
                continue
        if any(p.typ in (pt.pum, pt.spi, pt.spr) for p in ps12):
            if rise(zt.jac, left_grave):
                continue
        if zs and sum(z.hp for z in zs) > 300:
            if rise([zt.dan, zt.jac, zt.pol], left_grave):
                continue
        if not any(p.typ == pt.fum for p in ps) and not any(p.typ == pt.glo for p in ctx.plants if r-1 <= p.row <= r+1):
            if rise(zt.dor, left_grave):
                continue
        rise([zt.bkt, zt.con, zt.pol, zt.zom], left_grave)

    # Special handling for garlic 2
    if any(pl.typ == pt.gar for pl in ctx.plants):
        for p in ctx.plants:
            if p.typ == pt.mag:
                rise(zt.dor, left_graves[p.row])

    # Spend the remaining budget.
    for grave in graves:
        if costs[zt.zom] > budget:
            break
        rise(list(costs.keys()), grave)

    return plan or None
