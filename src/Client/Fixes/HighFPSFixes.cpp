#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"

static double jumpElapsedTime = -1.0;
static double swimJumpElapsedTime = -1.0;
static double velocityAccumulator = 0.0;
static double velocityTimeAccumulator = 0.0;
static double lastReportedVelocity = 0.0;
static double prevWindowSpeed = 0.0;
static double velocityUncheckedTime = 0.0;
static double cameraBlendRotationTime = 0.0;
static double turningWindowRealTime = 0.0;
static double turningWindowFrameTime = 0.0;
static double gotoNodeTime = 0.0;
static double frictionGroundTime = 0.0;
static double steepGroundTime = 0.0;
static float turningRate = 0.0f;
static float windowStartX = 0.0f;
static float windowStartY = 0.0f;
static float windowStartZ = 0.0f;
static int impededWindowCount = 0;
static float steepGroundPosition[3] = {};
static float prevPosX = 0.0f;
static float prevPosY = 0.0f;
static float prevPosZ = 0.0f;
static bool prevPosValid;
static bool moveGraceUsed;
static bool inFriction = false;
static bool previousJumpState = false;
static bool previousSwimJumpState = false;
static bool useVelocitySmoothing = false;
static bool velocityChecked = false;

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

struct PositionSample
{
	float position[3];
	double time;
};
static std::deque<PositionSample> gotoNodePositions;

struct EffectTickEntry
{
	double lastTime;
	double remainder;
};
static std::unordered_map<int, EffectTickEntry> effectTickCache;
static double effectTickCachePruneTime = 0.0;

// ======================
// HighFPSFixes
// ======================

static bool __fastcall LoadFxDll_Hook(int thisPtr, int, char* Source, char a3)
{
	// Load the DLL
	char result = LoadFxDll(thisPtr, Source, a3);

	// Get the path
	char* clientFXPath = ((char*)thisPtr + 0x24);

	// Get the handle
	wchar_t wFileName[MAX_PATH];
	MultiByteToWideChar(CP_ACP, 0, clientFXPath, -1, wFileName, MAX_PATH);
	HMODULE clientFxDll = GetModuleHandleW(wFileName);

	if (clientFxDll)
	{
		g_State.GameClientFX = clientFxDll;
		ApplyClientFXPatch();
	}

	return result;
}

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

static double __fastcall GetMaxRecentVelocityMag_Hook(int thisPtr, int)
{
	if (!useVelocitySmoothing)
	{
		return GetMaxRecentVelocityMag(thisPtr);
	}

	velocityChecked = true;

	if (velocityUncheckedTime >= TARGET_FRAME_TIME)
	{
		lastReportedVelocity = 0.0;
		prevWindowSpeed = 0.0;
		impededWindowCount = 0;
		velocityAccumulator = 0.0;
		velocityTimeAccumulator = 0.0;
		prevPosValid = false;
		moveGraceUsed = false;
	}
	velocityUncheckedTime = 0.0;

	double dt = g_State.simulationFrameTime;
	bool dtUsable = (dt > 0.0 && dt <= 0.2);

	float* currentPos = (float*)((char*)thisPtr - 12); // m_vLastPos is 12 bytes before m_vLastVel

	// Game's actual idle cutoff. Used for block detection and the walk/idle hysteresis,
	// and as a floor on the reported value: the game animates idle below it, so a slow
	// but real slide must report at least this to animate walk.
	float forceIdleVel = *(float*)((char*)thisPtr - 900);
	if (!(forceIdleVel > 0.0f && forceIdleVel < 10000.0f))
	{
		forceIdleVel = 45.0f;
	}

	bool reportingIdle = (lastReportedVelocity < 0.1);

	// INSTANT: a confirmed walk-speed position delta in a single frame commits to walk
	// immediately, before a window can resolve (covers the start of a move and breaking
	// free of a wall). Gate on real ground covered this frame, not just speed: in slowmo
	// a tiny dt turns wall jitter into a huge frameSpeed at near-zero displacement, so
	// INSTANT_MIN_DISP keeps jitter/slides out and defers them to the window.
	const double INSTANT_MIN_DISP = 3.0;

	if (reportingIdle && dtUsable && prevPosValid)
	{
		float fdx = currentPos[0] - prevPosX;
		float fdy = currentPos[1] - prevPosY;
		float fdz = currentPos[2] - prevPosZ;
		double frameDisp = sqrt(fdx * fdx + fdy * fdy + fdz * fdz);
		double frameSpeed = frameDisp / dt;

		if (frameSpeed >= forceIdleVel && frameDisp >= INSTANT_MIN_DISP && frameDisp < 250.0) // 250: teleport guard
		{
			double startSpeed = std::max(std::min(frameSpeed, 400.0), (double)forceIdleVel);
			lastReportedVelocity = startSpeed;
			prevWindowSpeed = startSpeed;
			impededWindowCount = 0;
			velocityAccumulator = 0.0;
			velocityTimeAccumulator = 0.0;
			moveGraceUsed = false;
			prevPosX = currentPos[0];
			prevPosY = currentPos[1];
			prevPosZ = currentPos[2];
			prevPosValid = true;
			return startSpeed;
		}
	}

	// GRACE: one optimistic walk frame to bridge the gap until a sim step can confirm the
	// move. Re-armed only by INSTANT or by smoothing turning off, and suppressed once a
	// block is confirmed so it can't bounce a wall stop back to walk.
	if (reportingIdle && !moveGraceUsed && impededWindowCount < 2)
	{
		moveGraceUsed = true;
		lastReportedVelocity = (double)forceIdleVel + 1.0;
		prevWindowSpeed = (double)forceIdleVel + 1.0;
		velocityAccumulator = 0.0;
		velocityTimeAccumulator = 0.0;
		return lastReportedVelocity;
	}

	// No usable sim step this frame (dt==0 render frame or a hitch): hold the last
	// decision rather than fall back to raw, which is frozen/jittery here.
	if (!dtUsable)
	{
		return lastReportedVelocity;
	}

	double rawVelocity = GetMaxRecentVelocityMag(thisPtr);

	// Remember this position for next frame's INSTANT delta.
	prevPosX = currentPos[0];
	prevPosY = currentPos[1];
	prevPosZ = currentPos[2];
	prevPosValid = true;

	if (velocityTimeAccumulator == 0.0)
	{
		windowStartX = currentPos[0];
		windowStartY = currentPos[1];
		windowStartZ = currentPos[2];
		velocityAccumulator = 0.0;
	}

	// Reject spike samples: physics jitter can produce absurd per-frame raw values
	// (700-40000+) at extreme FPS while displacement is zero
	if (rawVelocity < 600.0 || dt >= 0.005)
	{
		velocityAccumulator += rawVelocity * dt;
	}
	velocityTimeAccumulator += dt;

	bool timeIsUp = velocityTimeAccumulator >= 0.05;
	double runningAvg = velocityAccumulator / velocityTimeAccumulator;

	// Confirmed-block recovery trigger: idle, but the running average says we're moving again.
	bool isStartingToMove = lastReportedVelocity < 0.1 && runningAvg > std::max(10.0, (double)forceIdleVel * 0.5);

	// Resolve only on a full window. Net displacement is measured from windowStart, so
	// resolving early (mid-window) would see ~zero displacement and misjudge movement.
	if (timeIsUp)
	{
		float dx = currentPos[0] - windowStartX;
		float dy = currentPos[1] - windowStartY;
		float dz = currentPos[2] - windowStartZ;

		double netDisplacement = sqrt(dx * dx + dy * dy + dz * dz);
		double displacementVelocity = netDisplacement / velocityTimeAccumulator;
		double avgRawVelocity = velocityAccumulator / velocityTimeAccumulator;

		// How much of intended movement actually happened
		// Normal ≈ 0.9-1.0, angled wall ≈ 0.05-0.08, straight wall ≈ 0.0
		double velocityEfficiency = (avgRawVelocity > 5.0) ? (displacementVelocity / avgRawVelocity) : 1.0;

		// Block detection scaled off the game's idle threshold. The efficiency term on
		// the low-speed clause exempts a slow but directed slide (high efficiency) so it
		// isn't treated as grinding a wall.
		bool isBlocked = (avgRawVelocity < forceIdleVel * 1.1 && displacementVelocity < forceIdleVel && velocityEfficiency < 0.5) || (velocityEfficiency < 0.15 && avgRawVelocity > forceIdleVel * 0.6);

		// Protect against slowmo timing (raw ≈ 0 but displacement spikes)
		if (avgRawVelocity < 5.0 && displacementVelocity > 200.0)
		{
			isBlocked = false;
		}

		// Use whichever signal shows movement (raw for normal play, displacement for slowmo)
		double effectiveVelocity = std::max(avgRawVelocity, displacementVelocity);

		// Cap displacement spikes from teleports/glitches to normal walking speed
		if (displacementVelocity > avgRawVelocity && displacementVelocity > 400.0)
		{
			effectiveVelocity = std::max(avgRawVelocity, 400.0);
		}

		// Poisoned window: raw is absurdly high but player didn't actually move
		if (avgRawVelocity > 600.0 && displacementVelocity < 50.0)
		{
			velocityAccumulator = 0.0;
			velocityTimeAccumulator = 0.0;
			return lastReportedVelocity;
		}

		// Snapshot blocked state before updating the counter, so isStartingToMove
		// sees the previous window's confirmed block status
		bool wasConfirmedBlocked = (impededWindowCount >= 2);

		if (isStartingToMove && wasConfirmedBlocked)
		{
			// Recovering from wall block: require both raw intent and real
			// displacement to prevent brush-oscillation restarts
			double reentryRawThreshold = forceIdleVel * 2.0;
			double reentryDispThreshold = forceIdleVel * 0.75;

			if (avgRawVelocity >= reentryRawThreshold && displacementVelocity >= reentryDispThreshold)
			{
				lastReportedVelocity = std::max(effectiveVelocity, (double)forceIdleVel);
				prevWindowSpeed = lastReportedVelocity;
				impededWindowCount = 0;
			}
			else
			{
				lastReportedVelocity = 0.0;
				prevWindowSpeed = 0.0;
				impededWindowCount = 2;
				moveGraceUsed = true;
			}
		}
		else
		{
			if (isBlocked)
			{
				impededWindowCount++;
			}
			else
			{
				impededWindowCount = 0;
			}

			// One displacement-driven walk/idle decision for both steady movement and
			// normal (non-blocked) starts, so a per-frame raw spike can't force walk
			// against the window's displacement verdict. Hysteresis (enter above leave)
			// stops a slide whose speed straddles the cutoff from flip-flopping, a
			// directed slide uses a lower bar so it animates walk like vanilla.
			bool directed = (velocityEfficiency >= 0.5);
			double slideEnter = directed ? (forceIdleVel * 0.45) : forceIdleVel;
			double slideLeave = directed ? (forceIdleVel * 0.30) : (forceIdleVel * 0.9);
			bool wasMoving = (lastReportedVelocity >= forceIdleVel);
			bool moving = wasMoving ? (displacementVelocity >= slideLeave) : (displacementVelocity >= slideEnter);

			// Require 2 consecutive blocked windows (100ms) to confirm wall collision
			if (impededWindowCount >= 2 || !moving)
			{
				lastReportedVelocity = 0.0;
				prevWindowSpeed = 0.0;
				moveGraceUsed = true;
			}
			else
			{
				// Floor the output at the idle cutoff: the game idles below it, so a slow
				// directed slide we judged "moving" must report >= it to animate walk.
				double out = std::max(effectiveVelocity, (double)forceIdleVel);

				// Instant response when accelerating, smoothed decay when decelerating
				if (out > prevWindowSpeed)
				{
					lastReportedVelocity = out;
					prevWindowSpeed = out;
				}
				else
				{
					// Sharp velocity collapse (wall hit while moving), snap down
					// instead of smoothing through the idle threshold over multiple windows
					double ratio = (prevWindowSpeed > 1.0) ? (out / prevWindowSpeed) : 1.0;

					if (ratio < 0.25)
					{
						prevWindowSpeed = out;
					}
					else
					{
						double decayFactor = std::min(velocityTimeAccumulator / 0.05, 1.0);
						prevWindowSpeed = prevWindowSpeed * (1.0 - decayFactor * 0.5) + out * (decayFactor * 0.5);
					}

					lastReportedVelocity = std::max(prevWindowSpeed, (double)forceIdleVel);
				}
			}
		}

		velocityAccumulator = 0.0;
		velocityTimeAccumulator = 0.0;
	}

	return lastReportedVelocity;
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

static void __fastcall UpdateNormalControlFlags_Hook(int thisPtr, int)
{
	useVelocitySmoothing = true;
	velocityChecked = false;
	UpdateNormalControlFlags(thisPtr);
	useVelocitySmoothing = false;

	// The game only checks the velocity while moving above 90% of the maximum speed
	if (!velocityChecked)
	{
		velocityUncheckedTime += g_State.simulationFrameTime;
	}
}

static void __fastcall UpdateRotation_Hook(int thisPtr, int)
{
	int playerCamera = *(int*)(MemoryHelper::ReadMemory<int>(g_State.playerMgrAddr) + 0x28);
	int cameraDesc = *(int*)(playerCamera + 0x190);

	if ((cameraDesc == 29 || cameraDesc == 30) && !TimerIsTimedOut(playerCamera + 0x80))
	{
		cameraBlendRotationTime += g_State.simulationFrameTime;
		if (cameraBlendRotationTime < TARGET_FRAME_TIME)
		{
			return;
		}
		cameraBlendRotationTime -= TARGET_FRAME_TIME;
	}
	else
	{
		cameraBlendRotationTime = 0.0;
	}

	UpdateRotation(thisPtr);
}

static void __fastcall UpdateNormalFriction_Hook(int thisPtr, int)
{
	inFriction = true;
	UpdateNormalFriction(thisPtr);
	inFriction = false;

	if (*reinterpret_cast<bool*>(thisPtr + 0x64)) // 'm_bOnGround'
	{
		frictionGroundTime = g_State.totalRealTime;
	}
}

static double __fastcall GetTimerElapsedS_Hook(int thisPtr, int)
{
	double elapsedTime = GetTimerElapsedS(thisPtr);

	if (inFriction && g_State.realFrameTime < MIN_TARGET_FRAME_TIME)
	{
		double brakeTime = std::min(g_State.totalRealTime - frictionGroundTime, static_cast<double>(TARGET_FRAME_TIME));
		if (brakeTime > g_State.realFrameTime)
		{
			return elapsedTime * brakeTime / g_State.realFrameTime;
		}
	}

	return elapsedTime;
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
	if (!bSwimJumped || swimJumpElapsedTime < 0.0 || swimJumpElapsedTime + g_State.simulationFrameTime * 0.5 >= TARGET_FRAME_TIME)
	{
		swimJumpElapsedTime = -1.0;
		MoveLocalSolidObject(thisPtr);
		return;
	}

	using Velocity_t = int(__thiscall*)(int, int, float*);
	int physicsLT = MemoryHelper::ReadMemory<int>(g_State.physicsLTAddr);
	auto vtable = *(uintptr_t*)physicsLT;
	Velocity_t getVelocity = (Velocity_t)(*(uintptr_t*)(vtable + 0x28));
	Velocity_t setVelocity = (Velocity_t)(*(uintptr_t*)(vtable + 0x2C));

	int hObject = thisPtr[4];
	float velocity[3];
	getVelocity(physicsLT, hObject, velocity);
	float jumpVelocity = velocity[1];

	MoveLocalSolidObject(thisPtr);

	getVelocity(physicsLT, hObject, velocity);
	if (velocity[1] > 0.0f && velocity[1] < jumpVelocity)
	{
		velocity[1] = jumpVelocity;
		setVelocity(physicsLT, hObject, velocity);
	}

	swimJumpElapsedTime += g_State.simulationFrameTime;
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
	using Velocity_t = int(__thiscall*)(int, int, float*);
	int physicsLT = MemoryHelper::ReadMemory<int>(g_State.physicsLTAddr);
	int hObject = *reinterpret_cast<int*>(thisPtr + 0x10);

	if (!physicsLT || !hObject)
	{
		UpdatePushers(thisPtr);
		return;
	}

	auto vtable = *(uintptr_t*)physicsLT;
	Velocity_t getVelocity = (Velocity_t)(*(uintptr_t*)(vtable + 0x28));
	Velocity_t setVelocity = (Velocity_t)(*(uintptr_t*)(vtable + 0x2C));

	float previousVelocity[3];
	getVelocity(physicsLT, hObject, previousVelocity);

	UpdatePushers(thisPtr);

	float velocity[3];
	getVelocity(physicsLT, hObject, velocity);
	if (velocity[0] == previousVelocity[0] && velocity[1] == previousVelocity[1] && velocity[2] == previousVelocity[2])
		return;

	// Pushers add their push to the velocity every frame
	float pushScale = static_cast<float>(GetFrameScale());
	for (int i = 0; i < 3; i++)
	{
		velocity[i] = previousVelocity[i] + (velocity[i] - previousVelocity[i]) * pushScale;
	}
	setVelocity(physicsLT, hObject, velocity);
}

static void __fastcall UpdateGotoNodeMovement_Hook(int thisPtr, int)
{
	int hGotoNode = *reinterpret_cast<int*>(MemoryHelper::ReadMemory<int>(g_State.playerMgrAddr) + 0x620);
	if (!hGotoNode)
	{
		gotoNodePositions.clear();
		gotoNodeTime = 0.0;
		UpdateGotoNodeMovement(thisPtr);
		return;
	}

	float* lastPosition = reinterpret_cast<float*>(thisPtr + 0x428);
	gotoNodePositions.push_back({ { lastPosition[0], lastPosition[1], lastPosition[2] }, gotoNodeTime });
	gotoNodeTime += g_State.realFrameTime;

	while (gotoNodePositions.size() > 1 && gotoNodeTime - gotoNodePositions[1].time >= MIN_TARGET_FRAME_TIME)
	{
		gotoNodePositions.pop_front();
	}

	if (gotoNodeTime - gotoNodePositions.front().time < MIN_TARGET_FRAME_TIME)
		return;

	float currentLastPosition[3] = { lastPosition[0], lastPosition[1], lastPosition[2] };
	std::copy_n(gotoNodePositions.front().position, 3, lastPosition);
	UpdateGotoNodeMovement(thisPtr);
	std::copy_n(currentLastPosition, 3, lastPosition);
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

static int __cdecl EffectElapsedTicks(int effect, float elapsedTime)
{
	double currentTime = g_State.totalRealTime;
	EffectTickEntry& entry = effectTickCache.try_emplace(effect, EffectTickEntry{ currentTime, 0.0 }).first->second;
	double ticks = elapsedTime * 10000.0 + entry.remainder;
	int elapsedTicks = static_cast<int>(ticks);
	entry.remainder = ticks - elapsedTicks;
	entry.lastTime = currentTime;

	if (currentTime - effectTickCachePruneTime > 1.0)
	{
		std::erase_if(effectTickCache, [currentTime](const auto& cached) { return currentTime - cached.second.lastTime > 1.0; });
		effectTickCachePruneTime = currentTime;
	}

	return elapsedTicks;
}

// Replaces 'fmul 10000.0' and '__ftol2' in 'CSnowFX' and 'CScatterFX', st0 = elapsed seconds and esi = effect
static __declspec(naked) void EffectElapsedTicks_Hook()
{
	__asm
	{
		sub esp, 4
		fstp dword ptr [esp]
		push esi
		call EffectElapsedTicks
		add esp, 8
		ret
	}
}

// The client charge is the one displayed by the HUD, the server mirrors it in single player
void __fastcall UpdateSlowMo_Hook(int* pThis, int)
{
	UpdateSlowMo(pThis);
	g_State.clientSlowMoCharge = *(double*)((char*)pThis + 880);
}

// Charge sent by the server (pickups, loading, end of slowmo)
unsigned int __fastcall HandleMsgSlowMo_Hook(int* pThis, int, void* pMsg)
{
	unsigned int result = HandleMsgSlowMo(pThis, pMsg);
	g_State.clientSlowMoCharge = *(double*)((char*)pThis + 880);
	return result;
}

// ====================================
//  HighFPSFixes & PlayerAnimationFixes
// ====================================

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
		steepGroundTime += g_State.simulationFrameTime;
		*pOnGround = isJumpHeld && steepGroundTime >= 0.5;
	}
}

static void __fastcall UpdateOnGround_Hook(int thisPtr, int)
{
	bool* pJumped = reinterpret_cast<bool*>(thisPtr + 0x78);
	bool* pOnGround = reinterpret_cast<bool*>(thisPtr + 0x64);

	// Detect jump start
	if (HighFPSFixes && !previousJumpState && *pJumped)
	{
		jumpElapsedTime = 0.0;
	}

	UpdateOnGround(thisPtr);

	if (HighFPSFixes && g_State.CurrentFEARGame != FEARMP)
	{
		UpdateSteepGround(thisPtr);
	}

	// Maintain jump state for a few frames
	if (jumpElapsedTime >= 0.0)
	{
		if (jumpElapsedTime < TARGET_FRAME_TIME)
		{
			*pJumped = true;
			*pOnGround = false;
			jumpElapsedTime += g_State.simulationFrameTime;
		}
		else
		{
			jumpElapsedTime = -1.0; // Mark as inactive
		}
	}

	// Update tracking state
	previousJumpState = *pJumped;

	if (PlayerAnimationFixes)
	{
		UpdateFallAnimation(thisPtr, reinterpret_cast<DWORD>(_ReturnAddress()));
	}
}
