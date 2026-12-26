#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

// ======================
// SoundFixes
// ======================

// Replaces 'CollisionActor::HandleCollision', the compiled one overrides the response with the highest impulse instead of the lowest
static bool __fastcall CollisionActorHandleCollision_Hook(int thisPtr, int, int collisionMgr, bool isActorA, int collisionData)
{
	if (!*(int*)(thisPtr + 0x4)) // 'm_pOtherCollisionActor'
		return false;

	int lowestResponse = 0;

	for (int i = 0; i < 3; i++)
	{
		int response = thisPtr + 0x28 + i * 0x48; // 'm_aCollisionResponses'

		if (CollisionResponseIsDone(response))
			return CollisionResponseInit(response, collisionMgr, thisPtr, isActorA, collisionData);

		if (!lowestResponse || *(float*)(response + 0x28) < *(float*)(lowestResponse + 0x28))
		{
			lowestResponse = response;
		}
	}

	if (*(float*)(lowestResponse + 0x28) >= *(float*)(collisionData + 0x38)) // 'fImpulse'
		return false;

	return CollisionResponseInit(lowestResponse, collisionMgr, thisPtr, isActorA, collisionData);
}
