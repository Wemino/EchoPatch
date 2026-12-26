#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Core/EngineInterface.cpp"
#include "../../Engine/Fixes/HavokPhysicsFix.cpp"
#include <algorithm>

static double jumpElapsedTime = -1.0;
static double swimJumpElapsedTime = -1.0;
static double cameraBlendRotationTime = 0.0;
static double turningWindowRealTime = 0.0;
static double turningWindowFrameTime = 0.0;
static double lastGroundTime = 0.0;
static double steepGroundTime = 0.0;
static double previousRecoilTime = 0.0;
static double previousRecoilFrameTime = 0.0;
static float turningRate = 0.0f;
static float recoilDecayStart = 0.03f;
static float previousRecoil = 0.0f;
static float effectTicksPerSecond = 100000.0f;
static double effectTickLength = 0.00001;
static float cameraSmoothingFrameTime = 1.0f / 60.0f;
static float stairsBrakeRange = 1000.0f;
static float steepGroundPosition[3] = {};
static bool previousJumpState = false;
static bool previousSwimJumpState = false;

struct SplashEntry
{
    uint64_t key;
    double lastTime;
    uint32_t tick;
    int substep;
};
static std::array<SplashEntry, 64> splashCache{};
static std::unordered_map<int, float> waveUpdateAccumulators;
static size_t splashIndex = 0;

// ======================
// HighFPSFixes
// ======================

static void __fastcall UpdateWaveProp_Hook(int thisPtr, int, float frameDelta)
{
	// 'frameDelta' is scaled by slow-mo
	float waveStep = static_cast<float>(TARGET_FRAME_TIME * g_State.simulationTimeScale);
	if (waveStep <= 0.0f)
		return;

	// The start-up frames of the water aren't scaled
	if (frameDelta > waveStep * 5)
		waveStep = static_cast<float>(TARGET_FRAME_TIME);

	// Updates water wave propagation at fixed time intervals for consistent simulation
	float& waveUpdateAccumulator = waveUpdateAccumulators[thisPtr];
	waveUpdateAccumulator += frameDelta;

	if (waveUpdateAccumulator > waveStep * 5)
		waveUpdateAccumulator = waveStep * 5;

	while (waveUpdateAccumulator >= waveStep)
	{
		UpdateWaveProp(thisPtr, waveStep);
		waveUpdateAccumulator -= waveStep;
	}
}

// The game takes the speed of one frame, at high FPS that is mostly jitter
static double __fastcall GetMaxRecentVelocityMag_Hook(int thisPtr, int)
{
	static float startPos[3] = {};
	static double startTime = 0.0;
	static double lastTime = 0.0;
	static double speed = 0.0;

	// 'm_vLastPos' is before 'm_vLastVel'
	const float* pos = reinterpret_cast<const float*>(thisPtr) - 3;
	double time = g_State.totalGameTime;
	bool isStarting = time - lastTime > g_State.simulationFrameTime + 0.05;
	lastTime = time;

	// The position is from before the last frame
	time -= g_State.simulationFrameTime;
	double elapsedTime = time - startTime;

	// In slow motion the player is faster than the game and needs less game time
	if (isStarting || elapsedTime >= MIN_TARGET_FRAME_TIME * 2 * sqrt(g_State.simulationTimeScale))
	{
		float dx = pos[0] - startPos[0];
		float dy = pos[1] - startPos[1];
		float dz = pos[2] - startPos[2];
		double newSpeed = isStarting ? GetMaxRecentVelocityMag(thisPtr) : sqrt(dx * dx + dy * dy + dz * dz) / elapsedTime;
		float idleSpeed = *reinterpret_cast<float*>(thisPtr - 0x384); // m_fForceIdleVel

		// A start without game time gives 0, a speed near the limit would switch the animation constantly
		if ((isStarting && newSpeed == 0.0) || (speed >= idleSpeed && newSpeed >= idleSpeed * 0.9))
		{
			newSpeed = std::max(newSpeed, static_cast<double>(idleSpeed));
		}

		speed = newSpeed;
		memcpy(startPos, pos, sizeof(startPos));
		startTime = time;
	}

	return speed;
}

static void __cdecl PolyGridFXCollisionHandlerCB_Hook(int hBody1, int hBody2, int* a3, int* a4, float a5, BYTE* a6, int a7)
{
	uint32_t b1 = static_cast<uint32_t>(hBody1);
	uint32_t b2 = static_cast<uint32_t>(hBody2);

	// Create order-independent key so (A,B) and (B,A) collisions map to the same entry
	uint64_t key = (b1 < b2) ? (uint64_t(b2) << 32) | b1 : (uint64_t(b1) << 32) | b2;

	double currentGameTime = g_State.totalGameTime;

	// Search for existing entry in circular buffer cache
	SplashEntry* foundEntry = nullptr;
	for (auto& entry : splashCache)
	{
		if (entry.key == key)
		{
			foundEntry = &entry;
			break;
		}
	}

	// Only process splash if this pair hasn't splashed this frame
	bool isAllowed = !foundEntry || (currentGameTime - foundEntry->lastTime) >= TARGET_FRAME_TIME;

	// Physics ticks are at 60Hz already, only the other substeps of one would add ripples
	if (foundEntry && HavokPhysicsFix)
	{
		isAllowed = foundEntry->tick != s_worldTick || foundEntry->substep == s_substep;
	}

	if (isAllowed)
	{
		PolyGridFXCollisionHandlerCB(hBody1, hBody2, a3, a4, a5, a6, a7);

		if (foundEntry)
		{
			*foundEntry = { key, currentGameTime, s_worldTick, s_substep };
		}
		else
		{
			// Overwrite oldest entry in circular buffer (size 64)
			splashCache[splashIndex] = { key, currentGameTime, s_worldTick, s_substep };
			splashIndex = (splashIndex + 1) % splashCache.size();
		}
	}
	else
	{
		// The contact is solid unless the handler sets 'bIgnoreCollision'
		*a6 = 1;
	}
}

static void __fastcall UpdateRotation_Hook(int thisPtr, int)
{
	int playerCamera = *(int*)(MemoryHelper::ReadMemory<int>(g_State.playerMgrAddr) + 0x28);
	int cameraDesc = *(int*)(playerCamera + 0x190);

	bool isBlending = (cameraDesc == 29 || cameraDesc == 30) && !TimerIsTimedOut(playerCamera + 0x80);
	if (!isBlending || IsTargetFrameDue(cameraBlendRotationTime))
	{
		UpdateRotation(thisPtr);
	}
}

static double __fastcall GetFrictionElapsedS_Hook(int thisPtr, int)
{
	double elapsedTime = GetTimerElapsedS(thisPtr);

	// The first frame on the ground brakes as long as a 60 FPS frame
	double brakeTime = std::min(g_State.totalRealTime - lastGroundTime, static_cast<double>(TARGET_FRAME_TIME));
	return brakeTime > g_State.realFrameTime ? elapsedTime * brakeTime / g_State.realFrameTime : elapsedTime;
}

void __fastcall MoveLocalSolidObject_Hook(int* thisPtr, int)
{
	bool bSwimJumped = *((BYTE*)thisPtr + 121);

	// Detect jump out of water start
	if (!previousSwimJumpState && bSwimJumped)
	{
		swimJumpElapsedTime = 0.0;
	}
	previousSwimJumpState = bSwimJumped;

	// Gravity is off on the first frame of a jump out of water, keep the jump velocity for the length of a 60 FPS frame
	if (!bSwimJumped || swimJumpElapsedTime < 0.0 || swimJumpElapsedTime + g_State.realFrameTime * 0.5 >= TARGET_FRAME_TIME)
	{
		swimJumpElapsedTime = -1.0;
		MoveLocalSolidObject(thisPtr);
		return;
	}

	DWORD physicsLT = MemoryHelper::ReadMemory<DWORD>(g_State.physicsLTAddr);
	int hObject = thisPtr[4];
	float velocity[3];
	EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_GetVelocity, hObject, velocity);
	float jumpVelocity = velocity[1];

	MoveLocalSolidObject(thisPtr);

	EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_GetVelocity, hObject, velocity);
	if (velocity[1] > 0.0f && velocity[1] < jumpVelocity)
	{
		velocity[1] = jumpVelocity;
		EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_SetVelocity, hObject, velocity);
	}

	swimJumpElapsedTime += g_State.realFrameTime;
}

static float __cdecl TurningPerturbRate(int accuracyMgr, float oneMinusDot, float frameTime, float* forward)
{
	// The game divides how far the camera turned by the frame time, which shrinks with the frame time, measure the turn over a 60 FPS frame instead
	turningWindowRealTime += g_State.realFrameTime;
	turningWindowFrameTime += frameTime;

	if (turningWindowRealTime < MIN_TARGET_FRAME_TIME)
	{
		// Keep the forward from the start of the window
		float* lastForward = reinterpret_cast<float*>(accuracyMgr + 0x8);
		forward[0] = lastForward[0];
		forward[1] = lastForward[1];
		forward[2] = lastForward[2];
		return turningRate;
	}

	if (turningWindowFrameTime > 0.0)
	{
		double windowScale = TARGET_FRAME_TIME / turningWindowRealTime;
		double turnAngle = std::acos(std::clamp(1.0 - oneMinusDot, -1.0, 1.0)) * windowScale;
		turningRate = static_cast<float>((1.0 - std::cos(turnAngle)) / (turningWindowFrameTime * windowScale));
	}

	turningWindowRealTime = 0.0;
	turningWindowFrameTime = 0.0;
	return turningRate;
}

// Replaces the division by the frame time in the turning perturb, the forward is in st1 and st2 and on the stack
static __declspec(naked) void TurningPerturbRate_Hook()
{
	__asm
	{
		sub esp, 16
		fstp dword ptr [esp + 12]
		fstp dword ptr [esp + 4]
		fstp dword ptr [esp]
		mov eax, [esp + 44]
		mov [esp + 8], eax
		mov eax, esp
		push eax
		push dword ptr [esp + 32]
		push dword ptr [esp + 20]
		push edi
		call TurningPerturbRate
		add esp, 16
		fstp dword ptr [esp + 12]
		fld dword ptr [esp]
		fld dword ptr [esp + 4]
		fld dword ptr [esp + 12]
		mov eax, [esp + 8]
		mov [esp + 44], eax
		fst dword ptr [esp + 28]
		add esp, 16
		ret
	}
}

static float __cdecl MovementEncodingFrameTime(int hObject)
{
	// 0x2C = elapsed seconds, 0x48 / 0x4C = time scale
	int timer = *reinterpret_cast<int*>(hObject + 0x4C);
	if (!timer || *reinterpret_cast<unsigned int*>(timer + 0x48) == 0)
		return static_cast<float>(g_State.simulationFrameTime);

	// The animation moves by the player timer, which is scaled on top of the simulation timer
	return *reinterpret_cast<float*>(timer + 0x2C) * *reinterpret_cast<unsigned int*>(timer + 0x4C) / *reinterpret_cast<unsigned int*>(timer + 0x48);
}

// Replaces 'ILTClient::GetFrameTime' in 'CMoveMgr::UpdateMovementEncoding', esi = CMoveMgr
static __declspec(naked) void MovementEncodingFrameTime_Hook()
{
	__asm
	{
		push dword ptr [esi + 0x10]
		call MovementEncodingFrameTime
		add esp, 4
		ret
	}
}

static void __fastcall UpdatePushers_Hook(int thisPtr, int)
{
	DWORD physicsLT = MemoryHelper::ReadMemory<DWORD>(g_State.physicsLTAddr);
	int hObject = *reinterpret_cast<int*>(thisPtr + 0x10);

	float previousVelocity[3];
	EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_GetVelocity, hObject, previousVelocity);

	UpdatePushers(thisPtr);

	float velocity[3];
	EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_GetVelocity, hObject, velocity);
	if (velocity[0] == previousVelocity[0] && velocity[1] == previousVelocity[1] && velocity[2] == previousVelocity[2])
		return;

	// Pushers add their push to the velocity every frame
	float pushScale = static_cast<float>(GetFrameScale());
	for (int i = 0; i < 3; i++)
	{
		velocity[i] = previousVelocity[i] + (velocity[i] - previousVelocity[i]) * pushScale;
	}
	EngineInterface::CallOffset<int>(physicsLT, EngineInterface::Physics_SetVelocity, hObject, velocity);
}

static void __fastcall UpdateGotoNodeMovement_Hook(int thisPtr, int)
{
	static float windowPosition[3] = {};
	static double windowTime = 0.0;

	int hGotoNode = *reinterpret_cast<int*>(MemoryHelper::ReadMemory<int>(g_State.playerMgrAddr) + 0x620);
	if (!hGotoNode)
	{
		windowTime = 0.0;
		return;
	}

	float* lastPosition = reinterpret_cast<float*>(thisPtr + 0x428);
	if (windowTime == 0.0)
	{
		memcpy(windowPosition, lastPosition, sizeof(windowPosition));
	}

	windowTime += g_State.realFrameTime;
	if (windowTime < MIN_TARGET_FRAME_TIME)
		return;

	windowTime = 0.0;

	// The game takes a player that moved less than 0.01 since 'm_vLastPos' as arrived
	float previousPosition[3];
	memcpy(previousPosition, lastPosition, sizeof(previousPosition));
	memcpy(lastPosition, windowPosition, sizeof(windowPosition));
	UpdateGotoNodeMovement(thisPtr);
	memcpy(lastPosition, previousPosition, sizeof(previousPosition));
}

static float __fastcall GetCameraSmoothingDistance_Hook(int thisPtr, int, float defaultValue)
{
	// The player moves in whole ms, a step can be longer than the frame
	int moveMgr = *reinterpret_cast<int*>(MemoryHelper::ReadMemory<int>(g_State.playerMgrAddr) + 0x14);
	double stepTime = MovementEncodingFrameTime(*reinterpret_cast<int*>(moveMgr + 0x10)) / g_State.simulationTimeScale;
	double stepScale = stepTime > 0.0 && stepTime < MIN_TARGET_FRAME_TIME ? stepTime / TARGET_FRAME_TIME : 1.0;
	return GetCameraSmoothingDistance(thisPtr, defaultValue) * static_cast<float>(stepScale);
}

static void __fastcall UpdateDuck_Hook(int thisPtr, int)
{
	float* pDuckDownVelocity = reinterpret_cast<float*>(thisPtr + 0x110);
	float* pDuckUpVelocity = reinterpret_cast<float*>(thisPtr + 0x114);
	float duckDownVelocity = *pDuckDownVelocity;
	float duckUpVelocity = *pDuckUpVelocity;

	// Every frame moves the camera by the time since the duck started
	float duckScale = static_cast<float>(GetFrameScale());
	*pDuckDownVelocity *= duckScale;
	*pDuckUpVelocity *= duckScale;

	UpdateDuck(thisPtr);

	*pDuckDownVelocity = duckDownVelocity;
	*pDuckUpVelocity = duckUpVelocity;

	// A duck that ends before the camera moved leaves its timer running, which drops the camera at once on the next duck
	bool isDucking = (*reinterpret_cast<uint32_t*>(thisPtr + 0x2C) & 0x20) != 0 || *reinterpret_cast<bool*>(thisPtr + 0x1A8);
	if (!isDucking && *reinterpret_cast<float*>(thisPtr + 0x10C) == 0.0f)
	{
		*reinterpret_cast<bool*>(thisPtr + 0x108) = false;
	}
}

// The recovery starts 0.03 s after a shot and counts whole frames
static void __fastcall DecayWeaponRecoil_Hook(int thisPtr, int)
{
	bool isHighFramerate = g_State.realFrameTime < MIN_TARGET_FRAME_TIME;
	recoilDecayStart = isHighFramerate ? 0.0f : 0.03f;

	double recoilTime = GetElapseTime(thisPtr + 0x220);
	float& recoil = *reinterpret_cast<float*>(thisPtr + 0x84);
	float startRecoil = recoil;

	DecayWeaponRecoil(thisPtr);

	if (isHighFramerate)
	{
		double recovery = startRecoil - recoil;

		if (startRecoil > previousRecoil)
		{
			// At 60 FPS the recoil before a shot recovers for the whole frame of the shot
			recovery *= std::max(TARGET_FRAME_TIME - previousRecoilFrameTime, 0.0) / g_State.realFrameTime;
			recovery = std::min(recovery, static_cast<double>(previousRecoil));
		}
		else
		{
			// Two frames at 60 FPS, the frame that passes this time counts in part
			double frameTime = std::max(recoilTime - previousRecoilTime, 0.0001);
			recovery *= std::clamp((recoilTime - TARGET_FRAME_TIME * 2.0) / frameTime + 1.0, 0.0, 1.0);
		}

		recoil = static_cast<float>(startRecoil - recovery);
	}

	previousRecoil = recoil;
	previousRecoilTime = recoilTime;
	previousRecoilFrameTime = g_State.realFrameTime;
}

// The client charge is the one displayed by the HUD, the server mirrors it in single player
void __fastcall UpdateSlowMo_Hook(int* pThis, int)
{
	UpdateSlowMo(pThis);
	g_State.clientSlowMoCharge = *(double*)((char*)pThis + 880);

	// Each frame on stairs takes the camera offset divided by this range off the speed
	stairsBrakeRange = static_cast<float>(1000.0 / GetFrameScale());
}

// Charge sent by the server (pickups, loading, end of slowmo)
unsigned int __fastcall HandleMsgSlowMo_Hook(int* pThis, int, void* pMsg)
{
	unsigned int result = HandleMsgSlowMo(pThis, pMsg);
	g_State.clientSlowMoCharge = *(double*)((char*)pThis + 880);
	return result;
}

// 'CMoveMgr::UpdateOnGround' clears 'm_bOnGround' on ground steeper than 45 degrees, the jump needs it
static void UpdateSteepGround(int thisPtr)
{
	bool* pOnGround = reinterpret_cast<bool*>(thisPtr + 0x64);
	bool isJumpHeld = (*reinterpret_cast<int*>(thisPtr + 0x28) & 0x10) != 0; // 'BC_CFLG_JUMP'
	bool isOnSteepGround = *reinterpret_cast<int*>(thisPtr + 0x48) != -1 && *reinterpret_cast<float*>(thisPtr + 0x5C) < 0.707f;
	int containerCode = *reinterpret_cast<int*>(thisPtr + 0xC0);
	bool isInLiquid = containerCode >= 1 && containerCode <= 3;

	float position[3];
	EngineInterface::Call<int>(EngineInterface::GetClient(), EngineInterface::Slot::GetObjectPos, *reinterpret_cast<DWORD*>(thisPtr + 0x10), (void*)position);

	float x = position[0] - steepGroundPosition[0];
	float y = position[1] - steepGroundPosition[1];
	float z = position[2] - steepGroundPosition[2];

	if (*pOnGround || isInLiquid || x * x + y * y + z * z > 10.0f * 10.0f)
	{
		memcpy(steepGroundPosition, position, sizeof(position));
		steepGroundTime = 0.0;
	}
	else if (isOnSteepGround)
	{
		steepGroundTime += g_State.realFrameTime;
		*pOnGround = isJumpHeld && steepGroundTime >= 0.5;
	}
}
