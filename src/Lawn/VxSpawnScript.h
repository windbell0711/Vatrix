#ifndef __VXSPAWNSCRIPT_H__
#define __VXSPAWNSCRIPT_H__

#include <vector>

#include "../ConstEnums.h"

class Board;

namespace SpawnLogic
{
	struct BossFireballDecision;
	struct BossSummonDecision;
	struct BossTargetDecision;
}

// vx: Python bridge for the 5-10 / 6-10 spawn-decision callbacks
namespace VxSpawnScript
{
	struct WaveZombiePlan
	{
		ZombieType mType;
		int mRow;
		int mCol;
	};

	bool IsLevelEnabled(Board* theBoard);
	void BeginBoard(Board* theBoard);
	void EndBoard();
	bool HasFailed();

	bool PickWavePlan(Board* theBoard, int theWaveIndex, int theZombiePoints, std::vector<WaveZombiePlan>& theOut);
	bool PickBossSummon(Board* theBoard, int theZombieAge, int theSpawnPoints, SpawnLogic::BossSummonDecision& theOut);
	bool PickBossFireball(Board* theBoard, SpawnLogic::BossFireballDecision& theOut);
	bool PickBossRVTarget(Board* theBoard, SpawnLogic::BossTargetDecision& theOut);
	bool PickBossBungeeCol(Board* theBoard, int& theOut);
	bool PickBossBungeeTarget(Board* theBoard, int theColumn, bool aAllowSunFlowerTarget, SpawnLogic::BossTargetDecision& theOut);
}

#endif // __VXSPAWNSCRIPT_H__
