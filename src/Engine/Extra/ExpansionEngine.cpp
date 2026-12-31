#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Core/EngineInterface.cpp"

// ===========================
// ExpansionsMenu
// ===========================

namespace ExpansionEngine
{
    using EngineInterface::Vector3;

    static constexpr int MAX_NODES = 24;
    static constexpr int TRAIL_LENGTH = 5;
    static constexpr float MIN_TIME = 1e-11f;

    struct ShaderParameter
    {
        int functions[3];
        short type;
        short handle;
        int members[4];
    };

    struct Matrix
    {
        float m[12] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };

        Matrix operator*(const Matrix& other) const
        {
            Matrix result;
            for (int i = 0; i < 12; i++)
            {
                const float* row = &m[i / 4 * 4];
                int column = i % 4;
                result.m[i] = row[0] * other.m[column] + row[1] * other.m[column + 4] + row[2] * other.m[column + 8] + (column == 3 ? row[3] : 0.0f);
            }

            return result;
        }

        Vector3 operator*(const Vector3& v) const
        {
            auto multiplyRow = [&](const float* row) { return row[0] * v.x + row[1] * v.y + row[2] * v.z + row[3]; };
            return { multiplyRow(&m[0]), multiplyRow(&m[4]), multiplyRow(&m[8]) };
        }
    };

    struct MotionTrail
    {
        Vector3 positions[TRAIL_LENGTH];
        double times[TRAIL_LENGTH] = {};
        Vector3 lastPosition;
        double lastTime = 0.0;
        float timeBetween = 0.0f;
        float fadeTime = 0.0f;
        int count = 0;
        bool isEnabled = false;
        bool isUsed = false;
    };

    struct ModelState
    {
        std::vector<Matrix> transforms;
        std::vector<Matrix> velocities;
        double velocityTime = 0.0;
        MotionTrail trail;
    };

    static std::unordered_map<int, ModelState> s_models;

    static ShaderParameter s_velocityParameter;
    static ShaderParameter s_trailPositionsParameter;
    static ShaderParameter s_trailAlphasParameter;
    static Matrix s_nodeVelocities[MAX_NODES];
    static Vector3 s_trailPositions[TRAIL_LENGTH];
    static float s_trailAlphas[TRAIL_LENGTH];

    static uintptr_t LoadChildModel = 0;
    static bool(__cdecl* IsDrawnBefore)(const int*, const int*) = nullptr;
    static void(__thiscall* FreeModel)(int) = nullptr;
    static int(__thiscall* SetServerSoundVolume)(int, uint8_t*, int, float) = nullptr;
    static int(__cdecl* WriteSound)(int, int, int) = nullptr;
    static int(__thiscall* SetClientSoundVolume)(int, int, float) = nullptr;

    template <typename T>
    static T GetFunction(Addr address)
    {
        return reinterpret_cast<T>(GetAddress(address));
    }

    static double GetTime()
    {
        return EngineInterface::CallOffset<double>(GetAddress(Addr::Console_ClientInterface), 0x124);
    }

    static bool IsModel(int object)
    {
        return object && *reinterpret_cast<uint8_t*>(object + 0x57) == 1;
    }

    static void AddParameter(ShaderParameter& parameter, const char* name, int type, int size, void* data)
    {
        GetFunction<void*(__thiscall*)(void*, const char*, int, int, void*)>(Addr::ShaderParameterConstructor)(&parameter, name, type, size, data);
    }

    static void CommitParameter(ShaderParameter& parameter)
    {
        GetFunction<void(__thiscall*)(void*)>(Addr::CommitParameter)(&parameter);
    }

    static void UpdateVelocities(int object, const Matrix& objectToWorld)
    {
        ModelState& model = s_models[object];
        const Matrix* nodes = *reinterpret_cast<Matrix**>(object + 0x190);
        size_t nodeCount = *reinterpret_cast<int*>(*reinterpret_cast<int*>(object + 0x110) + 0x30);
        bool isNew = model.transforms.size() != nodeCount;

        double time = GetTime();
        float elapsedTime = static_cast<float>(time - model.velocityTime);
        if (!isNew && elapsedTime < 0.025f) return;

        model.velocityTime = time;
        model.transforms.resize(nodeCount);
        model.velocities.resize(nodeCount);
        float oldPart = expf(elapsedTime * -5.0f);

        for (size_t i = 0; i < nodeCount; i++)
        {
            Matrix transform = objectToWorld * nodes[i];
            for (int j = 0; j < 12; j++)
            {
                float& velocity = model.velocities[i].m[j];
                velocity = isNew ? 0.0f : velocity * oldPart + (transform.m[j] - model.transforms[i].m[j]) * (1.0f - oldPart);
            }

            model.transforms[i] = transform;
        }
    }

    static void __stdcall SetNodeTransformsCall_Hook(int object, const uint8_t* mesh)
    {
        GetFunction<void(__stdcall*)(int, const uint8_t*)>(Addr::SetNodeTransforms)(object, mesh);
        if (s_velocityParameter.handle == -1) return;

        auto it = s_models.find(object);
        for (int i = 0; i < MAX_NODES; i++)
        {
            bool isUsed = it != s_models.end() && i < mesh[0x17] && mesh[0x18 + i] < it->second.velocities.size();
            s_nodeVelocities[i] = isUsed ? it->second.velocities[mesh[0x18 + i]] : Matrix();
        }

        CommitParameter(s_velocityParameter);
    }

    static Vector3 GetPosition(int object)
    {
        return *reinterpret_cast<Vector3*>(object + 0x9C);
    }

    static Vector3 Interpolate(const Vector3& from, const Vector3& to, float time, float duration)
    {
        if (time <= MIN_TIME || duration <= MIN_TIME || time > duration)
            return {};

        return from + (to - from) * (time / duration);
    }

    static void AddTrailPosition(MotionTrail& trail, int index, const Vector3& position, double time)
    {
        trail.positions[index] = trail.lastPosition = position;
        trail.times[index] = trail.lastTime = time;
        trail.count = std::min(TRAIL_LENGTH, trail.count + 1);
    }

    static void MoveTrailPositions(MotionTrail& trail, int count)
    {
        for (int i = TRAIL_LENGTH - 1; i >= count; i--)
        {
            trail.positions[i] = trail.positions[i - count];
            trail.times[i] = trail.times[i - count];
        }
    }

    static void EnableMotionTrail(int object, bool isEnabled)
    {
        auto it = s_models.find(object);
        if (it == s_models.end() || !it->second.trail.isUsed) return;

        MotionTrail& trail = it->second.trail;
        trail.isEnabled = isEnabled;
        if (isEnabled)
        {
            MoveTrailPositions(trail, 1);
            AddTrailPosition(trail, 0, GetPosition(object), GetTime());
        }
    }

    static void UpdateTrail(MotionTrail& trail, const Vector3& position, double time)
    {
        if (!trail.isEnabled || trail.timeBetween <= MIN_TIME) return;

        int count = static_cast<int>((time - trail.lastTime) / trail.timeBetween);
        if (count > TRAIL_LENGTH)
        {
            float skippedTime = (count - TRAIL_LENGTH) * trail.timeBetween;
            trail.lastPosition = Interpolate(trail.lastPosition, position, skippedTime, static_cast<float>(time - trail.lastTime));
            trail.lastTime += skippedTime;
            count = TRAIL_LENGTH;
        }

        if (count <= 0) return;

        MoveTrailPositions(trail, count);
        for (int i = count - 1; i >= 0; i--)
        {
            Vector3 newPosition = Interpolate(trail.lastPosition, position, trail.timeBetween, static_cast<float>(time - trail.lastTime));
            AddTrailPosition(trail, i, newPosition, trail.lastTime + trail.timeBetween);
        }
    }

    static float GetTrailAlpha(MotionTrail& trail, int index, const Vector3& position, double time)
    {
        if (trail.fadeTime <= MIN_TIME || index >= trail.count)
            return 0.0f;

        Vector3 distance = position - trail.positions[index];
        if (index == 0 && distance.Dot(distance) < 25.0f)
            return 0.0f;

        float alpha = 1.0f - static_cast<float>(time - trail.times[index]) / trail.fadeTime;
        if (alpha > MIN_TIME)
            return alpha;

        trail.positions[index] = {};
        trail.times[index] = 0.0;
        trail.count--;
        return 0.0f;
    }

    static float ReadMaterialTime(int object, const char* name)
    {
        int materialCount = *reinterpret_cast<int*>(object + 0x138);
        for (int i = 0; i < materialCount; i++)
        {
            char path[MAX_PATH] = "";
            GetFunction<bool(__thiscall*)(int, int, char*, int)>(Addr::GetMaterialPath)(object, i, path, sizeof(path));

            int material = 0;
            int time = 0;
            void* materials = GetFunction<void*(__cdecl*)()>(Addr::GetMaterialMgr)();
            bool isFound = GetFunction<bool(__thiscall*)(void*, const char*, int*)>(Addr::LoadMaterial)(materials, path, &material);
            isFound = isFound && GetFunction<bool(__cdecl*)(int, const char*, int*)>(Addr::GetMaterialValue)(material, name, &time);
            if (material)
            {
                GetFunction<void(__thiscall*)(int)>(Addr::ReleaseMaterial)(material);
            }

            if (isFound)
                return *reinterpret_cast<float*>(&time) * 0.001f;
        }

        return 0.0f;
    }

    static void SetMotionTrail(int object, const Matrix& worldToObject)
    {
        MotionTrail& trail = s_models[object].trail;
        trail.isUsed = true;

        double time = GetTime();
        Vector3 position = GetPosition(object);
        if (trail.isEnabled)
        {
            if (trail.timeBetween <= MIN_TIME && trail.fadeTime <= MIN_TIME)
            {
                trail.timeBetween = ReadMaterialTime(object, "fMotionTrailTimeBetween");
                trail.fadeTime = ReadMaterialTime(object, "fMotionTrailFadeTime");
            }

            UpdateTrail(trail, position, time);
        }

        for (int i = TRAIL_LENGTH - 1; i >= 0; i--)
        {
            Vector3 trailPosition = trail.positions[i];
            s_trailAlphas[i] = GetTrailAlpha(trail, i, position, time);
            s_trailPositions[i] = trailPosition.Length() > 0.0f ? worldToObject * trailPosition : trailPosition;
        }

        CommitParameter(s_trailPositionsParameter);
        CommitParameter(s_trailAlphasParameter);
    }

    static void __stdcall SetObjectTransformsCall_Hook(int object, int pass, const Matrix* objectToWorld, const Matrix* worldToObject, int view)
    {
        GetFunction<void(__stdcall*)(int, int, const Matrix*, const Matrix*, int)>(Addr::SetObjectTransforms)(object, pass, objectToWorld, worldToObject, view);
        if (pass != 0 || !IsModel(object)) return;

        if (s_velocityParameter.handle != -1)
        {
            UpdateVelocities(object, *objectToWorld);
        }

        // Third parameter of the function that draws the list
        int technique = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(&object) + 0xC4);
        if (technique == 1 && s_trailPositionsParameter.handle != -1 && s_trailAlphasParameter.handle != -1)
        {
            SetMotionTrail(object, *worldToObject);
        }
    }

    static void __fastcall FreeModel_Hook(int object, int)
    {
        s_models.erase(object);
        FreeModel(object);
    }

    static bool __cdecl IsDrawnBefore_Hook(const int* a, const int* b)
    {
        if (g_State.CurrentFEARGame != FEAR && *reinterpret_cast<const float*>(a + 6) == *reinterpret_cast<const float*>(b + 6))
        {
            auto getLayer = [](int object) { return object ? *reinterpret_cast<uint8_t*>(*reinterpret_cast<int*>(object + 0xD4) + 8) : 0; };
            int layerA = getLayer(a[2]);
            int layerB = getLayer(b[2]);
            if (layerA != layerB)
                return layerA < layerB;
        }

        return IsDrawnBefore(a, b);
    }

    // Perseus Mandate has full paths
    static const char* __fastcall GetChildModelFolder(const char* parentPath, const char* name)
    {
        return g_State.CurrentFEARGame == FEARXP2 && name[0] != '.' && strpbrk(name, "\\/") ? "" : parentPath;
    }

    static __declspec(naked) void LoadChildModel_Hook()
    {
        __asm
        {
            mov edx, [esp + 4]
            call GetChildModelFolder
            mov ecx, eax
            jmp LoadChildModel
        }
    }

    // FEAR.exe has one volume for a sound, the volume at the start is stored next to it
    static constexpr int VOLUME = 0x4C;
    static constexpr int START_VOLUME = 0x4D;

    static bool __fastcall CreateServerSound_Hook(uint8_t* sound, int, int playSoundInfo, double time, int a4, int a5, int a6)
    {
        bool isCreated = GetFunction<bool(__thiscall*)(uint8_t*, int, double, int, int, int)>(Addr::CreateServerSound)(sound, playSoundInfo, time, a4, a5, a6);
        sound[START_VOLUME] = sound[VOLUME];
        return isCreated;
    }

    static int __fastcall SetServerSoundVolume_Hook(int thisPtr, int, uint8_t* sound, int volume, float fadeTime)
    {
        if (sound)
        {
            sound[START_VOLUME] = sound[VOLUME];
        }

        return SetServerSoundVolume(thisPtr, sound, volume, fadeTime);
    }

    static int __cdecl WriteSound_Hook(int client, int id, int stream)
    {
        if (g_State.CurrentFEARGame != FEARXP2)
            return WriteSound(client, id, stream);

        int objectMgr = *reinterpret_cast<int*>(*reinterpret_cast<int*>(GetAddress(Addr::ServerMgr)) + 0x6B8);
        uint8_t* sound = GetFunction<uint8_t*(__thiscall*)(int, int)>(Addr::GetServerSound)(objectMgr, id);
        if (!sound || !GetFunction<int(__thiscall*)(int, int)>(Addr::GetClientByIndex)(objectMgr, client))
            return WriteSound(client, id, stream);

        uint8_t volume = sound[VOLUME];
        sound[VOLUME] = sound[START_VOLUME];
        int result = WriteSound(client, id, stream);
        sound[VOLUME] = volume;

        auto writeBits = GetFunction<void(__thiscall*)(int, int, int)>(Addr::WriteBits);
        bool isFading = volume != sound[START_VOLUME];
        writeBits(stream, isFading, 1);
        if (isFading)
        {
            writeBits(stream, volume, 8);
            writeBits(stream, *reinterpret_cast<int*>(sound + 0x70), 32);
        }

        return result;
    }

    static int __fastcall ReadSound_Hook(int thisPtr, int, int a2, int stream)
    {
        int sound = GetFunction<int(__thiscall*)(int, int, int)>(Addr::ReadSound)(thisPtr, a2, stream);
        auto readBits = GetFunction<int(__thiscall*)(int, int)>(Addr::ReadBits);
        if (g_State.CurrentFEARGame == FEARXP2 && readBits(stream, 1))
        {
            int volume = readBits(stream, 8);
            int fadeTime = readBits(stream, 32);
            if (sound)
            {
                EngineInterface::CallOffset<int>(sound, 0x4C, volume, fadeTime);
            }
        }

        return sound;
    }

    static int __fastcall SetClientSoundVolume_Hook(int sound, int, int volume, float fadeTime)
    {
        int result = SetClientSoundVolume(sound, volume, fadeTime);
        if (g_State.CurrentFEARGame == FEARXP2 && fadeTime <= 0.0f)
        {
            EngineInterface::CallOffset<int>(sound, 0x44, volume & 0xFF, 1.0f);
        }

        return result;
    }

    static void SelectGame(FEARGAME game)
    {
        // Bits of the child model count in the message with the model files
        uint8_t countBits = game == FEARXP2 ? 4 : 3;
        for (Addr address : { Addr::ChildModelCountBits1, Addr::ChildModelCountBits2, Addr::ChildModelCountBits3 })
        {
            MemoryHelper::WriteMemory<uint8_t>(GetAddress(address), countBits);
        }

        if (game == FEAR || LoadChildModel) return;

        AddParameter(s_velocityParameter, "mModelVelocityNodes", 8, sizeof(s_nodeVelocities), s_nodeVelocities);
        AddParameter(s_trailPositionsParameter, "vMotionTrailPositions", 2, sizeof(s_trailPositions), s_trailPositions);
        AddParameter(s_trailAlphasParameter, "fMotionTrailAlphas", 5, sizeof(s_trailAlphas), s_trailAlphas);

        LoadChildModel = GetAddress(Addr::LoadChildModel);
        MemoryHelper::MakeCALL(GetAddress(Addr::LoadChildModelCall), reinterpret_cast<uintptr_t>(&LoadChildModel_Hook));
        MemoryHelper::MakeCALL(GetAddress(Addr::SetNodeTransformsCall), reinterpret_cast<uintptr_t>(&SetNodeTransformsCall_Hook));
        MemoryHelper::MakeCALL(GetAddress(Addr::SetObjectTransformsCall), reinterpret_cast<uintptr_t>(&SetObjectTransformsCall_Hook));
        MemoryHelper::MakeCALL(GetAddress(Addr::CreateServerSoundCall), reinterpret_cast<uintptr_t>(&CreateServerSound_Hook));
        MemoryHelper::MakeCALL(GetAddress(Addr::ReadSoundCall), reinterpret_cast<uintptr_t>(&ReadSound_Hook));
        HookHelper::ApplyHook((void*)GetAddress(Addr::FreeModel), &FreeModel_Hook, (LPVOID*)&FreeModel);
        HookHelper::ApplyHook((void*)GetAddress(Addr::IsDrawnBefore), &IsDrawnBefore_Hook, (LPVOID*)&IsDrawnBefore);
        HookHelper::ApplyHook((void*)GetAddress(Addr::SetServerSoundVolume), &SetServerSoundVolume_Hook, (LPVOID*)&SetServerSoundVolume);
        HookHelper::ApplyHook((void*)GetAddress(Addr::WriteSound), &WriteSound_Hook, (LPVOID*)&WriteSound);
        HookHelper::ApplyHook((void*)GetAddress(Addr::SetClientSoundVolume), &SetClientSoundVolume_Hook, (LPVOID*)&SetClientSoundVolume);
    }
}
