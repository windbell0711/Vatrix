"""Shared spawn-script context.

Rows and columns are 1-based; zombie types use zt.* and plant types use pt.*.
"""

from dataclasses import dataclass

from .basic import Plant, Zombie


@dataclass(frozen=True)
class Ctx:
    level: int
    row_count: int
    col_count: int
    zombies: list[Zombie]
    plants: list[Plant]


def make_ctx(raw: dict) -> Ctx:
    zombies = [
        Zombie(
            id=z["id"],
            typ=z["typ"] + 100,
            row=z["row"] + 1,
            col=z["col"] + 1,
            x=z["x"],
            v=z["v"],
            age=z["age"],
            hp=z["hp"],
            hp_max=z["hp_max"],
            helm=z["helm"],
            helm_max=z["helm_max"],
            slow=z["slow"],
        )
        for z in raw["zombies"]
    ]
    plants = [
        Plant(
            id=p["id"],
            typ=p["typ"],
            row=p["row"] + 1,
            col=p["col"] + 1,
            age=p["age"],
            hp=p["hp"],
            hp_max=p["hp_max"],
            asleep=p["asleep"],
        )
        for p in raw["plants"]
    ]
    return Ctx(
        level=raw["level"],
        row_count=raw["row_count"],
        col_count=raw["col_count"],
        zombies=zombies,
        plants=plants,
    )
