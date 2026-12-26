#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Controller/Controller.hpp"

int(__stdcall* SetConsoleVariableFloat)(const char*, float) = nullptr;

// The arms and the weapon of CustomFOV are drawn nearer to the camera
static constexpr float CUSTOM_FOV_NEAR_Z = 1.5f;

// The collision of the camera keeps 12 units to walls
static constexpr float CAMERA_WALL_DISTANCE = 11.9f;

// The stock 320x240 slice buffer and 128x128 shadow map are sized for 480 lines
static constexpr float VOLUMETRIC_LIGHT_BASE_HEIGHT = 480.0f;

struct ConsoleVariable
{
    const char* name;
    float* value;
};

// Values asked by the game, the EchoPatch menu goes back to them
static const ConsoleVariable gameVariables[] =
{
    { "ModelLODDistanceScale",     &g_State.modelLODDistanceScale },
    { "CameraFirstPersonLODBias",  &g_State.cameraFirstPersonLODBias },
    { "CrosshairSize",             &g_State.crosshairSize },
    { "PerturbScale",              &g_State.perturbScale },
    { "UseTextScaling",            &g_State.useTextScaling },
    { "VolumetricLightSliceRes",   &g_State.volumetricLightSliceRes },
    { "VolumetricLightShadowSize", &g_State.volumetricLightShadowSize },
};

static const ConsoleVariable gamepadVariables[] =
{
    { "GPadAimSensitivity",    &GPadAimSensitivity },
    { "GPadAimEdgeThreshold",  &GPadAimEdgeThreshold },
    { "GPadAimEdgeAccelTime",  &GPadAimEdgeAccelTime },
    { "GPadAimEdgeDelayTime",  &GPadAimEdgeDelayTime },
    { "GPadAimEdgeMultiplier", &GPadAimEdgeMultiplier },
    { "GPadAimAspectRatio",    &GPadAimAspectRatio },
};

static float GetCameraOffset(float fov)
{
    constexpr float data[][2] = 
    {
        {70.0f,  0.0f},   {75.0f,  2.5f},   {78.0f,  4.5f},
        {80.0f,  5.75f},  {85.0f,  8.5f},   {93.0f,  12.0f},
        {95.0f,  13.0f},  {105.0f, 17.0f},  {115.0f, 19.5f},
        {128.0f, 23.0f}
    };
    constexpr size_t N = sizeof(data) / sizeof(data[0]);

    size_t i = 0;
    if (fov >= data[N - 1][0])
    {
        i = N - 2;
    }
    else if (fov > data[0][0])
    {
        while (fov > data[i + 1][0]) i++;
    }

    float t = (fov - data[i][0]) / (data[i + 1][0] - data[i][0]);
    return data[i][1] + t * (data[i + 1][1] - data[i][1]);
}

static float GetNearZ()
{
    if (CustomFOV <= DEFAULT_FOV)
        return DEFAULT_NEAR_Z;

    if (g_State.isWeaponInHand)
        return CUSTOM_FOV_NEAR_Z;

    float tanY = tanf(CustomFOV * 0.5f * DEGREES_TO_RADIANS);
    float tanX = tanY * g_State.displayWidth / g_State.displayHeight;
    return std::min(DEFAULT_NEAR_Z, CAMERA_WALL_DISTANCE / sqrtf(1.0f + tanX * tanX + tanY * tanY));
}

static float GetPerturbScale()
{
    float scale = HUDScaling ? g_State.perturbScale * g_State.scalingFactorCrosshair : g_State.perturbScale;
    return CustomFOV > DEFAULT_FOV ? scale * tanf(DEFAULT_FOV * 0.5f * DEGREES_TO_RADIANS) / tanf(CustomFOV * 0.5f * DEGREES_TO_RADIANS) : scale;
}

static float GetVolumetricLightResolution(float resolution)
{
    return resolution * std::max(static_cast<float>(g_State.displayHeight), VOLUMETRIC_LIGHT_BASE_HEIGHT) / VOLUMETRIC_LIGHT_BASE_HEIGHT;
}

static float* FindVariable(const ConsoleVariable* variables, size_t count, const char* name)
{
    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(variables[i].name, name) == 0)
            return variables[i].value;
    }

    return nullptr;
}

static float ReplaceValue(const char* name, float value)
{
    auto is = [name](const char* other) { return strcmp(name, other) == 0; };

    if (NoLODBias && is("ModelLODDistanceScale"))
        return value > 0.0f ? 0.003f : value;

    // Above 90 degrees the tangents of the zoom give values up to several thousand
    if (CustomFOV > 90.0f && is("ModelLODDistanceScale"))
        return std::min(value, 1.0f);

    if (NoLODBias && is("CameraFirstPersonLODBias"))
        return 0.0f;

    if (HUDScaling && is("CrosshairSize"))
        return value * g_State.scalingFactorCrosshair;

    if (HUDScaling && is("UseTextScaling"))
        return 0.0f;

    if (is("PerturbScale"))
        return GetPerturbScale();

    if (OptimizeSaveSpeed && is("CheckPointOptimizeVideoMemory"))
        return 0.0f;

    if (InfiniteFlashlight && is("FlashlightBattery"))
        return 0.0f;

    if (DisableLetterbox && is("LetterBoxDisabled"))
        return 1.0f;

    if (EnablePersistentWorldState && (is("ShellMinLifetime") || is("ShellMaxLifetime")))
        return FLT_MAX;

    if (HighResolutionVolumetricLights && (is("VolumetricLightSliceRes") || is("VolumetricLightShadowSize")))
        return GetVolumetricLightResolution(value);

    if (CustomFOV != 0.0f && (is("FovY") || is("FovYWidescreen")))
        return CustomFOV;

    if (CustomFOV != 0.0f && is("CameraAttachedOffsetZ"))
        return g_State.CurrentFEARGame == FEARMP ? GetCameraOffset(CustomFOV) : 0.0f;

    bool isAutoResolution = g_State.isInAutoDetect && AutoResolution != 0;
    if (isAutoResolution && is("Performance_ScreenWidth"))
        return static_cast<float>(g_State.screenWidth);

    if (isAutoResolution && is("Performance_ScreenHeight"))
        return static_cast<float>(g_State.screenHeight);

    float* gamepadValue = SDLGamepadSupport ? FindVariable(gamepadVariables, std::size(gamepadVariables), name) : nullptr;
    return gamepadValue ? *gamepadValue : value;
}

static int __stdcall SetConsoleVariableFloat_Hook(const char* pszVarName, float fValue)
{
    float* gameValue = FindVariable(gameVariables, std::size(gameVariables), pszVarName);
    if (gameValue)
    {
        *gameValue = fValue;
    }

    if (SDLGamepadSupport && strcmp(pszVarName, "MouseInvertY") == 0)
    {
        SetGyroInvertY(fValue == 1.0f);
    }

    if (ForceWindowed && strcmp(pszVarName, "StreamResources") == 0)
    {
        SetConsoleVariableFloat("Windowed", 1.0f);
        ForceWindowed = false;
    }

    return SetConsoleVariableFloat(pszVarName, ReplaceValue(pszVarName, fValue));
}

static void ApplyConsoleVariableHook()
{
    HookHelper::ApplyHook((void*)GetAddress(Addr::SetConsoleVariableFloat), &SetConsoleVariableFloat_Hook, (LPVOID*)&SetConsoleVariableFloat);
}
