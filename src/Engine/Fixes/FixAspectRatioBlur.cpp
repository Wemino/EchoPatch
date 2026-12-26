#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Shaders/shaders_fxo_lz4.hpp"

bool(__thiscall* GetShaderFile)(int, char*, DWORD*, size_t*) = nullptr;

// =======================
// FixAspectRatioBlur
// =======================

struct ShaderOverride
{
    const char* path;
    ShaderFile file;
    // Extraction Point and Perseus Mandate ship their own build of some effects
    ShaderFile expansionFile = {};
    // The normal of the facing test is turned by c80 to c82, set by the render hooks of CustomFOV
    bool isCustomFOV = false;
};

static const ShaderOverride ShaderOverrides[] =
{
    { "ShadowBlur_BlurBuffer.fxo", ShadowBlur_fxo },
    { "rigid\\Translucent\\Effect\\blur.fxo", Blur_fxo },
    { "skeletal\\Translucent\\Effect\\blur.fxo", BlurSkeletal_fxo },
    { "rigid\\Solid\\Effect\\mirror.fxo", Mirror_fxo },
    { "rigid\\Translucent\\Effect\\screeneffect.fxo", ScreenEffect_fxo },
    { "rigid\\Translucent\\Effect\\screeneffect_bleach.fxo", ScreenEffectBleach_fxo },
    { "rigid\\Translucent\\Effect\\refract.fxo", Refract_fxo },
    { "skeletal\\Translucent\\Effect\\refract.fxo", RefractSkeletal_fxo },
    { "rigid\\Translucent\\Effect\\refract_additive.fxo", RefractAdditive_fxo, RefractAdditiveExpansion_fxo },
    { "skeletal\\Translucent\\Effect\\refract_additive.fxo", RefractAdditiveSkeletal_fxo },
    { "rigid\\Translucent\\Effect\\refract_blur.fxo", RefractBlur_fxo },
    { "skeletal\\Translucent\\Effect\\refract_blur.fxo", RefractBlurSkeletal_fxo },
    { "rigid\\Translucent\\Effect\\refract_dx9.fxo", RefractDX9_fxo, RefractDX9Expansion_fxo },
    { "rigid\\Translucent\\Effect\\refract_thick.fxo", RefractThick_fxo },
    { "skeletal\\Translucent\\Effect\\refract_thick.fxo", RefractThickSkeletal_fxo },
    { "rigid\\Translucent\\Effect\\feedback.fxo", Feedback_fxo },
    { "skeletal\\Translucent\\Effect\\feedback.fxo", FeedbackSkeletal_fxo },
    { "rigid\\Translucent\\Effect\\feedbackblur.fxo", FeedbackBlur_fxo },
    { "skeletal\\Translucent\\Effect\\feedbackblur.fxo", FeedbackBlurSkeletal_fxo },
    { "rigid\\Solid\\Effect\\depthoffield.fxo", DepthOfField_fxo },
    { "skeletal\\Solid\\Effect\\depthoffield.fxo", DepthOfFieldSkeletal_fxo },
    { "rigid\\Translucent\\neon_outside.fxo", NeonOutside_fxo },
    { "skeletal\\Translucent\\neon_outside.fxo", NeonOutsideSkeletal_fxo },
    { "skeletal\\rigidshadowvolume.fxo", RigidShadowVolume_fxo, {}, true },
    { "skeletal\\rigidshadowvolume_safe.fxo", RigidShadowVolumeSafe_fxo, {}, true },
};

// The game keeps pointers into it
static uint8_t shaderData[Shaders_fxo_len];

static size_t ReadLZ4Length(const uint8_t*& source, size_t length)
{
    if (length != 15)
        return length;

    uint8_t value;
    do
    {
        value = *source++;
        length += value;
    }
    while (value == 255);

    return length;
}

static void UnpackShaders()
{
    const uint8_t* source = Shaders_fxo_lz4;
    uint8_t* dest = shaderData;

    while (true)
    {
        uint8_t token = *source++;
        size_t literals = ReadLZ4Length(source, token >> 4);
        memcpy(dest, source, literals);
        source += literals;
        dest += literals;

        if (source == std::end(Shaders_fxo_lz4)) return;

        const uint8_t* match = dest - *reinterpret_cast<const uint16_t*>(source);
        source += sizeof(uint16_t);

        // Can reach into the bytes it writes
        for (size_t length = ReadLZ4Length(source, token & 0xF) + 4; length > 0; length--)
        {
            *dest++ = *match++;
        }
    }
}

static bool __fastcall GetShaderFile_Hook(int thisptr, int, char* String1, DWORD* a3, size_t* a4)
{
    if (String1)
    {
        for (const ShaderOverride& shader : ShaderOverrides)
        {
            bool isEnabled = shader.isCustomFOV ? g_State.areShadowVolumesReplaced : FixAspectRatioBlur;
            if (!isEnabled || !StrStrIA(String1, shader.path)) continue;

            const ShaderFile& file = shader.expansionFile.size != 0 && g_State.IsExpansion() ? shader.expansionFile : shader.file;
            *a3 = (DWORD)(uintptr_t)(shaderData + file.offset);
            *a4 = file.size;
            return true;
        }
    }

    return GetShaderFile(thisptr, String1, a3, a4);
}

static void ApplyFixAspectRatioBlur()
{
    if (!FixAspectRatioBlur && CustomFOV == 0.0f && !EchoPatchMenu) return;

    UnpackShaders();
    HookHelper::ApplyHook((void*)GetAddress(Addr::GetShaderFile), &GetShaderFile_Hook, (LPVOID*)&GetShaderFile);
}
