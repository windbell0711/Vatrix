#ifdef VX_SCRIPT
#include <Python.h>
#endif

#include "VxSpawnScript.h"

#include <filesystem>
#include <fstream>
#include <string>

#include "Board.h"
#include "LawnApp.h"
#include "SeedPacket.h"
#include "SpawnLogic.h"
#include "VxScript.h"
#include "../PvzpLib/PvzpCommon.h"

namespace
{
	bool gFailed = false;
	bool gErrorShown = false;
	// vx: Python zombie constants (zt.*) are the C++ enum value + 100
	constexpr int VX_ZOMBIE_TYPE_OFFSET = 100;

	void SpawnLog(const std::string& theText)
	{
		std::filesystem::path aDir(VX::GetScriptsDir());
		if (aDir.empty())
			return;
		std::ofstream aLog(aDir / "vx_script.log", std::ios::app);
		if (aLog)
			aLog << theText << std::endl;
	}

	void FailOnce(Board* theBoard, const char* theContext)
	{
		if (gFailed)
			return;
		gFailed = true;
		SpawnLog(std::string("[vx] spawn script failed: ") + theContext);
		if (theBoard && !gErrorShown)
		{
			gErrorShown = true;
			theBoard->DisplayAdvice("Spawn script error", MessageStyle::MESSAGE_STYLE_HINT_STAY, AdviceType::ADVICE_NONE);
		}
	}

	int PlayableColCount(Board* theBoard)
	{
		if (theBoard->mApp->IsAdventureMode() && theBoard->mLevel == 50)
			return 5;
		return MAX_GRID_SIZE_X;
	}

	int PlayableRowCount(Board* theBoard)
	{
		return theBoard->StageHas6Rows() ? MAX_GRID_SIZE_Y : MAX_GRID_SIZE_Y - 1;
	}

#ifdef VX_SCRIPT
	PyObject* gSpawnModule = nullptr;
	PyObject* gMakeCtx = nullptr;
	PyObject* gWavePick = nullptr;
	PyObject* gBossSummon = nullptr;
	PyObject* gBossFireball = nullptr;
	PyObject* gBossRVTarget = nullptr;
	PyObject* gBossBungeeCol = nullptr;
	PyObject* gBossBungeeTarget = nullptr;

	class GilLock
	{
	public:
		GilLock()
		{
			mState = PyGILState_Ensure();
		}

		~GilLock()
		{
			PyGILState_Release(mState);
		}

	private:
		PyGILState_STATE mState;
	};

	void LogPythonError(const char* theContext)
	{
		PyObject* aType = nullptr;
		PyObject* aValue = nullptr;
		PyObject* aTraceback = nullptr;
		PyErr_Fetch(&aType, &aValue, &aTraceback);
		PyErr_NormalizeException(&aType, &aValue, &aTraceback);

		std::string aText;
		PyObject* aTracebackModule = PyImport_ImportModule("traceback");
		if (aTracebackModule)
		{
			PyObject* aLines = PyObject_CallMethod(
				aTracebackModule, "format_exception", "OOO",
				aType ? aType : Py_None,
				aValue ? aValue : Py_None,
				aTraceback ? aTraceback : Py_None);
			if (aLines && PyList_Check(aLines))
			{
				Py_ssize_t aCount = PyList_Size(aLines);
				for (Py_ssize_t i = 0; i < aCount; i++)
				{
					PyObject* aLine = PyList_GetItem(aLines, i);
					if (aLine && PyUnicode_Check(aLine))
					{
						const char* aUtf8 = PyUnicode_AsUTF8(aLine);
						if (aUtf8)
							aText += aUtf8;
					}
				}
			}
			Py_XDECREF(aLines);
			Py_DECREF(aTracebackModule);
		}
		if (aText.empty() && aValue)
		{
			PyObject* aValueText = PyObject_Str(aValue);
			if (aValueText && PyUnicode_Check(aValueText))
			{
				const char* aUtf8 = PyUnicode_AsUTF8(aValueText);
				if (aUtf8)
					aText = aUtf8;
			}
			Py_XDECREF(aValueText);
		}

		Py_XDECREF(aType);
		Py_XDECREF(aValue);
		Py_XDECREF(aTraceback);
		PyErr_Clear();

		SpawnLog(std::string("[vx] spawn script error (") + theContext + "):\n" + aText);
	}

	bool FailPythonCall(Board* theBoard, const char* theContext)
	{
		LogPythonError(theContext);
		FailOnce(theBoard, theContext);
		return false;
	}

	bool DictSet(PyObject* theDict, const char* theKey, PyObject* theValue)
	{
		if (!theValue)
			return false;
		int aResult = PyDict_SetItemString(theDict, theKey, theValue);
		Py_DECREF(theValue);
		return aResult == 0;
	}

	bool DictSetInt(PyObject* theDict, const char* theKey, long theValue)
	{
		return DictSet(theDict, theKey, PyLong_FromLong(theValue));
	}

	bool AppendItem(PyObject* theList, PyObject* theItem)
	{
		if (!theItem)
			return false;
		int aResult = PyList_Append(theList, theItem);
		Py_DECREF(theItem);
		return aResult == 0;
	}

	PyObject* BuildRawCtx(Board* theBoard)
	{
		PyObject* aRaw = PyDict_New();
		PyObject* aZombies = PyList_New(0);
		PyObject* aPlants = PyList_New(0);
		if (!aRaw || !aZombies || !aPlants)
		{
			Py_XDECREF(aRaw);
			Py_XDECREF(aZombies);
			Py_XDECREF(aPlants);
			return nullptr;
		}

		for (Zombie* aZombie : theBoard->mZombies)
		{
			if (aZombie->mDead)
				continue;
			PyObject* aDict = Py_BuildValue(
				"{s:i,s:i,s:i,s:i,s:d,s:d,s:i,s:i,s:i,s:i,s:i,s:i}",
				"id", static_cast<int>(theBoard->mZombies.DataArrayGetID(aZombie)),
				"typ", static_cast<int>(aZombie->mZombieType),
				"row", aZombie->mRow,
				"col", theBoard->PixelToGridXKeepOnBoard(static_cast<int>(aZombie->mPosX), static_cast<int>(aZombie->mPosY)),
				"x", aZombie->mPosX,
				"v", aZombie->mVelX,
				"age", aZombie->mAnimCounter,
				"hp", aZombie->mBodyHealth,
				"hp_max", aZombie->mBodyMaxHealth,
				"helm", aZombie->mHelmHealth,
				"helm_max", aZombie->mHelmMaxHealth,
				"slow", aZombie->mChilledCounter);
			if (!AppendItem(aZombies, aDict))
			{
				Py_DECREF(aRaw);
				Py_DECREF(aZombies);
				Py_DECREF(aPlants);
				return nullptr;
			}
		}

		for (Plant* aPlant : theBoard->mPlants)
		{
			if (aPlant->mDead || aPlant->mSquished)
				continue;
			SeedType aSeedType = aPlant->mSeedType == SeedType::SEED_IMITATER ? aPlant->mImitaterType : aPlant->mSeedType;
			PyObject* aDict = Py_BuildValue(
				"{s:i,s:i,s:i,s:i,s:i,s:i,s:i,s:O}",
				"id", static_cast<int>(theBoard->mPlants.DataArrayGetID(aPlant)),
				"typ", static_cast<int>(aSeedType),
				"row", aPlant->mRow,
				"col", aPlant->mPlantCol,
				"age", aPlant->mAnimCounter,
				"hp", aPlant->mPlantHealth,
				"hp_max", aPlant->mPlantMaxHealth,
				"asleep", aPlant->mIsAsleep ? Py_True : Py_False);
			if (!AppendItem(aPlants, aDict))
			{
				Py_DECREF(aRaw);
				Py_DECREF(aZombies);
				Py_DECREF(aPlants);
				return nullptr;
			}
		}

		if (!DictSetInt(aRaw, "level", theBoard->mLevel) ||
			!DictSetInt(aRaw, "row_count", PlayableRowCount(theBoard)) ||
			!DictSetInt(aRaw, "col_count", PlayableColCount(theBoard)))
		{
			if (!PyErr_Occurred())
				PyErr_SetString(PyExc_RuntimeError, "failed to build spawn context");
			Py_DECREF(aZombies);
			Py_DECREF(aPlants);
			Py_DECREF(aRaw);
			return nullptr;
		}
		if (!DictSet(aRaw, "zombies", aZombies))
		{
			if (!PyErr_Occurred())
				PyErr_SetString(PyExc_RuntimeError, "failed to build spawn context");
			Py_DECREF(aPlants);
			Py_DECREF(aRaw);
			return nullptr;
		}
		if (!DictSet(aRaw, "plants", aPlants))
		{
			if (!PyErr_Occurred())
				PyErr_SetString(PyExc_RuntimeError, "failed to build spawn context");
			Py_DECREF(aRaw);
			return nullptr;
		}

		return aRaw;
	}

	PyObject* BuildCtx(Board* theBoard)
	{
		if (!gMakeCtx)
			return nullptr;
		PyObject* aRaw = BuildRawCtx(theBoard);
		if (!aRaw)
			return nullptr;
		PyObject* aCtx = PyObject_CallFunctionObjArgs(gMakeCtx, aRaw, nullptr);
		Py_DECREF(aRaw);
		return aCtx;
	}

	PyObject* MakePool(Board* theBoard, const ZombieType* thePool, int theCount, bool aFilterAllowed)
	{
		PyObject* aList = PyList_New(0);
		if (!aList)
			return nullptr;
		for (int i = 0; i < theCount; i++)
		{
			ZombieType aType = thePool[i];
			if (aFilterAllowed && !theBoard->mZombieAllowed[aType])
				continue;
			if (!AppendItem(aList, PyLong_FromLong(static_cast<int>(aType) + VX_ZOMBIE_TYPE_OFFSET)))
			{
				Py_DECREF(aList);
				return nullptr;
			}
		}
		return aList;
	}

	PyObject* MakeCosts(const ZombieType* thePool, const int* theCosts, int theCount)
	{
		PyObject* aDict = PyDict_New();
		if (!aDict)
			return nullptr;
		for (int i = 0; i < theCount; i++)
		{
			PyObject* aKey = PyLong_FromLong(static_cast<int>(thePool[i]) + VX_ZOMBIE_TYPE_OFFSET);
			PyObject* aValue = PyLong_FromLong(theCosts[i]);
			if (!aKey || !aValue)
			{
				Py_XDECREF(aKey);
				Py_XDECREF(aValue);
				Py_DECREF(aDict);
				return nullptr;
			}
			int aResult = PyDict_SetItem(aDict, aKey, aValue);
			Py_DECREF(aKey);
			Py_DECREF(aValue);
			if (aResult != 0)
			{
				Py_DECREF(aDict);
				return nullptr;
			}
		}
		return aDict;
	}

	PyObject* MakeRowAllowed(Board* theBoard, const ZombieType* thePool, int theCount)
	{
		PyObject* aRows = PyList_New(0);
		if (!aRows)
			return nullptr;
		int aRowCount = PlayableRowCount(theBoard);
		for (int aRow = 0; aRow < aRowCount; aRow++)
		{
			PyObject* aRowList = PyList_New(0);
			if (!aRowList)
			{
				Py_DECREF(aRows);
				return nullptr;
			}
			for (int i = 0; i < theCount; i++)
			{
				ZombieType aType = thePool[i];
				if (!theBoard->RowCanHaveZombieType(aRow, aType))
					continue;
				if (!AppendItem(aRowList, PyLong_FromLong(static_cast<int>(aType) + VX_ZOMBIE_TYPE_OFFSET)))
				{
					Py_DECREF(aRows);
					Py_DECREF(aRowList);
					return nullptr;
				}
			}
			if (!AppendItem(aRows, aRowList))
			{
				Py_DECREF(aRows);
				return nullptr;
			}
		}
		return aRows;
	}

	PyObject* MakeSeedBank(Board* theBoard)
	{
		PyObject* aList = PyList_New(0);
		if (!aList)
			return nullptr;
		if (theBoard->mSeedBank)
		{
			for (int i = 0; i < theBoard->mSeedBank->mNumPackets; i++)
			{
				SeedType aType = theBoard->mSeedBank->mSeedPackets[i].mPacketType;
				if (aType == SeedType::SEED_IMITATER)
					aType = theBoard->mSeedBank->mSeedPackets[i].mImitaterType;
				if (aType == SeedType::SEED_NONE)
					continue;
				if (!AppendItem(aList, PyLong_FromLong(static_cast<int>(aType))))
				{
					Py_DECREF(aList);
					return nullptr;
				}
			}
		}
		return aList;
	}

	PyObject* MakeCells(Board* theBoard, bool aTargeted)
	{
		PyObject* aList = PyList_New(0);
		if (!aList)
			return nullptr;
		for (int x = 0; x < MAX_GRID_SIZE_X; x++)
		{
			for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
			{
				bool aAdd;
				if (aTargeted)
				{
					aAdd = theBoard->BungeeIsTargetingCell(x, y);
				}
				else
				{
					aAdd = theBoard->GetGraveStoneAt(x, y) != nullptr ||
						theBoard->mGridSquareType[x][y] == GridSquareType::GRIDSQUARE_DIRT;
				}
				if (!aAdd)
					continue;
				// vx: callbacks use (row, col) 1-based tuples
				if (!AppendItem(aList, Py_BuildValue("(ii)", y + 1, x + 1)))
				{
					Py_DECREF(aList);
					return nullptr;
				}
			}
		}
		return aList;
	}

	bool GetCallable(const char* theName, PyObject*& theCache, Board* theBoard)
	{
		if (theCache)
			return true;
		if (!gSpawnModule)
		{
			if (!PyErr_Occurred())
				PyErr_SetString(PyExc_RuntimeError, "spawn module is not loaded");
			return FailPythonCall(theBoard, theName);
		}
		PyObject* aCallable = PyObject_GetAttrString(gSpawnModule, theName);
		if (!aCallable || !PyCallable_Check(aCallable))
		{
			Py_XDECREF(aCallable);
			if (!PyErr_Occurred())
				PyErr_Format(PyExc_TypeError, "spawn_logic.%s is not callable", theName);
			return FailPythonCall(theBoard, theName);
		}
		theCache = aCallable;
		return true;
	}

	bool PoolContains(const ZombieType* thePool, int theCount, ZombieType theType)
	{
		for (int i = 0; i < theCount; i++)
		{
			if (thePool[i] == theType)
				return true;
		}
		return false;
	}
#endif
}

namespace VxSpawnScript
{
	bool IsLevelEnabled(Board* theBoard)
	{
		return theBoard && theBoard->mApp && theBoard->mApp->IsAdventureMode() &&
			(theBoard->mLevel == 50 || theBoard->mLevel == 60);
	}

	void EndBoard()
	{
#ifdef VX_SCRIPT
		if (!Py_IsInitialized())
		{
			gSpawnModule = nullptr;
			gMakeCtx = nullptr;
			gWavePick = nullptr;
			gBossSummon = nullptr;
			gBossFireball = nullptr;
			gBossRVTarget = nullptr;
			gBossBungeeCol = nullptr;
			gBossBungeeTarget = nullptr;
			return;
		}
		GilLock aLock;
		Py_XDECREF(gSpawnModule);
		Py_XDECREF(gMakeCtx);
		Py_XDECREF(gWavePick);
		Py_XDECREF(gBossSummon);
		Py_XDECREF(gBossFireball);
		Py_XDECREF(gBossRVTarget);
		Py_XDECREF(gBossBungeeCol);
		Py_XDECREF(gBossBungeeTarget);
		gSpawnModule = nullptr;
		gMakeCtx = nullptr;
		gWavePick = nullptr;
		gBossSummon = nullptr;
		gBossFireball = nullptr;
		gBossRVTarget = nullptr;
		gBossBungeeCol = nullptr;
		gBossBungeeTarget = nullptr;
#endif
	}

	void BeginBoard(Board* theBoard)
	{
		EndBoard();
		gFailed = false;
		gErrorShown = false;
#ifdef VX_SCRIPT
		if (!Py_IsInitialized())
		{
			FailOnce(theBoard, "python is not initialized");
			return;
		}
		GilLock aLock;
		VX::SetupPythonPath();
		PyObject* aImportlib = PyImport_ImportModule("importlib");
		if (aImportlib)
		{
			PyObject* aResult = PyObject_CallMethod(aImportlib, "invalidate_caches", nullptr);
			Py_XDECREF(aResult);
			Py_DECREF(aImportlib);
		}

		PyObject* aModule = PyImport_ImportModule("vx.spawn_logic");
		if (aModule)
		{
			PyObject* aReloaded = PyImport_ReloadModule(aModule);
			Py_DECREF(aModule);
			aModule = aReloaded;
		}
		if (!aModule)
		{
			FailPythonCall(theBoard, "import vx.spawn_logic");
			return;
		}
		gSpawnModule = aModule;

		PyObject* aSpawnModule = PyImport_ImportModule("vx.spawn");
		if (aSpawnModule)
			gMakeCtx = PyObject_GetAttrString(aSpawnModule, "make_ctx");
		Py_XDECREF(aSpawnModule);
		if (!gMakeCtx || !PyCallable_Check(gMakeCtx))
		{
			Py_XDECREF(gMakeCtx);
			gMakeCtx = nullptr;
			if (!PyErr_Occurred())
				PyErr_SetString(PyExc_TypeError, "vx.spawn.make_ctx is not callable");
			FailPythonCall(theBoard, "vx.spawn.make_ctx");
		}
#else
		FailOnce(theBoard, "VX_SCRIPT is disabled");
#endif
	}

	bool HasFailed()
	{
		return gFailed;
	}

	bool PickWave(Board* theBoard, int theZombiePoints, int theWaveIndex, ZombieType& theOutType)
	{
		theOutType = ZombieType::ZOMBIE_INVALID;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aPool = gFailed ? nullptr : MakePool(theBoard, SpawnLogic::gGraveZombieList, SpawnLogic::GRAVE_ZOMBIE_LIST_COUNT, true);
		PyObject* aCosts = gFailed ? nullptr : MakeCosts(SpawnLogic::gGraveZombieList, SpawnLogic::gGraveZombieCost, SpawnLogic::GRAVE_ZOMBIE_LIST_COUNT);
		PyObject* aResult = nullptr;
		if (aCtx && aPool && aCosts && GetCallable("wave_pick", gWavePick, theBoard))
		{
			aResult = PyObject_CallFunction(gWavePick, "OiiiOO", aCtx, theWaveIndex + 1, theBoard->mNumWaves, theZombiePoints, aPool, aCosts);
		}
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "wave_pick");
		}
		else if (aResult == Py_None)
		{
			theOutType = ZombieType::ZOMBIE_INVALID;
		}
		else
		{
			long aType = PyLong_AsLong(aResult);
			long aRawType = aType - VX_ZOMBIE_TYPE_OFFSET;
			if (PyErr_Occurred() || aRawType < static_cast<long>(ZombieType::ZOMBIE_NORMAL) ||
				aRawType >= static_cast<long>(ZombieType::NUM_ZOMBIE_TYPES) ||
				!theBoard->mZombieAllowed[static_cast<ZombieType>(aRawType)] ||
				!PoolContains(SpawnLogic::gGraveZombieList, SpawnLogic::GRAVE_ZOMBIE_LIST_COUNT, static_cast<ZombieType>(aRawType)))
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "wave_pick returned an invalid zombie type");
				aOk = FailPythonCall(theBoard, "wave_pick");
			}
			else
			{
				theOutType = static_cast<ZombieType>(aRawType);
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aPool);
		Py_XDECREF(aCosts);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		(void)theZombiePoints;
		(void)theWaveIndex;
		return false;
#endif
	}

	bool PickBossSummon(Board* theBoard, int theZombieAge, int theSpawnPoints, SpawnLogic::BossSummonDecision& theOut)
	{
		theOut.mZombieType = ZombieType::ZOMBIE_NORMAL;
		theOut.mRow = -1;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aPool = MakePool(theBoard, SpawnLogic::gBossZombieListV5, SpawnLogic::BOSS_ZOMBIE_LIST_COUNT, false);
		PyObject* aCosts = MakeCosts(SpawnLogic::gBossZombieListV5, SpawnLogic::gBossZombieCostV5, SpawnLogic::BOSS_ZOMBIE_LIST_COUNT);
		PyObject* aRows = MakeRowAllowed(theBoard, SpawnLogic::gBossZombieListV5, SpawnLogic::BOSS_ZOMBIE_LIST_COUNT);
		PyObject* aResult = nullptr;
		if (aCtx && aPool && aCosts && aRows && GetCallable("boss_summon", gBossSummon, theBoard))
		{
			aResult = PyObject_CallFunction(gBossSummon, "OiiOOO", aCtx, theZombieAge, theSpawnPoints, aPool, aCosts, aRows);
		}
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "boss_summon");
		}
		else if (!PyTuple_Check(aResult) || PyTuple_Size(aResult) != 2)
		{
			PyErr_SetString(PyExc_TypeError, "boss_summon must return (type, row)");
			aOk = FailPythonCall(theBoard, "boss_summon");
		}
		else
		{
			long aType = PyLong_AsLong(PyTuple_GetItem(aResult, 0));
			PyObject* aRowObject = PyTuple_GetItem(aResult, 1);
			long aRow = aRowObject == Py_None ? -1 : PyLong_AsLong(aRowObject);
			long aRawType = aType - VX_ZOMBIE_TYPE_OFFSET;
			bool aValidRow = aRowObject == Py_None || (aRow >= 1 && aRow <= PlayableRowCount(theBoard));
			if (PyErr_Occurred() || !aValidRow || aRawType < static_cast<long>(ZombieType::ZOMBIE_NORMAL) ||
				aRawType >= static_cast<long>(ZombieType::NUM_ZOMBIE_TYPES) ||
				!PoolContains(SpawnLogic::gBossZombieListV5, SpawnLogic::BOSS_ZOMBIE_LIST_COUNT, static_cast<ZombieType>(aRawType)))
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "boss_summon returned an invalid zombie type");
				aOk = FailPythonCall(theBoard, "boss_summon");
			}
			else
			{
				theOut.mZombieType = static_cast<ZombieType>(aRawType);
				theOut.mRow = aRowObject == Py_None ? -1 : static_cast<int>(aRow - 1);
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aPool);
		Py_XDECREF(aCosts);
		Py_XDECREF(aRows);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		(void)theZombieAge;
		(void)theSpawnPoints;
		return false;
#endif
	}

	bool PickBossFireball(Board* theBoard, SpawnLogic::BossFireballDecision& theOut)
	{
		theOut.mRow = 0;
		theOut.mIsFireBall = true;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aSeedBank = MakeSeedBank(theBoard);
		PyObject* aResult = nullptr;
		if (aCtx && aSeedBank && GetCallable("boss_fireball", gBossFireball, theBoard))
			aResult = PyObject_CallFunction(gBossFireball, "OO", aCtx, aSeedBank);
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "boss_fireball");
		}
		else if (!PyTuple_Check(aResult) || PyTuple_Size(aResult) != 2)
		{
			PyErr_SetString(PyExc_TypeError, "boss_fireball must return (row, is_fireball)");
			aOk = FailPythonCall(theBoard, "boss_fireball");
		}
		else
		{
			long aRow = PyLong_AsLong(PyTuple_GetItem(aResult, 0));
			int aIsFireBall = PyObject_IsTrue(PyTuple_GetItem(aResult, 1));
			if (PyErr_Occurred() || aRow < 1 || aRow > PlayableRowCount(theBoard) || aIsFireBall < 0)
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "boss_fireball returned an invalid decision");
				aOk = FailPythonCall(theBoard, "boss_fireball");
			}
			else
			{
				theOut.mRow = static_cast<int>(aRow - 1);
				theOut.mIsFireBall = aIsFireBall != 0;
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aSeedBank);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		return false;
#endif
	}

	bool PickBossRVTarget(Board* theBoard, SpawnLogic::BossTargetDecision& theOut)
	{
		theOut.mRow = 0;
		theOut.mCol = 0;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aResult = nullptr;
		if (aCtx && GetCallable("boss_rv_target", gBossRVTarget, theBoard))
			aResult = PyObject_CallFunction(gBossRVTarget, "O", aCtx);
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "boss_rv_target");
		}
		else if (!PyTuple_Check(aResult) || PyTuple_Size(aResult) != 2)
		{
			PyErr_SetString(PyExc_TypeError, "boss_rv_target must return (row, col)");
			aOk = FailPythonCall(theBoard, "boss_rv_target");
		}
		else
		{
			long aRow = PyLong_AsLong(PyTuple_GetItem(aResult, 0));
			long aCol = PyLong_AsLong(PyTuple_GetItem(aResult, 1));
			if (PyErr_Occurred() || aRow < 1 || aRow + 1 > PlayableRowCount(theBoard) ||
				aCol < 1 || aCol + 2 > PlayableColCount(theBoard))
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "boss_rv_target returned an invalid target");
				aOk = FailPythonCall(theBoard, "boss_rv_target");
			}
			else
			{
				theOut.mRow = static_cast<int>(aRow - 1);
				theOut.mCol = static_cast<int>(aCol - 1);
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		return false;
#endif
	}

	bool PickBossBungeeCol(Board* theBoard, int& theOut)
	{
		theOut = 0;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aResult = nullptr;
		if (aCtx && GetCallable("boss_bungee_col", gBossBungeeCol, theBoard))
			aResult = PyObject_CallFunction(gBossBungeeCol, "O", aCtx);
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "boss_bungee_col");
		}
		else
		{
			long aCol = PyLong_AsLong(aResult);
			if (PyErr_Occurred() || aCol < 1 || aCol > 3)
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "boss_bungee_col returned an invalid column");
				aOk = FailPythonCall(theBoard, "boss_bungee_col");
			}
			else
			{
				theOut = static_cast<int>(aCol - 1);
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		return false;
#endif
	}

	bool PickBossBungeeTarget(Board* theBoard, int theColumn, bool aAllowSunFlowerTarget, SpawnLogic::BossTargetDecision& theOut)
	{
		theOut.mRow = -1;
		theOut.mCol = -1;
#ifdef VX_SCRIPT
		if (gFailed)
			return false;
		GilLock aLock;
		PyObject* aCtx = BuildCtx(theBoard);
		PyObject* aBlocked = MakeCells(theBoard, false);
		PyObject* aTargeted = MakeCells(theBoard, true);
		PyObject* aResult = nullptr;
		if (aCtx && aBlocked && aTargeted && GetCallable("boss_bungee_target", gBossBungeeTarget, theBoard))
		{
			aResult = PyObject_CallFunction(
				gBossBungeeTarget, "OiOOO", aCtx, theColumn + 1,
				aAllowSunFlowerTarget ? Py_True : Py_False, aBlocked, aTargeted);
		}
		bool aOk = true;
		if (!aResult)
		{
			aOk = FailPythonCall(theBoard, "boss_bungee_target");
		}
		else if (aResult == Py_None)
		{
			theOut.mRow = -1;
			theOut.mCol = -1;
		}
		else if (!PyTuple_Check(aResult) || PyTuple_Size(aResult) != 2)
		{
			PyErr_SetString(PyExc_TypeError, "boss_bungee_target must return (row, col) or None");
			aOk = FailPythonCall(theBoard, "boss_bungee_target");
		}
		else
		{
			long aRow = PyLong_AsLong(PyTuple_GetItem(aResult, 0));
			long aCol = PyLong_AsLong(PyTuple_GetItem(aResult, 1));
			if (PyErr_Occurred() || aRow < 1 || aRow > PlayableRowCount(theBoard) || aCol != theColumn + 1)
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_ValueError, "boss_bungee_target returned an invalid target");
				aOk = FailPythonCall(theBoard, "boss_bungee_target");
			}
			else
			{
				theOut.mRow = static_cast<int>(aRow - 1);
				theOut.mCol = static_cast<int>(aCol - 1);
			}
		}
		Py_XDECREF(aCtx);
		Py_XDECREF(aBlocked);
		Py_XDECREF(aTargeted);
		Py_XDECREF(aResult);
		return aOk;
#else
		(void)theBoard;
		(void)theColumn;
		(void)aAllowSunFlowerTarget;
		return false;
#endif
	}
}
