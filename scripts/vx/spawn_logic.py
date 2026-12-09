"""Player-editable spawn decisions for 5-10 and 6-10.

5-10 uses boss_summon / boss_fireball / boss_rv_target / boss_bungee_col /
boss_bungee_target. 6-10 uses wave_pick. Rows, columns and waves are 1-based;
row_allowed[r - 1] lists the zombie types allowed on row r. Zombie types use
zt.*, plant and seed-bank types use pt.*. Use _vx.rand / _vx.rand_range for
random choices so a fixed game seed stays reproducible.
"""

import _vx

from .name import pt, zt
from .spawn import Ctx


def _sign(value: int) -> int:
    return (value > 0) - (value < 0)


def _row_stats(ctx: Ctx) -> list[dict]:
    stats = [
        {
            "plant_count": 0,
            "pult_count": 0,
            "melon_count": 0,
            "pot_count": 0,
            "last_col_melon": False,
            "toughness": 0.0,
            "zombie_count": 0,
            "car_count": 0,
            "gargantuar_count": 0,
        }
        for _ in range(ctx.row_count)
    ]

    for plant in ctx.plants:
        stat = stats[plant.row - 1]
        stat["plant_count"] += 1
        if plant.typ == pt.pot:
            stat["pot_count"] += 1
            stat["toughness"] += 0.2
        if plant.typ in (pt.cab, pt.ker, pt.mel, pt.win):
            stat["pult_count"] += 1
            stat["toughness"] += 1.0
            if plant.typ == pt.mel:
                stat["melon_count"] += 1
                stat["toughness"] += 1.0
                if plant.col == 1:
                    stat["last_col_melon"] = True
                    stat["toughness"] += 0.4
                elif plant.col == 2:
                    stat["toughness"] += 0.2

    for zombie in ctx.zombies:
        if zombie.typ in (zt.bos, zt.bun, zt.zom, zt.dor, zt.pap):
            continue
        if zombie.typ not in (zt.ggt, zt.red) and zombie.hp * 5 < zombie.hp_max * 2:
            continue
        stat = stats[zombie.row - 1]
        stat["zombie_count"] += 1
        if zombie.typ in (zt.ggt, zt.red):
            stat["gargantuar_count"] += 1
        if zombie.typ == zt.zbn:
            stat["car_count"] += 1

    return stats


def _pick_row(ctx: Ctx, stats: list[dict], compare, allow) -> int | None:
    best_row = None
    tie_count = 0
    for row in range(1, ctx.row_count + 1):
        if not allow(row, stats[row - 1]):
            continue
        if best_row is None:
            best_row = row
            tie_count = 1
            continue
        result = compare(stats[row - 1], stats[best_row - 1])
        if result == 1:
            best_row = row
            tie_count = 1
        elif result == 0:
            tie_count += 1
            if _vx.rand(tie_count) == 0:
                best_row = row
    return best_row


def _random_choice_if(items, predicate, fallback):
    filtered = [item for item in items if predicate(item)]
    if not filtered:
        return fallback
    return filtered[_vx.rand_range(0, len(filtered) - 1)]


def _row_allows(row_allowed: list[list[int]], row: int, typ: int) -> bool:
    return 1 <= row <= len(row_allowed) and typ in row_allowed[row - 1]


def _score_bungee_steal(plant, stats: list[dict]) -> int:
    stat = stats[plant.row - 1]
    is_pult = plant.typ in (pt.cab, pt.ker, pt.mel, pt.win)
    score = 0
    if stat["zombie_count"] >= 2:
        score += 3
    if is_pult and stat["pult_count"] <= 3:
        score += 2
    if is_pult and plant.col == 5:
        score += 2
    if is_pult and plant.col == 4:
        score += 1
    if plant.typ == pt.mel:
        score += 3
    if plant.typ == pt.ker:
        score += 3 if stat["gargantuar_count"] > 0 else 1
    return score


def wave_pick(ctx: Ctx, wave: int, wave_count: int, points: int,
              pool: list[int], costs: dict[int, int]) -> int | None:
    if ctx.level != 60 or points <= 0:
        return None
    for typ in reversed(pool):
        if costs[typ] < points:
            return typ
    return zt.zom


def boss_summon(ctx: Ctx, age: int, points: int, pool: list[int],
                costs: dict[int, int], row_allowed: list[list[int]]) -> tuple[int, int | None]:
    stats = _row_stats(ctx)

    if age < 3500:
        typ = zt.zom
        row = _pick_row(
            ctx,
            stats,
            lambda a, b: _sign(b["pult_count"] - a["pult_count"]),
            lambda row, stat: True,
        )
    elif age < 8000:
        typ = zt.con
        row = _pick_row(
            ctx,
            stats,
            lambda a, b: _sign(b["toughness"] - a["toughness"]),
            lambda row, stat: stat["zombie_count"] <= 1,
        )
    elif age < 12500:
        typ = zt.bkt
        row = _pick_row(
            ctx,
            stats,
            lambda a, b: _sign((a["zombie_count"] * 5 - a["toughness"]) -
                               (b["zombie_count"] * 5 - b["toughness"])),
            lambda row, stat: stat["zombie_count"] <= 3,
        )
    elif points <= 8:
        row = _pick_row(
            ctx,
            stats,
            lambda a, b: _sign(b["toughness"] - a["toughness"]),
            lambda row, stat: True,
        )
        typ = _random_choice_if(
            [zt.zom, zt.dor, zt.pap],
            lambda t: costs[t] <= points and _row_allows(row_allowed, row, t),
            zt.zom,
        )
    else:
        row = _pick_row(
            ctx,
            stats,
            lambda a, b: _sign(b["toughness"] - a["toughness"]),
            lambda row, stat: stat["zombie_count"] <= 1,
        )
        if row is None:
            row = _vx.rand_range(1, min(ctx.row_count, 5))

        stat = stats[row - 1]
        if stat["toughness"] < 2.0:
            tactic = [zt.lad, zt.pog, zt.pol]
        elif stat["toughness"] < 4.0:
            tactic = [zt.pog, zt.ggt, zt.ftb, zt.jac, zt.ftb]
        elif stat["last_col_melon"] and stat["zombie_count"] > 0:
            tactic = [zt.ctp]
        else:
            tactic = [zt.ftb, zt.jac, zt.ggt, zt.pol]

        typ = _random_choice_if(
            tactic,
            lambda t: costs[t] <= points
            and _row_allows(row_allowed, row, t)
            and not (stat["car_count"] > 0 and t == zt.zbn)
            and not (stat["gargantuar_count"] > 0 and t == zt.ggt)
            and not (stat["zombie_count"] == 0 and t == zt.jac),
            zt.zom,
        )

    if costs[typ] > points:
        typ = zt.zom
    return typ, row


def boss_fireball(ctx: Ctx, seed_bank: list[int]) -> tuple[int, bool]:
    stats = _row_stats(ctx)
    row = _pick_row(
        ctx,
        stats,
        lambda a, b: _sign((a["toughness"] - a["zombie_count"] * 5) -
                           (b["toughness"] - b["zombie_count"] * 5)),
        lambda row, stat: True,
    )
    if row is None:
        row = 1
    return row, pt.ice not in seed_bank


def boss_rv_target(ctx: Ctx) -> tuple[int, int]:
    stats = _row_stats(ctx)
    best_row = None
    best_col = None
    best_score = 0
    tie_count = 0

    for row in range(1, min(4, ctx.row_count - 1) + 1):
        for col in range(1, min(3, ctx.col_count - 2) + 1):
            plant_count = 0
            melon_count = 0
            last_col_melons = 0
            for plant in ctx.plants:
                if plant.row < row or plant.row > row + 1:
                    continue
                if plant.col < col or plant.col > col + 2:
                    continue
                plant_count += 1
                if plant.typ == pt.mel:
                    melon_count += 1
                    if plant.col == 5:
                        last_col_melons += 1
            score = (plant_count + melon_count * 2 + last_col_melons +
                     (stats[row - 1]["zombie_count"] + stats[row]["zombie_count"]) * 2)
            if best_row is None or score > best_score:
                best_row = row
                best_col = col
                best_score = score
                tie_count = 1
            elif score == best_score:
                tie_count += 1
                if _vx.rand(tie_count) == 0:
                    best_row = row
                    best_col = col

    return (best_row if best_row is not None else 1,
            best_col if best_col is not None else 1)


def boss_bungee_col(ctx: Ctx) -> int:
    stats = _row_stats(ctx)
    best_col = None
    best_score = 0

    for col in range(1, min(3, ctx.col_count - 2) + 1):
        block_score = 0
        for i in range(3):
            col_best = 0
            for plant in ctx.plants:
                if plant.col != col + i:
                    continue
                col_best = max(col_best, _score_bungee_steal(plant, stats))
            block_score += col_best
        if best_col is None or block_score > best_score:
            best_col = col
            best_score = block_score

    return best_col if best_col is not None else 1


def boss_bungee_target(ctx: Ctx, column: int, allow_sunflower: bool,
                       blocked_cells: list[tuple[int, int]],
                       targeted_cells: list[tuple[int, int]]) -> tuple[int, int] | None:
    stats = _row_stats(ctx)
    blocked = set(blocked_cells)
    targeted = set(targeted_cells)
    best = None
    best_score = -1

    for row in range(1, ctx.row_count + 1):
        cell = (row, column)
        if cell in blocked or cell in targeted:
            continue

        cell_score = 0
        plants_at_cell = [p for p in ctx.plants if p.row == row and p.col == column]
        if plants_at_cell:
            best_plant_score = -1
            for plant in plants_at_cell:
                if not allow_sunflower and plant.typ in (pt.sun, pt.twi, pt.ssh):
                    continue
                if plant.typ in (pt.gra, pt.pao):
                    continue
                best_plant_score = max(best_plant_score, _score_bungee_steal(plant, stats))
            if best_plant_score < 0:
                continue
            cell_score = best_plant_score

        if best is None or cell_score > best_score:
            best = cell
            best_score = cell_score

    return best
