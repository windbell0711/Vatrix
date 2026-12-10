#ifndef __SPAWNLOGIC_H__
#define __SPAWNLOGIC_H__

#include <cstdint>

#include "../ConstEnums.h"
#include "Board.h"
struct ZombiePicker;

// vx: SpawnLogic: centralized zombie-spawn / boss-target decision layer (Vatrix mod)
namespace SpawnLogic
{
	struct BossFireballDecision
	{
		int							mRow;
		bool						mIsFireBall;
	};

	struct BossTargetDecision
	{
		int							mRow;
		int							mCol;
	};

	struct BossSummonDecision
	{
		ZombieType					mZombieType;
		int							mRow;
	};

	// vx: per-boss variant selection; V1 keeps the vanilla random config,
	// 5-10 delegates its decisions to the Python spawn script
	struct BossSpawnConfig
	{
		BossSummonDecision (*mPickSummon)(Board* theBoard, int theZombieAge, int theSpawnPoints);
		BossFireballDecision (*mPickFireball)(Board* theBoard);
		BossTargetDecision (*mPickRVTarget)(Board* theBoard);
		int (*mPickBungeeCol)(Board* theBoard);
		bool mUsePythonDecisions;
	};

	// vx: boss summon pool; V5 adds a free NORMAL pick (Vatrix mod)
	constexpr int BOSS_ZOMBIE_LIST_COUNT = 13;
	extern const ZombieType			gBossZombieListV5[BOSS_ZOMBIE_LIST_COUNT];
	extern const int				gBossZombieCostV5[BOSS_ZOMBIE_LIST_COUNT];

	// vx: 6-10 gravestone battle pool (Vatrix mod)
	constexpr int GRAVE_ZOMBIE_LIST_COUNT = 8;
	extern const ZombieType			gGraveZombieList[GRAVE_ZOMBIE_LIST_COUNT];
	extern const int				gGraveZombieCost[GRAVE_ZOMBIE_LIST_COUNT];

	constexpr int					BOSS_SUMMON_POINTS_INIT = 8;
	constexpr int					BOSS_SUMMON_POINTS_ADD  = 6;

	int								GetBossZombieCost(ZombieType theZombieType);
	int								GetWaveZombieCost(Board* theBoard, ZombieType theZombieType);

	// vx: per-level wave-composition hook; 6-10 delegates to the Python spawn
	// script, every other level keeps the default C++ picker
	struct WaveSpawnConfig
	{
		ZombieType (*mPickWaveZombieType)(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker);
		bool mComposeAtSpawn; // vx: defer composition until the wave actually spawns
	};

	ZombieType						PickWaveZombieType(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker);
	ZombieType						PickWaveZombieTypeDefault(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker);
	WaveSpawnConfig					GetWaveSpawnConfig(Board* theBoard);
	BossTargetDecision				PickBossRVTarget(Board* theBoard);
	int								PickBossStompRow(Board* theBoard, const intptr_t* theRowArray, int theRowCount);
	int								PickBossBungeeCol(Board* theBoard);
	BossTargetDecision				PickBossBungeeTarget(Board* theBoard, int theColumn, bool aAllowSunFlowerTarget);
	BossSpawnConfig					GetBossConfig(Board* theBoard);
	BossFireballDecision			PickBossFireball(Board* theBoard);
	BossSummonDecision				PickBossSummon(Board* theBoard, int theZombieAge, int theSpawnPoints);
}

#endif // __SPAWNLOGIC_H__
