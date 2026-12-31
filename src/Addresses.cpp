#pragma once

#include "Globals.cpp"

enum class Addr
{
	// FixDirectInputFps
	DirectInputFps_HID1,
	DirectInputFps_HID2,

	// HighFPSFixes
	AnimTrackerUpdate,
	TimerListUpdate,
	TimerUpdate,
	SoundVelocityFrameTime,
	ShadowOutlineStep,

	// HavokPhysicsFix
	PhysicsSimUpdate,
	PhysicsSimTerm,
	PhysicsSimStepForward,
	hkWorldStepDeltaTime,
	RigidBodyKeyframe,
	RigidBodySoftKeyframe,
	RigidBodyTerm,
	RigidBodyTeleport,
	RigidBodySetKeyframed,
	RigidBodyApplyForce,
	RigidBodyApplyTorque,
	BreakableBuildJacobian,
	RigidBodyMarkTransformDirty,
	ObjectMarkAttachmentsDirty,

	// OptimizeSaveSpeed
	SaveObjects,

	// OptimizePerformance
	RenderListRotate,
	EffectBeginPassCall,
	EffectCommitChangesCall1,
	EffectCommitChangesCall2,
	LoadWorldModel,
	IntersectWorldModel,
	DrawShadowVolumes,
	DrawShadowBuffer,
	IntersectLightBounds,
	CopyPreviousFrame,
	LightShadowBlur,

	// FixNvidiaShadowCorruption
	DrawMeshBatch,
	RendererDevice,
	DisablePrimitiveRendering,

	// LoadSoundDriverHook
	LoadSoundDriver,

	// FixAspectRatioBlur
	GetShaderFile,

	// FastVRAMDetection
	GetVRAM_1,
	GetVRAM_2,

	// FixRAMDetection
	PhysicalMemoryRound,

	// WindowedFixes
	SetGamma,

	// SoundFixes
	ParseWave,

	// CrashFixes
	GetTextAtlasSize,
	CreateMeshVertexBuffer,
	CreateMeshIndexBuffer,
	KeepSharedAssets,
	LoadMesh,
	ShaderParameterNames,
	VideoFinishedJump,

	// FixTranslucentRendering
	LightPasses,
	BlackLightPass,
	RenderListIsEmpty,
	RenderListClear,
	ComputeSortKeys,
	RenderSortedList,
	LightTranslucentObjects,
	LightTranslucentDirectional,

	// FixZFighting
	RenderScene,
	BuildSceneView,
	SetSceneTransforms,
	ClearSceneDepth,

	// FixWaterReflections
	FindSector,
	CollectVisibleSectors,

	// FixKeyboardInputLanguage
	GetDeviceObjectName,
	GetDeviceObjectDesc,

	// FixWindow
	DisableNoWinKey,

	// SSAAScale
	CreateRenderTarget,
	StretchRect,

	// ReducedMipMapBias
	MipMapBias,
	LoadWorld,
	DestroyTextureWrapper,
	CreateTextureWrapper,

	// ClientHook
	LoadGameDLL,

	// SkipIntro
	CreateVideoTexture,

	// ConsoleVariableHook
	SetConsoleVariableFloat,

	// AutoResolution
	ScreenWidth,
	ScreenHeight,
	FindRenderMode,

	// CustomFOV
	SetObjectTransforms,
	SetNodeTransforms,
	RenderListDraw,
	CommitParameter,
	ObjectToClip,
	ObjectToClipParameter,
	ModelObjectNodes,
	ModelObjectNodesParameter,

	// MainLoop
	MainGameLoop,

	// MaxFPS
	InitializePresentationParameters,
	Direct3D,

	// WindowStylePerMode
	InitRender,

	// DisplayModeMenuOption
	WriteConfigFileFields,

	// DisablePunkBuster
	PunkBusterRet,
	PunkBusterZero,

	// ForceRenderMode
	SetRenderMode,

	// DisableJoystick
	DisableJoystickInit,

	// DeviceCreationHook
	CreateAndInitializeDevice,

	// KeepRendererOnFocusLoss
	FocusLostTermRenderer,
	FocusGainedInitRenderer,
	RendererActive,

	// HardwareVertexProcessing
	DeviceBehaviorFlags,

	// FixHardwareCursor
	LoadCursorBitmapResource,

	// CacheShaderValidation & CrashFixes
	LoadShader,
	ValidateTechnique,

	// ReduceTextureMemory
	RebindTextures,

	// ConsoleEnabled
	Console_CursorLock,
	Console_CvarListHead,
	Console_CvarArrayStart,
	Console_CvarArrayEnd,
	Console_VtableFloat,
	Console_VtableInt,
	Console_Present,
	Console_ResetDevice,
	Console_WindowProc,
	Console_Print,
	Console_ClientManager,
	Console_ServerManager,
	Console_ExecuteCommand,
	Console_DebugLevel,
	Console_GetEngineVars,
	Console_GetNumEngineVars,

	// ConsoleDebugTools
	Console_ClientInterface,
	Console_ServerInterface,
	Console_ClientCommon,
	Console_UpdateObject,

	// ButtonGlyphs
	TextureDataConstructor,
	TextureDataDestructor,
	ReadDDSTextureData,

	// DX12Mode
	Direct3DCreate9Import,

	// ExpansionsMenu
	CommandLine,
	WindowTitle,
	SetUserDirectory,
	ClientGlobals,
	ClientMgr,
	ClientSoundMgr,
	CreateClientMgr,
	InitClient,
	EndShell,
	TermRenderer,
	TermClientMgr,
	ClientMgrDestructor,
	ClientMgrDeleteCall,
	GetFileMgr,
	CloseFileTree,
	FreeModelFiles,
	FreeVertexLayouts,
	FreeShaders,
	FreeShaderFiles,
	FreeMeshDeclarations,
	FreeModelDeclarations,
	ShaderListState,
	BlurDeclaration,
	DeclarationMap,
	EraseDeclarations,
	DeclarationAddRef,
	DynamicTexturePool,
	ReleaseDynamicTexture,
	ClientModel,
	ServerModel,
	ClientPhysics,
	ServerPhysics,
	ServerCommon,
	GameUtil,
	TextureMgr,
	RegisterInterface,
	GetMasterDatabase,
	ServerInterfaceParam,
	ServerShell1,
	ServerShell2,
	ServerShell3,
	ServerShell4,
	ServerShell5,
	OnPrecreateCall1,
	OnPrecreateCall2,
	OnPrecreateCall3,
	OnPrecreateCall4,
	MoveServerObject,
	ShaderParameterConstructor,
	SetNodeTransformsCall,
	SetObjectTransformsCall,
	GetMaterialPath,
	GetMaterialMgr,
	LoadMaterial,
	GetMaterialValue,
	ReleaseMaterial,
	FreeModel,
	IsDrawnBefore,
	LoadChildModel,
	LoadChildModelCall,
	ChildModelCountBits1,
	ChildModelCountBits2,
	ChildModelCountBits3,
	CreateServerSound,
	CreateServerSoundCall,
	SetServerSoundVolume,
	ServerMgr,
	GetServerSound,
	GetClientByIndex,
	WriteSound,
	WriteBits,
	ReadSound,
	ReadSoundCall,
	ReadBits,
	SetClientSoundVolume,

	Count
};

namespace
{
	constexpr uintptr_t kAddressTable[static_cast<size_t>(Addr::Count)][4] =
	{
		// FixDirectInputFps
		/* DirectInputFps_HID1              */ {  0x840DD,  0x841FD,  0xB895D,  0xB99AD },
		/* DirectInputFps_HID2              */ {  0x84057,  0x84177,  0xB88D7,  0xB9927 },

		// HighFPSFixes
		/* AnimTrackerUpdate                */ {   0x16B0,   0x16B0,   0x2FA0,   0x2FA0 },
		/* TimerListUpdate                  */ {  0x19DF0,  0x19F10,  0x260F0,  0x262C0 },
		/* TimerUpdate                      */ {  0x19E20,  0x19F40,  0x26120,  0x262F0 },
		/* SoundVelocityFrameTime           */ {  0x6AFF9,  0x6B119,  0x910E9,  0x91E19 },
		/* ShadowOutlineStep                */ {      0x0,      0x0,  0x4CF16,  0x4D2B6 },

		// HavokPhysicsFix
		/* PhysicsSimUpdate                 */ {  0x4D100,  0x4D220,  0x6B330,  0x6BFA0 },
		/* PhysicsSimTerm                   */ {  0x4D2D0,  0x4D3F0,  0x6B600,  0x6C270 },
		/* PhysicsSimStepForward            */ {  0x2A590,  0x2A6B0,  0x3CE00,  0x3CFE0 },
		/* hkWorldStepDeltaTime             */ {  0x96F40,  0x97060,  0xDA710,  0xDB780 },
		/* RigidBodyKeyframe                */ {  0x4B230,  0x4B350,  0x68ED0,  0x69B40 },
		/* RigidBodySoftKeyframe            */ {  0x3ACE0,  0x3AE00,  0x526A0,  0x53340 },
		/* RigidBodyTerm                    */ {  0x4ABA0,  0x4ACC0,  0x68840,  0x694B0 },
		/* RigidBodyTeleport                */ {  0x4AD10,  0x4AE30,  0x689B0,  0x69620 },
		/* RigidBodySetKeyframed            */ {  0x4BF10,  0x4C030,  0x69DB0,  0x6AA20 },
		/* RigidBodyApplyForce              */ {  0x4B760,  0x4B880,  0x69560,  0x6A1D0 },
		/* RigidBodyApplyTorque             */ {  0x4B980,  0x4BAA0,  0x69780,  0x6A3F0 },
		/* BreakableBuildJacobian           */ {  0x4A050,  0x4A170,  0x66D80,  0x679F0 },
		/* RigidBodyMarkTransformDirty      */ {  0x4B200,  0x4B320,  0x68EA0,  0x69B10 },
		/* ObjectMarkAttachmentsDirty       */ {  0x29220,  0x29340,  0x3B240,  0x3B420 },

		// OptimizeSaveSpeed
		/* SaveObjects                      */ {  0x5D7C0,      0x0,  0x81400,  0x82140 },

		// OptimizePerformance
		/* RenderListRotate                 */ { 0x10E470, 0x10E590, 0x1AEDD0, 0x1B04B0 },
		/* EffectBeginPassCall              */ { 0x10FC23, 0x10FD43, 0x1B0B1B, 0x1B206B },
		/* EffectCommitChangesCall1         */ { 0x10FDE4, 0x10FF04, 0x1B0CD8, 0x1B2259 },
		/* EffectCommitChangesCall2         */ { 0x10FE00, 0x10FF20, 0x1B0CF3, 0x1B2274 },
		/* LoadWorldModel                   */ {  0x7B280,  0x7B3A0,  0xAC0A0,  0xAD100 },
		/* IntersectWorldModel              */ {  0x13CE0,  0x13E00,  0x1E230,  0x1E3E0 },
		/* DrawShadowVolumes                */ { 0x1166F0, 0x116810, 0x1BB6B0, 0x1BD150 },
		/* DrawShadowBuffer                 */ { 0x1101D0, 0x1102F0, 0x1B1600, 0x1B2B80 },
		/* IntersectLightBounds             */ { 0x121A90, 0x121BB0, 0x1C8350, 0x1C9DF0 },
		/* CopyPreviousFrame                */ {  0xFD640,  0xFD760, 0x196630, 0x197C60 },
		/* LightShadowBlur                  */ { 0x16D5A4, 0x16D5A4, 0x212B74, 0x214B84 },

		// FixNvidiaShadowCorruption
		/* DrawMeshBatch                    */ { 0x1123C0, 0x1124E0, 0x1B5BB0, 0x1B7120 },
		/* RendererDevice                   */ { 0x176FF0, 0x176FF0, 0x21BFD0, 0x21E010 },
		/* DisablePrimitiveRendering        */ { 0x16D964, 0x16D964, 0x212F34, 0x214F44 },

		// LoadSoundDriverHook
		/* LoadSoundDriver                  */ {  0x23B50,  0x23C70,  0x33830,  0x33A10 },

		// FixAspectRatioBlur
		/* GetShaderFile                    */ { 0x111700, 0x111820, 0x1B4770, 0x1B5DF0 },

		// FastVRAMDetection
		/* GetVRAM_1                        */ {  0x8E950,  0x8EA70,  0xC70A0,  0xC80F0 },
		/* GetVRAM_2                        */ {      0x0,      0x0, 0x18DC60, 0x18F260 },

		// FixRAMDetection
		/* PhysicalMemoryRound              */ {  0x8ECF0,  0x8EE10,  0xC7440,  0xC848F },

		// WindowedFixes
		/* SetGamma                         */ {  0xFFB50,  0xFFC70, 0x1997A0, 0x19ADD0 },

		// SoundFixes
		/* ParseWave                        */ {  0x77110,  0x77230,  0xA19B0,  0xA2A10 },

		// CrashFixes
		/* GetTextAtlasSize                 */ {  0x85161,  0x85281,  0xB9E91,  0xBAEE1 },
		/* CreateMeshVertexBuffer           */ { 0x112210, 0x112330, 0x1B5A00, 0x1B6F70 },
		/* CreateMeshIndexBuffer            */ { 0x112290, 0x1123B0, 0x1B5A80, 0x1B6FF0 },
		/* KeepSharedAssets                 */ {  0x79A64,  0x79B84,  0xAA434,  0xAB494 },
		/* LoadMesh                         */ { 0x112F40, 0x113060, 0x1B6C50, 0x1B81C0 },
		/* ShaderParameterNames             */ { 0x104191, 0x1042B1, 0x19F6B1, 0x1A0CE1 },
		/* VideoFinishedJump                */ { 0x10046C, 0x10058C, 0x19A4CC, 0x19BAFC },

		// FixTranslucentRendering
		/* LightPasses                      */ { 0x117700, 0x117820, 0x1BCAC0, 0x1BE560 },
		/* BlackLightPass                   */ { 0x117100, 0x117220, 0x1BC3B0, 0x1BDE50 },
		/* RenderListIsEmpty                */ { 0x117C20, 0x117D40, 0x1BCFF0, 0x1BEA90 },
		/* RenderListClear                  */ { 0x10FF00, 0x110020, 0x1B0DF0, 0x1B2370 },
		/* ComputeSortKeys                  */ { 0x10EA20, 0x10EB40, 0x1AF640, 0x1B0BB0 },
		/* RenderSortedList                 */ { 0x10FFF0, 0x110110, 0x1B0EE0, 0x1B2460 },
		/* LightTranslucentObjects          */ { 0x116EA0, 0x116FC0, 0x1BC150, 0x1BDBF0 },
		/* LightTranslucentDirectional      */ { 0x117010, 0x117130, 0x1BC2C0, 0x1BDD60 },

		// FixZFighting
		/* RenderScene                      */ { 0x110680, 0x1107A0, 0x1B1FE0, 0x1B3560 },
		/* BuildSceneView                   */ { 0x109750, 0x109870, 0x1A7180, 0x1A8850 },
		/* SetSceneTransforms               */ {  0xFFC80,  0xFFDA0, 0x1998D0, 0x19AF00 },
		/* ClearSceneDepth                  */ { 0x1184BB, 0x1185DB, 0x1BD89B, 0x1BF33B },

		// FixWaterReflections
		/* FindSector                       */ {  0x58420,  0x58540,  0x7AD40,  0x7B9D0 },
		/* CollectVisibleSectors            */ { 0x121080, 0x1211A0, 0x1C7890, 0x1C9330 },

		// FixKeyboardInputLanguage
		/* GetDeviceObjectName              */ {  0x815A0,  0x816C0,  0xB52D0,  0xB6350 },
		/* GetDeviceObjectDesc              */ {  0x81E10,  0x81F30,  0xB5DE0,  0xB6E10 },

		// FixWindow
		/* DisableNoWinKey                  */ {  0x81B4B,  0x81C6B,  0xB58CB,  0xB68FB },

		// SSAAScale
		/* CreateRenderTarget               */ {  0xF3F10,  0xF4030, 0x189350, 0x18A880 },
		/* StretchRect                      */ {  0xF48B0,  0xF49D0, 0x189D90, 0x18B2C0 },

		// ReducedMipMapBias
		/* MipMapBias                       */ { 0x16D5C4, 0x16D5C4, 0x212B94, 0x214BA4 },
		/* LoadWorld                        */ {  0x60D50,  0x60E70,  0x84E10,  0x85B70 },
		/* DestroyTextureWrapper            */ { 0x10A1A0, 0x10A2C0, 0x1A7DD0, 0x1A94A0 },
		/* CreateTextureWrapper             */ { 0x10B790, 0x10B8B0, 0x1AA040, 0x1AB700 },

		// ClientHook
		/* LoadGameDLL                      */ {  0x7D730,  0x7D850,  0xAF260,  0xB02C0 },

		// SkipIntro
		/* CreateVideoTexture               */ {  0xF5990,  0xF5AB0, 0x18AFC0, 0x18C4F0 },

		// ConsoleVariableHook
		/* SetConsoleVariableFloat          */ {   0x9360,   0x9360,  0x10120,  0x10360 },

		// AutoResolution
		/* ScreenWidth                      */ { 0x16ABF4, 0x16ABF4, 0x20EC2C, 0x210C2C },
		/* ScreenHeight                     */ { 0x16ABF8, 0x16ABF8, 0x20EC30, 0x210C30 },
		/* FindRenderMode                   */ {  0xF9C50,  0xF9D70, 0x191710, 0x192D40 },

		// CustomFOV
		/* SetObjectTransforms              */ { 0x10EC10,      0x0, 0x1AF850, 0x1B0DC0 },
		/* SetNodeTransforms                */ { 0x10E6E0,      0x0, 0x1AF060, 0x1B0740 },
		/* RenderListDraw                   */ { 0x10FA70, 0x10FB90, 0x1B0970, 0x1B1EC0 },
		/* CommitParameter                  */ { 0x106F60, 0x107080, 0x1A3EC0, 0x1A54B0 },
		/* ObjectToClip                     */ { 0x177690, 0x177690, 0x21C670, 0x21E768 },
		/* ObjectToClipParameter            */ { 0x177670, 0x177670, 0x21C650, 0x21E748 },
		/* ModelObjectNodes                 */ { 0x177750, 0x177750, 0x21C730, 0x21E828 },
		/* ModelObjectNodesParameter        */ { 0x177730, 0x177730, 0x21C710, 0x21E808 },

		// MainLoop
		/* MainGameLoop                     */ {   0xFB20,   0xFC30,  0x19100,  0x192B0 },

		// MaxFPS
		/* InitializePresentationParameters */ {  0xF8B80,  0xF8CA0, 0x18F2B0, 0x1908D0 },
		/* Direct3D                         */ { 0x177190, 0x177190, 0x21C170, 0x21E1D0 },

		// WindowStylePerMode
		/* InitRender                       */ {  0x844F0,  0x84610,  0xB8EC0,  0xB9F10 },

		// DisplayModeMenuOption
		/* WriteConfigFileFields            */ {   0x9B10,   0x9B10,  0x10910,  0x10B50 },

		// DisablePunkBuster
		/* PunkBusterRet                    */ { 0x139B60, 0x139C80, 0x17CDB0, 0x17E2E0 },
		/* PunkBusterZero                   */ { 0x16EAEC, 0x16EAEC, 0x211B34, 0x213B44 },

		// ForceRenderMode
		/* SetRenderMode                    */ {   0xA800,   0xA800,  0x11710,  0x119B0 },

		// DisableJoystick
		/* DisableJoystickInit              */ {  0x84166,  0x84286,  0xB89E6,  0xB9A36 },

		// DeviceCreationHook
		/* CreateAndInitializeDevice        */ {  0xF91E0,  0xF9300, 0x18F930, 0x190F60 },

		// KeepRendererOnFocusLoss
		/* FocusLostTermRenderer            */ {  0x7DB50,  0x7DC70,  0xAF7E0,  0xB0840 },
		/* FocusGainedInitRenderer          */ {  0x7DAA0,  0x7DBC0,  0xAF730,  0xB0790 },
		/* RendererActive                   */ { 0x175D3C, 0x175D3C, 0x219E04, 0x21BE3C },

		// HardwareVertexProcessing
		/* DeviceBehaviorFlags              */ {  0xF9222,  0xF9342, 0x18F972, 0x190FA2 },

		// FixHardwareCursor
		/* LoadCursorBitmapResource         */ {  0x84260,  0x84380,  0xB8B60,  0xB9BB0 },

		// CacheShaderValidation & CrashFixes
		/* LoadShader                       */ { 0x105390, 0x1054B0, 0x1A0BC0, 0x1A21B0 },
		/* ValidateTechnique                */ { 0x1052A0, 0x1053C0, 0x1A0AD0, 0x1A20C0 },

		// ReduceTextureMemory
		/* RebindTextures                   */ {  0x16BA0,  0x16CC0,  0x218F0,  0x21AA0 },

		// ConsoleEnabled
		/* Console_CursorLock               */ { 0x16ABB4,      0x0, 0x20EBEC, 0x210BEC },
		/* Console_CvarListHead             */ { 0x1773D4,      0x0, 0x21C3B4, 0x21E414 },
		/* Console_CvarArrayStart           */ { 0x16D0F8,      0x0, 0x2126C8, 0x2146D8 },
		/* Console_CvarArrayEnd             */ { 0x16DAB8,      0x0, 0x213088, 0x215098 },
		/* Console_VtableFloat              */ { 0x15E698,      0x0, 0x1FEBF8, 0x200C48 },
		/* Console_VtableInt                */ { 0x15E6A0,      0x0, 0x1FEC00, 0x200C50 },
		/* Console_Present                  */ {  0xF8730,  0xF8850, 0x18ED10, 0x190310 },
		/* Console_ResetDevice              */ {  0xF9350,      0x0, 0x18FAA0, 0x1910D0 },
		/* Console_WindowProc               */ {  0x7D9C0,      0x0,  0xAF650,  0xB06B0 },
		/* Console_Print                    */ {  0x90C70,      0x0,  0xCA780,  0xCB7F0 },
		/* Console_ClientManager            */ { 0x16FB50,      0x0, 0x213BA8, 0x215BC8 },
		/* Console_ServerManager            */ { 0x172484,      0x0, 0x21654C, 0x21856C },
		/* Console_ExecuteCommand           */ {  0x16480,      0x0,  0x20E30,  0x20FE0 },
		/* Console_DebugLevel               */ { 0x16F6C4,      0x0, 0x21370C, 0x21572C },
		/* Console_GetEngineVars            */ {  0x19CF0,      0x0,  0x25C00,  0x25DD0 },
		/* Console_GetNumEngineVars         */ {  0x19D00,      0x0,  0x25C10,  0x25DE0 },

		// ConsoleDebugTools
		/* Console_ClientInterface          */ { 0x16A2A8,      0x0, 0x20E2E0, 0x2102E0 },
		/* Console_ServerInterface          */ { 0x16BCF8, 0x16BCF8, 0x20FD30, 0x211D38 },
		/* Console_ClientCommon             */ { 0x169F60,      0x0, 0x20DF98, 0x20FF98 },
		/* Console_UpdateObject             */ {  0x573E0,      0x0,  0x79900,  0x7A590 },

		// ButtonGlyphs
		/* TextureDataConstructor           */ { 0x122FD0,      0x0, 0x186940,      0x0 },
		/* TextureDataDestructor            */ { 0x123000,      0x0, 0x186970,      0x0 },
		/* ReadDDSTextureData               */ { 0x123EC0,      0x0, 0x1D3BF0,      0x0 },

		// DX12Mode
		/* Direct3DCreate9Import            */ { 0x14C4E0, 0x14C4E0, 0x1EA654, 0x1EC668 },

		// ExpansionsMenu
		/* CommandLine                      */ { 0x1754B4,      0x0,      0x0,      0x0 },
		/* WindowTitle                      */ { 0x16C2D4,      0x0,      0x0,      0x0 },
		/* SetUserDirectory                 */ { 0x12C470,      0x0,      0x0,      0x0 },
		/* ClientGlobals                    */ { 0x16C288,      0x0,      0x0,      0x0 },
		/* ClientMgr                        */ { 0x16F94C,      0x0,      0x0,      0x0 },
		/* ClientSoundMgr                   */ { 0x172B90,      0x0,      0x0,      0x0 },
		/* CreateClientMgr                  */ {  0x10940,      0x0,      0x0,      0x0 },
		/* InitClient                       */ {  0x7D800,      0x0,      0x0,      0x0 },
		/* EndShell                         */ {   0xDD80,      0x0,      0x0,      0x0 },
		/* TermRenderer                     */ {  0x84410,      0x0,      0x0,      0x0 },
		/* TermClientMgr                    */ {  0x10980,      0x0,      0x0,      0x0 },
		/* ClientMgrDestructor              */ {  0x10830,      0x0,      0x0,      0x0 },
		/* ClientMgrDeleteCall              */ {  0x7DFEC,      0x0,      0x0,      0x0 },
		/* GetFileMgr                       */ {  0x1C2B0,      0x0,      0x0,      0x0 },
		/* CloseFileTree                    */ {  0x1C100,      0x0,      0x0,      0x0 },
		/* FreeModelFiles                   */ { 0x147F30,      0x0,      0x0,      0x0 },
		/* FreeVertexLayouts                */ { 0x14AF80,      0x0,      0x0,      0x0 },
		/* FreeShaders                      */ { 0x14B080,      0x0,      0x0,      0x0 },
		/* FreeShaderFiles                  */ { 0x14B970,      0x0,      0x0,      0x0 },
		/* FreeMeshDeclarations             */ { 0x14B9B0,      0x0,      0x0,      0x0 },
		/* FreeModelDeclarations            */ { 0x14B9C0,      0x0,      0x0,      0x0 },
		/* ShaderListState                  */ { 0x1774E0,      0x0,      0x0,      0x0 },
		/* BlurDeclaration                  */ { 0x1773C8,      0x0,      0x0,      0x0 },
		/* DeclarationMap                   */ { 0x178378,      0x0,      0x0,      0x0 },
		/* EraseDeclarations                */ { 0x1154E0,      0x0,      0x0,      0x0 },
		/* DeclarationAddRef                */ { 0x1154B0,      0x0,      0x0,      0x0 },
		/* DynamicTexturePool               */ { 0x16D07C,      0x0,      0x0,      0x0 },
		/* ReleaseDynamicTexture            */ {  0xF7700,      0x0,      0x0,      0x0 },
		/* ClientModel                      */ { 0x169F80,      0x0,      0x0,      0x0 },
		/* ServerModel                      */ { 0x16BC84,      0x0,      0x0,      0x0 },
		/* ClientPhysics                    */ { 0x169FB8,      0x0,      0x0,      0x0 },
		/* ServerPhysics                    */ { 0x16BCA4,      0x0,      0x0,      0x0 },
		/* ServerCommon                     */ { 0x16BC5C,      0x0,      0x0,      0x0 },
		/* GameUtil                         */ { 0x16DF34,      0x0,      0x0,      0x0 },
		/* TextureMgr                       */ { 0x16CFBC,      0x0,      0x0,      0x0 },
		/* RegisterInterface                */ {  0x28660,      0x0,      0x0,      0x0 },
		/* GetMasterDatabase                */ {  0x28A50,      0x0,      0x0,      0x0 },
		/* ServerInterfaceParam             */ {   0x657D,      0x0,      0x0,      0x0 },
		/* ServerShell1                     */ { 0x16F6DC,      0x0,      0x0,      0x0 },
		/* ServerShell2                     */ { 0x171E78,      0x0,      0x0,      0x0 },
		/* ServerShell3                     */ { 0x172314,      0x0,      0x0,      0x0 },
		/* ServerShell4                     */ { 0x172478,      0x0,      0x0,      0x0 },
		/* ServerShell5                     */ { 0x172578,      0x0,      0x0,      0x0 },
		/* OnPrecreateCall1                 */ {  0x2068C,      0x0,      0x0,      0x0 },
		/* OnPrecreateCall2                 */ {  0x57D83,      0x0,      0x0,      0x0 },
		/* OnPrecreateCall3                 */ {  0x60748,      0x0,      0x0,      0x0 },
		/* OnPrecreateCall4                 */ {  0x63298,      0x0,      0x0,      0x0 },
		/* MoveServerObject                 */ {  0x67510,      0x0,      0x0,      0x0 },
		/* ShaderParameterConstructor       */ { 0x106FA0,      0x0,      0x0,      0x0 },
		/* SetNodeTransformsCall            */ { 0x10EAC4,      0x0,      0x0,      0x0 },
		/* SetObjectTransformsCall          */ { 0x10FCBC,      0x0,      0x0,      0x0 },
		/* GetMaterialPath                  */ {  0x361B0,      0x0,      0x0,      0x0 },
		/* GetMaterialMgr                   */ { 0x103440,      0x0,      0x0,      0x0 },
		/* LoadMaterial                     */ { 0x103240,      0x0,      0x0,      0x0 },
		/* GetMaterialValue                 */ {  0xFF350,      0x0,      0x0,      0x0 },
		/* ReleaseMaterial                  */ { 0x111A90,      0x0,      0x0,      0x0 },
		/* FreeModel                        */ {  0x37100,      0x0,      0x0,      0x0 },
		/* IsDrawnBefore                    */ { 0x10E070,      0x0,      0x0,      0x0 },
		/* LoadChildModel                   */ {  0x31730,      0x0,      0x0,      0x0 },
		/* LoadChildModelCall               */ {  0x32985,      0x0,      0x0,      0x0 },
		/* ChildModelCountBits1             */ {  0x54D83,      0x0,      0x0,      0x0 },
		/* ChildModelCountBits2             */ {  0x54DF0,      0x0,      0x0,      0x0 },
		/* ChildModelCountBits3             */ {  0x64DEA,      0x0,      0x0,      0x0 },
		/* CreateServerSound                */ {  0x71720,      0x0,      0x0,      0x0 },
		/* CreateServerSoundCall            */ {  0x5AB17,      0x0,      0x0,      0x0 },
		/* SetServerSoundVolume             */ {  0x5A7D0,      0x0,      0x0,      0x0 },
		/* ServerMgr                        */ { 0x17258C,      0x0, 0x216654, 0x218674 },
		/* GetServerSound                   */ {  0x72C40,      0x0,      0x0,      0x0 },
		/* GetClientByIndex                 */ {  0x72B40,      0x0,      0x0,      0x0 },
		/* WriteSound                       */ {  0x55220,      0x0,      0x0,      0x0 },
		/* WriteBits                        */ {  0x49660,      0x0,      0x0,      0x0 },
		/* ReadSound                        */ {  0x65750,      0x0,      0x0,      0x0 },
		/* ReadSoundCall                    */ {   0xE790,      0x0,      0x0,      0x0 },
		/* ReadBits                         */ {  0x49510,      0x0,      0x0,      0x0 },
		/* SetClientSoundVolume             */ {  0x68BF0,      0x0,      0x0,      0x0 },
	};
}

uintptr_t GetAddress(Addr id)
{
	uintptr_t offset = kAddressTable[static_cast<size_t>(id)][g_State.ExecutableGame];
	if (offset == 0)
		return 0;

	return g_State.BaseAddress + offset;
}

IDirect3DDevice9* GetRendererDevice()
{
	return *reinterpret_cast<IDirect3DDevice9**>(GetAddress(Addr::RendererDevice));
}
