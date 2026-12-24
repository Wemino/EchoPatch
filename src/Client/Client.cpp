#pragma once
#define NOMINMAX

#include "../Globals.cpp"
#include "../Controller/Controller.hpp"
#include "../Controller/ScreenJoystickHook.hpp"
#include "../ClientFX/ClientFX.hpp"
#include "../Server/Server.hpp"

// ======================
// Client Function Pointers
// ======================

bool(__thiscall* LoadFxDll)(int, char*, char) = nullptr;

// HighFPSFixes
void(__thiscall* UpdateWaveProp)(int, float) = nullptr;
double(__thiscall* GetMaxRecentVelocityMag)(int) = nullptr;
void(__cdecl* PolyGridFXCollisionHandlerCB)(int, int, int*, int*, float, BYTE*, int) = nullptr;
void(__thiscall* UpdateNormalControlFlags)(int) = nullptr;
void(__thiscall* UpdateNormalFriction)(int) = nullptr;
double(__thiscall* GetTimerElapsedS)(int) = nullptr;
void(__thiscall* MoveLocalSolidObject)(int*) = nullptr;
void(__thiscall* UpdateRotation)(int) = nullptr;
bool(__thiscall* TimerIsTimedOut)(int) = nullptr;
unsigned int(__thiscall* HandleMsgSlowMo)(int*, void*) = nullptr;
void(__thiscall* UpdateSlowMo)(int*) = nullptr;
void(__thiscall* UpdatePushers)(int) = nullptr;
void(__thiscall* UpdateGotoNodeMovement)(int) = nullptr;
void(__thiscall* UpdateDuck)(int) = nullptr;

// FixKeyboardInputLanguage
void(__thiscall* LoadUserProfile)(int, bool, bool) = nullptr;
bool(__thiscall* RestoreDefaults)(int, uint8_t) = nullptr;
void(__thiscall* SetBinding)(int, const DWORD*, bool) = nullptr;

// WeaponFixes
BYTE* (__thiscall* AimMgrCtor)(BYTE*) = nullptr;
void(__thiscall* AnimationClearLock)(DWORD) = nullptr;
void(__thiscall* UpdateWeaponModel)(DWORD*) = nullptr;
void(__thiscall* SetAnimProp)(DWORD*, int, int) = nullptr;
bool(__thiscall* InitAnimations)(DWORD*) = nullptr;
void(__thiscall* NextWeapon)(DWORD*) = nullptr;
void(__thiscall* PreviousWeapon)(DWORD*) = nullptr;
unsigned __int8(__thiscall* GetWeaponSlot)(int, int) = nullptr;
bool(__thiscall* CanFireWeapon)(int) = nullptr;
int(__thiscall* ClientWeaponMgrUpdate)(int, const void*, const void*) = nullptr;
void(__thiscall* ClientWeaponSetVisible)(int, bool, bool) = nullptr;
int(__thiscall* GetWeaponContext)(int) = nullptr;
int(__thiscall* GetCurrentAnimProp)(int, int, int) = nullptr;
void(__thiscall* HUDWeaponListUpdate)(int) = nullptr;
void(__thiscall* HUDWeaponSelect)(int, bool) = nullptr;

// SoundFixes
bool(__thiscall* CollisionResponseIsDone)(int) = nullptr;
bool(__thiscall* CollisionResponseInit)(int, int, int, bool, int) = nullptr;

// CrashFixes
void(__thiscall* InterfaceMgrLoadFailed)(int, int, const wchar_t*, bool) = nullptr;
void(__cdecl* GetRendererData)(int, bool, bool) = nullptr;

// HighResolutionReflections
bool(__thiscall* RenderTargetGroupFXCreateRenderTarget)(int, uint32_t) = nullptr;
bool(__thiscall* RenderTargetGroupFXUpdate)(int) = nullptr;

// FixWaterReflections
bool(__thiscall* RenderTargetFXBindToMaterialParam)(int) = nullptr;
bool(__thiscall* RenderTargetFXUnbindMaterialParam)(int) = nullptr;
bool(__thiscall* RenderTargetFXUpdateRenderTarget)(int, const float*, const float*) = nullptr;
const char*(__thiscall* RenderTargetFXMaterialCStr)(int) = nullptr;

// SSAAScale
void(__thiscall* Camera_UpdateRenderTarget)(int) = nullptr;

// EnablePersistentWorldState
float(__stdcall* GetShatterLifetime)(int) = nullptr;
int(__stdcall* CreateFX)(char*, int, int) = nullptr;
void(__thiscall* ModelDecalMgrSave)(int, int*, int) = nullptr;
void(__thiscall* ModelDecalMgrCleanDecalList)(int) = nullptr;

// SavePersistentWorldState
void(__thiscall* BuildClientSaveMsg)(int, int*, int) = nullptr;
bool(__thiscall* CreateClientFX)(int, int, void*, bool, bool) = nullptr;
int(__thiscall* CreateSFX)(int, uint8_t, void*, int, int) = nullptr;
void(__thiscall* ModelDecalMgrLoad)(int, DWORD, int) = nullptr;
int(__cdecl* GetModelDecalCategory)() = nullptr;
void(__thiscall* ModelDecalMgrUpdate)(int) = nullptr;
void(__thiscall* ModelDecalMgrAddDecal)(int, DWORD, uint32_t, void*) = nullptr;
bool(__thiscall* CreateShatterEffect)(int, uint32_t, const float*, const float*, const float*, DWORD) = nullptr;

// HUDScaling
void(__thiscall* HUDTerminate)(int) = nullptr;
bool(__thiscall* HUDInit)(int) = nullptr;
void(__thiscall* HUDRender)(int, int) = nullptr;
int(__thiscall* HUDWeaponListReset)(int) = nullptr;
bool(__thiscall* HUDWeaponListInit)(int) = nullptr;
bool(__thiscall* HUDGrenadeListInit)(int) = nullptr;
int(__thiscall* ScreenDimsChanged)(int) = nullptr;
DWORD* (__stdcall* LayoutDBGetPosition)(DWORD*, int, char*, int) = nullptr;
float* (__stdcall* GetRectF)(DWORD*, int, char*, int) = nullptr;
int(__thiscall* DBGetRecord)(int, int, char*) = nullptr;
int(__thiscall* DBGetInt32)(int, int, unsigned int, int) = nullptr;
float(__thiscall* DBGetFloat)(int, int, unsigned int, float) = nullptr;
float* (__thiscall* DBGetVector4)(int, float*, int, unsigned int, float*) = nullptr;
const char* (__thiscall* DBGetString)(int, int, unsigned int, int) = nullptr;
void(__stdcall* InitAdditionalTextureData)(int, int, int*, DWORD*, DWORD*, float) = nullptr;
void(__thiscall* HUDPausedInit)(int) = nullptr;
void(__thiscall* HUDDialogueRender)(int) = nullptr;
int(__thiscall* GUIStringRender)(int) = nullptr;
void(__thiscall* HUDNavMarkerRender)(int) = nullptr;
void(__thiscall* HUDNavMarkerRenderArrow)(int) = nullptr;
void(__thiscall* HUDNavMarkerScaleChanged)(int) = nullptr;
bool(__thiscall* HUDNavMarkerMgrInit)(int) = nullptr;
void(__thiscall* HUDNavMarkerMgrAddMarker)(int, int) = nullptr;
void(__thiscall* GUIStringSetSourceString)(int, int) = nullptr;
bool(__thiscall* HUDTimerInit)(int) = nullptr;
bool(__thiscall* HUDCTFFlagInit)(int) = nullptr;

// CustomFOV
void(__thiscall* ClientFXMgrEnumerateObjects)(int, void(__cdecl*)(int, DWORD, void*), void*) = nullptr;
bool(__thiscall* PlayerBodyMgrIsLocked)(int, int, int) = nullptr;
void(__thiscall* GetBreachTransform)(int, float*) = nullptr;
float*(__thiscall* CalcFirePos)(int, float*, const float*, bool) = nullptr;

// UnifyWeaponCameraPosition
void(__thiscall* GetTargetSocketPosRot)(int, float*, float*, int) = nullptr;
void(__thiscall* HandleWeaponChanged)(int, int, int, bool) = nullptr;
void(__cdecl* HeadBobNodeControl)(const void*, void*) = nullptr;

// PlayerAnimationFixes
void(__thiscall* AnimationUpdate)(int) = nullptr;
bool(__thiscall* PlayerBodyMgrSetAnimProp)(int, int, int, int) = nullptr;
void(__thiscall* SetWeaponModelAnimation)(int, const char*) = nullptr;

// AutoResolution
void(__cdecl* AutoDetectPerformanceSettings)() = nullptr;
void(__thiscall* SetOption)(int, int, int, int, int) = nullptr;
bool(__thiscall* SetQueuedConsoleVariable)(int, const char*, float, int) = nullptr;

// MissionStatistics
bool(__thiscall* WorldExists)(int, const char*) = nullptr;
void(__thiscall* HUDBarRender)(int) = nullptr;

// SDLGamepadSupport
bool(__thiscall* IsCommandOn)(int, int) = nullptr;
bool(__thiscall* OnCommandOn)(int, int) = nullptr;
bool(__thiscall* OnCommandOff)(int, int) = nullptr;
bool(__thiscall* ClientShellOnCommandOn)(int, int) = nullptr;
double(__thiscall* GetExtremalCommandValue)(int, int) = nullptr;
double(__thiscall* GetZoomMag)(int) = nullptr;
int(__thiscall* HUDActivateObjectSetObject)(int, void**, int, int, int, int) = nullptr;
int(__thiscall* SetOperatingTurret)(int, int) = nullptr;
const wchar_t* (__thiscall* GetTriggerNameFromCommandID)(int, int) = nullptr;
void(__thiscall* UseCursor)(int, bool, bool) = nullptr;
bool(__thiscall* OnMouseMove)(int, int, int) = nullptr;
void(__thiscall* ForceMouseUpdate)(DWORD*);
void(__thiscall* HUDSwapUpdate)(int) = nullptr;
void(__thiscall* SwitchToScreen)(int, int) = nullptr;
void(__thiscall* SetCurrentType)(int, int) = nullptr;
void(__cdecl* HUDSwapUpdateTriggerName)() = nullptr;
void(__thiscall* UpdatePlayerMovement)(int) = nullptr;
void(__thiscall* BeginAim)(BYTE*) = nullptr;
void(__thiscall* EndAim)(BYTE*) = nullptr;
void(__thiscall* CClientWeaponFire)(DWORD*) = nullptr;
void(__thiscall* HandleMsgPlayerDamage)(DWORD*, int*) = nullptr;
unsigned int(__thiscall* UpdateHealth)(DWORD*, unsigned int) = nullptr;
int(__thiscall* UpdateArmor)(DWORD*, unsigned int) = nullptr;
void(__thiscall* CHUDMgr_StartFlicker)(DWORD*, float) = nullptr;
bool(__cdecl* CClientWeapon_WeaponPath_OnImpactCB)(DWORD*, int) = nullptr;
bool(__thiscall* HandleFallLand)(DWORD*, float, int) = nullptr;
void(__thiscall* CTurretFX_SetDamageState)(DWORD*) = nullptr;
void(__thiscall* EnterSlowMo)(int, int, bool, double, bool) = nullptr;
void(__thiscall* ExitingSlowMo)(int) = nullptr;
void(__thiscall* CycleCtrlSetSelIndex)(int, unsigned __int8) = nullptr;
int(__thiscall* TextureStringCreate)(int, const wchar_t*, int) = nullptr;
int(__thiscall* TextureStringWordWrap)(int, int, int) = nullptr;
int(__thiscall* TextureStringRecreate)(int, int, const wchar_t*, int) = nullptr;
int(__thiscall* TextureStringGetStringExtents)(int, int, int*) = nullptr;
int(__thiscall* TextureStringGetStringLength)(int, int, uint32_t*) = nullptr;
int(__thiscall* TextureStringGetString)(int, int, wchar_t*, uint32_t) = nullptr;
int(__thiscall* TextureStringGetCharRect)(int, int, uint32_t, int*, int*, float*, float*) = nullptr;
void(__thiscall* TextureStringRelease)(int, int) = nullptr;
int(__thiscall* TextureStringSetupTextRendering)(int, int) = nullptr;
int(__thiscall* TextureStringRender)(int, int, int, const float*, uint32_t, const float*, const float*, const float*, const float*, bool) = nullptr;
int(__thiscall* TextureStringRenderClipped)(int, int, int, const int*, const float*, uint32_t, const float*, bool) = nullptr;
bool(__thiscall* BaseScreenRender)(int) = nullptr;

// ConsoleEnabled
void(__stdcall* SetInputState)(bool) = nullptr;
void*(__cdecl* GetBindMgr)() = nullptr;
void(__thiscall* BindMgrClearAllCommands)(void*) = nullptr;

// ConsoleDebugTools
void(__thiscall* UpdateRenderLevel)(DWORD) = nullptr;
const char*(__thiscall* GetMarkFXName)(DWORD, DWORD, const char*, uint32_t, const char*) = nullptr;
float(__thiscall* CalculateMovementPerturb)(DWORD) = nullptr;
float(__thiscall* CalculateFiringPerturb)(DWORD) = nullptr;
float(__thiscall* CalculateTurningPerturb)(DWORD) = nullptr;

// EnableCustomMaxWeaponCapacity
uint8_t(__thiscall* GetWeaponCapacity)(int) = nullptr;

// DisableHipFireAccuracyPenalty
void(__thiscall* AccuracyMgrUpdate)(float*) = nullptr;

// SDLGamepadSupport & HUDScaling
int(__thiscall* HUDWeaponListUpdateTriggerNames)(int) = nullptr;
int(__thiscall* HUDGrenadeListUpdateTriggerNames)(int) = nullptr;
void(__thiscall* SliderSetSliderPos)(int, int) = nullptr;

// EnableCustomMaxWeaponCapacity & WeaponFixes & SavePersistentWorldState
void(__thiscall* OnEnterWorld)(int) = nullptr;

// CustomFOV & WeaponFixes & PlayerAnimationFixes
int(__cdecl* PlayerBodyMgrInstance)() = nullptr;

// CustomFOV & UnifyWeaponCameraPosition
int(__thiscall* GetCurrentClientWeapon)(int) = nullptr;

// FixCameraPitchSnap & CustomFOV
void(__thiscall* CalcLocalRotationOffset)(int, const float*, const float*, float*) = nullptr;
double(__thiscall* GetTimerAccumulatedS)(int) = nullptr;

// SDLGamepadSupport & FixCameraPitchSnap & CustomFOV
void(__thiscall* ApplyLocalRotationOffset)(int, float*) = nullptr;

// HighFPSFixes & PlayerAnimationFixes
void(__thiscall* UpdateOnGround)(int) = nullptr;

// SDLGamepadSupport & ConsoleEnabled & DisplayModeMenuOption
static int(__stdcall* HookedWindowProc)(HWND, UINT, WPARAM, LPARAM) = nullptr;
bool(__thiscall* ChangeState)(int, int, int) = nullptr;
void(__thiscall* MsgBoxShow)(int, const wchar_t*, int, int, bool) = nullptr;
void(__thiscall* MsgBoxHide)(int, int) = nullptr;

// SDLGamepadSupport & FPSLimitMenuOption & DisplayModeMenuOption
const wchar_t* (__stdcall* LoadGameString)(int, char*) = nullptr;
bool(__stdcall* DEditLoadModule)(const char*) = nullptr;

// MissionStatistics & CrashFixes
const wchar_t*(__cdecl* LoadStringByID)(const char*) = nullptr;
