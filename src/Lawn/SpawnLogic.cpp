#include "SpawnLogic.h"

#include <algorithm>

#include "Board.h"
#include "../LawnApp.h"
#include "../PvzpLib/PvzpCommon.h"
#include "VxSpawnScript.h"

// vx: boss summon pool moved here from Zombie.cpp (Vatrix mod)
namespace SpawnLogic
{
// vanilla: original 12-entry random pool from the first-commit Zombie.cpp (V1)
const ZombieType gBossZombieListV1[12] = {
	ZombieType::ZOMBIE_TRAFFIC_CONE,
	ZombieType::ZOMBIE_PAIL,
	ZombieType::ZOMBIE_FOOTBALL,
	ZombieType::ZOMBIE_POLEVAULTER,
	ZombieType::ZOMBIE_JACK_IN_THE_BOX,
	ZombieType::ZOMBIE_LADDER,
	ZombieType::ZOMBIE_ZAMBONI,
	ZombieType::ZOMBIE_CATAPULT,
	ZombieType::ZOMBIE_POGO,
	ZombieType::ZOMBIE_NEWSPAPER,
	ZombieType::ZOMBIE_DOOR,
	ZombieType::ZOMBIE_GARGANTUAR,  // vx: must stay last, dropped on row 0
};

const ZombieType gBossZombieListV5[BOSS_ZOMBIE_LIST_COUNT] = {
	ZombieType::ZOMBIE_NORMAL,
	ZombieType::ZOMBIE_DOOR,
	ZombieType::ZOMBIE_NEWSPAPER,
	ZombieType::ZOMBIE_TRAFFIC_CONE,
	ZombieType::ZOMBIE_POLEVAULTER,
	ZombieType::ZOMBIE_PAIL,
	ZombieType::ZOMBIE_JACK_IN_THE_BOX,
	ZombieType::ZOMBIE_CATAPULT,
	ZombieType::ZOMBIE_LADDER,
	ZombieType::ZOMBIE_FOOTBALL,
	ZombieType::ZOMBIE_POGO,
	ZombieType::ZOMBIE_ZAMBONI,
	ZombieType::ZOMBIE_GARGANTUAR,
};

const int gBossZombieCostV5[BOSS_ZOMBIE_LIST_COUNT] = {
	0,  // NORMAL (free, budget-floor pick)
	2,  // DOOR
	2,  // NEWSPAPER
	4,  // TRAFFIC_CONE
	4,  // POLEVAULTER
	6,  // PAIL
	6,  // JACK_IN_THE_BOX
	6,  // CATAPULT
	6,  // LADDER
	8,  // FOOTBALL
	8,  // POGO
	8,  // ZAMBONI
	12, // GARGANTUAR
};

const ZombieType gGraveZombieList[GRAVE_ZOMBIE_LIST_COUNT] = {
	ZombieType::ZOMBIE_NORMAL,
	ZombieType::ZOMBIE_TRAFFIC_CONE,
	ZombieType::ZOMBIE_POLEVAULTER,
	ZombieType::ZOMBIE_DOOR,
	ZombieType::ZOMBIE_PAIL,
	ZombieType::ZOMBIE_JACK_IN_THE_BOX,
	ZombieType::ZOMBIE_LADDER,
	ZombieType::ZOMBIE_DANCER,
};

const int gGraveZombieCost[GRAVE_ZOMBIE_LIST_COUNT] = {
	1,  // NORMAL
	2,  // TRAFFIC_CONE
	3,  // POLEVAULTER
	4,  // DOOR
	5,  // PAIL
	6,  // JACK_IN_THE_BOX
	7,  // LADDER
	8,  // DANCER
};

// vx: zombie cost per pool entry
int GetBossZombieCost(ZombieType theZombieType)
{
	for (int i = 0; i < BOSS_ZOMBIE_LIST_COUNT; i++)
	{
		if (gBossZombieListV5[i] == theZombieType)
		{
			return gBossZombieCostV5[i];
		}
	}
	return 0;
}

// vx: wave budget cost; 6-10 uses its own gravestone point table
int GetWaveZombieCost(Board* theBoard, ZombieType theZombieType)
{
	if (theBoard->IsVxGraveOnlyLevel())
	{
		for (int i = 0; i < GRAVE_ZOMBIE_LIST_COUNT; i++)
		{
			if (gGraveZombieList[i] == theZombieType)
			{
				return gGraveZombieCost[i];
			}
		}
	}
	return GetZombieDefinition(theZombieType).mZombieValue;
}

// vanilla: wave-composition picker moved from Board::PickZombieType
ZombieType PickWaveZombieTypeDefault(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker)
{
	int aPickCount = 0;
	PvzpWeightedArray aZombieWeightArray[ZombieType::NUM_ZOMBIE_TYPES];
	for (int aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType++)
	{
		if (!theBoard->mZombieAllowed[aZombieType])
		{
			continue;
		}

		const ZombieDefinition& aZombieDef = GetZombieDefinition((ZombieType)aZombieType);

		// skip zombie types barred by spawn rules or over budget
		GameMode aGameMode = theBoard->mApp->mGameMode;
		if (aZombieType == ZombieType::ZOMBIE_BUNGEE && theBoard->mApp->IsSurvivalEndless(aGameMode))
		{
			if (!theBoard->IsFlagWave(theWaveIndex))
			{
				continue;
			}
		}
		else if (aGameMode != GameMode::GAMEMODE_CHALLENGE_POGO_PARTY && aGameMode != GameMode::GAMEMODE_CHALLENGE_BOBSLED_BONANZA && aGameMode != GameMode::GAMEMODE_CHALLENGE_AIR_RAID)
		{
			int aFirstAllowedWave = aZombieDef.mFirstAllowedWave;
			// endless mode: zombies appear progressively earlier
			if (theBoard->mApp->IsSurvivalEndless(aGameMode))
			{
				int aFlags = theBoard->GetSurvivalFlagsCompleted();
				int aAllowedWave = aFirstAllowedWave - PvzpAnimateCurve(18, 50, aFlags, 0, 15, PvzpCurves::CURVE_LINEAR);
				aFirstAllowedWave = std::max(aAllowedWave, 1);
			}
			if (theWaveIndex + 1 < aFirstAllowedWave || theZombiePoints < aZombieDef.mZombieValue)
			{
				continue;
			}
		}

		// survival mode: reweight zombies by flags completed
		int aPickWeight = aZombieDef.mPickWeight;
		if (theBoard->mApp->IsSurvivalMode())
		{
			int aFlags = theBoard->GetSurvivalFlagsCompleted();
			if (aZombieType == ZombieType::ZOMBIE_GARGANTUAR || aZombieType == ZombieType::ZOMBIE_ZAMBONI)
			{
				if (theZombiePicker->mZombieTypeCount[aZombieType] >= PvzpAnimateCurve(10, 50, aFlags, 2, 50, PvzpCurves::CURVE_LINEAR))
				{
					continue;
				}
			}
			else if (aZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
			{
				if (theBoard->IsFlagWave(theWaveIndex))
				{
					if (theZombiePicker->mZombieTypeCount[aZombieType] >= PvzpAnimateCurve(14, 100, aFlags, 1, 50, PvzpCurves::CURVE_LINEAR))
					{
						continue;
					}
				}
				else
				{
					if (theZombiePicker->mAllWavesZombieTypeCount[aZombieType] >= PvzpAnimateCurve(10, 110, aFlags, 1, 50, PvzpCurves::CURVE_LINEAR))
					{
						continue;
					}
					aPickWeight = 1000;
				}
			}
			else if (aZombieType == ZombieType::ZOMBIE_NORMAL)
			{
				aPickWeight = PvzpAnimateCurve(10, 50, aFlags, aPickWeight, aPickWeight / 10, PvzpCurves::CURVE_LINEAR);
			}
			else if (aZombieType == ZombieType::ZOMBIE_TRAFFIC_CONE)
			{
				aPickWeight = PvzpAnimateCurve(10, 50, aFlags, aPickWeight, aPickWeight / 4, PvzpCurves::CURVE_LINEAR);
			}
		}
		aZombieWeightArray[aPickCount].mItem = aZombieType;
		aZombieWeightArray[aPickCount].mWeight = aPickWeight;
		aPickCount++;
	}

	// weighted-random pick of a valid zombie type
	return (ZombieType)PvzpPickFromWeightedArray(aZombieWeightArray, aPickCount);
}

// vx: pick the wave-composition variant per level
WaveSpawnConfig GetWaveSpawnConfig(Board* theBoard)
{
	if (theBoard->mApp->IsAdventureMode() && theBoard->mLevel == 60)
		return { nullptr, true };

	return { PickWaveZombieTypeDefault, false };
}

ZombieType PickWaveZombieType(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker)
{
	WaveSpawnConfig aConfig = GetWaveSpawnConfig(theBoard);
	if (aConfig.mUsePythonDecisions)
	{
		ZombieType aType = ZombieType::ZOMBIE_INVALID;
		VxSpawnScript::PickWave(theBoard, theZombiePoints, theWaveIndex, aType);
		return aType;
	}
	return aConfig.mPickWaveZombieType(theBoard, theZombiePoints, theWaveIndex, theZombiePicker);
}

// vanilla: age-based fixed type, then pure-random pick from gBossZombieListV1
BossSummonDecision PickBossSummonV1(Board* theBoard, int theZombieAge, int theSpawnPoints)
{
	BossSummonDecision aSummon{ZombieType::ZOMBIE_NORMAL, -1};

	// vx: row decided first, like the original BossSpawnAttack
	aSummon.mRow = theBoard->PickRowForNewZombie(ZombieType::ZOMBIE_NORMAL);

	if (theZombieAge < 3500)
	{
		aSummon.mZombieType = ZombieType::ZOMBIE_NORMAL;
	}
	else if (theZombieAge < 8000)
	{
		aSummon.mZombieType = ZombieType::ZOMBIE_TRAFFIC_CONE;
	}
	else if (theZombieAge < 12500)
	{
		aSummon.mZombieType = ZombieType::ZOMBIE_PAIL;
	}
	else
	{
		int aZombieTypeCount = LENGTH(gBossZombieListV1);
		if (aSummon.mRow == 0)
		{
			aZombieTypeCount--;  // vx: original excluded GARGANTUAR on row 0
		}
		aSummon.mZombieType = PvzpPickFromArray(gBossZombieListV1, aZombieTypeCount);
	}
	return aSummon;
}

// vanilla: random row, 50/50 fire/ice ball
BossFireballDecision PickBossFireballV1(Board* theBoard)
{
	BossFireballDecision aDecision;
	aDecision.mRow = RandRangeInt(0, theBoard->StageHas6Rows() ? 5 : 4);
	aDecision.mIsFireBall = RandRangeInt(0, 1) == 0;
	return aDecision;
}

// vanilla: random 3x2 block (row 0-3, or 0-4 with 6 rows) + random column
BossTargetDecision PickBossRVTargetV1(Board* theBoard)
{
	BossTargetDecision aTarget;
	aTarget.mRow = RandRangeInt(0, theBoard->StageHas6Rows() ? 4 : 3);
	aTarget.mCol = RandRangeInt(0, 2);
	return aTarget;
}

// vanilla: random 3-column block
int PickBossBungeeColV1(Board* theBoard)
{
	return RandRangeInt(0, 2);
}

int PickBossStompRow(Board* theBoard, const intptr_t* theRowArray, int theRowCount)
{
	return (int)PvzpPickFromArray(theRowArray, theRowCount);
}

BossSummonDecision PickBossSummon(Board* theBoard, int theZombieAge, int theSpawnPoints)
{
	BossSpawnConfig aConfig = GetBossConfig(theBoard);
	if (!aConfig.mUsePythonDecisions)
		return aConfig.mPickSummon(theBoard, theZombieAge, theSpawnPoints);

	BossSummonDecision aSummon{ZombieType::ZOMBIE_NORMAL, -1};
	if (!VxSpawnScript::PickBossSummon(theBoard, theZombieAge, theSpawnPoints, aSummon))
		aSummon.mRow = theBoard->PickRowForNewZombie(ZombieType::ZOMBIE_NORMAL);

	// vx: safe clamp, never restore the old C++ V5 decision
	if (GetBossZombieCost(aSummon.mZombieType) > theSpawnPoints)
		aSummon.mZombieType = ZombieType::ZOMBIE_NORMAL;
	if (aSummon.mRow < 0)
		aSummon.mRow = theBoard->PickRowForNewZombie(aSummon.mZombieType);
	PvzpTraceAndLogLn("Summon: typ %d row %d  (Points: %d/%d)", static_cast<int>(aSummon.mZombieType), aSummon.mRow, GetBossZombieCost(aSummon.mZombieType), theSpawnPoints);
	return aSummon;
}

BossFireballDecision PickBossFireball(Board* theBoard)
{
	BossSpawnConfig aConfig = GetBossConfig(theBoard);
	if (!aConfig.mUsePythonDecisions)
		return aConfig.mPickFireball(theBoard);

	BossFireballDecision aDecision{0, true};
	VxSpawnScript::PickBossFireball(theBoard, aDecision);
	return aDecision;
}

BossTargetDecision PickBossRVTarget(Board* theBoard)
{
	BossSpawnConfig aConfig = GetBossConfig(theBoard);
	if (!aConfig.mUsePythonDecisions)
		return aConfig.mPickRVTarget(theBoard);

	BossTargetDecision aTarget{0, 0};
	VxSpawnScript::PickBossRVTarget(theBoard, aTarget);
	return aTarget;
}

int PickBossBungeeCol(Board* theBoard)
{
	BossSpawnConfig aConfig = GetBossConfig(theBoard);
	if (!aConfig.mUsePythonDecisions)
		return aConfig.mPickBungeeCol(theBoard);

	int aColumn = 0;
	VxSpawnScript::PickBossBungeeCol(theBoard, aColumn);
	return aColumn;
}

// vx: boss bungee cell picker; 5-10 delegates to Python, V1 uses vanilla scoring
BossTargetDecision PickBossBungeeTarget(Board* theBoard, int theColumn, bool aAllowSunFlowerTarget)
{
	BossTargetDecision aTarget{ -1, -1 };
	if (GetBossConfig(theBoard).mUsePythonDecisions)
		VxSpawnScript::PickBossBungeeTarget(theBoard, theColumn, aAllowSunFlowerTarget, aTarget);
	return aTarget;
}

// vx: per-mode boss spawn config; the Challenge final boss keeps the vanilla V1
// algorithm, 5-10 uses the Python spawn script
BossSpawnConfig GetBossConfig(Board* theBoard)
{
	if (theBoard->mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_FINAL_BOSS)
		return { PickBossSummonV1, PickBossFireballV1, PickBossRVTargetV1, PickBossBungeeColV1, false };
	return { nullptr, nullptr, nullptr, nullptr, true };
}
}