#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Controller/Controller.hpp"

int(__stdcall* SetConsoleVariableFloat)(const char*, float) = nullptr;

// Engine default, and while CustomFOV draws the arms and weapon nearer
constexpr float kDefaultNearZ = 4.3f;
constexpr float kCustomFOVNearZ = 1.5f;

// Cleared by CustomFOV without a weapon in hand, so the body at the camera stays out of view
static bool customFOVDrawsNearer = true;

static float GetNearZ(float nearZ)
{
    return CustomFOV > 70.0f && customFOVDrawsNearer ? std::min(nearZ, kCustomFOVNearZ) : nearZ;
}

static int __stdcall SetConsoleVariableFloat_Hook(const char* pszVarName, float fValue)
{
    switch (pszVarName[0])
    {
        case 'A':  // AntiAliasFSOverSample
        {
            if (SSAAScale == 1.0f && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::AntiAliasFSOverSample)
            {
                g_State.antiAliasFSOverSample = fValue;

                if (SSAAScale != 1.0f)
                    fValue = 0.0f;
            }
            break;
        }

        case 'G':  // GPad*
        {
            if (!SDLGamepadSupport) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            switch (varHash)
            {
                case HashHelper::CVarHashes::GPadAimSensitivity:
                    fValue = GPadAimSensitivity; break;
                case HashHelper::CVarHashes::GPadAimEdgeThreshold:
                    fValue = GPadAimEdgeThreshold; break;
                case HashHelper::CVarHashes::GPadAimEdgeAccelTime:
                    fValue = GPadAimEdgeAccelTime; break;
                case HashHelper::CVarHashes::GPadAimEdgeDelayTime:
                    fValue = GPadAimEdgeDelayTime; break;
                case HashHelper::CVarHashes::GPadAimEdgeMultiplier:
                    fValue = GPadAimEdgeMultiplier; break;
                case HashHelper::CVarHashes::GPadAimAspectRatio:
                    fValue = GPadAimAspectRatio; break;
            }
            break;
        }

        case 'M':  // ModelLODDistanceScale, MouseInvertY
        {
            if (!NoLODBias && !SDLGamepadSupport && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::ModelLODDistanceScale)
            {
                g_State.modelLODDistanceScale = fValue;

                if (NoLODBias && fValue > 0.0f)
                    fValue = 0.003f;
            }
            else if (SDLGamepadSupport && varHash == HashHelper::CVarHashes::MouseInvertY)
            {
                SetGyroInvertY(fValue == 1.0f);
            }
            break;
        }

        case 'C':  // CameraFirstPersonLODBias, CrosshairSize, CheckPointOptimizeVideoMemory, CameraAttachedOffsetZ
        {
            if (!NoLODBias && !HUDScaling && !OptimizeSaveSpeed && CustomFOV == 0.0f && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::CameraFirstPersonLODBias)
            {
                g_State.cameraFirstPersonLODBias = fValue;

                if (NoLODBias)
                    fValue = 0.0f;
            }
            else if (varHash == HashHelper::CVarHashes::CrosshairSize)
            {
                g_State.crosshairSize = fValue;

                if (HUDScaling)
                    fValue *= g_State.scalingFactorCrosshair;
            }
            else if (OptimizeSaveSpeed && varHash == HashHelper::CVarHashes::CheckPointOptimizeVideoMemory)
            {
                fValue = 0.0f;
            }
            else if (CustomFOV != 0.0f && varHash == HashHelper::CVarHashes::CameraAttachedOffsetZ)
            {
                // CustomFOV draws the arms and weapon larger instead
                fValue = 0.0f;
            }
            break;
        }

        case 'F':  // FovY*
        {
            if (CustomFOV == 0.0f) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::FovY || varHash == HashHelper::CVarHashes::FovYWidescreen)
            {
                fValue = CustomFOV;
            }
            break;
        }

        case 'N':  // NearZ
        {
            if (CustomFOV == 0.0f && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::NearZ)
            {
                fValue = GetNearZ(fValue);
            }
            break;
        }

        case 'S':  // StreamResources
        {
            if (!ForceWindowed) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::StreamResources)
            {
                SetConsoleVariableFloat("Windowed", 1.0f);
                ForceWindowed = false;
            }
            break;
        }

        case 'P':  // Performance_Screen*, PerturbScale
        {
            if (!(g_State.isInAutoDetect && AutoResolution != 0) && !HUDScaling && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (g_State.isInAutoDetect && AutoResolution != 0)
            {
                if (varHash == HashHelper::CVarHashes::Performance_ScreenHeight)
                {
                    fValue = static_cast<float>(g_State.screenHeight);
                }
                else if (varHash == HashHelper::CVarHashes::Performance_ScreenWidth)
                {
                    fValue = static_cast<float>(g_State.screenWidth);
                }
            }
            if (varHash == HashHelper::CVarHashes::PerturbScale)
            {
                g_State.perturbScale = fValue;

                if (HUDScaling)
                    fValue *= g_State.scalingFactorCrosshair;
            }
            break;
        }

        case 'U':  // UseTextScaling
        {
            if (!HUDScaling && !EchoPatchMenu) break;

            const uint32_t varHash = HashHelper::FNV1aRuntime(pszVarName);
            if (varHash == HashHelper::CVarHashes::UseTextScaling)
            {
                g_State.useTextScaling = fValue;

                if (HUDScaling)
                    fValue = 0.0f;
            }
            break;
        }
    }

    return SetConsoleVariableFloat(pszVarName, fValue);
}

static void ApplyConsoleVariableHook()
{
    HookHelper::ApplyHook((void*)GetAddress(Addr::SetConsoleVariableFloat), &SetConsoleVariableFloat_Hook, (LPVOID*)&SetConsoleVariableFloat, g_State.IsOriginalGame());
}
